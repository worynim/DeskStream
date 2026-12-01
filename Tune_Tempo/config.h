// worynim@gmail.com
/**
 * @file config.h
 * @brief Tune & Tempo 프로젝트 전용 상수 (보드 공통 핀은 ds_board.h)
 */
#pragma once

#define TT_VERSION "0.1.5"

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
#define TT_YIN_WINDOW       1446    // 적분 1024 + 최대 τ 422(38Hz, 베이스 E1 41Hz)
#define TT_YIN_HOP          512     // 32ms마다 한 번 추정
#define TT_YIN_MIN_HZ       38.0f
#define TT_YIN_MAX_HZ       1300.0f
#define TT_YIN_THRESHOLD    0.15f

// ── 측정 ─────────────────────────────────────────────────────
#define TT_FS_WARMUP_MS     2000    // fs 실측을 믿기 시작하는 시간
#define TT_NOISE_CAL_MS     3000    // BTN2 길게: 잡음 측정 길이
#define TT_CLIP_LOW         8       // 이 값 이하/이상인 원시 ADC 값을 클리핑으로 센다
#define TT_CLIP_HIGH        4087
#define TT_LOG_EVERY_HOPS   4       // 시리얼 로그 간격 (4 = 약 8줄/초, 0 = 끔)
#define TT_DISPLAY_MS       80      // 튜너 화면 갱신 간격
#define TT_METRO_DISPLAY_MS 50      // 메트로놈 화면 갱신 간격 (33ms는 화면 전송이 길어 ADC 버퍼가 넘쳤다)

// ── 튜너 ─────────────────────────────────────────────────────
#define TT_REF_MS           2000    // 기준음 길이
#define TT_REF_MIN_HZ       30.0f   // 기준음은 실제 음높이 그대로 (0.1.1까지 250Hz 아래만 줄마다 올려 순서가 뒤집혔다)
#define TT_IN_TUNE_CENTS    3.0f    // 이 안이면 "맞음"
#define TT_CENTS_EMA        0.35f   // 센트 표시 평활 (새 값 비중)
#define TT_HOLD_MS          1200    // 소리가 멈춘 뒤 마지막 음을 흐리게 보여 주는 시간
#define TT_CLICK_BLANK_MS   150     // 클릭 뒤 분석을 쉬는 시간 (창 90ms + 여유)

// ── 메트로놈 ─────────────────────────────────────────────────
#define TT_LED_PIN          8       // SuperMini 보드 LED (LOW = 켜짐)
#define TT_LED_MS           30
#define TT_FLASH_MS         80      // 무음 모드 강박 화면 반전
#define TT_REPEAT_DELAY_MS  400     // BPM 버튼 누르고 있으면 반복 시작
#define TT_REPEAT_MS        70

// ── 설정 기본값 ──────────────────────────────────────────────
#define TT_A4_MIN           430
#define TT_A4_MAX           450
