// worynim@gmail.com
/**
 * @file instruments.cpp
 * @brief 악기 프리셋 표와 줄 판정 구현
 */
#include "instruments.h"

#include <math.h>

#include "note_math.h"

namespace tt {

// MIDI: E1 28, A1 33, D2 38, G2 43, E2 40, A2 45, D3 50, G3 55, B3 59, E4 64,
//       C4 60, E4 64, G4 67, A4 69, D4 62, E5 76
static const Instrument kInstruments[(int)Preset::Count] = {
    {"CHROMATIC", 0, {0, 0, 0, 0, 0, 0}},
    {"GUITAR", 6, {64, 59, 55, 50, 45, 40}},   // 1 E4, 2 B3, 3 G3, 4 D3, 5 A2, 6 E2
    {"BASS", 4, {43, 38, 33, 28, 0, 0}},       // 1 G2, 2 D2, 3 A1, 4 E1
    {"UKULELE", 4, {69, 64, 60, 67, 0, 0}},    // 1 A4, 2 E4, 3 C4, 4 G4 (하이 G)
    {"VIOLIN", 4, {76, 69, 62, 55, 0, 0}},     // 1 E5, 2 A4, 3 D4, 4 G3
};

static const char* const kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

const Instrument& instrument(Preset p) {
    int i = (int)p;
    if (i < 0 || i >= (int)Preset::Count) i = 0;
    return kInstruments[i];
}

Preset nextPreset(Preset p) {
    int i = (int)p + 1;
    if (i >= (int)Preset::Count) i = 0;
    return (Preset)i;
}

const char* noteName(int midi) { return kNames[((midi % 12) + 12) % 12]; }

int noteOctave(int midi) { return (midi >= 0) ? midi / 12 - 1 : (midi - 11) / 12 - 1; }

StringMatch matchString(Preset p, float freqHz, float a4Hz) {
    StringMatch m;
    if (!(freqHz > 0.0f)) return m;
    const float mf = midiFloat(freqHz, a4Hz);
    const Instrument& ins = instrument(p);
    if (ins.stringCount == 0) {
        int r = (int)lroundf(mf);
        m.midi = r;
        m.cents = (mf - (float)r) * 100.0f;
        return m;
    }
    float best = 1e9f;
    for (int i = 0; i < ins.stringCount; i++) {
        float d = fabsf(mf - (float)ins.midi[i]);
        if (d < best) {
            best = d;
            m.index = i;
        }
    }
    m.stringNo = m.index + 1;
    m.midi = ins.midi[m.index];
    m.cents = (mf - (float)m.midi) * 100.0f;
    return m;
}

}  // namespace tt
