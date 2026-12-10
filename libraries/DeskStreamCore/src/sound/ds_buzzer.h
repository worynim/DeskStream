// worynim@gmail.com
/**
 * @file ds_buzzer.h
 * @brief 비차단 부저 (비프 · 멜로디)
 * @details tone()으로 소리를 내고, 끄는 시점과 다음 음은 FreeRTOS 원샷 타이머가 처리한다.
 *          그래서 beep()/playMelody()는 즉시 반환하고 메인 루프(버튼·애니메이션)가 멈추지 않는다.
 *          상태는 뮤텍스로 보호한다 — 어느 태스크(메인 루프·키 태스크·esp_timer 콜백)에서 불러도 된다.
 *          ISR에서는 부르지 않는다.
 * @note 출처: Hangeul_Clock/display_manager.cpp 의 beep()·playStartupMelody()·playChimeMelody()
 *       (v2.10.0). 멜로디는 원래 tone()+delay()로 메인 루프를 막았다.
 */
#ifndef DS_BUZZER_H
#define DS_BUZZER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <freertos/semphr.h>
#include "../ds_board.h"

namespace ds {

/** 멜로디의 한 음 — freq 0이면 쉼표 */
struct Note {
    uint16_t freq;    ///< Hz
    uint16_t durMs;   ///< 소리 나는 시간
    uint16_t gapMs;   ///< 다음 음까지 무음 시간
};

class Buzzer {
public:
    void begin(uint8_t pin = kBuzzerPin);

    /** 진행 중인 소리를 끊고 duration ms 동안 울린다 */
    void beep(uint16_t durationMs = 50, uint16_t freq = 3000);

    /**
     * @brief 멜로디를 백그라운드로 재생한다 (진행 중인 소리는 끊는다)
     * @param notes 재생이 끝날 때까지 유효해야 한다 — static const 배열을 넘긴다
     * @param loop  true면 stop()을 부를 때까지 처음부터 반복한다 (알람)
     */
    void playMelody(const Note* notes, uint8_t count, bool loop = false);

    /** 진행 중인 비프·멜로디를 즉시 끊는다 */
    void stop();

    bool isPlaying() const { return _playing; }
    /** 반복 멜로디(알람)가 울리는 중인가 */
    bool isLooping() const { return _playing && _loop; }

private:
    static void onTimer(TimerHandle_t t);
    void startNote();               // 잠금 안에서 부른다
    void arm(uint16_t ms);          // 잠금 안에서 부른다 — 타이머를 ms 뒤로 맞춘다
    void silence();                 // 잠금 안에서 부른다 — 소리·상태를 끈다

    uint8_t _pin = kBuzzerPin;
    TimerHandle_t _timer = nullptr;
    SemaphoreHandle_t _lock = nullptr;
    int64_t _dueUs = 0;             // 지금 단계가 끝날 시각 (오래된 타이머 만료 거르기)
    const Note* _notes = nullptr;
    uint8_t _count = 0;
    uint8_t _idx = 0;
    bool _inGap = false;
    bool _loop = false;
    volatile bool _playing = false;
};

}  // namespace ds

#endif
