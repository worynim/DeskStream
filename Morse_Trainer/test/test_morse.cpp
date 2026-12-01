// worynim@gmail.com
/** @file test_morse.cpp  @brief 부호표·소리 목록 검사 */
#include <string.h>
#include "check.h"
#include "morse_code.h"
using namespace mt;

int main() {
    CHECK(strcmp(morseEncode('A'), ".-") == 0);
    CHECK(strcmp(morseEncode('s'), "...") == 0);
    CHECK(strcmp(morseEncode('0'), "-----") == 0);
    CHECK(morseEncode('#') == nullptr);
    CHECK_EQ(morseDecode("...---..."), 0);
    CHECK_EQ(morseDecode(""), 0);
    // 모든 글자가 왕복되고 부호가 겹치지 않는다
    for (int i = 0; i < morseTableSize(); i++) {
        char c = morseTableChar(i);
        CHECK_EQ(morseDecode(morseEncode(c)), c);
        for (int j = i + 1; j < morseTableSize(); j++)
            CHECK(strcmp(morseEncode(c), morseEncode(morseTableChar(j))) != 0);
    }
    // Koch 순서 글자는 모두 표에 있다
    const char* koch = "KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X";
    CHECK_EQ(strlen(koch), 41);
    for (const char* p = koch; *p; p++) CHECK(morseEncode(*p) != nullptr);

    // 소리 목록: "ET A" → E(.) 글자 간격, T(-) 단어 간격, A(.-)
    ToneStep t[16];
    int n = morseToTones("ET A", 100, 700, t, 16);
    CHECK_EQ(n, 4);
    CHECK_EQ(t[0].durMs, 100); CHECK_EQ(t[0].gapMs, 300);
    CHECK_EQ(t[1].durMs, 300); CHECK_EQ(t[1].gapMs, 700);
    CHECK_EQ(t[2].durMs, 100); CHECK_EQ(t[2].gapMs, 100);
    CHECK_EQ(t[3].durMs, 300); CHECK_EQ(t[3].gapMs, 300);
    CHECK_EQ(t[0].freq, 700);
    CHECK_EQ(morseToTones("SOS", 50, 700, t, 4), 4);   // 넘치면 자름
    CHECK_EQ(morseToTones("#", 50, 700, t, 4), 0);
    return g_fail ? 1 : 0;
}
