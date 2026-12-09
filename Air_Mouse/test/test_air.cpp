// worynim@gmail.com
// Air_Mouse 움직임 계산 호스트 테스트
#include <math.h>
#include <stdio.h>
#include "air_math.h"

using namespace am;

static int fails = 0;
#define CHECK(c)                                                       \
    do {                                                               \
        if (!(c)) {                                                    \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);      \
            fails++;                                                   \
        }                                                              \
    } while (0)

// 200Hz로 ms 동안 같은 각속도를 넣고, 리포트(10ms)마다 꺼낸 합을 돌려준다
struct Sim {
    Pointer p;
    Pointer::Settings s;
    uint32_t t = 1000;
    long sumX = 0, sumY = 0;
    void begin(Vec3 accel) { p.begin(accel, {0, 0, 0}, t); }
    void run(Vec3 gyro, Vec3 accel, uint32_t ms) {
        for (uint32_t k = 0; k < ms; k += kSampleMs) {
            t += kSampleMs;
            p.sample(gyro, accel, t, kSampleMs / 1000.0f, s, false);
            if (t % kReportMs == 0) flush();
        }
    }
    void flush() {
        int8_t dx, dy;
        p.guard().take(t, dx, dy);
        sumX += dx;
        sumY += dy;
    }
};

static void testSpeedCurve() {
    printf("speedToPx\n");
    CHECK(speedToPx(0.5f, 5, 0) == 0);                     // 데드존
    CHECK(speedToPx(-0.9f, 5, 2) == 0);
    CHECK(speedToPx(1.5f, 5, 0) > 0 && speedToPx(1.5f, 5, 0) < 0.5f * 12);   // 부드럽게 시작
    CHECK(fabsf(speedToPx(11.0f, 5, 0) - 120.0f) < 0.01f);  // 10°/s × 12px
    CHECK(speedToPx(-11.0f, 5, 0) < 0);                     // 부호 유지
    CHECK(speedToPx(11.0f, 6, 0) > speedToPx(11.0f, 5, 0)); // 속도 단계
    CHECK(speedToPx(101.0f, 5, 3) > speedToPx(101.0f, 5, 0) * 2);   // 가속
    // 단조 증가
    float prev = 0;
    bool mono = true;
    for (float v = 0; v < 500; v += 0.25f) {
        float px = speedToPx(v, 5, 2);
        if (px < prev) mono = false;
        prev = px;
    }
    CHECK(mono);
}

// 화면 1 끝이 앞(End1), 화면이 위를 보고 평평하게 쥠: 위 = 센서 +z, 앞 = -x, 오른쪽 = 앞×위 = +y
static void testDirectionsFlat() {
    printf("directions (End1, flat)\n");
    const Vec3 g = {0, 0, 1};
    {   // 위에서 볼 때 반시계(+z 축 회전) → 왼쪽
        Sim m; m.begin(g); m.run({0, 0, 30}, g, 300); m.run({0, 0, 0}, g, 100);
        CHECK(m.sumX < -50); CHECK(abs((int)m.sumY) < 3);
    }
    {   // 오른쪽 축(+y) 회전 → 앞(-x)이 들림 → 커서 위
        Sim m; m.begin(g); m.run({0, 30, 0}, g, 300); m.run({0, 0, 0}, g, 100);
        CHECK(m.sumY < -50); CHECK(abs((int)m.sumX) < 3);
    }
    {   // 앞 축(-x) 회전 = 비틀기(롤) → 거의 안 움직임
        Sim m; m.begin(g); m.run({30, 0, 0}, g, 100); m.run({0, 0, 0}, g, 100);
        CHECK(abs((int)m.sumX) < 10); CHECK(abs((int)m.sumY) < 10);
    }
}

// 비틀어 쥐어도(화면이 옆을 봄) 좌우는 수직축 회전: 위 = 센서 +y
static void testDirectionsRolled() {
    printf("directions (End1, rolled 90°)\n");
    const Vec3 g = {0, 1, 0};
    Sim m; m.begin(g); m.run({0, 30, 0}, g, 300); m.run({0, 0, 0}, g, 100);
    CHECK(m.sumX < -50); CHECK(abs((int)m.sumY) < 3);
    Sim n; n.begin(g); n.run({0, 0, -30}, g, 300); n.run({0, 0, 0}, g, 100);   // 오른쪽 = (-x)×y = -z
    CHECK(n.sumY < -50); CHECK(abs((int)n.sumX) < 3);
}

static void testDelay() {
    printf("delay buffer\n");
    const Vec3 g = {0, 0, 1};
    Sim m; m.begin(g);
    m.run({0, 0, 30}, g, 40);       // 40ms 움직임 → 아직 50ms 안 지났다
    CHECK(m.sumX == 0);
    m.run({0, 0, 0}, g, 30);
    CHECK(m.sumX < 0);
}

