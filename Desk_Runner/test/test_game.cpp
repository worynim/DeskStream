// worynim@gmail.com
/**
 * @file test_game.cpp
 * @brief Desk_Runner 게임 로직 호스트 테스트
 * @details 빌드·실행: bash test/run_all.sh
 *          핵심은 "어떤 장애물 조합이 나와도 피할 방법이 있다"를 시뮬레이션으로 확인하는 것이다.
 *          점프 물리·속도·간격 상수를 바꾸면 이 테스트가 먼저 알려 준다.
 */
#include <cstdio>
#include "../game.h"

using namespace dr;

static int g_pass = 0;
static int g_fail = 0;

#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

static const char* kNames[] = {"Eraser", "Pencil", "Cup", "Gap", "PlaneLow", "PlaneHigh"};

/** 한 번 눌러 holdTicks 동안 누르고 있다가 착지할 때까지 진행. 최고 높이(px, 바닥 기준)를 돌려준다 */
static int jumpPeak(int holdTicks, int* airTicks) {
    Game g;
    g.setAutoSpawn(false);
    g.start(1);
    const int ground = g.robotY();
    int minY = ground, t = 0;
    g.tick(true, holdTicks > 0);
    t++;
    while (!g.onGround() && t < 200) {
        g.tick(false, t < holdTicks);
        t++;
        if (g.robotY() < minY) minY = g.robotY();
    }
    if (airTicks) *airTicks = t;
    return ground - minY;
}

// ── 피할 수 있는가: 다음 장애물마다 (기다릴 틱, 누를 틱) 조합을 찾아 본다 ──

/** 로봇 앞(아직 지나가지 않은)에 있는 가장 가까운 장애물 번호 */
static int nextAhead(const Game& g) {
    int best = -1;
    int32_t bestX = 0;
    for (int i = 0; i < Game::kMaxObstacles; i++) {
        const Obstacle& o = g.obstacle(i);
        if (!o.active) continue;
        const int right = (int)(o.x / kQ) + o.w;
        if (right <= kRobotX + kRobotInset) continue;   // 이미 지나감
        if (best < 0 || o.x < bestX) { best = i; bestX = o.x; }
    }
    return best;
}

/** idx 장애물이 로봇 뒤로 지나가고 로봇이 땅에 설 때까지 진행. 부딪히면 false */
static bool runPast(Game& g, int idx, int waitTicks, int holdTicks, bool jump) {
    int t = 0;
    int pressAt = jump ? waitTicks : -1;
    for (int guard = 0; guard < 2000; guard++, t++) {
        const bool press = (t == pressAt);
        const bool held = jump && t >= pressAt && t < pressAt + holdTicks;
        if (g.tick(press, held) & EV_CRASH) return false;
        const Obstacle& o = g.obstacle(idx);
        const bool passed = !o.active || (int)(o.x / kQ) + o.w <= kRobotX + kRobotInset;
        if (passed && g.onGround() && t > pressAt) return true;
        if (!jump && passed) return true;
    }
    return false;
}

static int g_maxHold = 12;   ///< 찾아볼 가장 긴 누름 (짧은 점프만으로 되는지 볼 때 1)

static bool solve(const Game& g, int depth) {
    const int idx = nextAhead(g);
    if (idx < 0) return true;
    if (depth > 6) return false;
    {   // 뛰지 않고 지나가기 (높은 비행기)
        Game c = g;
        if (runPast(c, idx, 0, 0, false) && solve(c, depth + 1)) return true;
    }
    static const int kHolds[] = {1, 3, 5, 8, 12};
    for (int w = 0; w < 220; w++) {
        // w틱 기다리는 동안 이미 부딪히면 더 기다려도 소용없다
        Game probe = g;
        bool crashed = false;
        for (int k = 0; k < w && !crashed; k++) crashed = probe.tick(false, false) & EV_CRASH;
        if (crashed) break;
        for (int h : kHolds) {
            if (h > g_maxHold) continue;
            Game c = g;
            if (runPast(c, idx, w, h, true) && solve(c, depth + 1)) return true;
        }
    }
    return false;
}

