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

#define AIR_MOUSE_VERSION "0.7.1"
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
// 데드존 (0.6.3): 멈춰 있을 때만 손떨림을 막는다. 회전 속도(요·피치 합친 크기)가 kDeadzoneDps를 넘으면 움직이기 시작하고,
// 그때부터는 아무것도 깎지 않고 다 보낸다. kDeadzoneDps 아래가 kStillMs 이어지면 다시 멈춤.
// (0.6.2까지는 축마다 늘 1°/s를 빼서, 느리게 돌아오는 움직임이 더 많이 깎여 가운데가 어긋났다)
constexpr float kDeadzoneDps = 1.0f;         ///< 멈춤 → 움직임 시작 문턱 (°/s)
constexpr uint32_t kStillMs = 200;           ///< 문턱 아래가 이만큼 이어지면 다시 멈춤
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
constexpr uint32_t kRestMs = 800;            ///< 이만큼 이어지면 가만히 있음 → 아무것도 보내지 않음
constexpr float kBiasBlend = 0.01f;          ///< 바이어스를 배울 때 샘플마다 따라가는 비율
// 0.7.1: 손에 들고 천천히 돌리는 것을 바이어스로 배워(0.01 → 0.38°/s) 좌우가 1분에 20°쯤 흘렀다.
// 바이어스는 남은 회전이 이보다 작고(책상 위처럼 정말 가만히) 그 상태가 kBiasLearnMs 이어질 때만 배운다.
constexpr float kBiasLearnDps = 0.4f;
constexpr uint32_t kBiasLearnMs = 2000;

// ── 각도 = 위치 (0.7.0) ───────────────────────────────────────
// 앞(롤) 축이 가리키는 방향의 요·피치로 커서 위치를 정한다. 피치는 중력 기준 절대 각도, 요는 위 축 둘레 회전을 적분
// (나침반이 없어 화면 3으로 기준을 다시 잡는다). 주 모니터 위에서는 절대 좌표 리포트로, 다른 모니터 쪽과 드래그는
// 이동량(상대 리포트)으로 보낸다. 1° = SPEED 단계 픽셀(kBaseGainPxPerDeg…) × SCALE(맥 픽셀).
constexpr float kAimMinCutoffHz = 1.0f;   ///< 1€ 필터: 멈춰 있을 때 차단 주파수 (작을수록 떨림이 줄고 느려진다)
constexpr float kAimBeta = 0.02f;         ///< 1€ 필터: 빠를수록 차단 주파수를 올리는 정도 (클수록 빠른 움직임이 덜 늦다)
constexpr float kAimDCutoffHz = 1.0f;     ///< 1€ 필터: 속도 추정 차단 주파수
constexpr uint32_t kAimLogMs = 500;       ///< [AIM] 로그 간격 (바뀌었을 때만)
constexpr int kMaxReportsPerTick = 2;     ///< 10ms마다 보내는 이동량 보고 수

// ── 모니터 ─────────────────────────────────────────────────────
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
// 배율 (0.6.4): 맥은 가속을 꺼도 "이동 속도" 설정만큼 이동 1카운트를 1픽셀보다 크게(또는 작게) 옮긴다.
// 다른 모니터 쪽·드래그 이동량과 각도 → 픽셀 게인에 쓴다.
// 설정 SCALE → MEAS로 잰다: 주 모니터 맨 위에 붙인 뒤(넘어가도 됨) 천천히 내려 맨 아래에 닿을 때까지 보낸 카운트.
constexpr float kScaleDefault = 1.0f;   ///< 픽셀/카운트
constexpr float kScaleMin = 0.3f, kScaleMax = 5.0f;   ///< 잰 값이 이 밖이면 실패로 본다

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
constexpr uint32_t kCalWarnMs = 5000;   ///< 켤 때 흔들려 못 맞췄으면 화면 4에 이만큼 알린다

// ── 설정 범위 ──────────────────────────────────────────────────
constexpr uint8_t kSpeedMin = 1, kSpeedMax = 20, kSpeedDefault = 5;
constexpr uint8_t kAccelDefault = 0;   ///< OFF

}  // namespace am

#endif
