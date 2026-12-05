// worynim@gmail.com
/**
 * @file test_level.cpp
 * @brief Tilt_Level 계산 호스트 테스트
 * @details 빌드·실행: bash test/run_all.sh
 *          각도 부호(기포가 높은 쪽으로), 자세 판단 히스테리시스, 필터 수렴·잡음, 표시 숫자 떨림 방지,
 *          기포 스프링, 과거 값, 180° 보정이 센서 오차를 없애는지,
 *          DMP 쿼터니언 → 중력 방향(보정값 반영) → 월드 축, 시작 때 DMP로 넘어가는 판단을 확인한다.
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include "../level_math.h"

using namespace tl;

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

static const float kD2R = 3.14159265f / 180.0f;

/** 세운 자세: 오른쪽을 rollDeg만큼 올림, 위쪽을 pitchDeg만큼 앞으로 → 월드 중력 방향 */
static Vec3 upright(float rollDeg, float pitchDeg = 0) {
    const float r = rollDeg * kD2R, p = pitchDeg * kD2R;
    return {-sinf(r) * cosf(p), cosf(r) * cosf(p), sinf(p)};
}
/** 눕힌 자세 (화면 위로): 오른쪽 xDeg, 위쪽 yDeg 올림 */
static Vec3 flat(float xDeg, float yDeg) {
    return {-sinf(xDeg * kD2R), sinf(yDeg * kD2R), -1.0f};
}

/** 월드 g → 센서 원시값 (config.h 축·부호의 역) + 센서 오차 */
static void toRaw(const Vec3& g, const int16_t err[3], int16_t raw[3]) {
    float w[3] = {g.x, g.y, g.z};
    const uint8_t ax[3] = {kWorldXAxis, kWorldYAxis, kWorldZAxis};
    const int8_t sg[3] = {kWorldXSign, kWorldYSign, kWorldZSign};
    for (int i = 0; i < 3; i++) raw[ax[i]] = (int16_t)lroundf(w[i] * sg[i] * kAccelOneG) + err[ax[i]];
}

static bool near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

static void testAngles() {
    Angles a = computeAngles(upright(3.0f));
    CHECK(near(a.roll, 3.0f, 0.01f), "upright roll 3 -> %f", a.roll);
    a = computeAngles(upright(-1.5f, 10.0f));
    CHECK(near(a.roll, -1.5f, 0.01f), "roll independent of pitch -> %f", a.roll);
    CHECK(near(a.pitch, 10.0f, 0.05f), "pitch 10 -> %f", a.pitch);
    a = computeAngles(flat(2.0f, -4.0f));
    CHECK(near(a.tiltX, 2.0f, 0.05f), "flat x 2 -> %f", a.tiltX);
    CHECK(near(a.tiltY, -4.0f, 0.05f), "flat y -4 -> %f", a.tiltY);
    // 기포는 높은 쪽으로 (+각도 → +오프셋)
    CHECK(bubbleOffset(1.0f, kTubeMaxOffset, kTubeScaleDeg) > 50, "1 deg bubble moves right");
    CHECK(bubbleOffset(-1.0f, kTubeMaxOffset, kTubeScaleDeg) < -50, "-1 deg bubble moves left");
    CHECK(std::fabs(bubbleOffset(0.1f, kTubeMaxOffset, kTubeScaleDeg)) > 5, "0.1 deg visible (>5px)");
    CHECK(bubbleOffset(90.0f, kTubeMaxOffset, kTubeScaleDeg) <= kTubeMaxOffset, "clamped");
    Angles r = subtract(computeAngles(upright(179.0f)), computeAngles(upright(-179.0f)));
    CHECK(near(r.roll, -2.0f, 0.05f), "wrap 180 -> %f", r.roll);
}

