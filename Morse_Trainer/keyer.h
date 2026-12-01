// worynim@gmail.com
/**
 * @file keyer.h
 * @brief 전신 키 판정 — 누른 길이로 점·선을, 쉰 길이로 글자 끝·띄어쓰기를 정한다
 * @details 자동 속도(AUTO): 최근 누름 길이 kHistory개를 정렬해 가장 크게 벌어지는 곳(비율)에서
 *          짧은 무리(점)와 긴 무리(선)로 나누고, 두 무리 평균의 기하평균을 점/선 경계로 쓴다.
 *          한 무리뿐이면(점만 또는 선만 쳤을 때) 지금 점·선 평균 중 가까운 쪽(로그 거리)으로 보고 그쪽만 고친다.
 *          그래서 처음 속도가 많이 달라도 점과 선을 한 번씩 치면 바로 맞춰진다.
 *          고정 속도: 점 = 1200/WPM, 선 = 점 × 3.
 *
 *          시간은 호출하는 쪽이 넘긴다(ms) — Arduino 의존 없음, 호스트 테스트 test/test_keyer.cpp.
 */
#ifndef MORSE_TRAINER_KEYER_H
#define MORSE_TRAINER_KEYER_H

#include <stdint.h>

#include "config.h"

namespace mt {

enum class KeyEv : uint8_t {
    None,
    Element,   ///< 점 또는 선 하나 (element)
    Char,      ///< 글자 끝 — ch (표에 없으면 0), pattern
    Error,     ///< 정정 부호 (점 kErrorDots개 이상) — 한 글자 지우기
    Space,     ///< 단어 띄어쓰기
};

struct KeyEvent {
    KeyEv type = KeyEv::None;
    char element = 0;                  ///< '.' 또는 '-' (Element)
    char ch = 0;                       ///< 풀이 글자 (Char)
    char pattern[kMaxElements + 1] = {0};   ///< 친 점·선 (Char)
};

class Keyer {
public:
    static constexpr int kHistory = 8;

    /** 자동 속도의 출발점(점 길이 ms)을 정하고 진행 중인 글자·기록을 지운다 */
    void reset(uint16_t dotMs);
    /** 0 = 자동, 그 밖 = 고정 WPM */
    void setFixedWpm(uint8_t wpm);
    uint8_t fixedWpm() const { return _fixedWpm; }

    void down(uint32_t t);
    /** 놓음 — 점/선이 정해지면 Element, 너무 짧으면 None */
    KeyEvent up(uint32_t t);
    /** 놓인 채 쉰 시간으로 글자 끝·띄어쓰기를 낸다. 루프마다 부른다 */
    KeyEvent poll(uint32_t t);
    /** 진행 중인 글자를 버린다 (띄어쓰기 대기도) */
    void clearPattern();

    bool isDown() const { return _down; }
    uint32_t downSince() const { return _downAt; }
    uint32_t lastUp() const { return _upAt; }
    const char* pattern() const { return _pattern; }
    int patternLen() const { return _len; }
    /** 띄어쓰기를 기다리는 중인가 (글자를 냈고 아직 다음 누름 없음) */
    bool spacePending() const { return _spacePending; }

    uint16_t dotMs() const { return _dot; }
    uint16_t dashMs() const { return _dash; }
    /** 이 길이 이상 누르면 선 */
    uint16_t thresholdMs() const;
    /** 한 단위 (글자·단어 간격 기준) */
    uint16_t unitMs() const;
    uint16_t charGapMs() const { return (uint16_t)(unitMs() * kCharGapX10 / 10); }
    uint16_t wordGapMs() const { return (uint16_t)(unitMs() * kWordGapX10 / 10); }
    uint8_t wpm() const;

private:
    void adapt(uint16_t ms);
    void setDot(uint32_t dot);

    bool _down = false;
    uint32_t _downAt = 0;
    uint32_t _upAt = 0;
    uint8_t _fixedWpm = 0;
    uint16_t _dot = 100;
    uint16_t _dash = 300;

    uint16_t _hist[kHistory] = {0};
    int _histN = 0;
    int _histPos = 0;

    char _pattern[kMaxElements + 1] = {0};
    int _len = 0;
    int _dots = 0;          ///< 이 글자에서 친 수 (넘침 포함) — 모두 점이면 _dots == _count
    int _count = 0;
    bool _spacePending = false;
};

/** 정수 제곱근 (내림) */
uint32_t isqrt32(uint32_t v);

}  // namespace mt

#endif
