// worynim@gmail.com
/**
 * @file air_math.cpp
 * @brief 에어 마우스 움직임 계산 구현 (air_math.h 참조)
 */
#include "air_math.h"
#include <math.h>

namespace am {

float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(Vec3 a) { return sqrtf(dot(a, a)); }
Vec3 normalize(Vec3 a, Vec3 fallback) {
    const float l = length(a);
    return l > 1e-6f ? a * (1.0f / l) : fallback;
}

// 센서 축: 0.1.0은 Tilt_Level 기준으로 화면 1 쪽 = 센서 +x라고 봤지만, V2 실기(2026-12-06)에서 END 1로 쥐고
// 앞을 들면 커서가 아래로 갔다 — 앞 방향이 반대였다. 그래서 화면 1 쪽 = 센서 -x로 둔다 (좌우 = 요는 앞 방향과 무관).
Vec3 forwardAxis(Grip g) {
    switch (g) {
        case Grip::End4: return {1, 0, 0};
        case Grip::Back: return {0, 0, -1};   // 화면이 나를 보고, 뒷면이 PC를 향한다
        case Grip::End1:
        default: return {-1, 0, 0};
    }
}

float speedToPx(float dps, uint8_t speed, uint8_t accel) {
    const float mag = fabsf(dps);
    // 부드러운 데드존: 0~2dz 구간에서 0부터 서서히 따라붙는다 (dz에서 끊기는 계단이 없다)
    float v;
    if (mag <= kDeadzoneDps) v = 0;
    else if (mag < 2 * kDeadzoneDps) v = (mag - kDeadzoneDps) * (mag - kDeadzoneDps) / kDeadzoneDps;
    else v = mag - kDeadzoneDps;
    if (speed < kSpeedMin) speed = kSpeedMin;
    if (speed > kSpeedMax) speed = kSpeedMax;
    const uint8_t nAccel = sizeof(kAccelLevels) / sizeof(kAccelLevels[0]);
    if (accel >= nAccel) accel = nAccel - 1;
    float gain = kBaseGainPxPerDeg * powf(kGainStep, (float)speed - 5.0f);
    const float capped = v < kAccelCapDps ? v : kAccelCapDps;
    gain *= 1.0f + kAccelLevels[accel] * capped / kAccelRefDps;
    const float px = v * gain;
    return dps < 0 ? -px : px;
}

// ---------------------------------------------------------------- GravityTracker
void GravityTracker::reset(Vec3 accelG) { _up = normalize(accelG, {0, 0, 1}); }

void GravityTracker::update(Vec3 gyroDps, Vec3 accelG, float dt) {
    // 세계에 고정된 벡터는 센서가 ω로 돌 때 센서 축에서 -ω × v로 돈다
    const float k = 0.017453292f * dt;   // °→rad
    const Vec3 w = gyroDps * k;
    _up = normalize(_up - cross(w, _up), _up);
    const float a = length(accelG);
    if (fabsf(a - 1.0f) < kGravityTrustG) {
        _up = normalize(_up + (accelG * (1.0f / a) - _up) * kGravityBlend, _up);
    }
}

// ---------------------------------------------------------------- RestTracker
Vec3 RestTracker::update(Vec3 rawDps, Vec3 accelG, uint32_t nowMs) {
    const Vec3 g = rawDps - _bias;
    const float accelStep = _haveAccel ? length(accelG - _lastAccel) : 0.0f;
    _lastAccel = accelG;
    _haveAccel = true;
    const bool calm = length(g) < kRestDps && accelStep < kRestAccelG;
    if (calm && !_calm) _calmSince = nowMs;
    _calm = calm;
    _resting = calm && (uint32_t)(nowMs - _calmSince) >= kRestMs;
    if (_resting) _bias = _bias + (rawDps - _bias) * kBiasBlend;
    return g;
}

// ---------------------------------------------------------------- ClickGuard
void ClickGuard::push(float dx, float dy, uint32_t nowMs) {
    if (frozen(nowMs)) {
        _dropped++;
        return;
    }
    if (_n == kCap) {   // 꺼내지 않고 쌓이기만 했다 — 가장 오래된 것을 그냥 나머지에 넘긴다
        _accX += _buf[_head].dx;
        _accY += _buf[_head].dy;
        _head = (_head + 1) % kCap;
        _n--;
    }
    _buf[(_head + _n) % kCap] = {dx, dy, nowMs};
    _n++;
}

void ClickGuard::buttonEdge(uint32_t nowMs) {
    _dropped += _n;
    _head = _n = 0;
    _freezeUntil = nowMs + kFreezeMs;
}

void ClickGuard::clear() {
    _head = _n = 0;
    _accX = _accY = 0;
}

static int8_t takeInt(float& acc) {
    float v = acc;
    if (v > 127) v = 127;
    if (v < -127) v = -127;
    const int8_t i = (int8_t)(v >= 0 ? floorf(v) : ceilf(v));   // 0 쪽으로 자르고 나머지는 남긴다
    acc -= i;
    return i;
}

void ClickGuard::take(uint32_t nowMs, int8_t& dx, int8_t& dy) {
    while (_n > 0 && (uint32_t)(nowMs - _buf[_head].t) >= kDelayMs) {
        _accX += _buf[_head].dx;
        _accY += _buf[_head].dy;
        _head = (_head + 1) % kCap;
        _n--;
    }
    dx = takeInt(_accX);
    dy = takeInt(_accY);
}

// ---------------------------------------------------------------- Pointer
void Pointer::begin(Vec3 accelG, Vec3 gyroBiasDps, uint32_t) {
    _grav.reset(accelG);
    _rest.setBias(gyroBiasDps);
    _guard.clear();
}

void Pointer::sample(Vec3 rawGyroDps, Vec3 accelG, uint32_t nowMs, float dt, const Settings& s, bool paused) {
    const Vec3 w = _rest.update(rawGyroDps, accelG, nowMs);
    _grav.update(w, accelG, dt);
    const Vec3 up = _grav.up();
    // 오른쪽 = 앞 × 위. 앞이 거의 수직이면(위나 아래를 가리킴) 직전 오른쪽을 쓴다
    const Vec3 fwd = forwardAxis(s.grip);
    const Vec3 r = cross(fwd, up);
    if (length(r) > 0.2f) _right = normalize(r, _right);
    // 요: 위쪽 축을 반시계(위에서 볼 때)로 돌면 왼쪽을 가리킨다 → x 감소
    // 피치: 오른쪽 축을 오른손 법칙으로 돌면 앞이 들린다 → 커서 위(y 감소)
    _yaw = dot(w, up);
    _pitch = dot(w, _right);
    if (paused || _rest.resting()) return;
    const float dx = -speedToPx(_yaw, s.speed, s.accel) * dt;
    const float dy = -speedToPx(_pitch, s.speed, s.accel) * dt;
    _guard.push(dx, dy, nowMs);
}

// ---------------------------------------------------------------- VirtualCursor
void VirtualCursor::center() {
    _x = kVirtW / 2.0f;
    _y = kVirtH / 2.0f;
    _lastX = _lastY = 0xFFFF;   // 다음 move()가 꼭 보내게
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

bool VirtualCursor::move(int dx, int dy) {
    _x = clampf(_x + dx, -kOvershootPx, kVirtW - 1 + kOvershootPx);
    _y = clampf(_y + dy, -kOvershootPx, kVirtH - 1 + kOvershootPx);
    const uint16_t ax = absX(), ay = absY();
    if (ax == _lastX && ay == _lastY) return false;
    _lastX = ax;
    _lastY = ay;
    return true;
}

uint16_t VirtualCursor::absX() const {
    return (uint16_t)lroundf(clampf(_x, 0, kVirtW - 1) * kAbsMax / (kVirtW - 1));
}
uint16_t VirtualCursor::absY() const {
    return (uint16_t)lroundf(clampf(_y, 0, kVirtH - 1) * kAbsMax / (kVirtH - 1));
}

// ---------------------------------------------------------------- EdgeCenter
void EdgeCenter::start() {
    _step = 0;
    _push = kEdgePushReports;
    _remX = kEdgeScreenW / 2;
    _remY = kEdgeScreenH / 2;
    const int moveX = (_remX + kEdgeStepPx - 1) / kEdgeStepPx;
    const int moveY = (_remY + kEdgeStepPx - 1) / kEdgeStepPx;
    _total = _push + (moveX > moveY ? moveX : moveY);
}

bool EdgeCenter::next(int8_t& dx, int8_t& dy) {
    if (!active()) return false;
    _step++;
    if (_push > 0) {
        _push--;
        dx = dy = -127;
        return true;
    }
    const int sx = _remX < kEdgeStepPx ? _remX : kEdgeStepPx;
    const int sy = _remY < kEdgeStepPx ? _remY : kEdgeStepPx;
    _remX -= sx;
    _remY -= sy;
    dx = (int8_t)sx;
    dy = (int8_t)sy;
    return true;
}

}  // namespace am