static void testPose() {
    Pose p = Pose::Upright;
    p = updatePose(upright(0, 50), p);
    CHECK(p == Pose::Upright, "50 deg back still upright (stand 40)");
    p = updatePose(upright(0, 65), p);   // stand 25
    CHECK(p == Pose::Flat, "stand 25 -> flat");
    p = updatePose(upright(0, 55), p);   // stand 35: hysteresis keeps flat
    CHECK(p == Pose::Flat, "stand 35 keeps flat");
    p = updatePose(upright(0, 45), p);   // stand 45
    CHECK(p == Pose::Upright, "stand 45 -> upright");
    CHECK(updatePose(flat(3, 3), Pose::Upright) == Pose::Flat, "flat detected");
}

static void testFilter() {
    srand(7);
    TiltFilter f;
    const Vec3 truth = upright(0.3f);
    int16_t raw[3], err[3] = {0, 0, 0}, bias[3] = {0, 0, 0};
    ShownAngle shown;
    int changes = 0;
    float last = 999;
    for (int k = 0; k < 400; k++) {   // 10초, 잡음 ±0.006g (약 ±0.35°)
        Vec3 n = truth;
        n.x += ((rand() % 2001) - 1000) / 1000.0f * 0.006f;
        n.y += ((rand() % 2001) - 1000) / 1000.0f * 0.006f;
        toRaw(n, err, raw);
        const Vec3& g = f.feed(toWorld(raw, bias));
        const float s = shown.update(computeAngles(g).roll);
        if (k > 80) {
            if (s != last) changes++;
            last = s;
        }
    }
    CHECK(near(shown.value(), 0.3f, 0.11f), "filtered shown ~0.3 -> %f", shown.value());
    CHECK(changes <= 4, "shown number steady (changes %d)", changes);

    // 빠른 반응: 0° → 5° 계단, 0.5초 안에 4.5° 넘게
    TiltFilter f2;
    f2.feed(upright(0));
    float roll = 0;
    for (int k = 0; k < 20; k++) roll = computeAngles(f2.feed(upright(5))).roll;
    CHECK(roll > 4.5f, "step response 0.5s -> %f", roll);
}

static void testShown() {
    ShownAngle s;
    CHECK(s.update(0.04f) == 0.0f, "0.04 -> 0.0");
    CHECK(s.update(0.07f) == 0.0f, "0.07 stays 0.0 (hysteresis)");
    CHECK(near(s.update(0.09f), 0.1f, 1e-4f), "0.09 -> 0.1");
    CHECK(near(s.update(0.04f), 0.1f, 1e-4f), "0.04 stays 0.1");
    CHECK(s.update(0.01f) == 0.0f, "0.01 -> 0.0");
    CHECK(!std::signbit(s.update(-0.02f)), "no -0.0");
    CHECK(isLevelShown(0.0f) && !isLevelShown(0.1f) && !isLevelShown(-0.1f), "level shown");
}

static void testSpring() {
    Spring sp;
    float maxPos = 0;
    int settle = -1;
    for (int k = 0; k < 200; k++) {
        sp.step(100);
        if (sp.pos > maxPos) maxPos = sp.pos;
        if (settle < 0 && std::fabs(sp.pos - 100) < 1 && std::fabs(sp.vel) < 0.2f) settle = k;
    }
    CHECK(maxPos < 115, "small overshoot (%f)", maxPos);
    CHECK(settle > 3 && settle < 60, "settles in 0.1~1.5s (frame %d)", settle);
}

static void testHistory() {
    AngleHistory h;
    for (int k = 0; k < 40; k++) h.push({(float)k, 0, 0, 0});
    CHECK(h.ago(0).roll == 39.0f, "ago 0");
    CHECK(h.ago(kLookbackFrames).roll == 39.0f - kLookbackFrames, "lookback");
    CHECK(h.ago(1000).roll == 40.0f - kHistoryFrames, "oldest");
    AngleHistory h2;
    h2.push({5, 0, 0, 0});
    CHECK(h2.ago(kLookbackFrames).roll == 5.0f, "short history");
}

