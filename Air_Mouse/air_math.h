// worynim@gmail.com
/**
 * @file air_math.h
 * @brief 에어 마우스 움직임 계산 (순수 C++ — 호스트 테스트 test/ 대상)
 * @details 흐름 (샘플마다, 200Hz):
 *   1. 자이로(°/s, 센서 축)에서 바이어스를 뺀다. 가만히 있으면 바이어스를 천천히 따라간다(흘러감 방지).
 *   2. 중력 방향을 자이로로 돌리고 가속도로 천천히 맞춘다 → 위쪽(up).
 *   3. 좌우 = 위쪽 축을 도는 회전(요), 위아래 = 오른쪽 축(앞 × 위)을 도는 회전(피치).
 *      쥔 손을 비틀어도(롤) 좌우가 늘 수평으로 움직인다.
 *   4. 데드존(멈춰 있을 때만)·속도·가속을 거쳐 픽셀로 바꾼다.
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

/**
 * "앞"(화면 1 쪽 끝, PC를 향하는) 센서 축.
 * 0.1.0은 Tilt_Level 기준으로 화면 1 쪽 = 센서 +x라고 봤지만, V2 실기(2026-12-06)에서 화면 1 쪽 끝으로 쥐고
 * 앞을 들면 커서가 아래로 갔다 — 앞 방향이 반대였다. 그래서 센서 -x로 둔다 (좌우 = 요는 앞 방향과 무관).
 */
constexpr Vec3 kForwardAxis = {-1, 0, 0};

/** 속도 단계·가속 단계 → 회전 속도(°/s)를 픽셀/초로 (부호 유지, 데드존 없음 — 데드존은 Pointer가 한다) */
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
    bool _calm = false, _still = false;
    uint32_t _calmSince = 0, _stillSince = 0;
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
    };
    void begin(Vec3 accelG, Vec3 gyroBiasDps, uint32_t nowMs);
    /** 샘플 하나. paused면(설정 메뉴 등) 계산만 하고 커서는 안 움직인다 */
    void sample(Vec3 rawGyroDps, Vec3 accelG, uint32_t nowMs, float dt, const Settings& s, bool paused);
    ClickGuard& guard() { return _guard; }
    const RestTracker& rest() const { return _rest; }
    Vec3 up() const { return _grav.up(); }
    float lastYawDps() const { return _yaw; }
    float lastPitchDps() const { return _pitch; }
    bool moving() const { return _moving; }

private:
    GravityTracker _grav;
    RestTracker _rest;
    ClickGuard _guard;
    Vec3 _right = {0, 1, 0};
    float _yaw = 0, _pitch = 0;
    bool _moving = false;
    uint32_t _quietSince = 0;
};

/** 1€ 필터 (Casiez 2012): 느릴 때는 떨림을 강하게, 빠를 때는 지연을 적게 */
class OneEuro {
public:
    void reset(float v);
    float filter(float x, float dt);

private:
    bool _have = false;
    float _x = 0, _dx = 0;
};

/**
 * @brief 각도 = 위치: 요·피치를 걸러 기준(화면 3)에서 몇 도 돌았는지 준다
 * @details kDelayMs 늦게 내보내고, 버튼을 누르거나 떼면 누르기 전 값으로 kFreezeMs 동안 고정한다 (클릭 흔들림).
 *          요는 늘 더한다 (바이어스를 뺀 각속도).
 */
class Aim {
public:
    void sample(float yawRateDps, float pitchDeg, float dt, uint32_t nowMs, bool resting);
    void center();
    void buttonEdge(uint32_t nowMs);
    /** 기준에서 돈 각도(°). 아직 값이 없으면 false */
    bool offset(uint32_t nowMs, float& yawDeg, float& pitchDeg) const;
    float yaw() const { return _yaw; }
    float pitch() const { return _pitch; }

private:
    bool delayed(uint32_t t, float& y, float& p) const;
    static constexpr int kHist = 48;   // 200Hz × 240ms
    struct H { uint32_t t; float y, p; };
    H _h[kHist];
    int _n = 0, _head = 0;
    OneEuro _fy, _fp;
    float _yaw = 0, _pitch = 0, _y0 = 0, _p0 = 0;
    uint32_t _freezeUntil = 0;
    bool _frozen = false;
    float _frY = 0, _frP = 0;
};

/**
 * @brief 목표 위치(px, 주 모니터 왼쪽 위가 0) → 절대 리포트(주 모니터) 또는 상대 리포트(다른 모니터)
 * @details 다른 모니터가 없는 쪽으로 나가면 주 모니터 끝에 붙인다. 다른 모니터 쪽은 마지막 위치에서 시작해
 *          목표까지 이동량(카운트 = px / scale)을 보내고, 주 모니터로 돌아오면 절대 좌표로 다시 정확히 맞춘다.
 *          drag이면 주 모니터 위에서도 이동량으로 보낸다 — 절대 리포트에는 버튼이 없어 맥이 드래그로 보지 않는다.
 */
class AimOutput {
public:
    /** mw·mh 주 모니터, ox·oy·ow·oh 다른 모니터 (주 모니터 왼쪽 위 기준, ow = 0이면 없음) */
    void setDesk(int mw, int mh, int ox, int oy, int ow, int oh);
    void setScale(float pxPerCount) { _scale = pxPerCount; }
    struct Out {
        bool abs;
        uint16_t ax, ay;   ///< abs: 0~32767
        int8_t dx, dy;     ///< rel: 카운트
        float px, py;      ///< 보낸 뒤 커서 위치(px)
    };
    /** 보낼 게 있으면 true. 보내는 데 성공하면 commit */
    bool plan(float tx, float ty, bool drag, Out& o) const;
    void commit(const Out& o);
    void forget() { _haveAbs = false; }   ///< 다음에 절대 좌표를 꼭 보낸다
    bool inRel() const { return _rel; }

private:
    int _mw = 1920, _mh = 1080, _ox = 0, _oy = 0, _ow = 0, _oh = 0;
    float _scale = 1.0f;
    bool _rel = false, _haveAbs = false;
    uint16_t _lastAx = 0, _lastAy = 0;
    float _px = 0, _py = 0;   // 커서 위치 추정 (px)
};

/** 배율 측정: 주 모니터 높이(px)를 지나는 데 보낸 카운트 → 픽셀/카운트. 범위 밖이면 0 */
float scaleFromMeasure(int heightPx, long counts);
}  // namespace am

#endif
