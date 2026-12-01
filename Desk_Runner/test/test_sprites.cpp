// worynim@gmail.com
/**
 * @file test_sprites.cpp
 * @brief sprites.h의 각 그림이 선언한 크기(w×h)와 실제 문자열 길이가 맞는지, 장애물 그림이 충돌 크기와 같은지
 * @details 빌드·실행: bash test/run_all.sh
 */
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "../sprites.h"
#include "../game.h"
#include "../background.h"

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
    checkSprite("Nut", kNut);
    checkSprite("Lamp", kLamp);
    checkSprite("Books", kBooks);
    checkSprite("Plant", kPlant);
    checkSprite("DeskClock", kDeskClock);
    checkSprite("PencilCupBg", kPencilCupBg);
    checkSprite("Speaker", kSpeaker);
    checkSprite("Moon", kMoon);
    checkSprite("Star0", kStar0);
    checkSprite("Star1", kStar1);
    checkSize("Eraser", kEraser, ObstacleType::Eraser);
    checkSize("Pencil", kPencil, ObstacleType::Pencil);
    checkSize("Cup", kCup, ObstacleType::Cup);
    checkSize("PlaneLow", kPlane, ObstacleType::PlaneLow);
    checkSize("PlaneHigh", kPlane, ObstacleType::PlaneHigh);
    if (kNut.w != pickupW(PickupType::Nut) || kNut.h != pickupH(PickupType::Nut)) { g_fail++; printf("  FAIL  너트 크기\n"); } else g_pass++;
    for (const Sprite* s : {&kStar0, &kStar1}) {
        if (s->w != pickupW(PickupType::Star) || s->h != pickupH(PickupType::Star)) { g_fail++; printf("  FAIL  별 크기\n"); } else g_pass++;
    }
    // 배경 소품 폭은 background.cpp의 배치 계산과 같아야 한다 (겹침 방지)
    const Sprite* props[(int)Prop::Count] = {&kMonitor, &kLamp, &kBooks, &kPlant, &kDeskClock, &kPencilCupBg, &kSpeaker};
    for (int i = 0; i < (int)Prop::Count; i++) {
        if (props[i]->w == propWidth((Prop)i) && props[i]->w <= kPropMaxW) g_pass++;
        else { g_fail++; printf("  FAIL  소품 %d 폭 %d, 배치 %d\n", i, props[i]->w, propWidth((Prop)i)); }
    }
    if (kMoon.w == kMoonW) g_pass++; else { g_fail++; printf("  FAIL  달 폭\n"); }
    if (kRobotRun0.w != kRobotW || kRobotRun0.h != kRobotH) { g_fail++; printf("  FAIL  로봇 크기\n"); } else g_pass++;
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