static void testPhysics() {
    int airShort = 0, airLong = 0;
    const int peakShort = jumpPeak(0, &airShort);
    const int peakLong = jumpPeak(30, &airLong);
    printf("  info  짧은 점프 %dpx/%d틱, 긴 점프 %dpx/%d틱\n", peakShort, airShort, peakLong, airLong);
    CHECK(peakShort >= 22 && peakShort <= 28, "짧은 점프 높이 %d (22~28 기대)", peakShort);
    CHECK(peakLong >= 38 && peakLong <= 42, "긴 점프 높이 %d (38~42 기대)", peakLong);
    CHECK(peakLong * 10 >= peakShort * 15, "긴 점프가 짧은 점프의 1.5배 이상 (%d vs %d)", peakLong, peakShort);
    // 로봇 머리가 화면 위로 나가지 않는다
    CHECK(kGroundY - kRobotH - peakLong >= 0, "긴 점프 때 로봇 위쪽 y %d >= 0", kGroundY - kRobotH - peakLong);
    CHECK(airLong <= kMaxAirTicks, "체공 %d틱 <= kMaxAirTicks %d", airLong, kMaxAirTicks);
}

static void testJumpBuffer() {
    // 착지 3틱 전에 누르면 착지하자마자 다시 뛴다
    Game g;
    g.setAutoSpawn(false);
    g.start(1);
    int air = 0;
    jumpPeak(0, &air);
    g.tick(true, false);
    int t = 1;
    for (; t < air - 3; t++) g.tick(false, false);
    g.tick(true, false);
    bool rejumped = false;
    for (int k = 0; k < 6; k++) {
        if (g.tick(false, false) & EV_JUMP) rejumped = true;
    }
    CHECK(rejumped, "착지 직전 입력이 버퍼로 다시 점프해야 한다");
}

static void testScoreAndSpeed() {
    Game g;
    g.setAutoSpawn(false);
    g.start(7);
    int milestones = 0;
    for (int t = 0; t < 50 * 60; t++) {   // 1분
        if (g.tick(false, false) & EV_MILESTONE) milestones++;
    }
    CHECK(g.state() == State::Play, "장애물이 없으면 계속 달린다");
    CHECK(g.speed() > kSpeedStart && g.speed() <= kSpeedMax, "속도 증가 %d", (int)g.speed());
    CHECK(g.score() == g.distancePx() / kPxPerPoint, "점수 = 거리/10");
    CHECK(milestones == (int)(g.score() / kMilestonePoints), "100점 이벤트 %d번 (점수 %u)", milestones, g.score());
    for (int t = 0; t < 50 * 300; t++) g.tick(false, false);
    CHECK(g.speed() == kSpeedMax, "5분 뒤 최고 속도 %d", (int)g.speed());
}

static void testCrashAndRecord() {
    Game g;
    g.setAutoSpawn(false);
    g.setHiScore(1);
    g.start(3);
    g.spawnAt(ObstacleType::Cup, 120);
    uint8_t ev = 0;
    for (int t = 0; t < 500 && g.state() == State::Play; t++) ev = g.tick(false, false);
    CHECK(g.state() == State::Over, "가만히 있으면 컵에 부딪힌다");
    CHECK(ev & EV_CRASH, "EV_CRASH");
    CHECK((ev & EV_NEW_RECORD) && g.hiScore() == g.score() && g.newRecord(), "최고 점수 갱신 (%u)", g.score());
    CHECK(!g.canRestart(), "부딪힌 직후엔 재시작 불가");
    for (int t = 0; t < kRestartDelayTicks; t++) g.tick(true, true);
    CHECK(g.canRestart(), "0.8초 뒤 재시작 가능");
    const uint32_t hi = g.hiScore();
    g.start(4);
    CHECK(g.hiScore() == hi && g.score() == 0 && !g.newRecord(), "새 판은 최고 점수만 유지");
}

static void testGapFall() {
    Game g;
    g.setAutoSpawn(false);
    g.start(5);
    g.spawnAt(ObstacleType::Gap, 100, 40);
    for (int t = 0; t < 500 && g.state() == State::Play; t++) g.tick(false, false);
    CHECK(g.state() == State::Over, "가만히 있으면 책상 틈에 빠진다");
}

