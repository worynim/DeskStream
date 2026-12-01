// worynim@gmail.com
/**
 * @file practice.h
 * @brief 연습 모드 — Koch 순서로 글자를 내고 채점한다. 자주 틀린 글자가 더 자주 나온다
 * @details 레벨 n = Koch 순서(kKochOrder)의 앞 n글자. 글자마다 가중치(기본 1)를 두고
 *          틀리면 +kMissWeight(최대 kMaxWeight), 맞히면 -1(최소 1). 가중치 비율로 뽑되 직전 글자는 피한다.
 *          지금 레벨에서 최근 kLevelWindow개 답의 맞음/틀림을 기록해 레벨 올릴 때를 알려 준다.
 *          Arduino 의존 없음 — 호스트 테스트 test/test_practice.cpp.
 */
#ifndef MORSE_TRAINER_PRACTICE_H
#define MORSE_TRAINER_PRACTICE_H

#include <stdint.h>

#include "config.h"

namespace mt {

class Practice {
public:
    void begin(uint8_t level, uint32_t seed);
    /** 레벨을 바꾼다 (범위 밖은 잘라 넣음). 문제를 새로 뽑고 점수는 유지, 최근 답 기록은 비움 */
    void setLevel(uint8_t level);
    uint8_t level() const { return _level; }
    /** 레벨에 들어 있는 글자들 (Koch 순서 앞부분) */
    const char* chars() const { return kKochOrder; }

    char target() const { return _target; }
    /** 새 문제를 뽑는다 */
    char next();
    /** 문제를 직접 정한다 (레벨 밖 글자면 무시) */
    void setTarget(char c);
    /** 친 글자를 채점한다 (0 = 표에 없는 부호 → 틀림). 맞으면 true. 문제는 바꾸지 않는다 */
    bool answer(char ch);
    void resetScore();

    uint16_t tries() const { return _tries; }
    uint16_t hits() const { return _hits; }
    uint16_t streak() const { return _streak; }
    uint16_t best() const { return _best; }
    /** 정확도 % (시도 0이면 0) */
    uint8_t accuracy() const;
    uint8_t weight(char c) const;

    /** 지금 레벨에서 기록된 최근 답 수 (최대 kLevelWindow) */
    uint8_t recentCount() const { return _recentCount; }
    /** 그중 맞힌 수 */
    uint8_t recentHits() const;
    /** 최근 kLevelWindow개가 꽉 찼고 kLevelUpPct% 이상 맞혔고 최대 레벨이 아니면 true */
    bool levelUpDue() const;

private:
    uint32_t rand32();
    int indexOf(char c) const;

    uint8_t _level = kDefaultLevel;
    uint8_t _weight[kMaxLevel] = {0};
    char _target = 0;
    uint32_t _rng = 1;
    uint16_t _tries = 0, _hits = 0, _streak = 0, _best = 0;
    uint32_t _recentBits = 0;   ///< 최근 답 (bit0 = 마지막, 1 = 맞음)
    uint8_t _recentCount = 0;
};

}  // namespace mt

#endif
