// worynim@gmail.com
/**
 * @file config.h
 * @brief Morse_Trainer 전용 상수 (키 타이밍·속도 범위·소리·연습·단어 맞추기)
 * @details Arduino에 의존하지 않는다 — 호스트 테스트(test/)도 같은 값을 쓴다.
 *          보드 공통 값(핀·화면 수)은 DeskStreamCore의 ds_board.h에 있다.
 *          시간은 모두 ms. 모스 한 "단위"(점 길이) = 1200 / WPM ms.
 */
#ifndef MORSE_TRAINER_CONFIG_H
#define MORSE_TRAINER_CONFIG_H

#include <stdint.h>

#define MORSE_TRAINER_VERSION "0.5.0"

namespace mt {

constexpr uint8_t kBrightness = 10;     ///< OLED 대비(0~255). 번인을 줄이려고 낮게 둔다

// ── 속도 ───────────────────────────────────────────────────────
constexpr uint8_t kMinWpm = 5;          ///< 점 240ms
constexpr uint8_t kMaxWpm = 40;         ///< 점 30ms
constexpr uint8_t kDefaultWpm = 12;     ///< 점 100ms — 처음 켰을 때 자동 맞춤의 출발점
constexpr uint16_t kMinDotMs = 1200 / kMaxWpm;
constexpr uint16_t kMaxDotMs = 1200 / kMinWpm;

// ── 키 판정 ────────────────────────────────────────────────────
constexpr uint16_t kDebounceMs = 5;     ///< 키 접점이 이만큼 안정돼야 눌림/놓임으로 친다 (양쪽 같아 길이는 그대로)
constexpr uint16_t kMinPressMs = 12;    ///< 이보다 짧은 누름은 잡음으로 버린다
/** 자동 맞춤: 새 길이를 1/kAdaptDiv씩 평균에 반영 (4 → 최근 몇 번 위주) */
constexpr int kAdaptDiv = 4;
/** 글자 끝: 점 길이 × kCharGapX10 / 10 쉬면 (정석은 3단위, 경계는 2단위. 초보 여유로 2.5) */
constexpr int kCharGapX10 = 25;
/** 단어 띄어쓰기: 점 길이 × kWordGapX10 / 10 쉬면 (정석 7단위) */
constexpr int kWordGapX10 = 50;
/** 점을 이만큼 이어 치면 정정 부호(HH, ........) — 한 글자 지운다 */
constexpr int kErrorDots = 8;
/** 한 글자 최대 점·선 수 (넘으면 그 글자는 버린다) */
constexpr int kMaxElements = 9;

// ── 소리 ───────────────────────────────────────────────────────
constexpr uint16_t kToneStepHz = 10;    ///< 설정값 × 10 = Hz
constexpr uint8_t kMinTone = 40;        ///< 400Hz
constexpr uint8_t kMaxTone = 120;       ///< 1200Hz
constexpr uint8_t kDefaultTone = 70;    ///< 700Hz — 무전기 연습음으로 흔한 높이

// ── 연습 ───────────────────────────────────────────────────────
/** Koch 순서 (LCWO). 레벨 n = 앞 n글자 */
constexpr const char* kKochOrder = "KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X";
constexpr uint8_t kMinLevel = 2;
constexpr uint8_t kMaxLevel = 41;
constexpr uint8_t kDefaultLevel = 2;
constexpr uint8_t kMaxWeight = 9;       ///< 틀린 글자 가중치 상한 (기본 1)
constexpr uint8_t kMissWeight = 3;      ///< 틀리면 가중치 +3
constexpr uint32_t kNextDelayMs = 700;  ///< 맞힌 뒤 다음 문제까지
constexpr uint8_t kLevelWindow = 20;    ///< 레벨 자동 올리기: 지금 레벨의 최근 답 수 (32 이하)
constexpr uint8_t kLevelUpPct = 90;     ///< 그중 이만큼(%) 맞히면 레벨 +1
constexpr uint32_t kLevelUpShowMs = 1500;   ///< "LEVEL UP!" 표시 시간

// ── 단어 맞추기 ────────────────────────────────────────────────
constexpr uint8_t kWordLevels = 5;      ///< 단어 난이도 1~5 (word_list.h)
constexpr uint8_t kDefaultWordLevel = 1;
constexpr uint8_t kWordWindow = 10;     ///< 레벨 자동 올리기: 지금 레벨의 최근 단어 수 (32 이하)
constexpr uint8_t kWordUpPct = 80;      ///< 그중 이만큼(%) 실수 없이 맞히면 레벨 +1
constexpr uint32_t kWordNextDelayMs = 800;   ///< 단어를 다 친 뒤 다음 단어까지

// ── 화면 ───────────────────────────────────────────────────────
constexpr int kTextCols = 14;           ///< 9x15 글꼴 한 줄 글자 수
constexpr int kTextLinesPerScreen = 3;
constexpr int kTextLines = kTextLinesPerScreen * 2;   ///< 화면 1·2

}  // namespace mt

#endif
