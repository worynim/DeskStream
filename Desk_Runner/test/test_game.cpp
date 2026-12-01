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
    CHECK(g.speed() > kSpeedCruise && g.speed() < kSpeedMax, "6분에도 아직 오르는 중 %d", (int)g.speed());
}

static void testSpeedCurve() {
    // 1분마다 속도를 찍어 보고: 상한까지는 매분 빨라지고, 상한에 닿으면 머문다
    Game g;
    g.setAutoSpawn(false);
    g.start(7);
    int32_t prev = g.speed();
    int risingMinutes = 0, reachedMaxMin = -1;
    int cruiseAtTick = -1, maxAtTick = -1;
    printf("  info  속도 곡선 (px/s):");
    for (int m = 1; m <= 15; m++) {
        for (int t = 0; t < 50 * 60; t++) {
            g.tick(false, false);
            const int tick = (m - 1) * 3000 + t + 1;
            if (cruiseAtTick < 0 && g.speed() >= kSpeedCruise) cruiseAtTick = tick;
            if (maxAtTick < 0 && g.speed() >= kSpeedMax) maxAtTick = tick;
        }
        printf(" %d분 %d", m, (int)(g.speed() * 50 / kQ));
        if (g.speed() > prev) risingMinutes++;
        if (reachedMaxMin < 0 && g.speed() == kSpeedMax) reachedMaxMin = m;
        prev = g.speed();
    }
    printf("\n  info  5.0px/틱 도달 %.1f초, 7.0px/틱 도달 %.1f초 (LV %d)\n", cruiseAtTick / 50.0, maxAtTick / 50.0, g.level());
    CHECK(cruiseAtTick > 0 && cruiseAtTick <= 50 * 155, "1단계 끝(5.0) 약 2분 30초 (%d틱)", cruiseAtTick);
    CHECK(risingMinutes == 10, "처음 10분 동안 매분 빨라진다 (%d분)", risingMinutes);
    CHECK(reachedMaxMin == 10 && maxAtTick > 50 * 540, "9분을 넘겨 상한에 닿는다 (%d분, %d틱)", reachedMaxMin, maxAtTick);
    CHECK(g.speed() == kSpeedMax, "15분에도 상한 %d에 머문다", (int)g.speed());
}

