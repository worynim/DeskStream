// worynim@gmail.com
/**
 * @file ds_buzzer.cpp
 * @brief 비차단 부저 구현
 * @details 타이머 콜백은 FreeRTOS 타이머 태스크에서 돈다 (ISR 아님 → tone()/noTone() 호출 가능).
 *          공개 함수와 타이머 콜백이 같은 상태(_notes·_idx 등)를 쓰므로 모두 뮤텍스 안에서 바꾼다.
 *
 *          오래된 만료: 타이머가 만료돼 콜백이 잠금을 기다리는 사이 beep()/playMelody()가 새 소리를
 *          시작하면, 그 콜백은 새 소리의 첫 단계를 끝내 버린다. 그래서 단계마다 끝날 시각(_dueUs)을 적어 두고,
 *          아직 그 시각이 안 됐으면 콜백을 무시한다 (새 소리용 타이머 명령이 이미 큐에 있다).
 */
#include "ds_buzzer.h"
#include <esp_timer.h>

namespace ds {

namespace {
/** 정상 만료도 틱 경계 때문에 끝날 시각보다 최대 1틱(1ms) 일찍 올 수 있다 — 그만큼 봐준다 */
constexpr int64_t kEarlyToleranceUs = 1500;

struct Guard {
    SemaphoreHandle_t m;
    explicit Guard(SemaphoreHandle_t mm) : m(mm) { xSemaphoreTake(m, portMAX_DELAY); }
    ~Guard() { xSemaphoreGive(m); }
};
}  // namespace

void Buzzer::begin(uint8_t pin) {
    _pin = pin;
    pinMode(_pin, OUTPUT);
    digitalWrite(_pin, LOW);
    if (!_lock) _lock = xSemaphoreCreateMutex();
    if (!_timer) _timer = xTimerCreate("Buzzer", pdMS_TO_TICKS(50), pdFALSE, this, onTimer);
}

void Buzzer::beep(uint16_t durationMs, uint16_t freq) {
    if (!_timer || !_lock) return;
    Guard g(_lock);
    _notes = nullptr;   // 진행 중인 멜로디를 끊는다
    _loop = false;
    _playing = true;
    tone(_pin, freq);
    arm(durationMs ? durationMs : 1);
}

void Buzzer::playMelody(const Note* notes, uint8_t count, bool loop) {
    if (!_timer || !_lock || !notes || count == 0) return;
    Guard g(_lock);
    _notes = notes;
    _count = count;
    _idx = 0;
    _loop = loop;
    _playing = true;
    startNote();
}

void Buzzer::startNote() {
    const Note& n = _notes[_idx];
    _inGap = false;
    if (n.freq) tone(_pin, n.freq);
    else noTone(_pin);
    arm(n.durMs ? n.durMs : 1);
}

void Buzzer::arm(uint16_t ms) {
    _dueUs = esp_timer_get_time() + (int64_t)ms * 1000;
    // 주기 변경 = (재)시작. 타이머 명령 큐가 차서 실패하면 소리가 끝나지 않으므로 바로 끈다
    if (xTimerChangePeriod(_timer, pdMS_TO_TICKS(ms), 0) != pdPASS) silence();
}

void Buzzer::silence() {
    noTone(_pin);
    digitalWrite(_pin, LOW);
    _notes = nullptr;
    _loop = false;
    _playing = false;
}

void Buzzer::stop() {
    if (!_timer || !_lock) return;
    Guard g(_lock);
    xTimerStop(_timer, 0);
    silence();
}

void Buzzer::onTimer(TimerHandle_t t) {
    Buzzer* self = (Buzzer*)pvTimerGetTimerID(t);
    Guard g(self->_lock);
    if (!self->_playing) return;                                        // 그 사이 stop()
    if (esp_timer_get_time() + kEarlyToleranceUs < self->_dueUs) return;  // 오래된 만료
    if (!self->_notes) { self->silence(); return; }   // 단발 비프 종료

    const Note& n = self->_notes[self->_idx];
    if (!self->_inGap && n.gapMs) {                  // 음 → 쉼
        noTone(self->_pin);
        self->_inGap = true;
        self->arm(n.gapMs);
        return;
    }
    if (++self->_idx < self->_count) self->startNote();          // 다음 음
    else if (self->_loop) { self->_idx = 0; self->startNote(); }  // 처음부터 반복 (알람)
    else self->silence();
}

}  // namespace ds
