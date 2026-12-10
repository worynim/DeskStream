// worynim@gmail.com
/**
 * @file ds_screen_sleep.h
 * @brief 화면 자동 꺼짐 규칙 (순수 로직, 호스트 테스트 가능)
 * @details 활동이 timeoutMs 동안 없으면 끌 때를 알려 주고, 꺼진 뒤 첫 활동은 "깨우기만" 하라고 알려 준다.
 *          실제로 패널을 끄고 켜는 일은 DisplayCore::setPower()가 한다.
 *
 *          사용 예:
 *          @code
 *          ds::ScreenSleep sleep(5 * 60000UL);
 *          // 버튼이 눌리면
 *          if (sleep.touch(now)) { display.setPower(true); return; }   // 첫 누름은 깨우기만
 *          // loop()마다 (keepOn = 카운트다운 중처럼 끄면 안 되는 동안)
 *          if (sleep.tick(now, keepOn)) display.setPower(false);
 *          @endcode
 */
#ifndef DS_SCREEN_SLEEP_H
#define DS_SCREEN_SLEEP_H

#include <stdint.h>

namespace ds {

class ScreenSleep {
public:
    static constexpr uint32_t kDefaultMs = 5UL * 60UL * 1000UL;   ///< 기본 5분

    explicit ScreenSleep(uint32_t timeoutMs = kDefaultMs) : _timeoutMs(timeoutMs) {}

    /** 꺼지기까지 시간 (0 = 끄지 않음) */
    void setTimeout(uint32_t ms) { _timeoutMs = ms; }

    /**
     * @brief 활동이 있었다 (버튼·움직임 등)
     * @return true면 화면이 꺼져 있었다 — 호출한 쪽은 화면을 켜고 이 입력은 동작시키지 않는다
     */
    bool touch(uint32_t now) {
        _lastMs = now;
        if (_on) return false;
        _on = true;
        return true;
    }

    /**
     * @brief loop()마다 부른다
     * @param keepOn true인 동안은 끄지 않고 시간을 다시 센다 (카운트다운·알람 등)
     * @return true면 지금 화면을 끈다
     */
    bool tick(uint32_t now, bool keepOn = false) {
        if (!_on) return false;
        if (keepOn || _timeoutMs == 0) { _lastMs = now; return false; }
        if ((uint32_t)(now - _lastMs) < _timeoutMs) return false;
        _on = false;
        return true;
    }

    bool isOn() const { return _on; }

private:
    uint32_t _timeoutMs;
    uint32_t _lastMs = 0;
    bool _on = true;
};

}  // namespace ds

#endif
