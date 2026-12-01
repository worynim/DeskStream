// worynim@gmail.com
/**
 * @file test_sprites.cpp
 * @brief sprites.h의 각 그림이 선언한 크기(w×h)와 실제 문자열 길이가 맞는지, 장애물 그림이 충돌 크기와 같은지
 * @details 빌드·실행: bash test/run_all.sh
 */
#include <cstdio>
#include <cstring>
#include "../sprites.h"
#include "../game.h"

using namespace dr;

static int g_pass = 0, g_fail = 0;

static void checkSprite(const char* name, const Sprite& s) {
    bool ok = true;
    for (int y = 0; y < s.h; y++) {
        const size_t len = strlen(s.rows[y]);
        if (len != s.w) { printf("  FAIL  %s 줄 %d 길이 %zu, 기대 %d\n", name, y, len, s.w); ok = false; }
        for (size_t x = 0; x < len; x++) {
            const char c = s.rows[y][x];
            if (c != '#' && c != '.') { printf("  FAIL  %s 줄 %d 문자 '%c'\n", name, y, c); ok = false; }
        }
    }
    ok ? g_pass++ : g_fail++;
}

static void checkSize(const char* name, const Sprite& s, ObstacleType t) {
    const ObstacleSpec& sp = specOf(t);
    if (s.w == sp.w && s.h == sp.h) { g_pass++; return; }
    g_fail++;
    printf("  FAIL  %s 그림 %dx%d, 충돌 크기 %dx%d\n", name, s.w, s.h, sp.w, sp.h);
}

int main() {
    printf("test_sprites\n");
    checkSprite("RobotRun0", kRobotRun0);
    checkSprite("RobotRun1", kRobotRun1);
    checkSprite("RobotJump", kRobotJump);
    checkSprite("RobotCrash", kRobotCrash);
    checkSprite("Eraser", kEraser);
    checkSprite("Pencil", kPencil);
    checkSprite("Cup", kCup);
    checkSprite("Plane", kPlane);
    checkSprite("Monitor", kMonitor);
    checkSize("Eraser", kEraser, ObstacleType::Eraser);
    checkSize("Pencil", kPencil, ObstacleType::Pencil);
    checkSize("Cup", kCup, ObstacleType::Cup);
    checkSize("PlaneLow", kPlane, ObstacleType::PlaneLow);
    checkSize("PlaneHigh", kPlane, ObstacleType::PlaneHigh);
    if (kRobotRun0.w != kRobotW || kRobotRun0.h != kRobotH) { g_fail++; printf("  FAIL  로봇 크기\n"); } else g_pass++;
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
