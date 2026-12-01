// worynim@gmail.com
/**
 * @file background.cpp
 * @brief Desk_Runner 배경 배치 구현 (Arduino 의존 없음)
 */
#include "background.h"

namespace dr {

namespace {
/** 정수 해시 — 같은 입력이면 항상 같은 값 (위치를 정하는 의사난수) */
uint32_t hash32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// 구역마다 다른 소품 세트 (5종씩)
const Prop kPropSets[kZoneCount][5] = {
    {Prop::Monitor, Prop::Lamp, Prop::Books, Prop::Plant, Prop::PencilCup},   // 공부 책상
    {Prop::Speaker, Prop::Monitor, Prop::Clock, Prop::Plant, Prop::Books},    // 음악 책상
    {Prop::Lamp, Prop::Clock, Prop::PencilCup, Prop::Plant, Prop::Speaker},   // 아늑한 책상
};
const int kStarsPerTile[kZoneCount] = {14, 22, 30};

const uint8_t kPropW[(int)Prop::Count] = {32, 16, 24, 16, 14, 12, 14};

constexpr uint32_t kShootEveryPx = 2400;  ///< 별똥별 후보 간격 (바닥 거리)
constexpr uint32_t kShootLenPx = 90;      ///< 별똥별이 보이는 거리
}  // namespace

int zoneAt(uint32_t distPx) { return (int)((distPx / kZonePx) % kZoneCount); }

int propWidth(Prop p) { return kPropW[(int)p]; }

int propsInView(uint32_t distPx, int worldW, PropPlace* out, int maxOut) {
    const int32_t off = (int32_t)(distPx / 4);          // 소품 층은 바닥의 1/4 속도
    int n = 0;
    // 칸 k는 소품 층 좌표 k*slot + jitter에 놓인다. 화면 왼쪽에 걸친 칸부터 오른쪽 끝까지
    const int32_t first = (off - kPropMaxW - kPropJitterPx) / kPropSlotPx;
    for (int32_t k = first < 0 ? 0 : first; n < maxOut; k++) {
        const uint32_t h = hash32((uint32_t)k * 2654435761U + 17);
        const int32_t pos = k * kPropSlotPx + (int32_t)(h % kPropJitterPx);
        const int x = (int)(pos - off);
        if (x >= worldW) break;
        // 칸의 구역은 그 칸이 놓인 바닥 거리로 정한다 → 구역이 바뀌어도 화면에 있는 소품은 그대로
        const int zone = zoneAt((uint32_t)pos * 4);
        const Prop p = kPropSets[zone][(h >> 8) % 5];
        if (x + propWidth(p) <= 0) continue;
        out[n++] = {p, x};
    }
    return n;
}

int skyStarsInView(uint32_t distPx, int worldW, SkyStar* out, int maxOut) {
    const int32_t off = (int32_t)(distPx / 8);          // 밤하늘은 1/8 속도
    int n = 0;
    for (int32_t t = off / kSkyTilePx; t * kSkyTilePx < off + worldW && n < maxOut; t++) {
        const int zone = zoneAt((uint32_t)(t * kSkyTilePx) * 8);
        for (int i = 0; i < kStarsPerTile[zone] && n < maxOut; i++) {
            const uint32_t h = hash32((uint32_t)t * 7919U + (uint32_t)i * 104729U + 3);
            const int x = (int)(t * kSkyTilePx + (int32_t)(h % kSkyTilePx) - off);
            if (x < 0 || x >= worldW) continue;
            const int y = kSkyTopY + (int)((h >> 12) % (kSkyBottomY - kSkyTopY + 1));
            out[n++] = {x, y, ((h >> 24) & 3) == 0, (uint8_t)((h >> 20) & 3)};
        }
    }
    return n;
}

int moonX(uint32_t distPx, int worldW) {
    const uint32_t loop = (uint32_t)worldW + kMoonW + 40;
    return worldW - (int)((distPx / 32) % loop);
}

bool shootingStarAt(uint32_t distPx, int worldW, ShootingStar* out) {
    const uint32_t e = distPx / kShootEveryPx;
    const uint32_t phase = distPx % kShootEveryPx;
    const uint32_t h = hash32(e * 31U + 5);
    if ((h & 1) || phase >= kShootLenPx) return false;   // 후보 둘 중 하나만 실제로 떨어진다
    const int startX = worldW / 4 + (int)((h >> 4) % (uint32_t)(worldW / 2));
    const int p = (int)phase / 3;                          // 0..29
    out->x = startX - p * 2;
    out->y = kSkyTopY + p / 2;
    return true;
}

bool groundMark(uint32_t p, int dy) {
    switch (zoneAt(p)) {
        case 0:   // 점 무늬
            return (dy == 2 && p % 13 == 0) || (dy == 4 && p % 29 == 7);
        case 1:   // 짧은 대시
            return (dy == 3 && p % 16 < 3) || (dy == 5 && p % 37 == 11);
        default:  // 나뭇결
            return (dy == 2 && p % 19 < 5) || (dy == 4 && p % 23 == 3) || (dy == 5 && p % 41 < 7);
    }
}

}  // namespace dr
