// worynim@gmail.com
/**
 * @file level_math.h
 * @brief 수평계 계산 (순수 C++, Arduino 의존 없음 — test/에서 호스트 테스트)
 * @details 가속도 → 월드 축 g 벡터 → 필터 → 자세(세움/눕힘) → 각도 → 기포 위치, 표시 숫자 떨림 방지,
 *          HOLD·기준 0용 과거 값, 180° 돌려 두 번 재는 보정.
 *          DMP 쿼터니언 → 중력 방향(보정값 반영) → 월드 축, 시작 때 가속도 필터에서 DMP로 넘어가는 판단.
 *          월드 축: x = 화면 오른쪽+, y = 화면 아래+(세웠을 때 땅 쪽), z = 화면 앞쪽. ESP32-C3는 FPU가 없지만
 *          프레임(25ms)마다 atan2 몇 번이라 float로 충분하다.
 */
#ifndef TILT_LEVEL_LEVEL_MATH_H
#define TILT_LEVEL_LEVEL_MATH_H

#include <stdint.h>
#include "config.h"

namespace tl {

struct Vec3 {
    float x, y, z;
};

/** 센서 원시값(축 3개)에서 보정값을 빼고 월드 축 g 단위로 바꾼다 (config.h의 축·부호) */
Vec3 toWorld(const int16_t raw[3], const int16_t bias[3]);

/** DMP 쿼터니언(w,x,y,z, 크기 1) → 센서 축 중력 방향 (크기 1, 가속도 원시값과 같은 부호) */
void quatToGravity(const float q[4], float g[3]);
/**
 * 센서 축 중력 방향에 가속도 보정값을 1차로 반영해 월드 축으로 바꾼다:
 * normalize(g - bias/16384) → config.h의 축·부호. DMP는 보정 전 가속도 방향에 맞춰지므로 같은 오차를 뺀다.
 */
Vec3 gravityToWorld(const float g[3], const int16_t bias[3]);
/** 두 벡터 사이 각도 (도) */
float angleBetweenDeg(const Vec3& a, const Vec3& b);
/** a에서 b로 w(0~1)만큼 섞고 크기를 1로 */
Vec3 blendDir(const Vec3& a, const Vec3& b, float w);

/**
 * 시작 전환: DMP가 맞는 자세에 도달할 때까지 가속도 필터 값을 쓰다가, 두 값이 kSwitchAgreeDeg 안으로
 * kSwitchHoldMs 동안 맞으면(늦어도 kSwitchMaxMs) DMP로 넘어간다. 넘어갈 땐 kSwitchFadeMs 동안 섞는다.
 */
class SourceSwitch {
public:
    void start(uint32_t nowMs);
    /** 프레임마다 두 중력 방향의 차이(도) */
    void feed(uint32_t nowMs, float diffDeg);
    /** DMP 쪽 비율 0~1 (0 = 가속도 필터만) */
    float weight(uint32_t nowMs) const;
    bool decided() const { return decided_; }
    /** 넘어간 때 (시작부터 ms) */
    uint32_t decidedAfterMs() const { return decidedAt_ - start_; }

private:
    uint32_t start_ = 0, agreeSince_ = 0, decidedAt_ = 0;
    bool agreeing_ = false, decided_ = false;
};

/** 움직이면 빠르게, 가만히 있으면 천천히 따라가는 저역 필터 (축마다 따로) */
class TiltFilter {
public:
    void reset() { init_ = false; }
    const Vec3& feed(const Vec3& g);
    const Vec3& value() const { return g_; }

private:
    Vec3 g_ = {0, 1, 0};
    bool init_ = false;
};

enum class Pose : uint8_t { Upright = 0, Flat = 1 };

/** 화면 평면이 수평에서 세워진 각도 (0 = 눕힘, 90 = 세움) */
float standDeg(const Vec3& g);
/** 자세를 히스테리시스로 고른다 (30°/40° 사이에서는 이전 자세 유지) */
Pose updatePose(const Vec3& g, Pose prev);

/** 각도 (도). 부호는 "기포가 가는 쪽 = 높은 쪽"이 + 가 되게 맞춘다 */
struct Angles {
    float roll;     ///< 세웠을 때 좌우: + = 오른쪽이 높다
    float pitch;    ///< 세웠을 때 앞뒤: + = 위쪽이 앞(보는 사람 쪽)으로 기울었다
    float tiltX;    ///< 눕혔을 때 좌우: + = 오른쪽이 높다
    float tiltY;    ///< 눕혔을 때 위아래: + = 화면 위쪽이 높다
};
Angles computeAngles(const Vec3& g);
/** 기준 0을 뺀 각도 */
Angles subtract(const Angles& a, const Angles& ref);

/** 기포 중심 이동 (px): max·tanh(deg/scale). 작은 각도는 크게, 큰 각도는 관 끝에서 멈추게 */
float bubbleOffset(float deg, float maxPx, float scaleDeg);

/** 기포 관성: 목표 위치로 스프링처럼 따라간다 */
struct Spring {
    float pos = 0, vel = 0;
    void step(float target, float k = kSpringK, float damp = kSpringDamp);
    void snap(float target) { pos = target; vel = 0; }
};

/** 표시 숫자 떨림 방지: 0.1° 단위로 반올림하되, 지금 표시값의 반올림 경계를 kShowHysteresisDeg 넘게 벗어날 때만 바꾼다 */
class ShownAngle {
public:
    float update(float deg);
    float value() const { return shown_; }
    void reset() { init_ = false; }

private:
    float shown_ = 0;
    bool init_ = false;
};

/** 0.1° 단위로 0.0인가 (수평 표시) */
bool isLevelShown(float shownDeg);

/** 최근 각도 기록 — HOLD·기준 0은 누르기 직전 값을 쓴다 */
class AngleHistory {
public:
    void push(const Angles& a);
    /** framesAgo 프레임 전 값 (기록이 모자라면 가장 오래된 값) */
    Angles ago(int framesAgo) const;
    int size() const { return count_; }

private:
    Angles buf_[kHistoryFrames] = {};
    int head_ = 0;   ///< 다음에 쓸 자리
    int count_ = 0;
};

/**
 * 보정: 평평한 곳에 놓고 재기 → 같은 자리에서 180° 돌려 다시 재기.
 * 돌리면 수평 축 두 개의 실제 기울기 성분은 부호가 바뀌고 센서 오차는 그대로라, 두 평균이 센서 오차다.
 * 세운 자세에서는 x·z 축, 눕힌 자세에서는 x·y 축이 보정된다 (중력 쪽 축은 이전 값을 둔다).
 * 원시값(보정 전)을 프레임마다 feed()로 넣는다.
 */
class CalibSession {
public:
    enum class Step : uint8_t { Idle, Place1, Settle1, Measure1, Place2, Settle2, Measure2, Done, Failed };
    enum class Fail : uint8_t { None, NotLevel, AxisChanged, TooLarge };

