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


float speedToPx(float dps, uint8_t speed, uint8_t accel) {
    const float v = fabsf(dps);
    if (speed < kSpeedMin) speed = kSpeedMin;
    if (speed > kSpeedMax) speed = kSpeedMax;
    const uint8_t nAccel = sizeof(kAccelLevels) / sizeof(kAccelLevels[0]);
    if (accel >= nAccel) accel = nAccel - 1;
    float gain = speed <= 10 ? kBaseGainPxPerDeg * powf(kGainStep, (float)speed - 5.0f)
                             : kBaseGainPxPerDeg * powf(kGainStep, 5.0f) * powf(kGainStepHigh, (float)speed - 10.0f);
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
    const bool still = calm && length(g) < kBiasLearnDps;
    if (still && !_still) _stillSince = nowMs;
    _still = still;
    if (still && (uint32_t)(nowMs - _stillSince) >= kBiasLearnMs) _bias = _bias + (rawDps - _bias) * kBiasBlend;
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
    const Vec3 r = cross(kForwardAxis, up);
    if (length(r) > 0.2f) _right = normalize(r, _right);
    // 요: 위쪽 축을 반시계(위에서 볼 때)로 돌면 왼쪽을 가리킨다 → x 감소
    // 피치: 오른쪽 축을 오른손 법칙으로 돌면 앞이 들린다 → 커서 위(y 감소)
    _yaw = dot(w, up);
    _pitch = dot(w, _right);
    // 데드존: 멈춰 있을 때 문턱 아래 떨림만 버린다. 움직이기 시작하면 멈출 때까지 깎지 않는다 (나간 만큼 돌아오게)
    const float mag = sqrtf(_yaw * _yaw + _pitch * _pitch);
    if (mag >= kDeadzoneDps) {
        _moving = true;
        _quietSince = nowMs;
    } else if (_moving && (uint32_t)(nowMs - _quietSince) >= kStillMs) {
        _moving = false;
    }
    const float dx = -speedToPx(_yaw, s.speed, s.accel) * dt;
    const float dy = -speedToPx(_pitch, s.speed, s.accel) * dt;
    if (paused || _rest.resting() || !_moving) return;
    _guard.push(dx, dy, nowMs);
}

// ---------------------------------------------------------------- OneEuro
static float alphaFor(float cutoffHz, float dt) {
    const float tau = 1.0f / (6.2831853f * cutoffHz);
    return 1.0f / (1.0f + tau / dt);
}

void OneEuro::reset(float v) {
    _x = v;
    _dx = 0;
    _have = true;
}

float OneEuro::filter(float x, float dt) {
    if (!_have || dt <= 0) {
        reset(x);
        return x;
    }
    const float dx = (x - _x) / dt;
    _dx += alphaFor(kAimDCutoffHz, dt) * (dx - _dx);
    const float cutoff = kAimMinCutoffHz + kAimBeta * fabsf(_dx);
    _x += alphaFor(cutoff, dt) * (x - _x);
    return _x;
}

// ---------------------------------------------------------------- Aim
void Aim::sample(float yawRateDps, float pitchDeg, float dt, uint32_t nowMs, bool resting) {
    (void)resting;   // 0.7.1: 가만히 있어도 더한다 — 아주 느린 회전을 잃지 않게 (바이어스는 뺀 값)
    _yaw += yawRateDps * dt;
    const float y = _fy.filter(_yaw, dt), p = _fp.filter(pitchDeg, dt);
    _pitch = p;
    _h[(_head + _n) % kHist] = {nowMs, y, p};
    if (_n < kHist) _n++;
    else _head = (_head + 1) % kHist;
}

bool Aim::delayed(uint32_t t, float& y, float& p) const {
    if (!_n) return false;
    // t 이전 가장 최근 값 (없으면 가장 오래된 값)
    int best = _head;
    for (int i = 0; i < _n; i++) {
        const H& h = _h[(_head + i) % kHist];
        if ((int32_t)(h.t - t) <= 0) best = (_head + i) % kHist;
    }
    y = _h[best].y;
    p = _h[best].p;
    return true;
}

