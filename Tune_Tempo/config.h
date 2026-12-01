// worynim@gmail.com
/**
 * @file config.h
 * @brief Tune & Tempo 프로젝트 전용 상수 (보드 공통 핀은 ds_board.h)
 */
#pragma once

#define TT_VERSION "0.0.2-p0"

// ── 오디오 입력 ─────────────────────────────────────────────
// ADC를 32kHz로 받아 FIR 저역 통과(2kHz) 후 16kHz로 솎아낸다.
// 8kHz로 바로 받으면 1kHz 이상에서 센트 오차가 10을 넘고, 마이크 신호의 4kHz 이상 성분이 접혀 들어온다.
#define TT_ADC_FS_HZ        32000
#define TT_ADC_FRAME        256     // DMA 한 번에 읽는 샘플 수 (8ms)
#define TT_DECIM            2
#define TT_FIR_TAPS         63
#define TT_FIR_CUTOFF_HZ    2000.0f
#define TT_FS_HZ            (TT_ADC_FS_HZ / TT_DECIM)   // 분석 속도 16kHz (명목값)

// ── 음높이 검출 (YIN) ────────────────────────────────────────
#define TT_YIN_WINDOW       1344    // 적분 1024 + 최대 τ 320(50Hz)
#define TT_YIN_HOP          512     // 32ms마다 한 번 추정
#define TT_YIN_MIN_HZ       50.0f
#define TT_YIN_MAX_HZ       1300.0f
#define TT_YIN_THRESHOLD    0.15f

// ── 측정 ─────────────────────────────────────────────────────
#define TT_FS_WARMUP_MS     2000    // fs 실측을 믿기 시작하는 시간
#define TT_NOISE_CAL_MS     3000    // BTN2 잡음 측정 길이
#define TT_CLIP_LOW         8       // 이 값 이하/이상인 원시 ADC 값을 클리핑으로 센다
#define TT_CLIP_HIGH        4087
#define TT_LOG_EVERY_HOPS   2       // 시리얼 로그 간격 (2 = 약 16줄/초)
#define TT_DISPLAY_MS       100     // 화면 갱신 간격

// ── 부저 시험 ───────────────────────────────────────────────
#define TT_REF_HZ           440
#define TT_REF_MS           1500
