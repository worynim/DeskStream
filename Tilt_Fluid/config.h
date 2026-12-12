// worynim@gmail.com
/**
 * @file config.h
 * @brief Tilt_Fluid 전용 상수 (수조 크기·알갱이 수·모드별 물리·센서)
 * @details Arduino에 의존하지 않는다 — 호스트 테스트(test/)도 같은 값을 쓴다.
 *          보드 공통 값(핀·화면 수)은 DeskStreamCore의 ds_board.h에 있다.
 *          위치·속도는 Q8 고정소수(256 = 1px)로 다룬다 (ESP32-C3는 FPU가 없다).
 */
#ifndef TILT_FLUID_CONFIG_H
#define TILT_FLUID_CONFIG_H

#include <stdint.h>

#define TILT_FLUID_VERSION "0.4.1"

namespace tf {

constexpr uint8_t kBrightness = 10;     ///< OLED 대비(0~255). 번인을 줄이려고 낮게 둔다

// ── 수조 (화면 4개 + 화면 사이 틈 3개 = 584x64) ─────────────────
// 화면 사이에는 베젤 때문에 약 4mm 틈이 있다. 0.96" SSD1306 픽셀 간격이 약 0.17mm라 4mm ≈ 24px.
// 이 폭의 "보이지 않는 칸"을 수조에 넣어, 알갱이가 틈을 지나는 동안 실제 거리만큼 사라졌다가 나타나게 한다.
constexpr int kScreenW = 128;
constexpr int kScreenH = 64;
constexpr int kBezelGapPx = 24;
constexpr int kScreenPitch = kScreenW + kBezelGapPx;      ///< 한 화면 + 틈
constexpr int kWorldW = kScreenPitch * 3 + kScreenW;      ///< 584
constexpr int kWorldH = kScreenH;                         ///< 64

// ── 알갱이 수 (버튼으로 순환, 기본 1000) ───────────────────────
constexpr int kMaxParticles = 3000;
constexpr int kCountLevels[] = {500, 1000, 2000, 3000};
constexpr int kNumCountLevels = sizeof(kCountLevels) / sizeof(kCountLevels[0]);
constexpr uint8_t kDefaultCountLevel = 1;

// ── 시간 ───────────────────────────────────────────────────────
constexpr uint32_t kFrameMs = 25;       ///< 화면 40fps 목표 (전송이 느리면 그만큼 느려진다)

// ── 모드별 물리 (단계마다 적용) ─────────────────────────────────
constexpr int kSlideMinG = 20;          ///< 화면 평면 중력이 이보다 작으면(Q8 g, 약 0.08g ≈ 4.5°) 미끄러지기를 하지 않는다

enum class Mode : uint8_t { Water = 0, Sand = 1, Honey = 2, Count = 3 };

struct ModeParams {
    const char* name;
    int16_t gravity;    ///< 1g일 때 가속 (Q8 px/단계²). 프레임당 4단계에서 256 = 25600px/s² ≈ 실제 중력의 0.44배 (0.17mm/px)
    uint8_t keep;       ///< 단계마다 남는 속도 비율 (/256). 작을수록 끈적하다
    int16_t maxV;       ///< 최대 속력 (Q8 px/단계). 256을 넘으면 1px씩 나눠 옮긴다
    uint8_t bounce;     ///< 부딪힐 때 튕기는 비율 (/256)
    uint8_t diagPct;    ///< 아래가 막혔을 때 비스듬히 아래로 미끄러질 확률 (%) — 모래 더미 경사
    uint8_t sidePct;    ///< 그것도 막혔을 때 옆으로 퍼질 확률 (%) — 물이 수평을 맞춘다
    uint8_t spread;     ///< 옆으로 퍼질 때 한 단계에 최대 몇 칸까지 가는가 (크면 순간이동처럼 보인다)
    int16_t slideV;     ///< 미끄러진 방향으로 주는 속력 (Q8) — 물이 흐르는 기세
    uint8_t noise;      ///< 단계마다 속도에 더하는 무작위 흔들림 (±, Q8)
    uint8_t flip;       ///< FLIP 격자 비율 (/256, 0 = 격자 안 씀). 쓰면 미끄러지기·흔들림 대신 압력으로 흐른다
    uint8_t steps;      ///< 프레임(25ms)마다 물리 단계 수. 바꾸면 gravity를 (4/steps)²배로 맞춰 같은 낙하 속도를 유지한다
};

constexpr ModeParams kModes[(int)Mode::Count] = {
    {"WATER", 1024, 254, 4096, 0, 0, 0, 0, 0, 0, 230, 2},
    {"SAND", 256, 250, 2048, 16, 50, 0, 0, 0, 4, 0, 4},
    {"HONEY", 64, 220, 96, 0, 25, 15, 1, 16, 1, 0, 4},
};

constexpr int kFlipIters = 20;          ///< 물 격자 압력 풀기 반복 수
constexpr int kCalmSteps = 120;         ///< 물: 기울기가 이만큼(단계, 2단계/프레임이라 1.5초) 그대로면 감쇠를 kCalmKeep으로 키운다
constexpr int kCalmKeep = 224;          ///< 그때 단계마다 남는 속도 비율 (/256)
constexpr int kFlipStillV = 64;         ///< 물: 두 축 속도가 모두 이보다 작으면(Q8 px/단계) 멈춘다 — 고인 물 잔떨림 제거
constexpr int kFlipRestDensity = 16;    ///< 칸(4x4px)에 이보다 많으면(겹침) 밀어낸다. 성기면 끌어모은다(flip.cpp kFillBelow). 0 = 둘 다 끔

// ── 센서 (MPU-6050, ±2g → 16384 LSB/g) ─────────────────────────
// 화면 평면 위의 중력 성분만 쓴다. 보드를 세우면 아래로 1g, 눕히면 기울인 만큼만 흐른다.
// 수조 x(오른쪽+)·y(아래+)에 센서의 어느 축을 어떤 부호로 쓸지 — 실기에서 확인해 맞춘다.
constexpr uint8_t kMpuAddr = 0x68;
constexpr uint32_t kMpuI2cHz = 400000;  ///< MPU-6050 정격 최대. 화면(1.1MHz)과 같은 버스여도 장치마다 속도를 따로 쓴다
constexpr int kAccelOneG = 16384;
constexpr uint8_t kWorldXAxis = 0;      ///< 0=ax, 1=ay, 2=az
constexpr int8_t kWorldXSign = -1;   ///< 실기: 처음 +1에서 기운 반대로 흘러 뒤집음
constexpr uint8_t kWorldYAxis = 1;
constexpr int8_t kWorldYSign = -1;
constexpr uint8_t kAccelSmoothShift = 2;   ///< 저역 통과 (새 값 1/4씩 반영)
constexpr int kAccelDeadband = 4;          ///< 걸러진 기울기가 이만큼(Q8 g, 약 0.9°) 넘게 바뀔 때만 반영 — 센서 잡음이 물을 계속 흔들지 않게
constexpr int kCalibReads = 32;            ///< 보정 때 평균 낼 읽기 수

// ── 데모 (MPU-6050이 없을 때) ───────────────────────────────────
// 센서가 없으면 가상 중력을 x·y 모든 방향으로 무작위로 바꿔 물을 출렁이게 한다:
// 무작위 시간마다 새 방향(0~360°)과 세기(kDemoMinG~1g)를 고르고, 지금 중력을 그쪽으로 부드럽게 따라가게 한다.
constexpr float kDemoMinG = 0.5f;          ///< 무작위 중력 세기 (최소, g)
constexpr uint32_t kDemoHoldMinMs = 1000;  ///< 목표를 바꾸는 간격 (최소)
constexpr uint32_t kDemoHoldMaxMs = 5000;  ///< 목표를 바꾸는 간격 (최대)
constexpr float kDemoFollow = 0.08f;       ///< 프레임마다 목표로 다가가는 비율 (클수록 급하게 바뀐다)

}  // namespace tf

#endif
