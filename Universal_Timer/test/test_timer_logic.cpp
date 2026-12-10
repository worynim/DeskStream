// worynim@gmail.com
/**
 * @file test_timer_logic.cpp
 * @brief TimerLogic 호스트 테스트 — 0이 되는 틱에 알람, 일시정지 뒤 남은 초 안의 시간 유지
 */
#include <stdio.h>
#include "TimerLogic.h"

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool ok) {
    if (ok) g_pass++;
    else { g_fail++; printf("  FAIL  %s\n", label); }
}

/** 0초부터 seconds만큼 설정한 새 타이머 */
static TimerLogic fresh(int secs) {
    TimerLogic t;
    t.reset();
    for (int i = 0; i < secs; i++) t.increment(2);
    return t;
}

int main() {
    {   // 3초 → 3번째 틱(3000ms)에 바로 알람
        TimerLogic t = fresh(3);
        check("3초 시작", t.start(1000));
        check("999ms 뒤 그대로", !t.update(1999) && t.getSeconds() == 3);
        check("1초 → 2", !t.update(2000) && t.getSeconds() == 2);
        check("2초 → 1", !t.update(3000) && t.getSeconds() == 1);
        check("3초 → 00:00:00과 함께 알람", t.update(4000) && t.getState() == TimerState::FINISHED && t.getTotalSeconds() == 0);
        check("알람 뒤 update는 false", !t.update(5000));
    }
    {   // 1:00:00 → 0:59:59 넘어가기
        TimerLogic t;
        t.reset();
        t.increment(0);
        t.start(0);
        t.update(1000);
        check("1시간 → 0:59:59", t.getHours() == 0 && t.getMinutes() == 59 && t.getSeconds() == 59);
    }
    {   // 일시정지 뒤 재개 — 초 안의 남은 시간을 유지
        TimerLogic t = fresh(5);
        t.start(0);
        t.update(1000);                 // 4
        t.pause(1700);                  // 그 초에서 700ms 지남
        check("일시정지 = SETTING", t.getState() == TimerState::SETTING && t.getSeconds() == 4);
        check("멈춘 동안 줄지 않음", !t.update(50000) && t.getSeconds() == 4);
        t.start(60000);
        check("재개 후 299ms → 그대로", !t.update(60299) && t.getSeconds() == 4);
        check("재개 후 300ms → 3 (남은 300ms만 기다림)", !t.update(60300) && t.getSeconds() == 3);
    }
    {   // 일시정지 뒤 시간을 바꾸면 새로 시작 — 남은 시간은 버린다
        TimerLogic t = fresh(5);
        t.start(0);
        t.pause(800);
        t.increment(2);                 // 6초
        t.start(10000);
        check("새 시작은 1초를 다 기다림", !t.update(10999) && t.update(11000) == false && t.getSeconds() == 5);
    }
    {   // 알람 해제 → 처음 설정 시간으로
        TimerLogic t = fresh(2);
        t.start(0);
        t.update(1000);
        t.update(2000);
        t.dismissAlarm();
        check("해제 후 설정 시간 2초로 복원", t.getState() == TimerState::SETTING && t.getSeconds() == 2);
    }
    {   // 0초는 시작하지 않음
        TimerLogic t = fresh(0);
        check("0초 시작 거부", !t.start(0));
    }
    {   // millis 넘침
        TimerLogic t = fresh(1);
        t.start(0xFFFFFE00u);
        check("넘침 걸쳐 1초 뒤 알람", !t.update(0x000001E7u) && t.update(0x000001E8u));
    }
    printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
