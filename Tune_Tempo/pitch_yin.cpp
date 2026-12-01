// worynim@gmail.com
/**
 * @file pitch_yin.cpp
 * @brief YIN 음높이 검출 구현
 */
#include "pitch_yin.h"

namespace tt {

static const int kMaxTauCap = 512;

Yin::Yin(const YinConfig& cfg) : _cfg(cfg) {
    _dprime = new float[kMaxTauCap + 2];
    _d = new float[kMaxTauCap + 2];
    _scaled = new int16_t[_cfg.windowSize];
}

Yin::~Yin() {
    delete[] _dprime;
    delete[] _d;
    delete[] _scaled;
}

int Yin::maxTau(float fs) const {
    int t = (int)(fs / _cfg.minFreqHz) + 1;
    if (t > kMaxTauCap) t = kMaxTauCap;
    if (t > _cfg.windowSize / 2) t = _cfg.windowSize / 2;
    return t;
}

int Yin::minTau(float fs) const {
    int t = (int)(fs / _cfg.maxFreqHz);
    return t < 2 ? 2 : t;
}

YinResult Yin::detect(const int16_t* x, float fs) {
    YinResult r;
    const int tauMax = maxTau(fs);
    const int tauMin = minTau(fs);
    const int w = _cfg.windowSize - tauMax;  // 적분 길이
    if (w <= 0 || tauMin >= tauMax - 1) return r;

    // 0) 32비트 누적이 넘치지 않게 필요하면 오른쪽 시프트한 사본을 쓴다.
    //    (2·최대값)² × w < 2^32 이면 시프트 없음. 지금 마이크 신호(±수백)는 대부분 시프트 없이 지나간다.
    //    ESP32-C3(RV32)에서 int64 누적은 int32보다 2배 가까이 느리다.
    int maxAbs = 0;
    for (int i = 0; i < _cfg.windowSize; i++) {
        int v = x[i] < 0 ? -x[i] : x[i];
        if (v > maxAbs) maxAbs = v;
    }
    int shift = 0;
    while ((uint64_t)((2 * maxAbs) >> shift) * (uint64_t)((2 * maxAbs) >> shift) * (uint64_t)w > 0xFFFFFFFFull) shift++;
    const int16_t* src = x;
    if (shift > 0) {
        for (int i = 0; i < _cfg.windowSize; i++) _scaled[i] = (int16_t)(x[i] >> shift);
        src = _scaled;
    }

    // 1) 차분 함수 + 2) 누적 평균 정규화
    _dprime[0] = 1.0f;
    float running = 0.0f;
    const int w4 = w & ~3;
    for (int tau = 1; tau <= tauMax; tau++) {
        uint32_t d = 0;
        const int16_t* a = src;
        const int16_t* b = src + tau;
        int j = 0;
        for (; j < w4; j += 4) {
            int32_t d0 = a[j] - b[j], d1 = a[j + 1] - b[j + 1], d2 = a[j + 2] - b[j + 2], d3 = a[j + 3] - b[j + 3];
            d += (uint32_t)(d0 * d0) + (uint32_t)(d1 * d1) + (uint32_t)(d2 * d2) + (uint32_t)(d3 * d3);
        }
        for (; j < w; j++) {
            int32_t df = a[j] - b[j];
            d += (uint32_t)(df * df);
        }
        float df = (float)d;
        running += df;
        _d[tau] = df;
        _dprime[tau] = running > 0.0f ? df * (float)tau / running : 1.0f;
    }

    // 3) 문턱값 아래로 처음 내려간 뒤의 극소
    int best = -1;
    for (int tau = tauMin; tau < tauMax; tau++) {
        if (_dprime[tau] < _cfg.threshold) {
            while (tau + 1 < tauMax && _dprime[tau + 1] < _dprime[tau]) tau++;
            best = tau;
            break;
        }
    }
    if (best < 0) {
        // 문턱값 아래가 없으면 전역 최소를 보고하되 voiced=false
        best = tauMin;
        for (int tau = tauMin + 1; tau < tauMax; tau++)
            if (_dprime[tau] < _dprime[best]) best = tau;
        r.aperiodicity = _dprime[best];
        r.tau = (float)best;
        r.freqHz = fs / r.tau;
        return r;
    }

    // 4) 포물선 보간
    float t = (float)best;
    if (best > 1 && best < tauMax) {
        // 보간은 정규화 전 d(τ)로 한다 (d'는 τ에 비례하는 가중 때문에 작은 τ에서 꼭짓점이 치우친다)
        float s0 = _d[best - 1], s1 = _d[best], s2 = _d[best + 1];
        float den = s0 - 2.0f * s1 + s2;
        if (den > 0.0f) {
            float delta = 0.5f * (s0 - s2) / den;
            if (delta > -1.0f && delta < 1.0f) t += delta;
        }
    }
    r.voiced = true;
    r.tau = t;
    r.freqHz = fs / t;
    r.aperiodicity = _dprime[best];
    return r;
}

}  // namespace tt
