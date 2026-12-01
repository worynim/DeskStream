// worynim@gmail.com
/** @file test_text_log.cpp  @brief 글자 기록 — 띄어쓰기 정리, 지우기, 줄 나누기, 꼬리 */
#include <string.h>
#include "check.h"
#include "text_log.h"
using namespace mt;

static void addStr(TextLog& t, const char* s) { for (; *s; s++) t.add(*s); }

int main() {
    TextLog t;
    t.add(' ');
    CHECK_EQ(t.length(), 0);
    addStr(t, "HI  THERE");
    CHECK(strcmp(t.text(), "HI THERE") == 0);
    t.backspace();
    CHECK(strcmp(t.text(), "HI THER") == 0);
    addStr(t, "E ");
    t.backspace();   // 끝 띄어쓰기와 E를 함께
    CHECK(strcmp(t.text(), "HI THER") == 0);

    char lines[6][kTextCols + 1];
    t.clear();
    CHECK_EQ(t.tailLines(lines, 6), 0);
    addStr(t, "CQ CQ DE HL1ABC HL1ABC K");   // 14칸 줄
    int n = t.tailLines(lines, 6);
    CHECK_EQ(n, 3);
    CHECK(strcmp(lines[0], "CQ CQ DE") == 0);
    CHECK(strcmp(lines[1], "HL1ABC HL1ABC") == 0);
    CHECK(strcmp(lines[2], "K") == 0);
    // 14자보다 긴 단어는 잘린다
    t.clear();
    addStr(t, "ABCDEFGHIJKLMNOPQRS");
    n = t.tailLines(lines, 6);
    CHECK_EQ(n, 2);
    CHECK(strcmp(lines[0], "ABCDEFGHIJKLMN") == 0);
    CHECK(strcmp(lines[1], "OPQRS") == 0);
    // 마지막 줄들만
    t.clear();
    for (int i = 0; i < 10; i++) addStr(t, "ABCDEFGHIJKLM ");
    n = t.tailLines(lines, 3);
    CHECK_EQ(n, 3);
    for (int i = 0; i < 3; i++) CHECK(strcmp(lines[i], "ABCDEFGHIJKLM") == 0);
    // 버퍼 넘침
    t.clear();
    for (int i = 0; i < 400; i++) t.add((char)('A' + i % 26));
    CHECK(t.length() <= TextLog::kCap);
    CHECK_EQ(t.text()[t.length() - 1], 'A' + 399 % 26);
    // 꼬리
    t.clear();
    addStr(t, "HELLO WORLD FOO");
    CHECK(strcmp(t.tail(100), "HELLO WORLD FOO") == 0);
    CHECK(strcmp(t.tail(9), "FOO") == 0);
    CHECK(strcmp(t.tail(11), "WORLD FOO") == 0);
    t.clear();
    addStr(t, "ABCDEFGHIJ");
    CHECK(strcmp(t.tail(4), "GHIJ") == 0);
    return g_fail ? 1 : 0;
}
