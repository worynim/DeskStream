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
    CHECK(fabsf(speedToPx(0.5f, 5, 0) - 6.0f) < 0.01f);    // 데드존 없음 (Pointer가 한다): 0.5°/s × 12px
    CHECK(fabsf(speedToPx(10.0f, 5, 0) - 120.0f) < 0.01f);  // 10°/s × 12px
    CHECK(speedToPx(-11.0f, 5, 0) < 0);                     // 부호 유지
    CHECK(speedToPx(11.0f, 6, 0) > speedToPx(11.0f, 5, 0)); // 속도 단계
    CHECK(speedToPx(101.0f, 5, 3) > speedToPx(101.0f, 5, 0) * 2);   // 가속
    CHECK(speedToPx(11.0f, 11, 0) > speedToPx(11.0f, 10, 0));        // 11~20도 단계마다 빨라진다
    CHECK(fabsf(speedToPx(10.0f, 20, 0) / 10.0f - 12.0f * powf(1.25f, 5) * powf(1.15f, 10)) < 0.5f);   // 20단계 ≈ 1° = 148px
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
    // 남은 바이어스 0.3°/s — 가만히 두면 배운다
    m.run({0, 0, 0.3f}, g, 5000);
    CHECK(m.p.rest().resting());
    CHECK(fabsf(m.p.rest().bias().z - 0.3f) < 0.05f);
    long x0 = m.sumX;
    m.run({0, 0, 0.3f}, g, 1000);
    CHECK(m.sumX == x0);
    // 손으로 천천히(1°/s) 돌리는 것은 바이어스로 배우지 않는다 (0.7.1)
    Sim h; h.begin(g);
    h.run({0, 0, 1.0f}, g, 5000);
    CHECK(fabsf(h.p.rest().bias().z) < 0.05f);
    // 다시 움직이면 쉼이 풀린다
    m.run({0, 0, 40.0f}, g, 200);
    CHECK(!m.p.rest().resting());
}

// 빠르게 나갔다 천천히 돌아와도 제자리 (0.6.2까지는 축마다 1°/s를 빼서 느린 쪽이 더 깎였다)
static void testDeadzoneSymmetry() {
    printf("deadzone: out fast, back slow\n");
    const Vec3 g = {0, 0, 1};
    Sim m; m.begin(g);
    m.run({0, 0, 0}, g, 300);
    m.run({0, 0, 60}, g, 200);      // 12° 왼쪽으로 (빠르게)
    const long out = m.sumX;
    m.run({0, 0, -3}, g, 4000);     // 12° 돌아옴 (천천히 3°/s)
    m.run({0, 0, 0}, g, 300);
    CHECK(out < -100);
    CHECK(m.sumX >= -2 && m.sumX <= 2);
    // 멈춰 있을 때 떨림(문턱 아래)은 안 보낸다
    Sim n; n.begin(g);
    for (int i = 0; i < 20; i++) { n.run({0.6f, 0, 0.6f}, g, 50); n.run({-0.6f, 0, -0.6f}, g, 50); }
    n.run({0, 0, 0}, g, 100);
    CHECK(n.sumX == 0 && n.sumY == 0);
    CHECK(!n.p.moving());
}

static void testScale() {
    printf("scale\n");
    CHECK(fabsf(scaleFromMeasure(1440, -720) - 2.0f) < 1e-4f);   // 위→아래가 음수여도 크기만 본다
    CHECK(scaleFromMeasure(1440, 0) == 0);
    CHECK(scaleFromMeasure(1440, 100) == 0);       // 14.4 — 범위 밖
}

