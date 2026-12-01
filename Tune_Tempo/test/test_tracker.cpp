// worynim@gmail.com
/**
 * @file test_tracker.cpp
 * @brief note_tracker 호스트 단위 테스트 — 실기 p0 로그에서 본 상황을 재현
 */
#include <math.h>
#include <stdio.h>

#include <initializer_list>

#include "note_tracker.h"

static int fails = 0, checks = 0;
#define CHECK(cond)                                                \
    do {                                                           \
        checks++;                                                  \
        if (!(cond)) {                                             \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            fails++;                                               \
        }                                                          \
    } while (0)

static tt::YinResult v(float f) {
    tt::YinResult r;
    r.voiced = true;
    r.freqHz = f;
    r.aperiodicity = 0.05f;
    return r;
}
static tt::YinResult unv() { return tt::YinResult(); }
static bool near(float a, float b, float cents = 5.0f) { return fabsf(1200.0f * log2f(a / b)) < cents; }

// 조용할 때(rms 13~17) 잡음이 E2·A2로 잡혀도 표시하지 않는다 (p0 첫 로그)
static void testQuietNoise() {
    tt::NoteTracker t;
    const float rms[] = {14.7f, 23.6f, 13.5f, 16.9f, 15.0f, 18.0f};
    const float f[] = {551.7f, 82.98f, 98.3f, 82.48f, 109.5f, 109.1f};
    int shown = 0;
    for (int rep = 0; rep < 20; rep++)
        for (int i = 0; i < 6; i++) shown += t.update(v(f[i]), rms[i]).active ? 1 : 0;
    CHECK(shown == 0);
}

// A2를 튕기고 잦아들 때 YIN이 A1(55Hz)을 내도 110Hz를 유지하고, 충분히 작아지면 멈춘다
static void testDecayOctaveDown() {
    tt::NoteTracker t;
    for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);   // 잡음 바닥 학습
    float rms = 125.0f;
    int wrong = 0, shown = 0, corrected = 0;
    bool stopped = false;
    for (int hop = 0; hop < 40; hop++) {
        float f = rms > 45 ? 110.7f : 55.22f;   // 약해지면 1/2
        tt::TrackOut o = t.update(v(f), rms);
        if (o.active) {
            shown++;
            if (!near(o.freqHz, 110.7f)) wrong++;
            if (o.corrected) corrected++;
        } else if (hop > 0) {
            stopped = true;
        }
        rms *= 0.92f;
    }
    CHECK(shown > 5);
    CHECK(wrong == 0);
    CHECK(corrected > 0);
    CHECK(stopped);
}

// E4가 C2(1/5), B3가 B1(1/4), G3가 C2(1/3)로 떨어지는 경우
static void testSubharmonicK() {
    struct C { float note, sub; } cs[] = {{330.47f, 66.04f}, {247.54f, 61.85f}, {195.34f, 65.34f}, {146.94f, 73.31f}};
    for (auto c : cs) {
        tt::NoteTracker t;
        for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
        t.update(v(c.note), 120.0f);
        t.update(v(c.note), 110.0f);
        int wrong = 0;
        for (int i = 0; i < 5; i++) {
            tt::TrackOut o = t.update(v(c.sub), 90.0f - i * 5);
            if (!o.active || !near(o.freqHz, c.note, 15.0f)) wrong++;
        }
        if (wrong) printf("  sub case %.1f/%.1f wrong %d\n", c.note, c.sub, wrong);
        CHECK(wrong == 0);
    }
}

// 새로 튕기면 바로 다른 음으로 바뀐다
static void testNewPluck() {
    tt::NoteTracker t;
    for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
    t.update(v(110.0f), 100.0f);
    t.update(v(110.0f), 90.0f);
    tt::TrackOut o = t.update(v(146.8f), 200.0f);   // 크기가 커짐 = 새로 튕김 → 첫 프레임은 확인 대기
    CHECK(!o.active);
    o = t.update(v(146.9f), 190.0f);
    CHECK(o.active && near(o.freqHz, 146.85f));
}

// 튕긴 첫 프레임에 직전 줄(E2)이나 1/2 값(B2)이 나와도 다음 프레임의 B3로 시작한다 (p0 2차 로그 7·8번)
static void testOnsetLeftover() {
    const float first[] = {82.61f, 123.49f, 247.4f};
    for (float f0 : first) {
        tt::NoteTracker t;
        for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
        tt::TrackOut o = t.update(v(f0), 190.0f);
        CHECK(!o.active);
        o = t.update(v(247.6f), 180.0f);
        CHECK(o.active && near(o.freqHz, 247.6f, 10.0f));
        o = t.update(v(247.5f), 170.0f);
        CHECK(o.active && near(o.freqHz, 247.5f, 10.0f));
    }
    // 관계없는 두 값이면 세 번째 프레임에서 확인
    tt::NoteTracker t;
    for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
    t.update(v(98.0f), 190.0f);
    tt::TrackOut o = t.update(v(146.8f), 185.0f);
    CHECK(!o.active);
    o = t.update(v(146.9f), 180.0f);
    CHECK(o.active && near(o.freqHz, 146.9f));
}

// 튕김 없이 한 홉만 튀는 값은 무시, 두 홉 연속이면 바꾼다 (줄을 감는 중)
static void testGlitchAndGlide() {
    tt::NoteTracker t;
    for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
    t.update(v(110.0f), 100.0f);
    t.update(v(110.0f), 98.0f);
    tt::TrackOut o = t.update(v(170.0f), 96.0f);
    CHECK(o.active && near(o.freqHz, 110.0f));
    o = t.update(v(110.2f), 95.0f);
    CHECK(near(o.freqHz, 110.1f));
    t.update(v(123.0f), 94.0f);
    o = t.update(v(123.4f), 93.0f);
    CHECK(o.active && near(o.freqHz, 123.2f, 10.0f));
}

// 메디안으로 한 번 튄 센트 값을 누른다
static void testMedian() {
    tt::NoteTracker t;
    for (int i = 0; i < 40; i++) t.update(unv(), 14.0f);
    t.update(v(110.0f), 100.0f);   // 확인 대기
    t.update(v(110.0f), 99.5f);
    t.update(v(110.1f), 99.0f);
    tt::TrackOut o = t.update(v(112.5f), 98.0f);   // +39센트 튐 (같은 음 범위)
    CHECK(near(o.freqHz, 110.05f, 2.0f));
}

// 잡음 측정(BTN2) 값을 넣으면 문턱값이 바로 바뀐다
static void testNoiseFloorSet() {
    tt::NoteTracker t;
    t.setNoiseFloor(30.0f);
    tt::TrackOut o = t.update(v(110.0f), 60.0f);   // 30 × 2.5 = 75보다 작음
    CHECK(!o.active && fabsf(o.gate - 75.0f) < 0.01f);
    o = t.update(v(110.0f), 160.0f);
    o = t.update(v(110.0f), 158.0f);
    CHECK(o.active);
}

int main() {
    testQuietNoise();
    testDecayOctaveDown();
    testSubharmonicK();
    testNewPluck();
    testOnsetLeftover();
    testGlitchAndGlide();
    testMedian();
    testNoiseFloorSet();
    printf("%s: %d/%d tracker checks passed\n", fails ? "FAILED" : "OK", checks - fails, checks);
    return fails ? 1 : 0;
}
