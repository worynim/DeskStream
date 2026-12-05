// worynim@gmail.com
/**
 * @file word_practice.cpp
 * @brief 단어 맞추기 모드 구현
 */
#include "word_practice.h"

#include <string.h>

#include "word_list.h"

namespace mt {

void WordPractice::begin(uint8_t level, uint32_t seed) {
    _rng = seed ? seed : 0x9E3779B9u;
    resetScore();
    _index = -1;
    setLevel(level);
}

void WordPractice::setLevel(uint8_t level) {
    if (level < 1) level = 1;
    if (level > kWordLevels) level = kWordLevels;
    _level = level;
    _recentBits = 0;
    _recentCount = 0;
    _index = -1;
    next();
}

void WordPractice::resetScore() { _tries = _hits = _streak = _best = 0; }

uint32_t WordPractice::rand32() {   // xorshift32
    _rng ^= _rng << 13;
    _rng ^= _rng >> 17;
    _rng ^= _rng << 5;
    return _rng;
}

const char* WordPractice::next() {
    const int n = wordCount(_level);
    if (n <= 1) {
        _index = 0;
    } else if (_index < 0) {
        _index = (int)(rand32() % (uint32_t)n);
    } else {
        int r = (int)(rand32() % (uint32_t)(n - 1));   // 직전 단어를 뺀 나머지에서
        if (r >= _index) r++;
        _index = r;
    }
    _done = 0;
    _missed = false;
    return current();
}

const char* WordPractice::current() const { return wordAt(_level, _index); }

int WordPractice::length() const { return (int)strlen(current()); }

char WordPractice::expected() const { return _done < length() ? current()[_done] : 0; }

WordPractice::Result WordPractice::answer(char ch) {
    const char want = expected();
    if (!want) return WordDone;
    if (ch == 0 || ch != want) {
        _missed = true;
        return Wrong;
    }
    _done++;
    if (_done < length()) return Right;

    // 단어 끝
    _lastOk = !_missed;
    _tries++;
    if (_lastOk) {
        _hits++;
        _streak++;
        if (_streak > _best) _best = _streak;
    } else {
        _streak = 0;
    }
    _recentBits = (_recentBits << 1) | (_lastOk ? 1u : 0u);
    if (_recentCount < kWordWindow) _recentCount++;
    return WordDone;
}

uint8_t WordPractice::accuracy() const { return _tries ? (uint8_t)((_hits * 100u + _tries / 2) / _tries) : 0; }

uint8_t WordPractice::recentHits() const {
    const uint32_t mask = _recentCount >= 32 ? 0xFFFFFFFFu : ((1u << _recentCount) - 1u);
    return (uint8_t)__builtin_popcount(_recentBits & mask);
}

bool WordPractice::levelUpDue() const {
    return _level < kWordLevels && _recentCount >= kWordWindow &&
           recentHits() * 100u >= (uint32_t)kWordUpPct * kWordWindow;
}

}  // namespace mt
