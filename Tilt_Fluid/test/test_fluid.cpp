// worynim@gmail.com
/**
 * @file test_fluid.cpp
 * @brief Tilt_Fluid 시뮬레이션 호스트 테스트
 * @details 빌드·실행: bash test/run_all.sh
 *          알갱이 보존(한 칸에 하나, 수조 안)과 모드별 성질(물은 퍼지고 모래는 쌓이고 꿀은 느림),
 *          기울기 방향으로 흐르는지, 화면 사이 틈도 수조로 쓰는지를 확인한다.
 */
#include <cstdio>
#include "../fluid.h"

using namespace tf;

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

static Fluid f;   // 40KB — 스택이 아니라 정적 영역에

/** 칸 비트 수 = 알갱이 수, 모든 알갱이가 수조 안이고 자기 칸이 차 있는가 */
static bool consistent() {
    int cells = 0;
    for (int y = 0; y < kWorldH; y++)
        for (int x = 0; x < kWorldW; x++) cells += f.occupied(x, y);
    if (cells != f.count()) return false;
    for (int i = 0; i < f.count(); i++) {
        const Particle& p = f.particle(i);
        if (p.x < 0 || p.x >= kWorldW * 256 || p.y < 0 || p.y >= kWorldH * 256) return false;
        if (!f.occupied(p.x >> 8, p.y >> 8)) return false;
    }
    return true;
}

/** 알갱이 수가 그대로이고 모두 수조 안인가 (물은 겹칠 수 있다) */
static bool inBounds() {
    if (f.count() != kMaxParticles) return false;
    for (int i = 0; i < f.count(); i++) {
        const Particle& p = f.particle(i);
        if (p.x < 0 || p.x >= kWorldW * 256 || p.y < 0 || p.y >= kWorldH * 256) return false;
    }
    return true;
}

/** 왼쪽 끝에 34x30 덩어리 (1020개) */
static void dropBlock(Mode m) {
    f = Fluid(7);
    f.setMode(m);
    for (int y = 34; y < kWorldH; y++)
        for (int x = 0; x < 34; x++) f.place(x, y);
}

static int maxX() {
    int m = 0;
    for (int i = 0; i < f.count(); i++) if ((f.particle(i).x >> 8) > m) m = f.particle(i).x >> 8;
    return m;
}

static int topY() {
    int t = kWorldH;
    for (int i = 0; i < f.count(); i++) if ((f.particle(i).y >> 8) < t) t = f.particle(i).y >> 8;
    return t;
}

static long meanX() {
    long s = 0;
    for (int i = 0; i < f.count(); i++) s += f.particle(i).x >> 8;
    return s / f.count();
}

static void testConservation() {
    printf("[보존] 모드·기울기·흔들기를 바꿔 가며 알갱이 수와 칸이 맞는지\n");
    f = Fluid(3);
    f.setCount(kMaxParticles);
    CHECK(f.count() == kMaxParticles, "count %d", f.count());
    f.pour();
    bool ok = true;
    const int dirs[][2] = {{0, 256}, {256, 0}, {0, -256}, {-181, 181}, {90, -240}, {0, 0}};
    // 물(FLIP)은 꽉 찼을 때 잠깐 겹칠 수 있어 수·범위만, 모래·꿀은 한 칸에 하나까지 본다.
    // 물 다음에 모래가 오므로 겹친 알갱이를 다시 나누는 것(separate)도 함께 확인된다.
    for (int m = 0; m < (int)Mode::Count && ok; m++) {
        f.setMode((Mode)m);
        for (auto& d : dirs) {
            for (int s = 0; s < 150; s++) f.step(d[0], d[1]);
            f.shake(256);
            ok = ok && (kModes[m].flip ? inBounds() : consistent());
        }
    }
    CHECK(ok, "알갱이·칸 불일치");
    f.setCount(1000);
    CHECK(f.count() == 1000 && consistent(), "줄이기 %d", f.count());
    f.setCount(2000);
    CHECK(f.count() == 2000 && consistent(), "늘리기 %d", f.count());
    CHECK(!f.place(-1, 0) && !f.place(kWorldW, 0), "수조 밖에는 놓지 않는다");
}

static void testSettle() {
    printf("[가라앉기] 흩뿌린 물은 바닥 몇 줄에 모인다\n");
    f = Fluid(5);
    f.setCount(1000);
    f.pour();
    for (int s = 0; s < 2000; s++) f.step(0, 256);
    // 1000개 / 584열 ≈ 1.7줄
    CHECK(topY() >= kWorldH - 6, "top %d", topY());
}