/** 보정 한 단계: 누르고, 기다렸다가 재기를 끝까지 */
static void runStep(CalibSession& c, uint32_t& t, const Vec3& g, const int16_t err[3], bool jolt = false) {
    c.press(t);
    int16_t raw[3];
    for (int k = 0; k < 200 && (c.step() == CalibSession::Step::Settle1 || c.step() == CalibSession::Step::Settle2 ||
                                c.step() == CalibSession::Step::Measure1 || c.step() == CalibSession::Step::Measure2);
         k++) {
        Vec3 n = g;
        if (jolt && k < 10) n.x += (k % 2) ? 0.1f : -0.1f;   // 누르는 손 흔들림
        n.x += ((rand() % 201) - 100) / 100.0f * 0.003f;
        toRaw(n, err, raw);
        c.feed(t, raw, true);
        t += kFrameMs;
    }
}

static void testCalib() {
    srand(3);
    const int16_t err[3] = {300, -200, 450};   // 센서 오차 (x 약 1°)
    const int16_t zero[3] = {0, 0, 0};
    uint32_t t = 1000;

    // 세운 자세: 표면이 0.4° 기운 곳에서 재고 180° 돌려 다시 잰다 (돌리면 roll·pitch 부호가 바뀐다)
    CalibSession c;
    c.start();
    CHECK(c.step() == CalibSession::Step::Place1, "place1");
    runStep(c, t, upright(0.4f, 0.7f), err, true);
    CHECK(c.sawMotion(), "jolt detected while settling");
    CHECK(c.step() == CalibSession::Step::Place2, "after measure1 -> place2 (%d)", (int)c.step());
    runStep(c, t, upright(-0.4f, -0.7f), err);
    CHECK(c.step() == CalibSession::Step::Done, "done (%d fail %d)", (int)c.step(), (int)c.fail());
    int16_t bias[3];
    c.result(zero, bias);
    CHECK(c.gravityAxis() == kWorldYAxis, "gravity axis y");
    CHECK(std::abs(bias[kWorldXAxis] - err[kWorldXAxis]) < 15, "x bias %d vs %d", bias[kWorldXAxis], err[kWorldXAxis]);
    CHECK(std::abs(bias[kWorldZAxis] - err[kWorldZAxis]) < 15, "z bias %d vs %d", bias[kWorldZAxis], err[kWorldZAxis]);
    CHECK(bias[kWorldYAxis] == 0, "gravity axis bias kept");

    // 보정 후 실제 기울기를 정확히 읽는가
    int16_t raw[3];
    toRaw(upright(0.4f), err, raw);
    const float roll = computeAngles(toWorld(raw, bias)).roll;
    CHECK(near(roll, 0.4f, 0.05f), "calibrated roll -> %f", roll);
    toRaw(upright(0.4f), err, raw);
    const float rollBad = computeAngles(toWorld(raw, zero)).roll;
    CHECK(!near(rollBad, 0.4f, 0.5f), "uncalibrated was off (%f)", rollBad);

    // 눕힌 자세: x·y 보정, z는 이전 값 유지
    CalibSession c2;
    c2.start();
    runStep(c2, t, flat(0.6f, -0.3f), err);
    runStep(c2, t, flat(-0.6f, 0.3f), err);
    CHECK(c2.step() == CalibSession::Step::Done, "flat done");
    int16_t b2[3];
    c2.result(bias, b2);
    CHECK(std::abs(b2[kWorldXAxis] - err[kWorldXAxis]) < 15, "flat x bias %d", b2[kWorldXAxis]);
    CHECK(std::abs(b2[kWorldYAxis] - err[kWorldYAxis]) < 15, "flat y bias %d", b2[kWorldYAxis]);
    CHECK(b2[kWorldZAxis] == bias[kWorldZAxis], "flat keeps z");

    // 실패: 두 번째에 다른 면으로
    CalibSession c3;
    c3.start();
    runStep(c3, t, upright(0.2f), err);
    runStep(c3, t, flat(0, 0), err);
    CHECK(c3.step() == CalibSession::Step::Failed && c3.fail() == CalibSession::Fail::AxisChanged, "axis changed fails");

    // 실패: 크게 기운 곳
    CalibSession c4;
    c4.start();
    runStep(c4, t, upright(0, 45), err);
    CHECK(c4.step() == CalibSession::Step::Failed && c4.fail() == CalibSession::Fail::NotLevel, "tilted fails");

    // 실패: 돌리지 않고 15° 기운 곳에서 두 번 (보정값이 너무 큼)
    CalibSession c5;
    c5.start();
    runStep(c5, t, upright(15), err);
    runStep(c5, t, upright(15), err);
    CHECK(c5.step() == CalibSession::Step::Failed && c5.fail() == CalibSession::Fail::TooLarge, "too large fails");

    // 취소
    CalibSession c6;
    c6.start();
    c6.cancel();
    CHECK(!c6.active(), "cancel");
}