    void start();
    void cancel() { step_ = Step::Idle; }
    /** 화면 4 누르기: 놓았다/돌렸다 → 기다린 뒤 재기 시작 */
    void press(uint32_t nowMs);
    /** 프레임마다 원시값 하나. ok=false면 읽기 실패(건너뜀) */
    void feed(uint32_t nowMs, const int16_t raw[3], bool ok);

    Step step() const { return step_; }
    Fail fail() const { return fail_; }
    bool active() const { return step_ != Step::Idle && step_ != Step::Done && step_ != Step::Failed; }
    /** 재는 중 진행률 0~1 (기다리는 중이면 0) */
    float progress() const;
    /** 기다리는 중 흔들림 때문에 다시 기다린 적이 있는가 (안내 문구용) */
    bool sawMotion() const { return sawMotion_; }
    /** Done일 때 새 보정값. 중력 쪽 축은 oldBias 값을 그대로 둔다 */
    void result(const int16_t oldBias[3], int16_t out[3]) const;
    /** 중력 쪽 센서 축 (0~2) */
    int gravityAxis() const { return gravAxis_; }

private:
    void beginMeasure();
    void finishMeasure(int which);

    Step step_ = Step::Idle;
    Fail fail_ = Fail::None;
    uint32_t settleStart_ = 0;
    bool havePrev_ = false;
    bool sawMotion_ = false;
    int16_t prev_[3] = {0, 0, 0};
    int32_t sum_[3] = {0, 0, 0};
    int16_t min_[3] = {0, 0, 0}, max_[3] = {0, 0, 0};
    int n_ = 0;
    float mean_[2][3] = {};
    int gravAxis_ = 2;
};

}  // namespace tl

#endif
