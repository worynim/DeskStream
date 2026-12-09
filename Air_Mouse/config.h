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

#define AIR_MOUSE_VERSION "0.6.0"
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
constexpr float kGainStep = 1.25f;           ///< 속도 1~10: 1단계마다 배율
constexpr float kGainStepHigh = 1.15f;       ///< 속도 11~20: 1단계마다 배율 (완만하게 — 20단계 ≈ 1° = 148px)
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

// ── 커서 위치 추정 ─────────────────────────────────────────────
// 커서는 이동량(상대 리포트)으로 움직이고, 장치는 바탕화면(왼쪽·오른쪽 모니터 두 직사각형) 위 커서 위치를 추정한다.
// 커서가 갈 수 없는 곳(모니터 밖, 높이가 다른 모니터의 빈 곳)으로 가는 이동은 보내지 않고 추정 위치에만 쌓아 두었다가
// (제한 없음) 되돌아올 때 넘친 만큼 지난 뒤부터 다시 보낸다 — 손 방향과 커서가 어긋나지 않게.
// 화면 3(가운데로)은 절대 좌표 리포트로 주 모니터 가운데에 보내고 추정 위치도 거기로 맞춘다.
struct MonitorPreset {
    const char* name;   ///< 설정 화면 표시 (세로 64px 폭에 맞게 짧게)
    uint16_t w, h;      ///< 해상도 (맥은 논리 해상도). 0이면 모니터 없음
};
constexpr MonitorPreset kMonitorPresets[] = {
    {"NONE", 0, 0},      {"FHD", 1920, 1080}, {"FHD V", 1080, 1920}, {"2K", 2560, 1440},
    {"2K V", 1440, 2560}, {"4K", 3840, 2160}, {"4K V", 2160, 3840},
};
constexpr uint8_t kMonitorPresetCount = sizeof(kMonitorPresets) / sizeof(kMonitorPresets[0]);
/// 두 모니터의 세로 정렬 (높이가 다를 때 작은 쪽이 큰 쪽의 위·가운데·아래에 붙는다)
enum class MonAlign : uint8_t { Top = 0, Mid = 1, Bottom = 2, Count = 3 };
// 기본: FHD 한 대 (오른쪽 칸에 두고 왼쪽은 없음)
constexpr uint8_t kMonLeftDefault = 0;    ///< NONE
constexpr uint8_t kMonRightDefault = 1;   ///< FHD
constexpr uint8_t kMainDefault = 1;       ///< 주 모니터(맥: 메뉴 막대가 있는 쪽) 0 왼쪽 / 1 오른쪽
constexpr uint8_t kAlignDefault = (uint8_t)MonAlign::Mid;
constexpr uint16_t kAbsCenter = 16384;   ///< 절대 좌표 리포트(0~32767)의 가운데
constexpr int kMaxReportsPerTick = 4;     ///< 한 번에 큰 이동(모니터 넘어가기)은 리포트 여러 개로 나눠 이만큼씩 보낸다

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
constexpr uint8_t kSpeedMin = 1, kSpeedMax = 20, kSpeedDefault = 5;
constexpr uint8_t kAccelDefault = 0;   ///< OFF
/// 쥐는 방향. 앱은 End1(화면 1 쪽 끝을 PC로)만 쓴다 — 나머지는 축 계산·호스트 테스트용
enum class Grip : uint8_t { End1 = 0, End4 = 1, Back = 2, Count = 3 };

}  // namespace am

#endif