/** 센서 축 중력 방향 (크기 1) — DMP는 보정 전 가속도 방향에 맞춰진다 */
static void rawDir(const int16_t raw[3], float g[3]) {
    const float n = sqrtf((float)raw[0] * raw[0] + (float)raw[1] * raw[1] + (float)raw[2] * raw[2]);
    for (int i = 0; i < 3; i++) g[i] = raw[i] / n;
}

static void testDmp() {
    // 쿼터니언 → 중력: 그대로면 z 위, x축 90° 돌리면 y
    const float qi[4] = {1, 0, 0, 0};
    float g[3];
    quatToGravity(qi, g);
    CHECK(near(g[0], 0, 1e-6f) && near(g[1], 0, 1e-6f) && near(g[2], 1, 1e-6f), "identity -> +z");
    const float h = sqrtf(0.5f);
    const float qx[4] = {h, h, 0, 0};
    quatToGravity(qx, g);
    CHECK(near(g[1], 1, 1e-5f) && near(g[2], 0, 1e-5f), "x 90 -> +y (%f %f)", g[1], g[2]);
    // 실기 표본 (보드 세움, DMP 테스트 2026-12-05): q → g = [+0.052 -0.998 -0.043]
    const float qr[4] = {0.6918f, -0.7208f, -0.0431f, 0.0053f};
    quatToGravity(qr, g);
    CHECK(near(g[0], 0.052f, 0.002f) && near(g[1], -0.998f, 0.002f) && near(g[2], -0.043f, 0.002f),
          "board sample g %f %f %f", g[0], g[1], g[2]);

    // 보정값 0: 가속도 경로(toWorld)와 같은 월드 방향
    const int16_t none[3] = {0, 0, 0};
    int16_t raw[3];
    toRaw(upright(1.3f, 4.0f), none, raw);
    rawDir(raw, g);
    Angles a = computeAngles(gravityToWorld(g, none));
    Angles b = computeAngles(toWorld(raw, none));
    CHECK(near(a.roll, b.roll, 0.01f) && near(a.pitch, b.pitch, 0.01f), "dmp path = accel path (%f %f)", a.roll, b.roll);

    // 센서 오차가 있어도 보정값을 빼면 실제 기울기 (세움·눕힘)
    const int16_t err[3] = {120, -90, 200};
    toRaw(upright(0.4f, -2.0f), err, raw);
    rawDir(raw, g);
    a = computeAngles(gravityToWorld(g, err));
    CHECK(near(a.roll, 0.4f, 0.03f), "bias removed upright roll %f", a.roll);
    CHECK(near(a.pitch, -2.0f, 0.05f), "bias removed upright pitch %f", a.pitch);
    toRaw(flat(-0.7f, 1.1f), err, raw);
    rawDir(raw, g);
    a = computeAngles(gravityToWorld(g, err));
    CHECK(near(a.tiltX, -0.7f, 0.03f) && near(a.tiltY, 1.1f, 0.03f), "bias removed flat %f %f", a.tiltX, a.tiltY);
    // 보정값을 빼지 않으면 틀린다 (오차가 실제로 각도에 나타나는지)
    a = computeAngles(gravityToWorld(g, none));
    CHECK(!near(a.tiltX, -0.7f, 0.2f) || !near(a.tiltY, 1.1f, 0.2f), "bias matters");

    // 두 방향 사이 각도, 섞기
    CHECK(near(angleBetweenDeg({1, 0, 0}, {0, 1, 0}), 90, 1e-3f), "angle 90");
    CHECK(near(angleBetweenDeg(upright(0), upright(0.3f)), 0.3f, 1e-3f), "angle 0.3 -> %f",
          angleBetweenDeg(upright(0), upright(0.3f)));
    Vec3 m = blendDir(upright(0), upright(2), 0.5f);
    CHECK(near(computeAngles(m).roll, 1.0f, 0.01f), "blend half -> %f", computeAngles(m).roll);
    CHECK(near(computeAngles(blendDir(upright(0), upright(2), 1)).roll, 2.0f, 1e-3f), "blend 1");
    CHECK(near(computeAngles(blendDir(upright(0), upright(2), 0)).roll, 0.0f, 1e-3f), "blend 0");
}

