// worynim@gmail.com
/**
 * @file note_math.cpp
 * @brief 주파수 → 음이름·센트 변환 구현
 */
#include "note_math.h"
#include <math.h>

namespace tt {

static const char* const kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

float midiFloat(float freqHz, float a4Hz) {
    return 69.0f + 12.0f * log2f(freqHz / a4Hz);
}

float freqFromMidi(int midi, float a4Hz) {
    return a4Hz * powf(2.0f, (midi - 69) / 12.0f);
}

NoteInfo noteFromFreq(float freqHz, float a4Hz) {
    NoteInfo n;
    if (!(freqHz > 0.0f) || !(a4Hz > 0.0f)) return n;
    float m = midiFloat(freqHz, a4Hz);
    int r = (int)lroundf(m);
    n.midi = r;
    n.cents = (m - (float)r) * 100.0f;
    int pc = ((r % 12) + 12) % 12;
    n.name = kNames[pc];
    n.octave = r / 12 - 1;
    if (r < 0 && r % 12 != 0) n.octave -= 1;
    return n;
}

}  // namespace tt
