// worynim@gmail.com
/**
 * @file morse_code.cpp
 * @brief 국제 모스 부호표 구현 (ITU-R M.1677-1)
 */
#include "morse_code.h"

#include <string.h>

namespace mt {

namespace {

struct Entry {
    char ch;
    const char* code;
};

const Entry kTable[] = {
    {'A', ".-"},     {'B', "-..."},   {'C', "-.-."},   {'D', "-.."},    {'E', "."},
    {'F', "..-."},   {'G', "--."},    {'H', "...."},   {'I', ".."},     {'J', ".---"},
    {'K', "-.-"},    {'L', ".-.."},   {'M', "--"},     {'N', "-."},     {'O', "---"},
    {'P', ".--."},   {'Q', "--.-"},   {'R', ".-."},    {'S', "..."},    {'T', "-"},
    {'U', "..-"},    {'V', "...-"},   {'W', ".--"},    {'X', "-..-"},   {'Y', "-.--"},
    {'Z', "--.."},
    {'0', "-----"},  {'1', ".----"},  {'2', "..---"},  {'3', "...--"},  {'4', "....-"},
    {'5', "....."},  {'6', "-...."},  {'7', "--..."},  {'8', "---.."},  {'9', "----."},
    {'.', ".-.-.-"}, {',', "--..--"}, {'?', "..--.."}, {'/', "-..-."},  {'=', "-...-"},
    {'-', "-....-"}, {'\'', ".----."}, {'(', "-.--."}, {')', "-.--.-"}, {':', "---..."},
    {'+', ".-.-."},  {'@', ".--.-."}, {'"', ".-..-."}, {'!', "-.-.--"}, {'&', ".-..."},
    {';', "-.-.-."},
};
const int kTableSize = sizeof(kTable) / sizeof(kTable[0]);

}  // namespace

const char* morseEncode(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (int i = 0; i < kTableSize; i++)
        if (kTable[i].ch == c) return kTable[i].code;
    return nullptr;
}

char morseDecode(const char* pattern) {
    if (!pattern || !*pattern) return 0;
    for (int i = 0; i < kTableSize; i++)
        if (strcmp(kTable[i].code, pattern) == 0) return kTable[i].ch;
    return 0;
}

int morseToTones(const char* text, unsigned short unitMs, unsigned short hz, ToneStep* out, int max) {
    int n = 0;
    for (const char* p = text; p && *p; p++) {
        if (*p == ' ') {
            if (n > 0) out[n - 1].gapMs = (unsigned short)(unitMs * 7);
            continue;
        }
        const char* code = morseEncode(*p);
        if (!code) continue;
        for (const char* e = code; *e; e++) {
            if (n >= max) return n;
            out[n].freq = hz;
            out[n].durMs = (unsigned short)(*e == '-' ? unitMs * 3 : unitMs);
            out[n].gapMs = (unsigned short)(e[1] ? unitMs : unitMs * 3);
            n++;
        }
    }
    return n;
}

int morseTableSize() { return kTableSize; }
char morseTableChar(int i) { return (i >= 0 && i < kTableSize) ? kTable[i].ch : 0; }

}  // namespace mt