static void testSwitch() {
    // 차이가 줄어들다 0.5° 안에서 0.5초 이어지면 넘어가고, 0.5초 동안 섞는다
    SourceSwitch s;
    uint32_t t = 1000;
    s.start(t);
    float diff = 90;
    while (diff >= kSwitchAgreeDeg) {
        s.feed(t, diff);
        CHECK(s.weight(t) == 0, "accel while far");
        diff *= 0.8f;
        t += kFrameMs;
    }
    const uint32_t agreeAt = t;
    while (!s.decided() && t - agreeAt < 2000) {
        s.feed(t, 0.2f);
        t += kFrameMs;
    }
    CHECK(s.decided(), "decided");
    CHECK(t - kFrameMs - agreeAt >= kSwitchHoldMs && t - kFrameMs - agreeAt < kSwitchHoldMs + 2 * kFrameMs,
          "after hold %u ms", (unsigned)(t - kFrameMs - agreeAt));
    const uint32_t d = t - kFrameMs;
    CHECK(near(s.weight(d + kSwitchFadeMs / 2), 0.5f, 0.01f), "fade half");
    CHECK(s.weight(d + kSwitchFadeMs) == 1.0f, "fade done");
    s.feed(d + 1000, 30);   // 넘어간 뒤 차이가 커져도 DMP 그대로
    CHECK(s.weight(d + 1000) == 1.0f, "latched");

    // 맞다가 잠깐 어긋나면 기다림을 다시 센다
    SourceSwitch r;
    r.start(0);
    r.feed(0, 0.1f);
    r.feed(400, 0.1f);
    r.feed(425, 0.9f);
    r.feed(450, 0.1f);
    r.feed(900, 0.1f);
    CHECK(!r.decided(), "interrupted hold restarts");
    r.feed(950, 0.1f);
    CHECK(r.decided(), "hold after restart");

    // 계속 어긋나면(움직이는 중) 최대 시간에 넘어간다
    SourceSwitch m;
    m.start(5);
    for (uint32_t t2 = 5; t2 < 5 + kSwitchMaxMs; t2 += kFrameMs) m.feed(t2, 3.0f);
    CHECK(!m.decided(), "not before max");
    m.feed(5 + kSwitchMaxMs, 3.0f);
    CHECK(m.decided() && m.decidedAfterMs() == kSwitchMaxMs, "max time");
}

int main() {
    testAngles();
    testPose();
    testFilter();
    testShown();
    testSpring();
    testHistory();
    testCalib();
    testDmp();
    testSwitch();
    printf("test_level: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
