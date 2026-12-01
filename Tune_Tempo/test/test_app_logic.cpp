// worynim@gmail.com
/**
 * @file test_app_logic.cpp
 * @brief instruments · metronome 호스트 단위 테스트
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "instruments.h"
#include "metronome.h"
#include "note_math.h"

static int fails = 0, checks = 0;
#define CHECK(cond)                                                \
    do {                                                           \
        checks++;                                                  \
        if (!(cond)) {                                             \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            fails++;                                               \
        }                                                          \
    } while (0)

static float hz(int midi, float cents = 0) { return tt::freqFromMidi(midi) * powf(2.0f, cents / 1200.0f); }

static void testGuitar() {
    using tt::Preset;
    // 6줄 그대로 → 줄 번호·0센트
    const int midis[6] = {40, 45, 50, 55, 59, 64};
    const int nos[6] = {6, 5, 4, 3, 2, 1};
    for (int i = 0; i < 6; i++) {
        tt::StringMatch m = tt::matchString(Preset::Guitar, hz(midis[i]), 440.0f);
        CHECK(m.stringNo == nos[i] && m.midi == midis[i] && fabsf(m.cents) < 0.1f);
    }
    // A줄을 반음 아래로 풀어 놓았어도 5번 줄, -100센트
    tt::StringMatch m = tt::matchString(Preset::Guitar, hz(44), 440.0f);
    CHECK(m.stringNo == 5 && fabsf(m.cents + 100.0f) < 0.1f);
    // G3(55)와 B3(59) 사이: 57(가운데)보다 낮으면 3번, 높으면 2번
    CHECK(tt::matchString(Preset::Guitar, hz(56, 90), 440.0f).stringNo == 3);
    CHECK(tt::matchString(Preset::Guitar, hz(57, 10), 440.0f).stringNo == 2);
    CHECK(strcmp(tt::instrument(Preset::Guitar).name, "GUITAR") == 0);
}

static void testUkulele() {
    using tt::Preset;
    // 하이 G: 4번 G4가 3번 C4보다 높다
    struct { int midi, no; } cs[] = {{67, 4}, {60, 3}, {64, 2}, {69, 1}};
    for (auto c : cs) {
        tt::StringMatch m = tt::matchString(Preset::Ukulele, hz(c.midi, 12), 440.0f);
        CHECK(m.stringNo == c.no && fabsf(m.cents - 12.0f) < 0.1f);
    }
    // A4=442 기준이면 440Hz A줄은 약 -7.8센트
    tt::StringMatch m = tt::matchString(Preset::Ukulele, 440.0f, 442.0f);
    CHECK(m.stringNo == 1 && fabsf(m.cents + 7.85f) < 0.1f);
}

static void testBassViolinChromatic() {
    using tt::Preset;
    CHECK(tt::matchString(Preset::Bass, 41.2f, 440.0f).stringNo == 4);
    CHECK(tt::matchString(Preset::Bass, 98.0f, 440.0f).stringNo == 1);
    CHECK(tt::matchString(Preset::Violin, 196.0f, 440.0f).stringNo == 4);
    CHECK(tt::matchString(Preset::Violin, 659.3f, 440.0f).stringNo == 1);
    tt::StringMatch m = tt::matchString(Preset::Chromatic, hz(61, 20), 440.0f);
    CHECK(m.stringNo == 0 && m.midi == 61 && fabsf(m.cents - 20.0f) < 0.1f);
    CHECK(strcmp(tt::noteName(61), "C#") == 0 && tt::noteOctave(61) == 4);
    CHECK(tt::noteOctave(28) == 1 && strcmp(tt::noteName(28), "E") == 0);
    CHECK(tt::nextPreset(Preset::Violin) == Preset::Chromatic);
    CHECK(tt::matchString(Preset::Guitar, 0.0f, 440.0f).stringNo == 0);
}

static void testMetronomeTiming() {
    tt::Metronome m;
    m.setBpm(120);
    m.setMeter(tt::Meter::M4_4);
    m.start(1000);
    // 10분 = 1200박: 마지막 박이 정확히 1000 + 1199 × 500000
    tt::Beat b;
    int strong = 0;
    for (int i = 0; i < 1200; i++) {
        b = m.advance();
        if (b.accent == tt::Accent::Strong) strong++;
    }
    CHECK(b.atUs == 1000 + 1199LL * 500000);
    CHECK(strong == 300);
    // 100 BPM = 600000us, 정수로 안 나눠떨어지는 BPM도 누적 오차 없이 k × 간격
    tt::Metronome n;
    n.setBpm(97);
    n.start(0);
    for (int i = 0; i < 970; i++) b = n.advance();
    CHECK(llabs(b.atUs - 969LL * (60000000LL / 97)) == 0);
}

static void testMetronomeBpmChange() {
    tt::Metronome m;
    m.setBpm(120);
    m.start(0);
    m.advance();                 // 0
    m.advance();                 // 500000
    CHECK(m.next().atUs == 1000000);
    m.setBpm(60);                // 이미 잡힌 1000000 박은 유지
    CHECK(m.next().atUs == 1000000);
    m.advance();
    CHECK(m.next().atUs == 2000000);
    m.setBpm(10);
    CHECK(m.bpm() == 30);
    m.setBpm(999);
    CHECK(m.bpm() == 250);
}

static void testMeters() {
    tt::Metronome m;
    m.setMeter(tt::Meter::M6_8);
    m.start(0);
    tt::Accent a[6];
    for (int i = 0; i < 6; i++) a[i] = m.advance().accent;
    CHECK(a[0] == tt::Accent::Strong && a[3] == tt::Accent::Medium && a[1] == tt::Accent::Normal);
    CHECK(m.next().index == 0);
    m.setMeter(tt::Meter::None);
    m.start(0);
    CHECK(m.advance().accent == tt::Accent::Normal && m.next().index == 0);
    CHECK(tt::nextMeter(tt::Meter::None) == tt::Meter::M2_4);
    CHECK(strcmp(tt::meterName(tt::Meter::M3_4), "3/4") == 0);
}

static void testPhase() {
    tt::Metronome m;
    m.setBpm(60);
    m.start(0);
    CHECK(m.phase(0) == 0.0f);
    m.advance();
    CHECK(fabsf(m.phase(250000) - 0.25f) < 1e-4f);
    CHECK(m.phase(5000000) == 1.0f);
}

static void testTapTempo() {
    tt::TapTempo t;
    CHECK(t.tap(0) == 0);
    CHECK(t.tap(500000) == 120);
    CHECK(t.tap(1000000) == 120);
    CHECK(t.tap(1520000) == 118);   // 평균 506667us
    // 2초 넘게 쉬면 새로 시작
    CHECK(t.tap(5000000) == 0);
    CHECK(t.tap(5750000) == 80);
    // 너무 느린/빠른 탭은 범위로 자른다
    tt::TapTempo f;
    f.tap(0);
    CHECK(f.tap(100000) == 250);
    CHECK(strcmp(tt::tempoName(120), "Allegro") == 0 && strcmp(tt::tempoName(40), "Largo") == 0);
}

int main() {
    testGuitar();
    testUkulele();
    testBassViolinChromatic();
    testMetronomeTiming();
    testMetronomeBpmChange();
    testMeters();
    testPhase();
    testTapTempo();
    printf("%s: %d/%d app logic checks passed\n", fails ? "FAILED" : "OK", checks - fails, checks);
    return fails ? 1 : 0;
}