static void testClickGuard() {
    printf("click guard\n");
    const Vec3 g = {0, 0, 1};
    Sim a; a.begin(g);
    a.run({0, 0, 0}, g, 50);
    a.run({0, -40, 0}, g, 40);      // 누르기 직전 손가락 힘으로 흔들림
    a.p.guard().buttonEdge(a.t);    // 누름 → 버퍼 버림
    a.run({0, 40, 0}, g, 140);      // 누른 뒤 흔들림 (멈춤 150ms 안)
    a.run({0, 0, 0}, g, 100);
    CHECK(a.sumX == 0 && a.sumY == 0);
    CHECK(a.p.guard().dropped() > 0);
    // 멈춤이 풀리면 다시 움직인다
    a.run({0, 0, 30}, g, 200); a.run({0, 0, 0}, g, 100);
    CHECK(a.sumX < -30);
}

static void testRestBias() {
    printf("rest + bias tracking\n");
    const Vec3 g = {0, 0, 1};
    Sim m; m.begin(g);
    // 바이어스 1.2°/s (데드존보다 크다) — 가만히 두면 바이어스를 배워 멈춘다
    m.run({0, 0, 1.2f}, g, 3000);
    CHECK(m.p.rest().resting());
    CHECK(fabsf(m.p.rest().bias().z - 1.2f) < 0.1f);
    long x0 = m.sumX;
    m.run({0, 0, 1.2f}, g, 1000);
    CHECK(m.sumX == x0);
    // 다시 움직이면 쉼이 풀린다
    m.run({0, 0, 40.0f}, g, 200);
    CHECK(!m.p.rest().resting());
}

static void testRemainder() {
    printf("subpixel remainder\n");
    ClickGuard c;
    uint32_t t = 100;
    long sum = 0;
    for (int i = 0; i < 100; i++) {
        t += 5;
        c.push(0.3f, 0, t);
        int8_t dx, dy;
        c.take(t + 1000, dx, dy);
        sum += dx;
    }
    CHECK(sum == 29 || sum == 30);   // 0.3 × 100 = 30 (부동소수 오차로 29.99…)
    // 큰 이동은 127씩 나눠 보낸다
    c.push(300, -300, t);
    int8_t dx, dy;
    c.take(t + 1000, dx, dy);
    CHECK(dx == 127 && dy == -127);
    c.take(t + 1000, dx, dy);
    CHECK(dx == 127 && dy == -127);
    c.take(t + 1000, dx, dy);
    CHECK(dx >= 45 && dx <= 46);
}

static void testEdgeCenter() {
    printf("edge center\n");
    EdgeCenter e;
    e.start();
    long sx = 0, sy = 0;
    int pushes = 0, n = 0;
    int8_t dx, dy;
    while (e.next(dx, dy)) {
        if (dx == -127) pushes++;
        else { sx += dx; sy += dy; }
        n++;
    }
    CHECK(pushes == kEdgePushReports);
    CHECK(sx == kEdgeScreenW / 2 && sy == kEdgeScreenH / 2);
    CHECK(!e.active());
}

static void testVirtualCursor() {
    printf("virtual cursor\n");
    VirtualCursor v;
    v.center();
    CHECK(v.move(0, 0));                        // 가운데로 한 번은 보낸다
    CHECK(abs((int)v.absX() - 16384) < 20);
    CHECK(!v.move(0, 0));                       // 안 바뀌면 안 보낸다
    // 오른쪽 끝을 넘어 300px 더 → 커서는 끝, 가상 위치는 밖
    for (int i = 0; i < 100; i++) v.move(10, 0);   // +1000: 960+1000 = 1960 (화면 끝 1919을 넘음)
    CHECK(v.absX() == kAbsMax);
    CHECK(v.x() > kVirtW);
    // 되돌아올 때: 넘친 만큼(약 41px) 돌아오는 동안 커서는 끝에 그대로
    bool moved = false;
    for (int i = 0; i < 4; i++) moved |= v.move(-10, 0);
    CHECK(!moved);
    CHECK(v.absX() == kAbsMax);
    v.move(-10, 0);
    v.move(-10, 0);
    CHECK(v.absX() < kAbsMax);
    // 아주 멀리 나가도 kOvershootPx까지만 → 화면 끝에 밀어 다시 맞출 수 있다
    for (int i = 0; i < 500; i++) v.move(-100, -100);
    CHECK(v.x() == -kOvershootPx && v.y() == -kOvershootPx);
    CHECK(v.absX() == 0 && v.absY() == 0);
    for (int i = 0; i < 48; i++) v.move(10, 0);    // 480px 돌아오면 다시 화면 왼쪽 끝
    CHECK(v.absX() == 0);
    v.move(10, 0);
    CHECK(v.absX() > 0);
}

int main() {
    testVirtualCursor();
    testSpeedCurve();
    testDirectionsFlat();
    testDirectionsRolled();
    testDelay();
    testClickGuard();
    testRestBias();
    testRemainder();
    testEdgeCenter();
    if (fails) printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