static void testLevels() {
    Game g;
    g.setAutoSpawn(false);
    g.start(8);
    CHECK(g.level() == 1, "처음은 LV1");
    int ups = 0;
    uint32_t firstUpAt = 0;
    for (int t = 0; t < 50 * 300; t++) {
        const uint16_t ev = g.tick(false, false);
        if (ev & EV_LEVEL_UP) {
            ups++;
            if (!firstUpAt) firstUpAt = g.distancePx() / kPxPerPoint;
            CHECK(ev & EV_MILESTONE, "레벨업은 100점 이벤트와 같은 틱");
        }
    }
    CHECK(firstUpAt == kLevelPoints && g.level() == ups + 1, "1000점에 LV2, 레벨 = 1000점마다 +1 (LV %d, 레벨업 %d번)",
          g.level(), ups);
    // 레벨별 무작위 여유: 140에서 20씩 줄어 40에서 멈춘다
    bool mono = true;
    for (int lv = 2; lv <= 30; lv++) mono &= spawnRandomPx(lv) <= spawnRandomPx(lv - 1);
    CHECK(spawnRandomPx(1) == kSpawnRandomPx && spawnRandomPx(6) == kSpawnRandomMinPx &&
          spawnRandomPx(30) == kSpawnRandomMinPx && mono, "무작위 여유 140 → 40 (LV6) 단조 감소");
    CHECK(gapMaxW(2) == 40 && gapMaxW(kWideGapLevel) == kGapMaxWideW, "LV3부터 책상 틈 최대 48");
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

static const char* kComboNames[] = {"None", "EraserPair", "EraserPencil", "PlanePair"};

/** 조합 장애물이 처음 나올 수 있는 속도 (거리 점수 1000점 = LV2가 되는 순간) */
static int32_t level2Speed() {
    Game g;
    g.setAutoSpawn(false);
    g.start(7);
    while (g.level() < kComboLevel) g.tick(false, false);
    return g.speed();
}

static void testCombosClearable() {
    const int32_t speeds[] = {level2Speed(), kSpeedCruise, (kSpeedCruise + kSpeedMax) / 2, kSpeedMax};
    printf("  info  LV2 시작 속도 %d (Q8)\n", (int)speeds[0]);
    for (int c = 1; c < (int)Combo::Count; c++) {
        for (int32_t sp : speeds) {
            Game g;
            g.setAutoSpawn(false);
            g.start(9);
            g.setSpeed(sp);
            g.spawnComboAt((Combo)c, kWorldW);
            CHECK(solve(g, 0), "%s 조합을 속도 %d에서 피할 수 있어야 한다", kComboNames[c], (int)sp);
        }
    }
    {   // 지우개 2개는 짧은 점프 한 번으로는 못 넘고, 긴 점프 한 번으로 넘는다 (LV2 속도)
        Game g;
        g.setAutoSpawn(false);
        g.start(9);
        g.setSpeed(speeds[0]);
        g.spawnComboAt(Combo::EraserPair, 200);
        const int idx = nextAhead(g);
        bool oneLong = false;
        for (int w = 0; w < 100 && !oneLong; w++) {
            Game c = g;
            if (!runPast(c, idx, w, 12, true)) continue;
            // 첫 지우개를 넘고 착지했을 때 두 번째도 이미 지나갔는가
            oneLong = nextAhead(c) < 0;
        }
        CHECK(oneLong, "지우개 2개를 긴 점프 한 번으로 넘을 수 있다");
    }
}

static void testCombosAtMinGap() {
    // 조합 → 장애물·조합, 장애물 → 조합을 가장 좁은 간격으로 이어도 피할 수 있어야 한다
    const int32_t speeds[] = {level2Speed(), kSpeedMax};
    int checked = 0;
    for (int32_t sp : speeds) {
        for (int c = 1; c < (int)Combo::Count; c++) {
            const Combo cb = (Combo)c;
            for (int b = 0; b < (int)ObstacleType::Count + (int)Combo::Count - 1; b++) {
                const bool otherCombo = b >= (int)ObstacleType::Count;
                const Combo oc = otherCombo ? (Combo)(b - (int)ObstacleType::Count + 1) : Combo::None;
                const ObstacleType ot = otherCombo ? ObstacleType::Eraser : (ObstacleType)b;
                const int ow = otherCombo ? comboSpanPx(oc) : (ot == ObstacleType::Gap ? kGapMaxWideW : specOf(ot).w);
                const char* oname = otherCombo ? kComboNames[c] : kNames[b];
                for (int order = 0; order < 2; order++) {
                    Game g;
                    g.setAutoSpawn(false);
                    g.start(13);
                    g.setSpeed(sp);
                    const int gap = g.minSpawnGapPx(ObstacleType::PlaneLow);
                    int x2;
                    if (order == 0) {   // 조합이 먼저
                        g.spawnComboAt(cb, 200);
                        x2 = 200 + comboSpanPx(cb) + gap;
                    } else {
                        if (otherCombo) g.spawnComboAt(oc, 200);
                        else g.spawnAt(ot, 200, kGapMaxWideW);
                        x2 = 200 + ow + gap;
                    }
                    const bool placeCombo = (order == 1);
                    if (placeCombo) g.spawnComboAt(cb, x2);
                    else if (otherCombo) g.spawnComboAt(oc, x2);
                    else g.spawnAt(ot, x2, kGapMaxWideW);
                    CHECK(solve(g, 0), "%s %s %s (속도 %d) 를 피할 수 있어야 한다", kComboNames[c],
                          order == 0 ? "→" : "←", oname, (int)sp);
                    checked++;
                }
            }
        }
    }
    printf("  info  조합 쌍 %d개 확인\n", checked);
}

static void testWideGap() {
    const int32_t speeds[] = {kSpeedStart, level2Speed(), kSpeedCruise, kSpeedMax};
    for (int32_t sp : speeds) {
        Game g;
        g.setAutoSpawn(false);
        g.start(9);
        g.setSpeed(sp);
        g.spawnAt(ObstacleType::Gap, kWorldW, kGapMaxWideW);
        CHECK(solve(g, 0), "책상 틈 48을 속도 %d에서 넘을 수 있어야 한다", (int)sp);
    }
}

static void testSpawnSpacingByLevel() {
    // 무적으로 12분 달리며, 새로 나온 장애물(조합은 한 묶음)과 바로 앞 묶음 사이 간격이
    // 최소 규칙 아래로 내려가지 않는지, 레벨별 무작위 여유가 범위 안인지 본다
    Game g;
    g.start(777);
    g.setInvincibleTicks(1 << 30);
    bool wasActive[Game::kMaxObstacles] = {};
    int32_t lastX[Game::kMaxObstacles] = {};
    int prevGroup[Game::kMaxObstacles], prevN = 0;
    bool prevPlane = false;
    int32_t prevSpeed = 0;
    int prevLevel = 1;
    int below = 0, above = 0, groups = 0, combos = 0, planes = 0, singles = 0;
    int extraMin[9], extraMax[9];
    for (int i = 0; i < 9; i++) { extraMin[i] = 1 << 30; extraMax[i] = -1; }
    for (int t = 0; t < 50 * 720; t++) {
        const int32_t sp = g.speed();
        const int lv = g.level();
        g.tick(false, false);
        int group[Game::kMaxObstacles], n = 0;
        for (int i = 0; i < Game::kMaxObstacles; i++) {
            const Obstacle& o = g.obstacle(i);
            if (o.active && (!wasActive[i] || o.x > lastX[i])) group[n++] = i;
            wasActive[i] = o.active;
            lastX[i] = o.x;
        }
        if (n == 0) continue;
        groups++;
        bool plane = false;
        int32_t left = 1 << 30;
        for (int k = 0; k < n; k++) {
            const Obstacle& o = g.obstacle(group[k]);
            plane |= o.type == ObstacleType::PlaneLow || o.type == ObstacleType::PlaneHigh;
            if (o.x < left) left = o.x;
        }
        if (n > 1) combos++;
        else if (plane) planes++;
        else singles++;
        if (prevN > 0 && !prevPlane) {
            int32_t right = 0;
            for (int k = 0; k < prevN; k++) {
                const Obstacle& o = g.obstacle(prevGroup[k]);
                if (o.active && o.x + (int32_t)o.w * kQ > right) right = o.x + (int32_t)o.w * kQ;
            }
            Game ref;
            ref.setSpeed(prevSpeed);
            const int minGap = ref.minSpawnGapPx(ObstacleType::PlaneLow);
            const int extra = (int)((left - right) / kQ) - minGap;
            if (extra < 0) below++;
            // 위쪽 한계: 무작위 여유 + 한 틱 넘침 + 아치 너트 앞자리
            if (extra > spawnRandomPx(prevLevel) + (int)(prevSpeed / kQ) + 1 + kNutSpacing) above++;
            const int li = prevLevel < 8 ? prevLevel : 8;
            if (extra < extraMin[li]) extraMin[li] = extra;
            if (extra > extraMax[li]) extraMax[li] = extra;
        }
        for (int k = 0; k < n; k++) prevGroup[k] = group[k];
        prevN = n;
        prevPlane = plane;
        prevSpeed = sp;
        prevLevel = lv;
    }
    printf("  info  12분: 장애물 묶음 %d개 (단일 %d, 비행기 %d, 조합 %d), 최종 LV %d\n", groups, singles, planes, combos,
           g.level());
    printf("  info  최소 간격 위 실제 여유(px):");
    for (int i = 1; i <= 8; i++) {
        if (extraMax[i] >= 0) printf(" LV%d%s %d~%d", i, i == 8 ? "+" : "", extraMin[i], extraMax[i]);
    }
    printf("\n");
    CHECK(below == 0, "최소 간격 아래로 내려간 묶음 %d개 (0 기대)", below);
    CHECK(above == 0, "레벨별 무작위 여유를 넘은 묶음 %d개 (0 기대)", above);
    CHECK(combos > 20 && g.level() >= 8, "조합 %d개가 나와야 한다", combos);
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

// ── 너트·별·보호막 ──

/** 장애물 없이 진행하며 이벤트 비트를 모은다 */
static uint8_t runTicks(Game& g, int ticks) {
    uint8_t all = 0;
    for (int t = 0; t < ticks && g.state() == State::Play; t++) all |= g.tick(false, false);
    return all;
}

static void testPickupPoints() {
    Game g;
    g.setAutoSpawn(false);
    g.start(21);
    g.spawnPickupAt(PickupType::Nut, 100, kNutYGround);
    const uint8_t ev = runTicks(g, 100);
    CHECK((ev & EV_NUT) && g.nuts() == 1, "바닥 너트는 달리면 먹는다");
    CHECK(g.score() == g.distancePx() / kPxPerPoint + kNutPoints, "너트 +10 (점수 %u)", g.score());

    Game s;
    s.setAutoSpawn(false);
    s.start(22);
    s.spawnPickupAt(PickupType::Star, 100, kGroundY - kRobotH);   // 로봇 몸 높이에 둔다
    const uint8_t ev2 = runTicks(s, 100);
    CHECK((ev2 & EV_STAR) && s.hasShield() && s.nuts() == 0, "별을 먹으면 보호막");
    CHECK(s.score() == s.distancePx() / kPxPerPoint + kStarPoints, "별 +50 (점수 %u)", s.score());
}

/** 너트 하나를 (기다릴 틱, 누를 틱) 조합으로 먹을 수 있는가. maxHold 0이면 뛰지 않는다 */
static bool canCollect(int yPx, int maxHold) {
    static const int kHolds[] = {1, 3, 5, 8, 12};
    for (int w = -1; w < 120; w++) {   // -1 = 뛰지 않기
        for (int h : kHolds) {
            if (w >= 0 && h > maxHold) continue;
            Game g;
            g.setAutoSpawn(false);
            g.start(23);
            g.spawnPickupAt(PickupType::Nut, 200, yPx);
            for (int t = 0; t < 200; t++) {
                const bool press = (t == w);
                const bool held = w >= 0 && t >= w && t < w + h;
                if (g.tick(press, held) & EV_NUT) return true;
            }
            if (w < 0) break;
        }
    }
    return false;
}

static bool collectWithoutJump(int yPx) {
    Game g;
    g.setAutoSpawn(false);
    g.start(23);
    g.spawnPickupAt(PickupType::Nut, 200, yPx);
    return runTicks(g, 200) & EV_NUT;
}

static void testNutHeights() {
    CHECK(collectWithoutJump(kNutYGround), "바닥 너트: 달리기로 먹는다");
    CHECK(!collectWithoutJump(kNutYMid) && canCollect(kNutYMid, 1), "중간 너트: 짧은 점프로 먹는다 (뛰지 않으면 못 먹음)");
    CHECK(!canCollect(kNutYHigh, 1) && canCollect(kNutYHigh, 12), "높은 너트: 긴 점프로만 먹는다");
    CHECK(canCollect(kStarY + 2, 1), "별 높이: 짧은 점프로 닿는다");
}

static void testShieldBlocksObstacle() {
    Game g;
    g.setAutoSpawn(false);
    g.start(24);
    g.spawnPickupAt(PickupType::Star, 60, kGroundY - kRobotH);
    g.spawnAt(ObstacleType::Cup, 150);
    uint8_t ev = 0;
    for (int t = 0; t < 200 && g.state() == State::Play; t++) ev |= g.tick(false, false);
    CHECK(g.state() == State::Play && (ev & EV_SHIELD_USED), "보호막이 컵 충돌을 막는다");
    CHECK(!g.hasShield(), "보호막은 한 번 쓰면 사라진다");
    bool cupLeft = false;
    for (int i = 0; i < Game::kMaxObstacles; i++) cupLeft |= g.obstacle(i).active;
    CHECK(!cupLeft, "부딪힌 컵은 사라진다");
    CHECK(g.invincibleTicks() == 0, "무적은 1초 뒤 끝난다");
    g.spawnAt(ObstacleType::Cup, 150);
    runTicks(g, 200);
    CHECK(g.state() == State::Over, "보호막을 쓴 뒤 다음 컵에는 부딪힌다");
}

static void testShieldSavesFromGap() {
    Game g;
    g.setAutoSpawn(false);
    g.start(25);
    g.spawnPickupAt(PickupType::Star, 60, kGroundY - kRobotH);
    g.spawnAt(ObstacleType::Gap, 150, 40);
    uint8_t ev = runTicks(g, 300);
    CHECK(g.state() == State::Play && (ev & EV_SHIELD_USED) && g.onGround(), "보호막이 책상 틈에서 튀어 올라 살린다");
    g.spawnAt(ObstacleType::Gap, 150, 40);
    runTicks(g, 300);
    CHECK(g.state() == State::Over, "보호막을 쓴 뒤 다음 틈에는 빠진다");
}

static void testPickupsNeverOverlapObstacles() {
    // 무적으로 오래 달리며(점수가 올라 별·비행기도 나온다) 줍는 것이 장애물 그림과 겹치는 순간이 없는지
    Game g;
    g.start(4242);
    g.setInvincibleTicks(1 << 30);
    int nuts = 0, stars = 0, overlaps = 0, maxActive = 0;
    bool seen[Game::kMaxPickups] = {};
    for (int t = 0; t < 50 * 900; t++) {
        g.tick(false, false);
        int n = 0;
        for (int i = 0; i < Game::kMaxPickups; i++) {
            const Pickup& p = g.pickup(i);
            if (!p.active) { seen[i] = false; continue; }
            n++;
            if (!seen[i]) { seen[i] = true; p.type == PickupType::Star ? stars++ : nuts++; }
            const int px = (int)(p.x / kQ);
            for (int k = 0; k < Game::kMaxObstacles; k++) {
                const Obstacle& o = g.obstacle(k);
                if (!o.active || o.type == ObstacleType::Gap) continue;
                if (rectsOverlap(px, p.y, pickupW(p.type), pickupH(p.type), (int)(o.x / kQ), o.y, o.w, o.h)) overlaps++;
            }
        }
        if (n > maxActive) maxActive = n;
    }
    printf("  info  무작위 15분: 너트 %d개, 별 %d개, 점수 %u, 동시 최대 %d개\n", nuts, stars, g.score(), maxActive);
    CHECK(g.state() == State::Play, "무적이면 계속 달린다");
    CHECK(nuts > 100 && stars > 3, "너트 %d개, 별 %d개가 나와야 한다", nuts, stars);
    CHECK(overlaps == 0, "줍는 것과 장애물이 겹친 틱 %d번 (0 기대)", overlaps);
    CHECK(maxActive < Game::kMaxPickups, "동시에 있는 줍는 것 %d개 < 칸 %d개", maxActive, Game::kMaxPickups);
}

int main() {
    printf("test_game\n");
    testPhysics();
    testJumpBuffer();
    testScoreAndSpeed();
    testSpeedCurve();
    testLevels();
    testCrashAndRecord();
    testGapFall();
    testPlaneHigh();
    testEachClearable();
    testNeedsLongPress();
    testPairsAtMinGap();
    testCombosClearable();
    testCombosAtMinGap();
    testWideGap();
    testSpawnSpacingByLevel();
    testRandomRunsSpawnValid();
    testPickupPoints();
    testNutHeights();
    testShieldBlocksObstacle();
    testShieldSavesFromGap();
    testPickupsNeverOverlapObstacles();
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
