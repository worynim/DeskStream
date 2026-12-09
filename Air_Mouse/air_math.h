// worynim@gmail.com
/**
 * @file air_math.h
 * @brief 에어 마우스 움직임 계산 (순수 C++ — 호스트 테스트 test/ 대상)
 * @details 흐름 (샘플마다, 200Hz):
 *   1. 자이로(°/s, 센서 축)에서 바이어스를 뺀다. 가만히 있으면 바이어스를 천천히 따라간다(흘러감 방지).
 *   2. 중력 방향을 자이로로 돌리고 가속도로 천천히 맞춘다 → 위쪽(up).
 *   3. 좌우 = 위쪽 축을 도는 회전(요), 위아래 = 오른쪽 축(앞 × 위)을 도는 회전(피치).
 *      쥔 손을 비틀어도(롤) 좌우가 늘 수평으로 움직인다.
 *   4. 데드존·속도·가속을 거쳐 픽셀로 바꾼다.
 *   5. 지연 버퍼(kDelayMs)에 넣고, 오래된 것만 내보낸다. 버튼이 눌리거나 떼지면 버퍼를 버리고 kFreezeMs 멈춘다.
 *   6. 리포트마다 정수 픽셀(-127~127)을 꺼내고 소수점 나머지는 다음에 더한다.
 */
#ifndef AIR_MOUSE_AIR_MATH_H
#define AIR_MOUSE_AIR_MATH_H

#include <stdint.h>
#include "config.h"

namespace am {

struct Vec3 {
    float x, y, z;
};
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec3 a, Vec3 b);
Vec3 cross(Vec3 a, Vec3 b);
float length(Vec3 a);
Vec3 normalize(Vec3 a, Vec3 fallback);

/** 쥐는 방향별 "앞"(화면 쪽을 가리키는) 센서 축 */
Vec3 forwardAxis(Grip g);

/** 속도 단계·가속 단계 → 회전 속도(°/s)를 픽셀/초로 (부호 유지, 데드존 포함) */
float speedToPx(float dps, uint8_t speed, uint8_t accel);

/** 중력(위쪽) 방향 추정 — 센서 축 */
class GravityTracker {
public:
    void reset(Vec3 accelG);
    /** gyroDps: 바이어스 뺀 각속도, accelG: 가속도(g), dt: 초 */
    void update(Vec3 gyroDps, Vec3 accelG, float dt);
    Vec3 up() const { return _up; }

private:
    Vec3 _up = {0, 0, 1};
};

/** 가만히 있음 판정 + 자이로 바이어스 따라가기 */
class RestTracker {
public:
    void setBias(Vec3 b) { _bias = b; }
    Vec3 bias() const { return _bias; }
    /** 원시 각속도(°/s)를 넣고 바이어스 뺀 값을 돌려준다 */
    Vec3 update(Vec3 rawDps, Vec3 accelG, uint32_t nowMs);
    bool resting() const { return _resting; }

private:
    Vec3 _bias = {0, 0, 0};
    Vec3 _lastAccel = {0, 0, 1};
    bool _haveAccel = false;
    bool _calm = false;
    uint32_t _calmSince = 0;
    bool _resting = false;
};

/** 지연 버퍼 + 클릭 멈춤 + 정수 픽셀 꺼내기 */
class ClickGuard {
public:
    static constexpr int kCap = 64;   ///< 200Hz × 50ms = 10개면 충분
    /** 이번 샘플 움직임(px)을 넣는다. 멈춤 중이면 버린다 */
    void push(float dx, float dy, uint32_t nowMs);
    /** 버튼이 눌리거나 떼진 순간: 안 보낸 움직임을 버리고 멈춘다 */
    void buttonEdge(uint32_t nowMs);
    /** 버퍼·나머지를 모두 버린다 (설정 메뉴·가운데로 등) */
    void clear();
    bool frozen(uint32_t nowMs) const { return (int32_t)(_freezeUntil - nowMs) > 0; }
    /** kDelayMs가 지난 움직임을 정수 픽셀(각 -127~127)로 꺼낸다. 남은 것은 다음에 */
    void take(uint32_t nowMs, int8_t& dx, int8_t& dy);
    int pending() const { return _n; }
    uint32_t dropped() const { return _dropped; }

private:
    struct Item {
        float dx, dy;
        uint32_t t;
    };
    Item _buf[kCap];
    int _head = 0, _n = 0;
    float _accX = 0, _accY = 0;
    uint32_t _freezeUntil = 0;
    bool _freezeArmed = false;
    uint32_t _dropped = 0;   ///< 버린 샘플 수 (통계)
};

/** 센서 샘플 → 커서 이동 전체 (위 조각들을 묶는다) */
class Pointer {
public:
    struct Settings {
        uint8_t speed = kSpeedDefault;
        uint8_t accel = kAccelDefault;
        Grip grip = Grip::End1;
    };
    void begin(Vec3 accelG, Vec3 gyroBiasDps, uint32_t nowMs);
    /** 샘플 하나. paused면(설정 메뉴 등) 계산만 하고 커서는 안 움직인다 */
    void sample(Vec3 rawGyroDps, Vec3 accelG, uint32_t nowMs, float dt, const Settings& s, bool paused);
    ClickGuard& guard() { return _guard; }
    const RestTracker& rest() const { return _rest; }
    Vec3 up() const { return _grav.up(); }
    float lastYawDps() const { return _yaw; }
    float lastPitchDps() const { return _pitch; }

private:
    GravityTracker _grav;
    RestTracker _rest;
    ClickGuard _guard;
    Vec3 _right = {0, 1, 0};
    float _yaw = 0, _pitch = 0;
};

/**
 * 커서 위치 추정: 바탕화면(w×h) 위 커서 위치를 들고, 보낼 이동량을 정한다.
 * 화면 끝을 넘은 만큼은 보내지 않고 추정 위치에만 쌓는다(제한 없음). 되돌아올 때 넘친 만큼 지난 뒤부터 보낸다.
 */
class CursorEstimate {
public:
    void setDesktop(int w, int h);   ///< 바탕화면 크기. 추정 위치는 가운데로
    void center();
    /** 이동(dx, dy)을 더하고, 실제로 보낼 이동을 outX·outY에 준다. 보낼 게 있으면 true */
    bool move(int dx, int dy, int& outX, int& outY);
    long x() const { return _x; }
    long y() const { return _y; }

private:
    int _w = kScreenW * kScreensDefault, _h = kScreenH;
    long _x = _w / 2, _y = _h / 2;
};

/** 모서리 방식 가운데로: 리포트 순서를 만든다 */
class EdgeCenter {
public:
    /** 바탕화면(w×h) 왼쪽 위 끝으로 민 뒤 가운데(w/2, h/2)까지 되돌린다 */
    void start(int w, int h);
    bool active() const { return _step < _total; }
    /** 다음 리포트 이동. active()가 아니면 false */
    bool next(int8_t& dx, int8_t& dy);

private:
    int _step = 0, _total = 0;
    int _push = 0;
    int _remX = 0, _remY = 0;
};

}  // namespace am

#endif
