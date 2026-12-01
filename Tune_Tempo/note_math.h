// worynim@gmail.com
/**
 * @file note_math.h
 * @brief 주파수 → 음이름·옥타브·센트 변환 (Arduino 의존 없음)
 */
#pragma once

namespace tt {

struct NoteInfo {
    int midi = 0;          ///< 가장 가까운 MIDI 번호 (A4 = 69)
    float cents = 0.0f;    ///< 그 음에서 벗어난 정도 (-50 ~ +50)
    const char* name = ""; ///< "C", "C#", ... "B"
    int octave = 0;        ///< 과학적 음높이 표기 옥타브 (A4 → 4)
};

/** @brief f(Hz)를 가장 가까운 평균율 음으로. a4Hz = 기준 A4. f <= 0이면 midi 0. */
NoteInfo noteFromFreq(float freqHz, float a4Hz = 440.0f);

/** @brief MIDI 번호의 주파수 */
float freqFromMidi(int midi, float a4Hz = 440.0f);

/** @brief 실수 MIDI 값 (69 + 12·log2(f/A4)) */
float midiFloat(float freqHz, float a4Hz = 440.0f);

}  // namespace tt
