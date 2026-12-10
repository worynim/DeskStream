// worynim@gmail.com
/**
 * @file test_screen_sleep.cpp
 * @brief 화면 자동 꺼짐 규칙(ScreenSleep) 호스트 테스트
 */
#include <stdio.h>
#include "display/ds_screen_sleep.h"

using namespace ds;

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool ok) {
    if (ok) g_pass++;
    else { g_fail++; printf("  FAIL  %s\n", label); }
}

int main() {
    ScreenSleep s(1000);
    s.touch(0);
    check("켜진 상태에서 활동 → 깨우기 아님", !s.touch(100) && s.isOn());
    check("시간 전 → 그대로", !s.tick(1099) && s.isOn());
    check("시간 지남 → 끈다", s.tick(1100) && !s.isOn());
    check("꺼진 뒤 tick → 다시 끄지 않음", !s.tick(5000));
    check("꺼진 뒤 첫 활동 → 깨우기만", s.touch(6000) && s.isOn());
    check("깨운 뒤 다시 센다", !s.tick(6999) && s.tick(7000));

    ScreenSleep k(1000);
    k.touch(0);
    check("keepOn 동안 끄지 않음", !k.tick(5000, true) && k.isOn());
    check("keepOn 끝나면 그때부터 센다", !k.tick(5999) && k.tick(6000));

    ScreenSleep z(0);
    check("timeout 0 → 끄지 않음", !z.tick(100000000) && z.isOn());

    ScreenSleep w(1000);
    w.touch(0xFFFFFF00u);
    check("millis 넘침에도 바르게 센다", !w.tick(0x00000100u) && w.tick(0x000002E8u + 0x100u));

    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
