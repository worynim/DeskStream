// worynim@gmail.com
/**
 * @file TimerLogic.cpp
 * @brief 범용 타이머 로직 구현체
 * @details 시/분/초 증가, 카운트다운 1초 틱 처리, 초기화 및 상태 관리
 */
#include "TimerLogic.h"
#include <Preferences.h>

// NVS 저장 위치 — 마지막 설정 시간 (시/분/초)
static const char* NVS_NAMESPACE = "utimer";

TimerLogic::TimerLogic()
    : hours(0)
    , minutes(0)
    , seconds(0)
    , init_hours(0)
    , init_minutes(0)
    , init_seconds(0)
    , paused(false)
    , edited(false)
    , state(TimerState::SETTING)
    , last_tick_ms(0)
    , paused_elapsed_ms(0) {}

void TimerLogic::begin() {
    Preferences prefs;
    prefs.begin(NVS_NAMESPACE, true);
    hours   = min<uint8_t>(prefs.getUChar("h", 0), MAX_HOURS);
    minutes = min<uint8_t>(prefs.getUChar("m", 0), MAX_MINUTES);
    seconds = min<uint8_t>(prefs.getUChar("s", 0), MAX_SECONDS);
    prefs.end();

    init_hours = hours;
    init_minutes = minutes;
    init_seconds = seconds;
}

void TimerLogic::increment(int unit) {
    // RUNNING 또는 FINISHED 상태일 때는 증감 방지
    if (state != TimerState::SETTING) return;

    paused = false;   // 일시정지 중에 바꾸면 새 설정 시간으로 본다
    edited = true;

    if (unit == 0) { // 시 (Hours: 0 ~ MAX_HOURS)
        hours++;
        if (hours > MAX_HOURS) {
            hours = 0;
        }
    } else if (unit == 1) { // 분 (Minutes: 0 ~ MAX_MINUTES)
        minutes++;
        if (minutes > MAX_MINUTES) {
            minutes = 0;
        }
    } else if (unit == 2) { // 초 (Seconds: 0 ~ MAX_SECONDS)
        seconds++;
        if (seconds > MAX_SECONDS) {
            seconds = 0;
        }
    }
}

bool TimerLogic::start(uint32_t now) {
    if (getTotalSeconds() == 0) {
        return false; // 설정된 시간이 없으면 시작하지 않음
    }

    // [중요] 새로 시작할 때만 설정 시간을 보관 — 일시정지 후 재개면 처음 시작한 시간을 유지
    if (!paused) {
        paused_elapsed_ms = 0;
        init_hours = hours;
        init_minutes = minutes;
        init_seconds = seconds;

        // 버튼으로 바꾼 시간만 NVS에 저장 (버튼을 누를 때마다 쓰지 않도록 시작 시 1회)
        if (edited) {
            Preferences prefs;
            prefs.begin(NVS_NAMESPACE, false);
            prefs.putUChar("h", hours);
            prefs.putUChar("m", minutes);
            prefs.putUChar("s", seconds);
            prefs.end();
            edited = false;
        }
    }
    paused = false;

    state = TimerState::RUNNING;
    last_tick_ms = now - paused_elapsed_ms;   // 재개면 멈춘 초 안의 남은 시간부터
    paused_elapsed_ms = 0;
    return true;
}

void TimerLogic::pause(uint32_t now) {
    if (state == TimerState::RUNNING) {
        const uint32_t elapsed = now - last_tick_ms;
        paused_elapsed_ms = elapsed < COUNTDOWN_TICK_MS ? elapsed : COUNTDOWN_TICK_MS - 1;
        state = TimerState::SETTING;
        paused = true;
    }
}

void TimerLogic::reset() {
    hours = 0;
    minutes = 0;
    seconds = 0;
    init_hours = 0;
    init_minutes = 0;
    init_seconds = 0;
    paused = false;
    state = TimerState::SETTING;
}

void TimerLogic::dismissAlarm() {
    // [중요] 알람 해제 시 직전에 설정했던 시간으로 자동 복원
    hours = init_hours;
    minutes = init_minutes;
    seconds = init_seconds;
    paused = false;
    state = TimerState::SETTING;
}

uint32_t TimerLogic::getTotalSeconds() const {
    return ((uint32_t)hours * 3600UL) + ((uint32_t)minutes * 60UL) + (uint32_t)seconds;
}

bool TimerLogic::update(uint32_t now) {
    if (state != TimerState::RUNNING) {
        return false;
    }

    if (now - last_tick_ms >= COUNTDOWN_TICK_MS) {
        last_tick_ms += COUNTDOWN_TICK_MS;

        if (seconds > 0) {
            seconds--;
        } else if (minutes > 0) {
            minutes--;
            seconds = 59;
        } else if (hours > 0) {
            hours--;
            minutes = 59;
            seconds = 59;
        }
        // 00:00:00이 되는 그 틱에 바로 알람
        if (getTotalSeconds() == 0) {
            state = TimerState::FINISHED;
            return true;
        }
    }
    return false;
}

// 전역 인스턴스
TimerLogic timer;

