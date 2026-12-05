// worynim@gmail.com
/** @file test_words.cpp  @brief 단어 맞추기 — 단어 목록 규칙, 뽑기, 글자 채점 흐름, 레벨 자동 올리기 */
#include <string.h>
#include "check.h"
#include "morse_code.h"
#include "word_list.h"
#include "word_practice.h"
using namespace mt;

/** 지금 단어를 실수 없이(또는 첫 글자에 한 번 틀리고) 끝까지 친다 */
static void typeWord(WordPractice& w, bool withMiss) {
    if (withMiss) CHECK(w.answer('#') == WordPractice::Wrong);
    const int n = (int)strlen(w.current());
    for (int i = 0; i < n; i++) {
        const WordPractice::Result r = w.answer(w.expected());
        CHECK(r == (i + 1 < n ? WordPractice::Right : WordPractice::WordDone));
    }
}

int main() {
    // 목록: 레벨별 개수·길이 규칙, 모든 글자 인코딩 가능, 레벨 안 중복 없음
    for (uint8_t l = 1; l <= kWordLevels; l++) {
        const int n = wordCount(l);
        CHECK(n >= 40 && n <= 80);
        CHECK(strlen(wordLevelName(l)) > 0);
        for (int i = 0; i < n; i++) {
            const char* w = wordAt(l, i);
            const int len = (int)strlen(w);
            switch (l) {
                case 1: CHECK(len >= 2 && len <= 3); break;
                case 2: CHECK_EQ(len, 4); break;
                case 3: CHECK_EQ(len, 5); break;
                case 4: CHECK(len >= 6 && len <= 7); break;
                default: CHECK(len >= 2 && len <= 7);
            }
            for (int k = 0; k < len; k++) {
                CHECK(w[k] >= '0' && w[k] <= 'Z' && !(w[k] > '9' && w[k] < 'A'));   // 대문자·숫자만
                CHECK(morseEncode(w[k]) != nullptr);
            }
            for (int j = 0; j < i; j++) CHECK(strcmp(w, wordAt(l, j)) != 0);
        }
    }
    CHECK_EQ(wordCount(0), 0);
    CHECK_EQ(wordCount(kWordLevels + 1), 0);
    CHECK(strcmp(wordAt(1, -1), "") == 0);

    // 뽑기: 레벨 범위 안, 직전 단어 피하기
    WordPractice w;
    w.begin(3, 11);
    CHECK_EQ(w.level(), 3);
    const char* prev = w.current();
    for (int i = 0; i < 300; i++) {
        const char* c = w.next();
        CHECK_EQ(strlen(c), 5);
        CHECK(strcmp(c, prev) != 0);
        prev = c;
    }
    w.setLevel(0);
    CHECK_EQ(w.level(), 1);
    w.setLevel(99);
    CHECK_EQ(w.level(), kWordLevels);

    // 채점 흐름: 맞음 → 다음 글자, 틀림 → 같은 글자 다시, 단어 끝
    w.begin(2, 5);
    const char* word = w.current();
    CHECK_EQ(w.done(), 0);
    CHECK(w.expected() == word[0]);
    CHECK(w.answer(word[0]) == WordPractice::Right);
    CHECK_EQ(w.done(), 1);
    CHECK(!w.missed());
    CHECK(w.answer(0) == WordPractice::Wrong);   // 표에 없는 부호
    CHECK(w.missed());
    CHECK_EQ(w.done(), 1);                         // 같은 글자를 다시
    CHECK(w.answer(word[1]) == WordPractice::Right);
    CHECK(w.answer(word[2]) == WordPractice::Right);
    CHECK(w.answer(word[3]) == WordPractice::WordDone);
    CHECK(!w.lastWordOk());                        // 실수가 있었으니 틀림
    CHECK_EQ(w.tries(), 1);
    CHECK_EQ(w.hits(), 0);
    CHECK(w.answer('A') == WordPractice::WordDone);   // 끝난 뒤 입력은 무시
    CHECK_EQ(w.tries(), 1);
    w.next();
    CHECK(!w.missed());
    typeWord(w, false);
    CHECK(w.lastWordOk());
    CHECK_EQ(w.hits(), 1);
    CHECK_EQ(w.streak(), 1);
    CHECK_EQ(w.accuracy(), 50);

    // 레벨 자동 올리기: 최근 10개 중 8개
    w.begin(1, 3);
    for (int i = 0; i < 9; i++) { typeWord(w, false); w.next(); }
    CHECK(!w.levelUpDue());                    // 10개 미만
    typeWord(w, true);                         // 9/10
    w.next();
    CHECK_EQ(w.recentCount(), kWordWindow);
    CHECK_EQ(w.recentHits(), 9);
    CHECK(w.levelUpDue());
    w.setLevel(2);                             // 레벨이 바뀌면 기록을 비운다
    CHECK_EQ(w.recentCount(), 0);
    CHECK(!w.levelUpDue());
    for (int i = 0; i < 7; i++) { typeWord(w, false); w.next(); }
    for (int i = 0; i < 3; i++) { typeWord(w, true); w.next(); }   // 7/10
    CHECK_EQ(w.recentHits(), 7);
    CHECK(!w.levelUpDue());
    typeWord(w, false);                        // 가장 오래된 맞음이 밀려남: 여전히 7/10
    w.next();
    CHECK_EQ(w.recentHits(), 7);
    CHECK(!w.levelUpDue());
    for (int i = 0; i < 7; i++) { typeWord(w, false); w.next(); }   // 틀림 3개 중 2개만 남음 → 8/10
    CHECK_EQ(w.recentHits(), 8);
    CHECK(w.levelUpDue());
    w.begin(kWordLevels, 3);                   // 최대 레벨에선 올리지 않는다
    for (int i = 0; i < 10; i++) { typeWord(w, false); w.next(); }
    CHECK_EQ(w.recentHits(), 10);
    CHECK(!w.levelUpDue());
    return g_fail ? 1 : 0;
}
