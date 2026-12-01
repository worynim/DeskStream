// worynim@gmail.com
/**
 * @file config.h
 * @brief Desk_Runner 전용 상수 (게임 물리·속도·화면 배치)
 * @details Arduino에 의존하지 않는다 — 호스트 테스트(test/)도 같은 값을 쓴다.
 *          보드 공통 값(핀·화면 수)은 DeskStreamCore의 ds_board.h에 있다.
 *          거리·속도는 Q8 고정소수(256 = 1px)로 다룬다 (ESP32-C3는 FPU가 없다).
 */
#ifndef DESK_RUNNER_CONFIG_H
#define DESK_RUNNER_CONFIG_H

#include <stdint.h>

#define DESK_RUNNER_VERSION "0.4.0"

namespace dr {

constexpr uint8_t kBrightness = 10;     ///< OLED 대비(0~255). 번인을 줄이려고 낮게 둔다

// ── 게임 세계 (화면 3개 + 화면 사이 틈 2개 = 432x64) ──────────
// 화면 사이에는 베젤과 OLED 테두리 때문에 약 4mm 틈이 있다. 0.96" SSD1306의 픽셀 간격은 약 0.17mm라
// 4mm ≈ 24px. 세계에 이 폭의 "보이지 않는 칸"을 넣어, 장애물이 틈을 지나는 동안 실제 거리만큼 사라졌다가
// 다음 화면에 나타나게 한다 (틈이 없으면 화면 끝에서 다음 화면으로 순간 이동하는 것처럼 보인다).
constexpr int kScreenW = 128;
constexpr int kBezelGapPx = 24;         ///< 화면 사이 틈 (보이지 않는 칸) 폭
constexpr int kScreenPitch = kScreenW + kBezelGapPx;  ///< 한 화면 + 틈
constexpr int kWorldW = kScreenPitch * 2 + kScreenW;  ///< 432
constexpr int kWorldH = 64;
constexpr int kGroundY = 58;            ///< 바닥 선의 y. 로봇 발은 이 줄 바로 위(57)에 닿는다
constexpr int kRobotX = 24;             ///< 로봇 왼쪽 x (고정, 세상이 왼쪽으로 흐른다)
constexpr int kRobotW = 16;
constexpr int kRobotH = 16;
constexpr int kRobotInset = 2;          ///< 로봇 충돌 상자를 그림보다 줄이는 폭
constexpr int kObstacleInset = 1;       ///< 장애물 충돌 상자를 그림보다 줄이는 폭

// ── 시간 ───────────────────────────────────────────────────────
constexpr uint32_t kTickMs = 20;        ///< 게임 로직 50Hz 고정 틱
constexpr int kRestartDelayTicks = 40;  ///< 게임 오버 후 0.8초 동안 재시작 입력을 받지 않는다

// ── 점프 (Q8: 256 = 1px/틱) ───────────────────────────────────
constexpr int32_t kQ = 256;
constexpr int32_t kJumpV = -1152;       ///< 점프 초속 -4.5px/틱 → 짧게 누르면 최고 약 25px
constexpr int32_t kGravity = 102;       ///< 중력 0.40px/틱²
constexpr int32_t kGravityHold = 51;    ///< 누르고 있는 동안의 중력 0.20px/틱² → 최고 약 41px
constexpr int kHoldMaxTicks = 8;        ///< 약한 중력을 쓰는 최대 틱 수
constexpr int kJumpBufferTicks = 5;     ///< 착지 직전 100ms 안의 입력은 착지하자마자 점프
constexpr int kMaxAirTicks = 32;        ///< 가장 긴 점프의 체공 틱 수 상한 (장애물 간격 계산용)
constexpr int kFallCrashPx = 6;         ///< 책상 틈에 이만큼 빠지면 게임 오버

// ── 속도·점수 ─────────────────────────────────────────────────
constexpr int32_t kSpeedStart = 512;    ///< 2.0px/틱 (100px/s)
constexpr int32_t kSpeedMax = 1280;     ///< 5.0px/틱 (250px/s)
constexpr int32_t kSpeedStep = 26;      ///< 약 0.1px/틱
constexpr int kSpeedStepTicks = 250;    ///< 5초마다 kSpeedStep씩 빨라진다
constexpr int32_t kPlaneExtraSpeed = 256; ///< 종이비행기는 바닥보다 1px/틱 빠르다
constexpr int kPxPerPoint = 10;         ///< 10px 달릴 때마다 1점
constexpr uint32_t kMilestonePoints = 100; ///< 이 점수마다 효과음
constexpr int kSpawnMarginPx = 40;      ///< 장애물 사이 최소 여유
constexpr int kSpawnRandomPx = 140;     ///< 최소 간격 위에 더하는 무작위 간격 최대값
constexpr int kRunFramePx = 6;          ///< 이만큼 달릴 때마다 달리기 그림을 바꾼다

// ── 줍는 것: 너트(모으기)·별(보호막) ─────────────────────────
// 로봇 충돌 상자는 서 있을 때 y 44~55. 너트(높이 6, 위쪽 y=Y)에 닿으려면 점프 높이 h > 38 - Y 여야 한다.
// 짧은 점프 최고 약 28px, 긴 점프 약 42px이라 아래 세 높이는 각각 "달리기 / 짧은 점프 / 긴 점프"로 먹는다.
constexpr int kNutW = 6;
constexpr int kNutH = 6;
constexpr int kNutYGround = 46;         ///< 바닥 — 달리면 먹는다 (점프하면 지나친다)
constexpr int kNutYMid = 26;            ///< 중간 — 짧은 점프 (h > 12)
constexpr int kNutYHigh = 6;            ///< 높음 — 긴 점프만 (h > 32)
constexpr int kNutSpacing = 12;         ///< 줄로 나올 때 너트 간격
constexpr int kNutRowPct = 50;          ///< 장애물 뒤 빈 구간에 너트 줄이 나올 확률 (%)
constexpr int kNutArchPct = 25;         ///< 지우개 위에 너트 아치(3개)가 나올 확률 (%)
constexpr int kNutArchY = 26;           ///< 아치 가운데 너트 y (양옆은 kNutArchSideY)
constexpr int kNutArchSideY = 32;
constexpr uint32_t kNutPoints = 10;

constexpr int kStarW = 8;
constexpr int kStarH = 8;
constexpr int kStarY = 24;              ///< 짧은 점프로 먹는 높이
constexpr uint32_t kStarPoints = 50;
constexpr uint32_t kStarUnlockScore = 300;  ///< 첫 별은 300~599점 사이
constexpr uint32_t kStarEveryMin = 600;     ///< 그 뒤로 600~900점마다 하나
constexpr uint32_t kStarEveryRand = 300;
constexpr int kInvincibleTicks = 50;    ///< 보호막을 쓴 뒤 1초 동안 무적 (로봇이 깜빡인다)

}  // namespace dr

#endif
