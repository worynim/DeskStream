// worynim@gmail.com
/**
 * @file morse_code.h
 * @brief 국제 모스 부호표 — 글자 ↔ 점·선 문자열 ("." = 점, "-" = 선)
 * @details 영문 대문자 26자, 숫자 10자, 문장부호 . , ? / = - ' ( ) : + @ " ! & ;
 *          Arduino에 의존하지 않는다 (호스트 테스트 test/test_morse.cpp).
 */
#ifndef MORSE_TRAINER_MORSE_CODE_H
#define MORSE_TRAINER_MORSE_CODE_H

namespace mt {

/** 글자의 부호 (소문자는 대문자로). 없으면 nullptr */
const char* morseEncode(char c);

/** 부호 → 글자. 표에 없으면 0 */
char morseDecode(const char* pattern);

/** 소리 한 토막 (ds::Note와 같은 모양) — freq 0 = 쉼 */
struct ToneStep {
    unsigned short freq;
    unsigned short durMs;
    unsigned short gapMs;
};

/**
 * @brief 글을 정석 간격(점 1·선 3·부호 사이 1·글자 사이 3·단어 사이 7단위)의 소리 목록으로 바꾼다
 * @return 채운 개수 (max를 넘는 뒤쪽은 버림). 표에 없는 글자는 건너뛴다
 */
int morseToTones(const char* text, unsigned short unitMs, unsigned short hz, ToneStep* out, int max);

/** 표에 있는 글자 수와 i번째 글자 (전체 목록 순회용) */
int morseTableSize();
char morseTableChar(int i);

}  // namespace mt

#endif
