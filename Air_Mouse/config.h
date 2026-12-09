// worynim@gmail.com
/**
 * @file config.h
 * @brief Air_Mouse 상수 (움직임 계산·클릭 흔들림 막기·센서·BLE·화면)
 * @details Arduino에 의존하지 않는다 — 호스트 테스트(test/)도 같은 값을 쓴다.
 *          핀·화면 수는 DeskStreamCore ds_board.h에 있다.
 */
#ifndef AIR_MOUSE_CONFIG_H
#define AIR_MOUSE_CONFIG_H

#include <stdint.h>

#define AIR_MOUSE_VERSION "0.4.0"
#define AM_BLE_NAME "DS Air Mouse"

namespace am {

constexpr uint8_t kBrightness = 10;          ///< OLED 대비(0~255). 번인을 줄이려고 낮게
constexpr uint32_t kScreenOffMs = 60000;     ///< 버튼을 이만큼 안 누르면 화면을 끈다 (버튼은 화면을 켜면서 그대로 동작)

// ── 시간 ───────────────────────────────────────────────────────
constexpr uint32_t kSampleMs = 5;            ///< 센서 읽기 200Hz
constexpr uint32_t kReportMs = 10;           ///< BLE 마우스 리포트 최대 100Hz

// ── 클릭 흔들림 막기 ──────────────────────────────────────────
// 움직임을 kDelayMs 동안 모았다가 보낸다. 버튼이 눌리면(뗄 때도) 아직 안 보낸 움직임을 버리고
// kFreezeMs 동안 커서를 멈춘다 — 누르기 직전 손가락 힘이 들어가며 생긴 흔들림과 누른 뒤 흔들림을 둘 다 막는다.
constexpr uint32_t kDelayMs = 50;
constexpr uint32_t kFreezeMs = 150;

// ── 움직임 → 커서 ─────────────────────────────────────────────
constexpr float kDeadzoneDps = 1.0f;         ///< 이보다 느린 회전(°/s)은 손떨림으로 보고 뺀다 (부드럽게 빼서 끊김 없게)
constexpr float kBaseGainPxPerDeg = 12.0f;   ///< 속도 5단계, 가속 끔일 때 1° = 12px
constexpr float kGainStep = 1.25f;           ///< 속도 1단계마다 배율
constexpr float kAccelRefDps = 100.0f;       ///< 가속: 이 속도에서 배율 = 1 + 가속값
constexpr float kAccelCapDps = 300.0f;       ///< 가속은 이 속도까지만 커진다
constexpr float kAccelLevels[] = {0.0f, 0.5f, 1.0f, 1.8f};   ///< 가속 OFF / LOW / MID / HIGH

// ── 중력 방향 (자이로로 돌리고 가속도로 천천히 맞춘다) ──────────
constexpr float kGravityBlend = 0.02f;       ///< 샘플마다 가속도 쪽으로 당기는 비율 (200Hz에서 시정수 약 0.25초)
constexpr float kGravityTrustG = 0.15f;      ///< 가속도 크기가 1g에서 이만큼 넘게 벗어나면(흔드는 중) 당기지 않는다

// ── 가만히 있음 (책상에 내려놓음) · 자이로 바이어스 따라가기 ─────
constexpr float kRestDps = 1.5f;             ///< 각속도 크기가 이보다 작고
constexpr float kRestAccelG = 0.02f;         ///< 가속도 변화가 이보다 작은 상태가
constexpr uint32_t kRestMs = 800;            ///< 이만큼 이어지면 가만히 있음 → 커서 멈춤, 바이어스 갱신
constexpr float kBiasBlend = 0.01f;          ///< 가만히 있을 때 샘플마다 바이어스를 따라가는 비율

// ── 가상 커서 (CURSOR=ABS) ─────────────────────────────────────
// 장치 쪽에서 커서 위치를 직접 계산해 절대 좌표로 보낸다. 커서가 화면 끝에 닿아도 가상 위치는 화면 밖으로
// kOvershootPx까지 계속 따라가므로, 되돌아올 때 손 방향과 커서가 다시 맞는다 (레이저 포인터처럼).
// 이보다 더 나가면 끝에 붙잡혀 있다가 — 화면 끝으로 밀면 손 방향과 커서를 다시 맞출 수 있다.
constexpr int kVirtW = 1920;                 ///< 가상 화면 (실제 해상도와 상관없이 화면 전체 = 이 폭)
constexpr int kVirtH = 1080;
constexpr int kOvershootPx = 480;            ///< 화면 밖으로 따라가는 최대 거리 (가상 px, 폭의 1/4)
constexpr uint16_t kAbsMax = 32767;          ///< 절대 좌표 리포트 범위 (0~32767, 가운데 16384)
// ── 커서 가운데로 (CURSOR=REL: 모서리 방식) ─────────────────────
constexpr int kEdgePushReports = 40;         ///< 모서리 방식: (-127,-127)을 이만큼 보내 왼쪽 위 끝으로
constexpr int kEdgeStepPx = 6;               ///< 그다음 한 리포트에 이만큼씩 (느리게 보내 OS 가속을 줄인다)
constexpr int kEdgeScreenW = 1920;           ///< 모서리 방식이 가정하는 화면 크기 (OS 가속 때문에 대략 가운데)
constexpr int kEdgeScreenH = 1080;

// ── 센서 (MPU-6050, HW I2C 0x68) ──────────────────────────────
constexpr uint8_t kMpuAddr = 0x68;
constexpr uint32_t kMpuI2cHz = 400000;
constexpr float kGyroLsbPerDps = 32.8f;      ///< ±1000°/s
constexpr float kAccelLsbPerG = 8192.0f;     ///< ±4g
// 시작할 때 자이로 바이어스 재기 (가만히 둔 채)
constexpr int kGyroCalSamples = 100;
constexpr uint32_t kGyroCalIntervalMs = 10;
constexpr int kGyroCalMaxRangeLsb = 100;
constexpr int kGyroCalTries = 3;

// ── 설정 범위 ──────────────────────────────────────────────────
constexpr uint8_t kSpeedMin = 1, kSpeedMax = 10, kSpeedDefault = 5;
constexpr uint8_t kAccelDefault = 2;   ///< MID
enum class Grip : uint8_t { End1 = 0, End4 = 1, Back = 2, Count = 3 };
/// CURSOR 방식: Abs = 가상 커서 + 절대 좌표(가운데 = 절대 좌표), Rel = 상대 이동(가운데 = 모서리 방식). NVS 키는 "center" 그대로
enum class CenterMode : uint8_t { Abs = 0, Edge = 1, Count = 2 };

}  // namespace am

#endif
