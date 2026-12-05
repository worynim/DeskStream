// worynim@gmail.com
/**
 * @file word_list.h
 * @brief 단어 맞추기 모드의 단어 목록 — 난이도 5단계
 * @details L1 = 2~3글자 쉬운 단어, L2 = 4글자, L3 = 5글자, L4 = 6~7글자, L5 = 무전 약어·Q부호.
 *          모두 대문자·숫자이고 모스 부호표에 있는 글자만 쓴다 (test/test_words.cpp가 검사).
 *          Arduino 의존 없음. const 배열이라 플래시(rodata)에 남는다.
 */
#ifndef MORSE_TRAINER_WORD_LIST_H
#define MORSE_TRAINER_WORD_LIST_H

#include <stdint.h>

namespace mt {

/** 레벨 l(1~kWordLevels)의 단어 수. 범위 밖이면 0 */
int wordCount(uint8_t level);
/** 레벨 l의 i번째 단어. 범위 밖이면 "" */
const char* wordAt(uint8_t level, int i);
/** 레벨 설명 (화면용, 영문 짧게) */
const char* wordLevelName(uint8_t level);

}  // namespace mt

#endif
