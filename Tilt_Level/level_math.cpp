// worynim@gmail.com
/**
 * @file level_math.cpp
 * @brief 수평계 계산 구현 (level_math.h 참조)
 */
#include "level_math.h"
#include <math.h>

namespace tl {

namespace {
constexpr float kRadToDeg = 57.29578f;

float absf(float v) { return v < 0 ? -v : v; }

int16_t axisRaw(const int16_t raw[3], const int16_t bias[3], uint8_t axis, int8_t sign) {
    return (int16_t)((raw[axis] - bias[axis]) * sign);
}
}  // namespace

Vec3 toWorld(const int16_t raw[3], const int16_t bias[3]) {
    const float s = 1.0f / kAccelOneG;
    return {axisRaw(raw, bias, kWorldXAxis, kWorldXSign) * s, axisRaw(raw, bias, kWorldYAxis, kWorldYSign) * s,
            axisRaw(raw, bias, kWorldZAxis, kWorldZSign) * s};
}

// ---------------------------------------------------------------- DMP
void quatToGravity(const float q[4], float g[3]) {
    const float w = q[0], x = q[1], y = q[2], z = q[3];
    g[0] = 2.0f * (x * z - w * y);
    g[1] = 2.0f * (w * x + y * z);
    g[2] = w * w - x * x - y * y + z * z;
}

static Vec3 normalized(const Vec3& v) {
    const float n = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (n < 1e-6f) return {0, 1, 0};
    return {v.x / n, v.y / n, v.z / n};
}

Vec3 gravityToWorld(const float g[3], const int16_t bias[3]) {
    float c[3];
    for (int i = 0; i < 3; i++) c[i] = g[i] - (float)bias[i] / kAccelOneG;
    return normalized({c[kWorldXAxis] * kWorldXSign, c[kWorldYAxis] * kWorldYSign, c[kWorldZAxis] * kWorldZSign});
}

float angleBetweenDeg(const Vec3& a, const Vec3& b) {
    // atan2(|a×b|, a·b): 작은 각도에서도 acos보다 정확하다
    const float cx = a.y * b.z - a.z * b.y, cy = a.z * b.x - a.x * b.z, cz = a.x * b.y - a.y * b.x;
    return atan2f(sqrtf(cx * cx + cy * cy + cz * cz), a.x * b.x + a.y * b.y + a.z * b.z) * kRadToDeg;
}

Vec3 blendDir(const Vec3& a, const Vec3& b, float w) {
    if (w <= 0) return normalized(a);
    if (w >= 1) return normalized(b);
    return normalized({a.x + (b.x - a.x) * w, a.y + (b.y - a.y) * w, a.z + (b.z - a.z) * w});
}

void SourceSwitch::start(uint32_t nowMs) {
    start_ = nowMs;
    agreeing_ = decided_ = false;
}

void SourceSwitch::feed(uint32_t nowMs, float diffDeg) {
    if (decided_) return;
    if (diffDeg < kSwitchAgreeDeg) {
        if (!agreeing_) agreeSince_ = nowMs;
        agreeing_ = true;
    } else {
        agreeing_ = false;
    }
    if ((agreeing_ && (uint32_t)(nowMs - agreeSince_) >= kSwitchHoldMs) || (uint32_t)(nowMs - start_) >= kSwitchMaxMs) {
        decided_ = true;
        decidedAt_ = nowMs;
    }
}

float SourceSwitch::weight(uint32_t nowMs) const {
    if (!decided_) return 0;
    const uint32_t t = nowMs - decidedAt_;
    return t >= kSwitchFadeMs ? 1.0f : (float)t / kSwitchFadeMs;
}

// ---------------------------------------------------------------- 필터
static float filterAxis(float cur, float target) {
    const float d = absf(target - cur);
    const float a = d > kFilterFastDiff ? kFilterFast : (d > kFilterMidDiff ? kFilterMid : kFilterSlow);
    return cur + (target - cur) * a;
}

const Vec3& TiltFilter::feed(const Vec3& g) {
    if (!init_) {
        g_ = g;
        init_ = true;
        return g_;
    }
    g_.x = filterAxis(g_.x, g.x);
    g_.y = filterAxis(g_.y, g.y);
    g_.z = filterAxis(g_.z, g.z);
    return g_;
}

// ---------------------------------------------------------------- 자세·각도
float standDeg(const Vec3& g) { return atan2f(sqrtf(g.x * g.x + g.y * g.y), absf(g.z)) * kRadToDeg; }

Pose updatePose(const Vec3& g, Pose prev) {
    const float s = standDeg(g);
    if (prev == Pose::Upright) return s < kFlatEnterDeg ? Pose::Flat : Pose::Upright;
    return s > kUprightEnterDeg ? Pose::Upright : Pose::Flat;
}

Angles computeAngles(const Vec3& g) {
    Angles a;
    a.roll = atan2f(-g.x, g.y) * kRadToDeg;
    a.pitch = atan2f(g.z, g.y) * kRadToDeg;
    a.tiltX = atan2f(-g.x, sqrtf(g.y * g.y + g.z * g.z)) * kRadToDeg;
    a.tiltY = atan2f(g.y, sqrtf(g.x * g.x + g.z * g.z)) * kRadToDeg;
    return a;
}

/** -180~180으로 감는다 (세운 채 뒤집혔을 때 roll 차이가 360을 넘지 않게) */
static float wrap180(float d) {
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    return d;
}

Angles subtract(const Angles& a, const Angles& ref) {
    return {wrap180(a.roll - ref.roll), wrap180(a.pitch - ref.pitch), a.tiltX - ref.tiltX, a.tiltY - ref.tiltY};
}

float bubbleOffset(float deg, float maxPx, float scaleDeg) { return maxPx * tanhf(deg / scaleDeg); }

void Spring::step(float target, float k, float damp) {
    vel += (target - pos) * k;
    vel *= (1.0f - damp);
    pos += vel;
}

// ---------------------------------------------------------------- 표시 숫자
static float round01(float v) { return roundf(v * 10.0f) / 10.0f; }

float ShownAngle::update(float deg) {
    if (!init_ || absf(deg - shown_) > kShowHysteresisDeg + 0.05f) {
        // 반올림한 표시값(±0.05 폭) 바깥으로 hysteresis만큼 넘게 나가야 바꾼다
        shown_ = round01(deg);
        init_ = true;
    }
    if (shown_ == 0.0f) shown_ = 0.0f;   // -0.0 → 0.0
    return shown_;
}

bool isLevelShown(float shownDeg) { return absf(shownDeg) < 0.05f; }

// ---------------------------------------------------------------- 기록
void AngleHistory::push(const Angles& a) {
    buf_[head_] = a;
    head_ = (head_ + 1) % kHistoryFrames;
    if (count_ < kHistoryFrames) count_++;
}

Angles AngleHistory::ago(int framesAgo) const {
    if (count_ == 0) return {};
    if (framesAgo >= count_) framesAgo = count_ - 1;
    if (framesAgo < 0) framesAgo = 0;
    const int idx = (head_ - 1 - framesAgo + 2 * kHistoryFrames) % kHistoryFrames;
    return buf_[idx];
}

// ---------------------------------------------------------------- 보정
void CalibSession::start() {
    step_ = Step::Place1;
    fail_ = Fail::None;
    sawMotion_ = false;
}

void CalibSession::press(uint32_t nowMs) {
    if (step_ == Step::Place1) step_ = Step::Settle1;
    else if (step_ == Step::Place2) step_ = Step::Settle2;
    else return;
    settleStart_ = nowMs;
    havePrev_ = false;
    sawMotion_ = false;
}

void CalibSession::beginMeasure() {
    n_ = 0;
    for (int i = 0; i < 3; i++) {
        sum_[i] = 0;
        min_[i] = INT16_MAX;
        max_[i] = INT16_MIN;
    }
}

void CalibSession::feed(uint32_t nowMs, const int16_t raw[3], bool ok) {
    if (!ok) return;
    if (step_ == Step::Settle1 || step_ == Step::Settle2) {
        if (havePrev_) {
            for (int i = 0; i < 3; i++) {
                const int d = raw[i] - prev_[i];
                if (d > kCalMoveLsb || d < -kCalMoveLsb) {
                    settleStart_ = nowMs;
                    sawMotion_ = true;
                    break;
                }
            }
        }
        for (int i = 0; i < 3; i++) prev_[i] = raw[i];
        havePrev_ = true;
        if ((uint32_t)(nowMs - settleStart_) >= kCalSettleMs) {
            beginMeasure();
            step_ = step_ == Step::Settle1 ? Step::Measure1 : Step::Measure2;
        }
        return;
    }
    if (step_ != Step::Measure1 && step_ != Step::Measure2) return;
    for (int i = 0; i < 3; i++) {
        sum_[i] += raw[i];
        if (raw[i] < min_[i]) min_[i] = raw[i];
        if (raw[i] > max_[i]) max_[i] = raw[i];
    }
    if (++n_ < kCalSamples) return;
    for (int i = 0; i < 3; i++) {
        if (max_[i] - min_[i] > kCalMaxRangeLsb) {   // 재는 동안 움직였다 — 다시 기다린다
            step_ = step_ == Step::Measure1 ? Step::Settle1 : Step::Settle2;
            settleStart_ = nowMs;
            havePrev_ = false;
            sawMotion_ = true;
            return;
        }
    }
    finishMeasure(step_ == Step::Measure1 ? 0 : 1);
}

static int dominantAxis(const float m[3]) {
    int best = 0;
    for (int i = 1; i < 3; i++)
        if (absf(m[i]) > absf(m[best])) best = i;
    return best;
}

void CalibSession::finishMeasure(int which) {
    for (int i = 0; i < 3; i++) mean_[which][i] = (float)sum_[i] / n_;
    const int d = dominantAxis(mean_[which]);
    if (which == 0) {
        gravAxis_ = d;
        if (absf(mean_[0][d]) < 0.8f * kAccelOneG) {   // 기울어져 있다 (약 37° 이상)
            fail_ = Fail::NotLevel;
            step_ = Step::Failed;
            return;
        }
        step_ = Step::Place2;
        return;
    }
    if (d != gravAxis_ || (mean_[0][d] > 0) != (mean_[1][d] > 0)) {   // 다른 면으로 놓았다
        fail_ = Fail::AxisChanged;
        step_ = Step::Failed;
        return;
    }
    for (int i = 0; i < 3; i++) {
        if (i == gravAxis_) continue;
        const float b = (mean_[0][i] + mean_[1][i]) * 0.5f;
        if (absf(b) > kCalMaxBiasLsb) {
            fail_ = Fail::TooLarge;
            step_ = Step::Failed;
            return;
        }
    }
    step_ = Step::Done;
}

void CalibSession::result(const int16_t oldBias[3], int16_t out[3]) const {
    for (int i = 0; i < 3; i++) {
        out[i] = oldBias[i];
        if (i == gravAxis_) continue;
        out[i] = (int16_t)lroundf((mean_[0][i] + mean_[1][i]) * 0.5f);
    }
}

float CalibSession::progress() const {
    if (step_ == Step::Measure1 || step_ == Step::Measure2) return (float)n_ / kCalSamples;
    return 0;
}

}  // namespace tl
