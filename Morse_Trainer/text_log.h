// worynim@gmail.com
/**
 * @file text_log.h
 * @brief 풀이된 글자 기록 — 글자 추가·지우기와 화면 줄 나누기(단어 단위 줄바꿈)
 * @details 버퍼가 차면 앞에서부터 버린다. Arduino 의존 없음 — 호스트 테스트 test/test_text_log.cpp.
 */
#ifndef MORSE_TRAINER_TEXT_LOG_H
#define MORSE_TRAINER_TEXT_LOG_H

#include "config.h"

namespace mt {

class TextLog {
public:
    static constexpr int kCap = 160;

    void clear();
    /** 글자 추가. 띄어쓰기는 맨 앞·연속이면 무시 */
    void add(char c);
    /** 마지막 글자 지우기 (끝 띄어쓰기도 함께) */
    void backspace();
    const char* text() const { return _buf; }
    int length() const { return _len; }

    /**
     * @brief 줄 나누기 결과의 마지막 maxLines줄을 out에 채운다
     * @return 채운 줄 수. out[0]이 가장 오래된 줄. 단어가 한 줄보다 길면 그 단어는 글자 단위로 자른다
     */
    int tailLines(char out[][kTextCols + 1], int maxLines) const;

    /** 끝에서 최대 n글자 (마지막 단어 경계부터 시작하도록 앞을 자름) — 다시 듣기용 */
    const char* tail(int n) const;

private:
    char _buf[kCap + 1] = {0};
    int _len = 0;
};

}  // namespace mt

#endif
