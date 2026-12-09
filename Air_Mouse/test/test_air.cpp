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
    CHECK(speedToPx(11.0f, 11, 0) > speedToPx(11.0f, 10, 0));        // 11~20도 단계마다 빨라진다
    CHECK(fabsf(speedToPx(11.0f, 20, 0) / 10.0f - 12.0f * powf(1.25f, 5) * powf(1.15f, 10)) < 0.5f);   // 20단계 ≈ 1° = 148px
    CHECK(speedToPx(11.0f, 25, 0) == speedToPx(11.0f, 20, 0));        // 최대 20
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

// 다 보낸 이동을 더한다
static void drain(CursorEstimate& c, long& sx, long& sy, int& reports) {
    int8_t dx, dy;
    while (c.next(dx, dy)) {
        CHECK(dx >= -127 && dx <= 127 && dy >= -127 && dy <= 127);
        sx += dx;
        sy += dy;
        reports++;
    }
}

static void testCursorEstimate() {
    printf("cursor estimate\n");
    CursorEstimate c;
    // 왼쪽 FHD 세로(1080×1920), 오른쪽 2K(2560×1440), 가운데 정렬 → 오른쪽은 y 240~1679
    c.setLayout(1080, 1920, 2560, 1440, MonAlign::Mid, 1);
    CHECK(c.monitorCount() == 2);
    CHECK(c.monitor(1).x == 1080 && c.monitor(1).y == 240);
    CHECK(c.cursorX() == 1080 + 1280 && c.cursorY() == 240 + 720);   // 주 모니터(오른쪽) 가운데
    long sx = c.cursorX(), sy = c.cursorY();
    int n = 0;
    // 화면 안: 그대로 보낸다
    c.move(10, -5);
    drain(c, sx, sy, n);
    CHECK(sx == 2370 && sy == 955 && n == 1);
    // 오른쪽 끝(3639)을 넘어 쌓고, 되돌아올 때 넘친 만큼 지난 뒤부터 보낸다
    for (int i = 0; i < 20; i++) c.move(100, 0);   // 2370 → 4370
    drain(c, sx, sy, n);
    CHECK(sx == 3639 && c.x() == 4370);
    n = 0;
    for (int i = 0; i < 7; i++) c.move(-100, 0);   // 3670: 아직 밖
    drain(c, sx, sy, n);
    CHECK(n == 0 && sx == 3639);
    c.move(-100, 0);                                // 3570
    drain(c, sx, sy, n);
    CHECK(sx == 3570);
    // 아주 멀리(위로 50000) 나가도 제한 없이 따라가고, 다 돌아오면 제자리
    for (int i = 0; i < 500; i++) c.move(0, -100);
    drain(c, sx, sy, n);
    CHECK(sy == 240 && c.y() == 955 - 50000);
    for (int i = 0; i < 500; i++) c.move(0, 100);
    drain(c, sx, sy, n);
    CHECK(sy == 955);
    // 왼쪽 모니터로: 겹치는 높이(240~1679)에서 그대로 넘어간다
    c.move(-3000, 0);                               // 570, 955
    drain(c, sx, sy, n);
    CHECK(sx == 570 && sy == 955);
    // 왼쪽 모니터 아래쪽(오른쪽에 없는 높이)으로
    c.move(0, 800);                                 // 570, 1755
    drain(c, sx, sy, n);
    CHECK(sy == 1755);
    // 오른쪽으로: 오른쪽 모니터 아래 끝보다 아래를 가리키면 오른쪽 모니터 아래 끝으로,
    // 가는 길은 겹치는 높이로 먼저 올라간 뒤 가로로 넘어간다
    c.move(1500, 0);                                // 손: 2070, 1755
    int8_t dx, dy;
    CHECK(c.next(dx, dy) && dx == 0 && dy < 0);     // 먼저 위로
    sy += dy;
    drain(c, sx, sy, n);
    CHECK(sx == 2070 && sy == 1679);
    // 주 모니터 가운데로
    c.center();
    CHECK(c.cursorX() == 2360 && c.cursorY() == 960 && !c.next(dx, dy));
    // 한 대만 (오른쪽 없음), 주 모니터를 오른쪽으로 골라도 왼쪽
    c.setLayout(1920, 1080, 0, 0, MonAlign::Top, 1);
    CHECK(c.monitorCount() == 1 && c.cursorX() == 960 && c.cursorY() == 540);
    // 왼쪽 없음 → 오른쪽 모니터가 x 0부터
    c.setLayout(0, 0, 2560, 1440, MonAlign::Bottom, 0);
    CHECK(c.monitorCount() == 1 && c.monitor(0).x == 0 && c.cursorX() == 1280);
    // 위 정렬: 짧은 쪽이 위에 붙는다
    c.setLayout(1080, 1920, 2560, 1440, MonAlign::Top, 0);
    CHECK(c.monitor(1).y == 0 && c.cursorX() == 540 && c.cursorY() == 960);
}

int main() {
    testCursorEstimate();
    testSpeedCurve();
    testDirectionsFlat();
    testDirectionsRolled();
    testDelay();
    testClickGuard();
    testRestBias();
    testRemainder();
    if (fails) printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
