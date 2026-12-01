// worynim@gmail.com
/**
 * @file test_background.cpp
 * @brief 배경 배치 — 거리만으로 결정되는지, 소품이 겹치지 않는지, 구역마다 바뀌는지
 * @details 빌드·실행: bash test/run_all.sh
 */
#include <cstdio>
#include "../background.h"
#include "../config.h"

using namespace dr;

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

int main() {
    printf("test_background\n");
    PropPlace a[kMaxProps], b[kMaxProps];
    SkyStar sa[kMaxSkyStars], sb[kMaxSkyStars];

    // 같은 거리 → 같은 결과
    bool sameProps = true, sameSky = true;
    for (uint32_t d = 0; d < 200000; d += 997) {
        const int na = propsInView(d, kWorldW, a, kMaxProps), nb = propsInView(d, kWorldW, b, kMaxProps);
        if (na != nb) sameProps = false;
        for (int i = 0; sameProps && i < na; i++) sameProps = a[i].type == b[i].type && a[i].x == b[i].x;
        const int ma = skyStarsInView(d, kWorldW, sa, kMaxSkyStars), mb = skyStarsInView(d, kWorldW, sb, kMaxSkyStars);
        if (ma != mb) sameSky = false;
        for (int i = 0; sameSky && i < ma; i++) sameSky = sa[i].x == sb[i].x && sa[i].y == sb[i].y;
    }
    CHECK(sameProps, "같은 거리면 같은 소품 배치");
    CHECK(sameSky, "같은 거리면 같은 별 배치");

    // 소품은 부드럽게 흐른다: 거리 4px마다 정확히 1px 왼쪽으로, 종류는 그대로
    bool smooth = true, noOverlap = true, inView = true;
    int maxProps = 0, maxStars = 0;
    bool seen[(int)Prop::Count] = {};
    for (uint32_t d = 0; d < 300000; d += 4) {
        const int na = propsInView(d, kWorldW, a, kMaxProps);
        const int nb = propsInView(d + 4, kWorldW, b, kMaxProps);
        if (na > maxProps) maxProps = na;
        for (int i = 0; i < na; i++) {
            seen[(int)a[i].type] = true;
            if (a[i].x + propWidth(a[i].type) <= 0 || a[i].x >= kWorldW) inView = false;
            if (i > 0 && a[i - 1].x + propWidth(a[i - 1].type) >= a[i].x) noOverlap = false;
            bool found = false;
            for (int j = 0; j < nb; j++) found |= b[j].type == a[i].type && b[j].x == a[i].x - 1;
            if (!found && a[i].x - 1 + propWidth(a[i].type) > 0) smooth = false;
        }
        const int ns = skyStarsInView(d, kWorldW, sa, kMaxSkyStars);
        if (ns > maxStars) maxStars = ns;
        for (int i = 0; i < ns; i++) {
            if (sa[i].x < 0 || sa[i].x >= kWorldW || sa[i].y < kSkyTopY || sa[i].y > kSkyBottomY) inView = false;
        }
    }
    int kinds = 0;
    for (bool s : seen) kinds += s;
    printf("  info  소품 %d종, 화면에 최대 소품 %d개 · 별 %d개\n", kinds, maxProps, maxStars);
    CHECK(smooth, "소품은 거리 4px마다 1px씩 흐르고 갑자기 바뀌지 않는다");
    CHECK(noOverlap, "소품끼리 겹치지 않는다");
    CHECK(inView, "돌려준 소품·별은 화면 안에 걸친다");
    CHECK(kinds == (int)Prop::Count, "모든 소품(%d종)이 나온다", kinds);
    CHECK(maxProps < kMaxProps && maxStars < kMaxSkyStars, "배열이 모자라지 않는다");

    // 구역마다 별 밀도와 바닥 무늬가 다르다
    int z0 = 0, z2 = 0;
    for (uint32_t d = 0; d < 8000; d += 800) z0 += skyStarsInView(d, kWorldW, sa, kMaxSkyStars);
    for (uint32_t d = 2 * kZonePx + 4000; d < 2 * kZonePx + 12000; d += 800) z2 += skyStarsInView(d, kWorldW, sa, kMaxSkyStars);
    CHECK(z2 > z0, "뒤 구역일수록 별이 많다 (%d vs %d)", z2, z0);
    CHECK(zoneAt(0) == 0 && zoneAt(kZonePx) == 1 && zoneAt(2 * kZonePx) == 2 && zoneAt(3 * kZonePx) == 0, "구역 순환");
    int diff = 0;
    for (uint32_t p = 0; p < 1000; p++) diff += groundMark(p, 2) != groundMark(p + kZonePx * 2, 2);
    CHECK(diff > 0, "구역마다 바닥 무늬가 다르다");

    // 달·별똥별
    CHECK(moonX(0, kWorldW) == kWorldW, "달은 오른쪽 끝에서 들어온다");
    int shoots = 0;
    ShootingStar s;
    for (uint32_t d = 0; d < 100000; d += 3) {
        if (!shootingStarAt(d, kWorldW, &s)) continue;
        shoots++;
        if (s.y < kSkyTopY || s.y > kSkyBottomY) { CHECK(false, "별똥별 y %d", s.y); break; }
    }
    CHECK(shoots > 0, "별똥별이 가끔 지나간다");
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
