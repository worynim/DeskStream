// worynim@gmail.com
/**
 * @file config.h
 * @brief Tilt_Level 전용 상수 (화면 배치·기포·필터·보정·센서·DMP)
 * @details Arduino에 의존하지 않는다 — 호스트 테스트(test/)도 같은 값을 쓴다.
 *          보드 공통 값(핀·화면 수)은 DeskStreamCore의 ds_board.h에 있다.
 */
#ifndef TILT_LEVEL_CONFIG_H
#define TILT_LEVEL_CONFIG_H

#include <stdint.h>

#define TILT_LEVEL_VERSION "0.4.0"

namespace tl {

constexpr uint8_t kBrightness = 10;     ///< OLED 대비(0~255). 번인을 줄이려고 낮게 둔다

// ── 화면 (화면 4개 + 화면 사이 틈 3개 = 584x64) ─────────────────
// 화면 사이 베젤 틈 약 4mm ≈ 24px. 막대 기포는 이 보이지 않는 칸을 지나는 동안 실제 거리만큼 가려진다.
constexpr int kScreenW = 128;
constexpr int kScreenH = 64;
constexpr int kBezelGapPx = 24;
constexpr int kScreenPitch = kScreenW + kBezelGapPx;      ///< 한 화면 + 틈
constexpr int kWorldW = kScreenPitch * 3 + kScreenW;      ///< 584
constexpr int kWorldCenterX = kWorldW / 2;                ///< 292 — 화면 2와 3 사이 틈 한가운데

// ── 시간 ───────────────────────────────────────────────────────
constexpr uint32_t kFrameMs = 25;       ///< 40fps
constexpr uint32_t kHintMs = 1500;      ///< 화면 4 짧게 누름 → 보정 안내 표시 시간
constexpr float kFrameHz = 1000.0f / kFrameMs;

// ── 막대 수평계 (보드를 세웠을 때) ─────────────────────────────
constexpr int kTubeTop = 20;            ///< 유리관 위 선 y
constexpr int kTubeBottom = 44;         ///< 유리관 아래 선 y
constexpr int kBubbleHalfW = 24;        ///< 기포 반폭 (px). 수평이면 기포 양 끝이 기준선에 맞는다
constexpr int kBubbleHalfH = 9;         ///< 기포 반높이
constexpr float kTubeMaxOffset = 262;   ///< 기포 중심이 움직이는 최대 거리 (px, 관 끝에서 기포가 멈추는 곳)
constexpr float kTubeScaleDeg = 4.0f;   ///< 기포 이동 = max·tanh(각도/scale). 0.1° ≈ 6.5px, 1° ≈ 64px, 5° ≈ 222px
constexpr float kTickDeg[] = {0.5f, 1.0f, 2.0f, 5.0f};    ///< 눈금 각도
constexpr int kNumTicks = sizeof(kTickDeg) / sizeof(kTickDeg[0]);

// ── 원형 수평계 (책상에 눕혔을 때, 화면 2) ─────────────────────
constexpr int kEyeCx = 64;
constexpr int kEyeCy = 32;
constexpr int kEyeRadius = 31;          ///< 바깥 원
constexpr int kEyeInner = 10;           ///< 가운데 원 (기포가 이 안에 들면 수평)
constexpr int kEyeBubbleR = 7;          ///< 기포 반지름
constexpr float kEyeMaxOffset = 23;     ///< 기포 중심 최대 이동 (px)
constexpr float kEyeScaleDeg = 4.0f;

// ── 기포 관성 (스프링·감쇠, 프레임마다) ────────────────────────
constexpr float kSpringK = 0.10f;       ///< 목표 쪽으로 당기는 세기
constexpr float kSpringDamp = 0.38f;    ///< 속도 감쇠 (0~1). 크면 출렁임 없이 따라간다

// ── 기울기 필터 (가속도, g 단위) — 시작 직후·DMP가 없을 때 쓴다 ──
// 차이가 크면(움직이는 중) 빨리, 작으면(가만히) 천천히 따라간다 — 움직일 땐 바로 반응하고 멈추면 숫자가 떨리지 않게.
constexpr float kFilterFastDiff = 0.03f;   ///< 이보다 크면(약 1.7°) 빠른 비율
constexpr float kFilterMidDiff = 0.008f;   ///< 이보다 크면(약 0.5°) 중간 비율
constexpr float kFilterFast = 0.35f;
constexpr float kFilterMid = 0.12f;
constexpr float kFilterSlow = 0.04f;       ///< 40fps에서 시정수 약 0.6초
constexpr float kShowHysteresisDeg = 0.03f;   ///< 표시 숫자는 반올림 경계(±0.05°)를 이만큼 더 넘어야 바꾼다 (0.1° 자리 떨림 방지)

// ── 자세 판단 (화면 평면이 수평에서 얼마나 세워졌나, 도) ──────
constexpr float kFlatEnterDeg = 30.0f;  ///< 세운 상태에서 이보다 눕히면 원형 수평계
constexpr float kUprightEnterDeg = 40.0f;   ///< 눕힌 상태에서 이보다 세우면 막대 수평계

// ── HOLD·기준 0: 버튼을 누르기 직전 값을 쓴다 (누르는 손이 기기를 흔들므로) ──
constexpr int kHistoryFrames = 24;
constexpr int kLookbackFrames = 16;     ///< 0.4초 전 (짧게 누름은 놓을 때 판정된다)

// ── 보정 (180° 돌려 두 번 재기) ─────────────────────────────────
constexpr uint32_t kCalSettleMs = 1500;     ///< 누른 뒤 흔들림이 가라앉기를 기다리는 시간
constexpr int kCalSamples = 48;             ///< 프레임마다 1회, 약 1.2초
constexpr int kCalMoveLsb = 300;            ///< 기다리는 동안 프레임 사이 변화가 이보다 크면(약 1°) 다시 기다린다
constexpr int kCalMaxRangeLsb = 400;        ///< 재는 동안 축별 최대-최소가 이보다 크면 다시 잰다
constexpr int kCalMaxBiasLsb = 2500;        ///< 이보다 큰 보정값(약 9°)은 거부 — 돌리지 않았거나 다른 면

// ── 센서 (MPU-6050, ±2g → 16384 LSB/g) ─────────────────────────
// 월드 축: x = 화면 오른쪽+, y = 화면 아래+ (세웠을 때 땅 쪽), z = 화면에서 나오는 쪽. Tilt_Fluid 실기에서 맞춘 값과 같다.
constexpr uint8_t kMpuAddr = 0x68;
constexpr uint32_t kMpuI2cHz = 400000;
constexpr int kAccelOneG = 16384;
constexpr uint8_t kWorldXAxis = 0;      ///< 0=ax, 1=ay, 2=az
constexpr int8_t kWorldXSign = -1;
constexpr uint8_t kWorldYAxis = 1;
constexpr int8_t kWorldYSign = -1;
constexpr uint8_t kWorldZAxis = 2;
constexpr int8_t kWorldZSign = 1;       ///< 자세 판단·앞뒤 기울기에만 쓴다 (부호는 앞뒤 표시 방향만 바꾼다)

// ── DMP (칩 안에서 자이로·가속도를 합친 자세) ──────────────────
constexpr uint8_t kDmpRateDiv = 3;          ///< DMP 출력 = 200Hz / (1 + 3) = 50Hz (40fps 화면에 충분, 버스 시간 절약)
constexpr uint32_t kDmpStaleMs = 500;       ///< 이 시간 넘게 새 패킷이 없으면 가속도 필터 값을 쓴다

constexpr float kWakeDeg = 1.0f;            ///< 기울기가 이보다 많이 바뀌면 활동으로 친다 (5분 동안 없으면 화면을 끈다)

// 시작할 때 자이로 바이어스 재기 (가만히 둔 채)
constexpr int kGyroCalSamples = 100;        ///< 10ms마다, 약 1초
constexpr uint32_t kGyroCalIntervalMs = 10;
constexpr int kGyroCalMaxRangeLsb = 100;    ///< 축별 최대-최소가 이보다 크면(약 3°/s, ±1000°/s 기준) 흔들렸다 — 다시 잰다
constexpr int kGyroCalTries = 3;            ///< 다 흔들리면 가장 덜 흔들린 시도를 쓴다 (DMP가 천천히 스스로도 맞춘다)

// 시작 전환: DMP는 평평한 자세에서 출발해 세운 자세까지 5~6초 걸린다. 그동안은 가속도 필터 값을 보여 준다.
constexpr float kSwitchAgreeDeg = 0.5f;     ///< 두 중력 방향 차이가 이보다 작게
constexpr uint32_t kSwitchHoldMs = 500;     ///< 이만큼 이어지면 DMP로 바꾼다
constexpr uint32_t kSwitchMaxMs = 8000;     ///< 늦어도 이때는 바꾼다 (움직이는 중이면 맞을 때를 기다릴 수 없다)
constexpr uint32_t kSwitchFadeMs = 500;     ///< 바꿀 때 두 값을 섞어 넘어가는 시간

}  // namespace tl

#endif
