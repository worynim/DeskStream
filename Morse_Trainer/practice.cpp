// worynim@gmail.com
/**
 * @file practice.cpp
 * @brief 연습 모드 구현
 */
#include "practice.h"

namespace mt {

void Practice::begin(uint8_t level, uint32_t seed) {
    _rng = seed ? seed : 0x9E3779B9u;
    for (int i = 0; i < kMaxLevel; i++) _weight[i] = 1;
    resetScore();
    _target = 0;
    setLevel(level);
}

void Practice::setLevel(uint8_t level) {
    if (level < kMinLevel) level = kMinLevel;
    if (level > kMaxLevel) level = kMaxLevel;
    _level = level;
    _recentBits = 0;
    _recentCount = 0;
    next();
}

void Practice::resetScore() { _tries = _hits = _streak = _best = 0; }

uint32_t Practice::rand32() {   // xorshift32
    _rng ^= _rng << 13;
    _rng ^= _rng >> 17;
    _rng ^= _rng << 5;
    return _rng;
}

int Practice::indexOf(char c) const {
    for (int i = 0; i < _level; i++)
        if (kKochOrder[i] == c) return i;
    return -1;
}

char Practice::next() {
    const int last = indexOf(_target);
    uint32_t total = 0;
    for (int i = 0; i < _level; i++)
        if (i != last) total += _weight[i];
    uint32_t r = rand32() % total;
    for (int i = 0; i < _level; i++) {
        if (i == last) continue;
        if (r < _weight[i]) {
            _target = kKochOrder[i];
            return _target;
        }
        r -= _weight[i];
    }
    _target = kKochOrder[0];   // 도달하지 않음
    return _target;
}

void Practice::setTarget(char c) {
    if (indexOf(c) >= 0) _target = c;
}

bool Practice::answer(char ch) {
    _tries++;
    const int idx = indexOf(_target);
    const bool ok = ch != 0 && ch == _target;
    _recentBits = (_recentBits << 1) | (ok ? 1u : 0u);
    if (_recentCount < kLevelWindow) _recentCount++;
    if (ok) {
        _hits++;
        _streak++;
        if (_streak > _best) _best = _streak;
        if (idx >= 0 && _weight[idx] > 1) _weight[idx]--;
    } else {
        _streak = 0;
        if (idx >= 0) _weight[idx] = (uint8_t)(_weight[idx] + kMissWeight > kMaxWeight ? kMaxWeight : _weight[idx] + kMissWeight);
    }
    return ok;
}

uint8_t Practice::accuracy() const { return _tries ? (uint8_t)((_hits * 100u + _tries / 2) / _tries) : 0; }

uint8_t Practice::recentHits() const {
    const uint32_t mask = _recentCount >= 32 ? 0xFFFFFFFFu : ((1u << _recentCount) - 1u);
    return (uint8_t)__builtin_popcount(_recentBits & mask);
}

bool Practice::levelUpDue() const {
    return _level < kMaxLevel && _recentCount >= kLevelWindow &&
           recentHits() * 100u >= (uint32_t)kLevelUpPct * kLevelWindow;
}

uint8_t Practice::weight(char c) const {
    const int i = indexOf(c);
    return i >= 0 ? _weight[i] : 0;
}

}  // namespace mt
