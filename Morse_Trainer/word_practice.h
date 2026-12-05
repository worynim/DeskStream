// worynim@gmail.com
/**
 * @file word_practice.h
 * @brief 단어 맞추기 모드 — 단어를 내고 글자 하나씩 채점한다
 * @details 글자를 맞게 치면 다음 글자로, 틀리면 그 단어에 실수를 남기고 같은 글자를 다시 치게 한다.
 *          마지막 글자까지 치면 단어 끝: 실수가 없었으면 맞음. 점수는 단어 단위(맞음/시도, 연속).
 *          지금 레벨에서 최근 kWordWindow개 단어의 맞음/틀림을 기록해 레벨 올릴 때를 알려 준다.
 *          건너뛴 단어는 기록하지 않는다. Arduino 의존 없음 — 호스트 테스트 test/test_words.cpp.
 */
#ifndef MORSE_TRAINER_WORD_PRACTICE_H
#define MORSE_TRAINER_WORD_PRACTICE_H

#include <stdint.h>

#include "config.h"

namespace mt {

class WordPractice {
public:
    /** 글자 하나 채점 결과 */
    enum Result : uint8_t { Right, Wrong, WordDone };

    void begin(uint8_t level, uint32_t seed);
    /** 레벨을 바꾼다 (1~kWordLevels로 잘라 넣음). 새 단어를 뽑고 점수는 유지, 최근 기록은 비움 */
    void setLevel(uint8_t level);
    uint8_t level() const { return _level; }

    /** 새 단어 (직전 단어는 피한다). 진행·실수 표시를 비운다 */
    const char* next();
    /** 지금 단어 (Arduino의 word() 매크로와 겹치지 않게 current) */
    const char* current() const;
    /** 이미 맞게 친 글자 수 (= 다음에 칠 글자 위치) */
    uint8_t done() const { return _done; }
    /** 다음에 칠 글자 (단어 끝이면 0) */
    char expected() const;
    /** 이 단어에서 실수가 있었나 */
    bool missed() const { return _missed; }

    /** 친 글자를 채점한다 (0 = 표에 없는 부호 → 틀림). 단어가 끝난 뒤에는 무시하고 WordDone */
    Result answer(char ch);
    /** 마지막으로 끝난 단어를 실수 없이 맞혔나 */
    bool lastWordOk() const { return _lastOk; }

    void resetScore();
    uint16_t tries() const { return _tries; }
    uint16_t hits() const { return _hits; }
    uint16_t streak() const { return _streak; }
    uint16_t best() const { return _best; }
    uint8_t accuracy() const;

    uint8_t recentCount() const { return _recentCount; }
    uint8_t recentHits() const;
    /** 최근 kWordWindow개가 꽉 찼고 kWordUpPct% 이상 맞혔고 최대 레벨이 아니면 true */
    bool levelUpDue() const;

private:
    uint32_t rand32();
    int length() const;

    uint8_t _level = 1;
    int _index = -1;
    uint8_t _done = 0;
    bool _missed = false, _lastOk = false;
    uint32_t _rng = 1;
    uint16_t _tries = 0, _hits = 0, _streak = 0, _best = 0;
    uint32_t _recentBits = 0;   ///< 최근 단어 (bit0 = 마지막, 1 = 맞음)
    uint8_t _recentCount = 0;
};

}  // namespace mt

#endif