void Aim::center() {
    const int last = (_head + _n - 1 + kHist) % kHist;
    if (_n) {
        _y0 = _h[last].y;
        _p0 = _h[last].p;
    }
    _frozen = false;
}

void Aim::buttonEdge(uint32_t nowMs) {
    float y, p;
    if (!delayed(nowMs - kDelayMs, y, p)) return;
    if (!_frozen || (int32_t)(nowMs - _freezeUntil) >= 0) {   // 이미 멈춰 있으면 처음 값을 그대로 쓴다
        _frY = y;
        _frP = p;
    }
    _frozen = true;
    _freezeUntil = nowMs + kFreezeMs;
}

bool Aim::offset(uint32_t nowMs, float& yawDeg, float& pitchDeg) const {
    float y, p;
    if (_frozen && (int32_t)(nowMs - _freezeUntil) < 0) {
        y = _frY;
        p = _frP;
    } else if (!delayed(nowMs - kDelayMs, y, p)) {
        return false;
    }
    yawDeg = y - _y0;
    pitchDeg = p - _p0;
    return true;
}

// ---------------------------------------------------------------- AimOutput
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void AimOutput::setDesk(int mw, int mh, int ox, int oy, int ow, int oh) {
    _mw = mw > 0 ? mw : 1920;
    _mh = mh > 0 ? mh : 1080;
    _ox = ox;
    _oy = oy;
    _ow = ow;
    _oh = oh;
    _rel = false;
    _haveAbs = false;
}

bool AimOutput::plan(float tx, float ty, bool drag, Out& o) const {
    const bool otherLeft = _ow > 0 && _ox < 0, otherRight = _ow > 0 && _ox >= _mw;
    const bool toOther = (tx < 0 && otherLeft) || (tx >= _mw && otherRight);
    if (!toOther && !drag) {
        o.abs = true;
        o.px = clampf(tx, 0, _mw - 1);
        o.py = clampf(ty, 0, _mh - 1);
        o.ax = (uint16_t)lroundf(o.px * 32767.0f / (_mw - 1));
        o.ay = (uint16_t)lroundf(o.py * 32767.0f / (_mh - 1));
        o.dx = o.dy = 0;
        return !_haveAbs || _rel || o.ax != _lastAx || o.ay != _lastAy;
    }
    // 이동량으로: 목표를 그 모니터 안으로 자르고 마지막 위치에서부터
    const float gx = toOther ? clampf(tx, _ox, _ox + _ow - 1) : clampf(tx, 0, _mw - 1);
    const float gy = toOther ? clampf(ty, _oy, _oy + _oh - 1) : clampf(ty, 0, _mh - 1);
    const float fromX = _px, fromY = _py;
    const long cx = lroundf((gx - fromX) / _scale), cy = lroundf((gy - fromY) / _scale);
    o.abs = false;
    o.dx = (int8_t)(cx > 127 ? 127 : cx < -127 ? -127 : cx);
    o.dy = (int8_t)(cy > 127 ? 127 : cy < -127 ? -127 : cy);
    o.px = fromX + o.dx * _scale;
    o.py = fromY + o.dy * _scale;
    o.ax = o.ay = 0;
    return o.dx || o.dy;
}

void AimOutput::commit(const Out& o) {
    if (o.abs) {
        _lastAx = o.ax;
        _lastAy = o.ay;
        _haveAbs = true;
    }
    _rel = !o.abs;
    _px = o.px;
    _py = o.py;
}

// ---------------------------------------------------------------- 배율
float scaleFromMeasure(int heightPx, long counts) {
    if (counts < 0) counts = -counts;
    if (counts == 0) return 0;
    const float s = (float)heightPx / counts;
    return s >= kScaleMin && s <= kScaleMax ? s : 0;
}

}  // namespace am
