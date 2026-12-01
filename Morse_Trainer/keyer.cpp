// worynim@gmail.com
/**
 * @file keyer.cpp
 * @brief 전신 키 판정 구현
 */
#include "keyer.h"

#include <string.h>

#include "morse_code.h"

namespace mt {

uint32_t isqrt32(uint32_t v) {
    uint32_t r = 0, bit = 1UL << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

static uint16_t clampDot(uint32_t d) {
    if (d < kMinDotMs) return kMinDotMs;
    if (d > kMaxDotMs) return kMaxDotMs;
    return (uint16_t)d;
}

void Keyer::setDot(uint32_t dot) {
    _dot = clampDot(dot);
    _dash = (uint16_t)(_dot * 3);
}

void Keyer::reset(uint16_t dotMs) {
    setDot(dotMs);
    _histN = _histPos = 0;
    _down = false;
    clearPattern();
    if (_fixedWpm) setDot(1200 / _fixedWpm);
}

void Keyer::setFixedWpm(uint8_t wpm) {
    _fixedWpm = wpm;
    if (wpm) setDot(1200 / wpm);
    _histN = _histPos = 0;   // 고정 → 자동으로 돌아오면 지금 속도에서 새로 배운다
}

uint16_t Keyer::thresholdMs() const { return (uint16_t)isqrt32((uint32_t)_dot * _dash); }

uint16_t Keyer::unitMs() const {
    if (_fixedWpm) return _dot;
    return (uint16_t)((_dot + _dash / 3) / 2);
}

uint8_t Keyer::wpm() const {
    uint32_t w = (1200 + unitMs() / 2) / unitMs();
    return (uint8_t)(w > 99 ? 99 : w);
}

void Keyer::clearPattern() {
    _pattern[0] = 0;
    _len = _dots = _count = 0;
    _spacePending = false;
}

void Keyer::down(uint32_t t) {
    if (_down) return;
    _down = true;
    _downAt = t;
}

/** 로그 거리 비교: a가 b보다 x에 가까운가 (|ln(x/a)| < |ln(x/b)| ⇔ max(x,a)/min(x,a) < …) */
static bool closerLog(uint32_t x, uint32_t a, uint32_t b) {
    // 비율 x/a 와 b/x (또는 역수)를 정수 곱으로 비교한다
    const uint64_t ra_n = x > a ? x : a, ra_d = x > a ? a : x;   // ≥1
    const uint64_t rb_n = x > b ? x : b, rb_d = x > b ? b : x;
    return ra_n * rb_d < rb_n * ra_d;
}

void Keyer::adapt(uint16_t ms) {
    _hist[_histPos] = ms;
    _histPos = (_histPos + 1) % kHistory;
    if (_histN < kHistory) _histN++;

    uint16_t s[kHistory];
    memcpy(s, _hist, sizeof(uint16_t) * _histN);
    for (int i = 1; i < _histN; i++)   // 삽입 정렬 (최대 8개)
        for (int j = i; j > 0 && s[j - 1] > s[j]; j--) {
            uint16_t tmp = s[j];
            s[j] = s[j - 1];
            s[j - 1] = tmp;
        }

    // 이웃 사이 비율이 가장 큰 곳에서 나눈다. 그 비율이 1.8배 이상이어야 두 무리로 본다
    int split = -1;
    uint32_t bestN = 18, bestD = 10;   // 1.8
    for (int i = 0; i + 1 < _histN; i++) {
        if ((uint32_t)s[i + 1] * bestD >= (uint32_t)s[i] * bestN) {
            bestN = s[i + 1];
            bestD = s[i];
            split = i;
        }
    }
    if (split >= 0) {
        uint32_t lo = 0, hi = 0;
        for (int i = 0; i <= split; i++) lo += s[i];
        for (int i = split + 1; i < _histN; i++) hi += s[i];
        lo /= (uint32_t)(split + 1);
        hi /= (uint32_t)(_histN - split - 1);
        _dot = clampDot(lo);
        _dash = (uint16_t)(hi < (uint32_t)_dot * 2 ? _dot * 2 : (hi > (uint32_t)_dot * 6 ? _dot * 6 : hi));
        return;
    }
    // 한 무리뿐: 그 평균이 점 쪽인지 선 쪽인지 보고 그쪽만 옮긴다 (선:점 = 3:1 유지)
    uint32_t avg = 0;
    for (int i = 0; i < _histN; i++) avg += s[i];
    avg /= (uint32_t)_histN;
    if (closerLog(avg, _dot, _dash)) setDot(avg);
    else setDot(avg / 3);
}

KeyEvent Keyer::up(uint32_t t) {
    KeyEvent ev;
    if (!_down) return ev;
    _down = false;
    const uint32_t ms = t - _downAt;
    if (ms < kMinPressMs) return ev;   // 잡음 — 놓은 시각도 갱신하지 않는다
    _upAt = t;
    const uint16_t d = (uint16_t)(ms > 60000 ? 60000 : ms);

    if (!_fixedWpm) adapt(d);
    const char el = d >= thresholdMs() ? '-' : '.';

    if (_spacePending) _spacePending = false;   // 띄어쓰기 전에 다시 쳤다 → 같은 단어
    if (_len < kMaxElements) {
        _pattern[_len++] = el;
        _pattern[_len] = 0;
    }
    _count++;
    if (el == '.') _dots++;

    ev.type = KeyEv::Element;
    ev.element = el;
    return ev;
}

KeyEvent Keyer::poll(uint32_t t) {
    KeyEvent ev;
    if (_down) return ev;
    const uint32_t idle = t - _upAt;
    if (_count > 0 && idle >= charGapMs()) {
        if (_dots == _count && _count >= kErrorDots) {
            ev.type = KeyEv::Error;
        } else {
            ev.type = KeyEv::Char;
            memcpy(ev.pattern, _pattern, sizeof(ev.pattern));
            ev.ch = _count > kMaxElements ? 0 : morseDecode(_pattern);
        }
        const bool wasError = ev.type == KeyEv::Error;
        clearPattern();
        _spacePending = !wasError;
        return ev;
    }
    if (_spacePending && idle >= wordGapMs()) {
        _spacePending = false;
        ev.type = KeyEv::Space;
    }
    return ev;
}

}  // namespace mt
