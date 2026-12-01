// worynim@gmail.com
/**
 * @file background.h
 * @brief Desk_Runner 배경 배치 — 밤하늘(별·달·별똥별), 책상 소품, 바닥 무늬
 * @details 게임 판정과 무관한 그림 배치만 계산한다. 모든 위치는 달린 거리(distancePx)로 정해지는
 *          결정론적 의사난수라, 같은 거리면 항상 같은 그림이 나오고 프레임마다 흔들리지 않는다.
 *          Arduino에 의존하지 않는다 — 호스트 테스트: test/test_background.cpp
 *
 *          층마다 흐르는 속도가 다르다: 밤하늘 1/8, 달 1/32, 책상 소품 1/4, 바닥 1/1.
 *          거리 10000px(거리 점수 1000점)마다 "구역"이 바뀌어 소품 세트·별 밀도·바닥 무늬가 달라진다.
 */
#ifndef DESK_RUNNER_BACKGROUND_H
#define DESK_RUNNER_BACKGROUND_H

#include <stdint.h>

namespace dr {

enum class Prop : uint8_t { Monitor, Lamp, Books, Plant, Clock, PencilCup, Speaker, Count };

struct PropPlace {
    Prop type;
    int x;              ///< 세계 x (왼쪽). 바닥에서 4px 위에 선다 (그리는 쪽이 높이로 y를 정한다)
};

struct SkyStar {
    int x, y;
    bool twinkles;      ///< 천천히 깜빡이는 별
    uint8_t phase;      ///< 깜빡임 위상 (0..3) — 별마다 고정이라 다른 별이 들고 나도 바뀌지 않는다
};

struct ShootingStar {
    int x, y;           ///< 머리 위치 (꼬리는 오른쪽 위로)
};

constexpr int kZonePx = 10000;          ///< 구역 길이 (바닥 거리 기준, 거리 점수 1000점)
constexpr int kZoneCount = 3;
constexpr int kPropSlotPx = 100;        ///< 소품 칸 간격 (소품 층 좌표)
constexpr int kPropJitterPx = 40;       ///< 칸 안에서 소품 위치를 흔드는 폭
constexpr int kPropMaxW = 32;           ///< 가장 넓은 소품 (모니터)
constexpr int kSkyTilePx = 512;         ///< 밤하늘 무늬가 반복되는 폭 (밤하늘 층 좌표)
constexpr int kSkyTopY = 1;
constexpr int kSkyBottomY = 22;         ///< 별은 이 위쪽에만 (소품·장애물과 겹치지 않게)
constexpr int kMaxSkyStars = 64;
constexpr int kMaxProps = 8;
constexpr int kMoonW = 10;
constexpr int kMoonY = 2;

/** 거리 dist(px)일 때의 구역 번호 (0..kZoneCount-1 반복) */
int zoneAt(uint32_t distPx);

/** 프롭 종류별 그림 폭 (sprites.h와 같아야 한다 — test_sprites가 확인) */
int propWidth(Prop p);

/** 지금 화면(세계 0..worldW)에 걸치는 책상 소품. 반환값 = 개수 */
int propsInView(uint32_t distPx, int worldW, PropPlace* out, int maxOut);

/** 지금 화면에 보이는 밤하늘 별. 반환값 = 개수 */
int skyStarsInView(uint32_t distPx, int worldW, SkyStar* out, int maxOut);

/** 달의 세계 x (화면 오른쪽 밖에서 들어와 왼쪽으로 나가기를 반복) */
int moonX(uint32_t distPx, int worldW);

/** 별똥별이 지나가는 중이면 true와 머리 위치 */
bool shootingStarAt(uint32_t distPx, int worldW, ShootingStar* out);

/** 바닥 무늬: 바닥 선 아래 dy(2..5)줄에 점을 찍는가. p = 세계 x + 달린 거리 */
bool groundMark(uint32_t p, int dy);

}  // namespace dr

#endif