static void testPlaneHigh() {
    Game g;
    g.setAutoSpawn(false);
    g.start(5);
    g.spawnAt(ObstacleType::PlaneHigh, 200);
    for (int t = 0; t < 300; t++) g.tick(false, false);
    CHECK(g.state() == State::Play, "높은 비행기는 서 있으면 지나간다");
}

static void testEachClearable() {
    const int32_t speeds[] = {kSpeedStart, (kSpeedStart + kSpeedMax) / 2, kSpeedMax};
    for (int t = 0; t < (int)ObstacleType::Count; t++) {
        for (int32_t sp : speeds) {
            Game g;
            g.setAutoSpawn(false);
            g.start(9);
            g.setSpeed(sp);
            g.spawnAt((ObstacleType)t, kWorldW, 40);
            CHECK(solve(g, 0), "%s 하나를 속도 %d에서 피할 수 있어야 한다", kNames[t], (int)sp);
        }
    }
}

static void testNeedsLongPress() {
    // 연필은 짧게 눌러서는 못 넘는다 (원버튼에 실력 차를 주는 장치)
    const ObstacleType types[] = {ObstacleType::Pencil};
    for (ObstacleType t : types) {
        Game g;
        g.setAutoSpawn(false);
        g.start(9);
        g.spawnAt(t, 200);
        g_maxHold = 1;
        const bool shortOk = solve(g, 0);
        g_maxHold = 12;
        const bool longOk = solve(g, 0);
        CHECK(!shortOk && longOk, "%s: 짧은 점프 %s, 긴 점프 %s (못 넘음/넘음 기대)", kNames[(int)t],
              shortOk ? "넘음" : "못 넘음", longOk ? "넘음" : "못 넘음");
    }
}

static void testPairsAtMinGap() {
    // 생성 규칙이 허용하는 가장 좁은 간격으로 두 장애물이 이어져도 둘 다 피할 수 있어야 한다
    const int32_t speeds[] = {kSpeedStart, kSpeedMax};
    int checked = 0;
    for (int32_t sp : speeds) {
        for (int a = 0; a < (int)ObstacleType::Count; a++) {
            for (int b = 0; b < (int)ObstacleType::Count; b++) {
                Game g;
                g.setAutoSpawn(false);
                g.start(11);
                g.setSpeed(sp);
                const ObstacleType ta = (ObstacleType)a, tb = (ObstacleType)b;
                const int wa = (ta == ObstacleType::Gap) ? 40 : specOf(ta).w;
                g.spawnAt(ta, 200, 40);
                // 실제 생성은 다음 종류를 모르므로 비행기 기준 간격을 쓴다 (spawnRandom)
                g.spawnAt(tb, 200 + wa + g.minSpawnGapPx(ObstacleType::PlaneLow), 40);
                CHECK(solve(g, 0), "%s → %s (속도 %d) 를 피할 수 있어야 한다", kNames[a], kNames[b], (int)sp);
                checked++;
            }
        }
    }
    printf("  info  장애물 쌍 %d개 확인\n", checked);
}

static void testRandomRunsSpawnValid() {
    // 무작위 생성이 화면 밖(오른쪽)에서만 나오고, 칸이 모자라지 않는지
    Game g;
    g.start(12345);
    int maxActive = 0;
    for (int t = 0; t < 50 * 600; t++) {
        // 로봇이 죽지 않도록 충돌을 무시하고 세기만 하려면 점프를 계속한다 — 여기선 생성만 본다
        g.tick(false, false);
        if (g.state() != State::Play) g.start(12345 + t);
        int n = 0;
        for (int i = 0; i < Game::kMaxObstacles; i++) n += g.obstacle(i).active;
        if (n > maxActive) maxActive = n;
    }
    CHECK(maxActive < Game::kMaxObstacles, "동시에 있는 장애물 %d개 < 칸 %d개", maxActive, Game::kMaxObstacles);
}

int main() {
    printf("test_game\n");
    testPhysics();
    testJumpBuffer();
    testScoreAndSpeed();
    testCrashAndRecord();
    testGapFall();
    testPlaneHigh();
    testEachClearable();
    testNeedsLongPress();
    testPairsAtMinGap();
    testRandomRunsSpawnValid();
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