static void testAim() {
    printf("aim (angle = position)\n");
    Aim a;
    uint32_t t = 1000;
    for (int i = 0; i < 200; i++) a.sample(0, 5.0f, 0.005f, t += 5, false);   // 1초 가만히 (피치 5°)
    a.center();
    float y, p;
    CHECK(a.offset(t, y, p) && fabsf(y) < 0.01f && fabsf(p) < 0.01f);
    for (int i = 0; i < 200; i++) a.sample(20.0f, 5.0f + i * 0.05f, 0.005f, t += 5, false);   // 1초: 요 +20°, 피치 +10°
    for (int i = 0; i < 400; i++) a.sample(0, 15.0f, 0.005f, t += 5, false);                 // 2초 멈춤 — 필터가 따라붙는다
    CHECK(a.offset(t, y, p) && fabsf(y - 20.0f) < 0.2f && fabsf(p - 10.0f) < 0.2f);
    for (int i = 0; i < 200; i++) a.sample(-20.0f, 15.0f - i * 0.05f, 0.005f, t += 5, false);   // 같은 방향으로 돌아옴
    for (int i = 0; i < 400; i++) a.sample(0, 5.0f, 0.005f, t += 5, false);
    CHECK(a.offset(t, y, p) && fabsf(y) < 0.2f && fabsf(p) < 0.2f);   // 같은 자리
    // 버튼: 누르기 직전 값으로 고정됐다가 풀린다
    a.buttonEdge(t);
    for (int i = 0; i < 20; i++) a.sample(100.0f, 5.0f, 0.005f, t += 5, false);   // 100ms 흔들림
    CHECK(a.offset(t, y, p) && fabsf(y) < 0.2f);
    for (int i = 0; i < 200; i++) a.sample(0, 5.0f, 0.005f, t += 5, false);
    CHECK(a.offset(t, y, p) && fabsf(y - 10.0f) < 0.3f);   // 고정이 풀리면 실제 각도 자리로 (기준은 그대로)
}

static void testAimOutput() {
    printf("aim output (abs main, rel other)\n");
    AimOutput o;
    o.setDesk(2560, 1440, -1080, -240, 1080, 1920);   // 왼쪽 FHD 세로, 가운데 맞춤
    o.setScale(2.5f);
    AimOutput::Out r;
    CHECK(o.plan(1280, 720, false, r) && r.abs && abs(r.ax - 16384) <= 7 && abs(r.ay - 16384) <= 12);
    o.commit(r);
    CHECK(!o.plan(1280, 720, false, r));                        // 그대로면 안 보낸다
    CHECK(o.plan(3000, -50, false, r) && r.abs && r.ax == 32767 && r.ay == 0);   // 오른쪽엔 모니터가 없다 — 끝에 붙는다
    o.commit(r);
    CHECK(o.plan(0, 700, false, r) && r.abs && r.ax == 0);
    o.commit(r);
    // 왼쪽 모니터로: 경계(x 0)에서 시작해 이동량으로
    CHECK(o.plan(-100, 700, false, r) && !r.abs && r.dx == -40 && r.dy == 0);
    o.commit(r);
    CHECK(o.inRel());
    int n = 0;   // 왼쪽 모니터 끝에서 자른다 (127칸씩 여러 리포트)
    while (o.plan(-2000, 700, false, r) && n < 10) { CHECK(!r.abs && r.dx >= -127); o.commit(r); n++; }
    CHECK(n == 4 && fabsf(r.px - -1080) < 2.5f);
    CHECK(!o.plan(-3000, 700, false, r));                       // 이미 끝 — 보낼 게 없다
    // 주 모니터로 돌아오면 절대 좌표로 정확히
    CHECK(o.plan(500, 300, false, r) && r.abs);
    o.commit(r);
    CHECK(!o.inRel());
    // 드래그: 주 모니터 위에서도 이동량으로 (버튼이 실린다), 놓으면 절대로 다시 맞춘다
    CHECK(o.plan(600, 250, true, r) && !r.abs && r.dx == 40 && r.dy == -20);
    o.commit(r);
    CHECK(!o.plan(600, 250, true, r));
    CHECK(o.plan(600, 250, false, r) && r.abs);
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
int main() {
    testSpeedCurve();
    testDirectionsFlat();
    testDirectionsRolled();
    testDelay();
    testClickGuard();
    testRestBias();
    testDeadzoneSymmetry();
    testScale();
    testAim();
    testAimOutput();
    testRemainder();
    if (fails) printf("%d failed\n", fails);
    return fails ? 1 : 0;
}
