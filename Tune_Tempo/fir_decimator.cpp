// worynim@gmail.com
/**
 * @file fir_decimator.cpp
 * @brief 저역 통과 FIR + 솎아내기 구현
 */
#include "fir_decimator.h"
#include <math.h>

namespace tt {

void FirDecimator::begin(float inFs, float cutoffHz, int taps, int factor) {
    if (taps > kMaxTaps) taps = kMaxTaps;
    if (taps < 1) taps = 1;
    if (factor < 1) factor = 1;
    _taps = taps;
    _factor = factor;
    const double pi = 3.14159265358979323846;
    const double fc = cutoffHz / inFs;  // 정규화 차단 (사이클/샘플)
    const double mid = (taps - 1) / 2.0;
    double h[kMaxTaps];
    double sum = 0;
    for (int i = 0; i < taps; i++) {
        double x = i - mid;
        double s = (x == 0) ? 2 * fc : sin(2 * pi * fc * x) / (pi * x);
        double w = (taps > 1) ? 0.54 - 0.46 * cos(2 * pi * i / (taps - 1)) : 1.0;
        h[i] = s * w;
        sum += h[i];
    }
    // DC 이득 1로 정규화 후 Q15. 반올림 오차로 합이 32768에서 벗어나면 가운데 탭에서 맞춘다.
    long total = 0;
    for (int i = 0; i < taps; i++) {
        _coef[i] = (int16_t)lround(h[i] / sum * 32768.0);
        total += _coef[i];
    }
    _coef[taps / 2] = (int16_t)(_coef[taps / 2] + (32768 - total));
    reset();
}

void FirDecimator::reset() {
    for (int i = 0; i < kMaxTaps; i++) _hist[i] = 0;
    _pos = 0;
    _phase = 0;
}

int FirDecimator::process(const int16_t* in, int n, int16_t* out) {
    int produced = 0;
    for (int k = 0; k < n; k++) {
        _hist[_pos] = in[k];
        _pos = (_pos + 1 == _taps) ? 0 : _pos + 1;
        if (++_phase < _factor) continue;
        _phase = 0;
        // _pos = 가장 오래된 샘플 위치
        int32_t acc = 0;
        int idx = _pos;
        for (int t = 0; t < _taps; t++) {
            acc += (int32_t)_coef[t] * _hist[idx];
            idx = (idx + 1 == _taps) ? 0 : idx + 1;
        }
        acc = (acc + (1 << 14)) >> 15;
        if (acc > 32767) acc = 32767;
        if (acc < -32768) acc = -32768;
        out[produced++] = (int16_t)acc;
    }
    return produced;
}

}  // namespace tt
