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

// ---------------------------------------------------------------- CursorEstimate
static long clampl(long v, long lo, long hi) { return v < lo ? lo : v > hi ? hi : v; }

void CursorEstimate::setLayout(int lw, int lh, int rw, int rh, MonAlign align, uint8_t mainIdx) {
    const bool hasL = lw > 0 && lh > 0, hasR = rw > 0 && rh > 0;
    if (!hasL && !hasR) {   // 둘 다 없으면 FHD 한 대로 본다
        lw = 1920;
        lh = 1080;
    }
    _n = 0;
    long x = 0;
    if (hasL || !hasR) {
        _mon[_n++] = {x, 0, lw, lh};
        x += lw;
    }
    if (hasR) _mon[_n++] = {x, 0, rw, rh};
    long maxH = 0;
    for (int i = 0; i < _n; i++) maxH = _mon[i].h > maxH ? _mon[i].h : maxH;
    for (int i = 0; i < _n; i++) {
        const long gap = maxH - _mon[i].h;
        _mon[i].y = align == MonAlign::Top ? 0 : align == MonAlign::Mid ? gap / 2 : gap;
    }
    _main = (_n == 2 && mainIdx == 1) ? 1 : 0;   // 고른 쪽이 없으면 남은 한 대
    center();
}

void CursorEstimate::center() {
    const MonRect& m = _mon[_main];
    _x = _sx = m.x + m.w / 2;
    _y = _sy = m.y + m.h / 2;
    _wpN = _wpI = 0;
}

int CursorEstimate::monitorAt(long px, long py) const {
    for (int i = 0; i < _n; i++)
        if (_mon[i].contains(px, py)) return i;
    return -1;
}

// 가로는 바탕화면 안으로 잘라 그 아래 모니터를 고르고, 세로는 그 모니터 안으로 자른다
void CursorEstimate::project(long px, long py, long& ox, long& oy) const {
    const MonRect& last = _mon[_n - 1];
    ox = clampl(px, 0, last.x + last.w - 1);
    int i = 0;
    while (i < _n - 1 && ox >= _mon[i].x + _mon[i].w) i++;
    oy = clampl(py, _mon[i].y, _mon[i].y + _mon[i].h - 1);
}

void CursorEstimate::move(int dx, int dy) {
    _x += dx;   // 화면 밖으로도 제한 없이 따라간다
    _y += dy;
    long tx, ty;
    project(_x, _y, tx, ty);
    plan(tx, ty);
}

// 지금 커서 위치에서 (tx, ty)까지 가는 길. 다른 모니터로 넘어가면 세로로 겹치는 구간으로 먼저 옮긴 뒤 가로로 넘어간다
void CursorEstimate::plan(long tx, long ty) {
    _wpN = _wpI = 0;
    if (tx == _sx && ty == _sy) return;
    const int from = monitorAt(_sx, _sy), to = monitorAt(tx, ty);
    if (from >= 0 && to >= 0 && from != to) {
        const MonRect &a = _mon[from], &b = _mon[to];
        const long lo = a.y > b.y ? a.y : b.y;
        const long hi = (a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h) - 1;
        if (lo <= hi) {
            const long cy = clampl(_sy, lo, hi);
            if (cy != _sy) {
                _wpX[_wpN] = _sx;
                _wpY[_wpN++] = cy;
            }
            if (tx != _sx) {
                _wpX[_wpN] = tx;
                _wpY[_wpN++] = cy;
            }
        }
    }
    _wpX[_wpN] = tx;
    _wpY[_wpN++] = ty;
}

bool CursorEstimate::next(int8_t& dx, int8_t& dy) {
    while (_wpI < _wpN && _sx == _wpX[_wpI] && _sy == _wpY[_wpI]) _wpI++;
    if (_wpI >= _wpN) return false;
    const long ddx = clampl(_wpX[_wpI] - _sx, -127, 127), ddy = clampl(_wpY[_wpI] - _sy, -127, 127);
    _sx += ddx;
    _sy += ddy;
    dx = (int8_t)ddx;
    dy = (int8_t)ddy;
    return true;
}

}  // namespace am