static void testModes() {
    printf("[모드] 물은 멀리 퍼지고, 모래는 쌓이고, 꿀은 느리다\n");
    dropBlock(Mode::Water);
    for (int s = 0; s < 1500; s++) f.step(0, 256);
    const int waterReach = maxX(), waterTop = topY();
    dropBlock(Mode::Sand);
    for (int s = 0; s < 1500; s++) f.step(0, 256);
    const int sandReach = maxX(), sandTop = topY();
    dropBlock(Mode::Honey);
    for (int s = 0; s < 100; s++) f.step(0, 256);
    const int honeyReach100 = maxX();
    dropBlock(Mode::Water);
    for (int s = 0; s < 100; s++) f.step(0, 256);
    const int waterReach100 = maxX();
    printf("  물 %d px까지·꼭대기 %d / 모래 %d px·꼭대기 %d / 100단계: 물 %d, 꿀 %d\n",
           waterReach, waterTop, sandReach, sandTop, waterReach100, honeyReach100);
    CHECK(waterReach > 300, "물이 퍼진 거리 %d", waterReach);
    CHECK(sandReach < 120, "모래가 퍼진 거리 %d", sandReach);
    CHECK(sandTop < waterTop, "모래 더미(%d)가 물(%d)보다 높다", sandTop, waterTop);
    CHECK(honeyReach100 < waterReach100, "꿀 %d < 물 %d", honeyReach100, waterReach100);
}

static void testTilt() {
    printf("[기울기] 기운 쪽으로 몰리고, 화면 사이 틈도 지나간다\n");
    f = Fluid(9);
    f.setMode(Mode::Water);
    f.setCount(1000);
    f.pour();
    for (int s = 0; s < 1000; s++) f.step(0, 256);
    const long center = meanX();
    for (int s = 0; s < 1500; s++) f.step(128, 222);   // 오른쪽으로 30°
    const long right = meanX();
    for (int s = 0; s < 2500; s++) f.step(-128, 222);  // 왼쪽으로 30°
    const long left = meanX();
    printf("  무게중심 x: 평평 %ld → 오른쪽 %ld → 왼쪽 %ld\n", center, right, left);
    CHECK(right > center + 150, "오른쪽 %ld", right);
    CHECK(left < center - 150, "왼쪽 %ld", left);

    // 거꾸로 세우면 천장으로
    for (int s = 0; s < 1500; s++) f.step(0, -256);
    CHECK(topY() == 0, "천장 쪽 top %d", topY());

    // 틈(첫 화면 오른쪽 128~151열)에 물이 지나간다: 평평하게 두면 그 열에도 알갱이가 있다
    f = Fluid(11);
    f.setMode(Mode::Water);
    f.setCount(1000);
    f.pour();
    for (int s = 0; s < 1500; s++) f.step(0, 256);
    int inGap = 0;
    for (int i = 0; i < f.count(); i++) {
        const int x = f.particle(i).x >> 8;
        if (x >= kScreenW && x < kScreenPitch) inGap++;
    }
    CHECK(inGap > 10, "틈 안 알갱이 %d", inGap);
}

static void testFallSpeed() {
    printf("[낙하] 1g에서 위에서 바닥까지 빠르게 떨어진다 (1px/단계 제한 없이)\n");
    f = Fluid(13);
    f.setMode(Mode::Water);
    f.place(100, 0);
    int s = 0;
    while ((f.particle(0).y >> 8) < kWorldH - 1 && s < 200) { f.step(0, 256); s++; }
    // 1px/단계²이면 63px에 약 11단계. 흔들림·감쇠 여유를 둔다 (예전 1px/단계 제한이면 63단계 이상)
    printf("  %d단계\n", s);
    CHECK(s <= 16, "바닥까지 %d단계", s);
}

static void testDeterminism() {
    printf("[재현] 같은 씨앗이면 같은 결과\n");
    static Fluid a(42), b(42);
    a.setCount(800); b.setCount(800);
    for (int s = 0; s < 300; s++) { a.step(50, 200); b.step(50, 200); }
    bool same = true;
    for (int i = 0; i < 800; i++) same = same && a.particle(i).x == b.particle(i).x && a.particle(i).y == b.particle(i).y;
    CHECK(same, "결과가 다르다");
}

int main() {
    testConservation();
    testSettle();
    testModes();
    testTilt();
    testFallSpeed();
    testDeterminism();
    printf("통과 %d, 실패 %d\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
