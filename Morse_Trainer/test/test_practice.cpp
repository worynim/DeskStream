// worynim@gmail.com
/** @file test_practice.cpp  @brief 연습 — 레벨 범위, 직전 글자 피하기, 가중치, 점수, 레벨 자동 올리기 */
#include <string.h>
#include "check.h"
#include "practice.h"
using namespace mt;

int main() {
    Practice p;
    p.begin(2, 42);
    CHECK_EQ(p.level(), 2);
    char prev = p.target();
    CHECK(prev == 'K' || prev == 'M');
    for (int i = 0; i < 50; i++) {   // 레벨 2면 번갈아 나온다
        char c = p.next();
        CHECK(c == 'K' || c == 'M');
        CHECK(c != prev);
        prev = c;
    }
    p.setLevel(0);
    CHECK_EQ(p.level(), kMinLevel);
    p.setLevel(200);
    CHECK_EQ(p.level(), kMaxLevel);

    // 레벨 5: 나오는 글자는 앞 5글자만
    p.begin(5, 7);
    for (int i = 0; i < 500; i++) {
        char c = p.next();
        CHECK(strchr("KMURE", c) != nullptr);
    }
    // 채점·가중치
    p.begin(5, 7);
    char t = p.target();
    CHECK(!p.answer(0));
    CHECK_EQ(p.weight(t), 1 + kMissWeight);
    CHECK(!p.answer('#'));
    CHECK_EQ(p.weight(t), 1 + 2 * kMissWeight);
    CHECK(!p.answer('#'));
    CHECK_EQ(p.weight(t), kMaxWeight);
    CHECK(p.answer(t));
    CHECK_EQ(p.weight(t), kMaxWeight - 1);
    CHECK_EQ(p.tries(), 4);
    CHECK_EQ(p.hits(), 1);
    CHECK_EQ(p.accuracy(), 25);
    CHECK(p.answer(t));
    CHECK_EQ(p.streak(), 2);
    CHECK_EQ(p.best(), 2);
    CHECK(!p.answer(0));
    CHECK_EQ(p.streak(), 0);
    CHECK_EQ(p.best(), 2);

    // 가중치가 큰 글자가 더 자주 나온다
    p.begin(5, 99);
    // 'R' 가중치를 최대로
    while (p.target() != 'R') p.next();
    for (int i = 0; i < 5; i++) p.answer(0);
    int cnt[128] = {0};
    for (int i = 0; i < 4000; i++) cnt[(int)p.next()]++;
    CHECK(cnt['R'] > cnt['K'] * 2);

    // 레벨 자동 올리기: 최근 kLevelWindow(20)개 중 90% 이상
    p.begin(3, 5);
    for (int i = 0; i < 19; i++) p.answer(p.target());
    CHECK_EQ(p.recentCount(), 19);
    CHECK(!p.levelUpDue());                  // 20개 미만
    p.answer(0);                             // 19/20
    CHECK_EQ(p.recentHits(), 19);
    CHECK(p.levelUpDue());
    p.setLevel(4);                           // 레벨이 바뀌면 기록을 비운다
    CHECK_EQ(p.recentCount(), 0);
    CHECK(!p.levelUpDue());
    for (int i = 0; i < 17; i++) p.answer(p.target());
    for (int i = 0; i < 3; i++) p.answer(0);   // 17/20
    CHECK_EQ(p.recentHits(), 17);
    CHECK(!p.levelUpDue());
    for (int i = 0; i < 19; i++) p.answer(p.target());   // 오래된 것부터 밀려남: 틀림 1개 남아 19/20
    CHECK_EQ(p.recentCount(), kLevelWindow);
    CHECK_EQ(p.recentHits(), 19);
    CHECK(p.levelUpDue());
    p.begin(kMaxLevel, 5);                   // 최대 레벨에선 올리지 않는다
    for (int i = 0; i < 20; i++) p.answer(p.target());
    CHECK(!p.levelUpDue());
    p.begin(3, 5);                           // begin도 기록을 비운다
    CHECK_EQ(p.recentCount(), 0);

    // setTarget: 레벨 안 글자만
    p.setTarget('U');
    CHECK_EQ(p.target(), 'U');
    p.setTarget('X');
    CHECK_EQ(p.target(), 'U');
    return g_fail ? 1 : 0;
}
