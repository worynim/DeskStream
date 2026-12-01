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

#define DESK_RUNNER_VERSION "0.1.0"

namespace dr {

// ── 게임 세계 (화면 3개 = 384x64) ─────────────────────────────
constexpr int kWorldW = 384;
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

}  // namespace dr

#endif
