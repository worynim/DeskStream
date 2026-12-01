// worynim@gmail.com
/**
 * @file test_pitch.cpp
 * @brief pitch_yin · note_math 호스트 단위 테스트
 * @details 실행: bash Tune_Tempo/test/run_all.sh
 *          합성 신호(사인·톱니·기음이 약한 현 소리·잡음 섞음)를 8kHz 12bit 정수로 만들어 YIN에 넣고 센트 오차를 본다.
 */
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include <initializer_list>

#include "fir_decimator.h"
#include "note_math.h"
#include "pitch_yin.h"

static int fails = 0;
static int checks = 0;
#define CHECK(cond)                                                \
    do {                                                           \
        checks++;                                                  \
        if (!(cond)) {                                             \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            fails++;                                               \
        }                                                          \
    } while (0)

static const float kFs = 16000.0f;     // 분석 속도 (ADC 32kHz를 2배 솎아냄)
static const float kAdcFs = 32000.0f;
static const int kFirTaps = 63;
static const float kFirCutoff = 2000.0f;
static const int kN = 1344;  // 적분 1024 + 최대 τ 320 (50Hz)
static const double kPi = 3.14159265358979323846;

enum Wave { SINE, SAW, STRING };

/** 12bit ADC를 흉내: 진폭 amp(LSB), 잡음 noise(LSB, 균등), DC 1800을 더한 뒤 빼서 int16으로 */
static void synth(int16_t* out, Wave w, double f, double amp, double noise, unsigned seed) {
    // 32kHz로 만들고 펌웨어와 같은 FIR로 16kHz에 솎아낸다 (앞쪽 탭 수만큼은 버린다)
    static int16_t raw32[(kN + kFirTaps) * 2];
    const int total = (kN + kFirTaps) * 2;
    srand(seed);
    for (int i = 0; i < total; i++) {
        double t = i / (double)kAdcFs;
        double v = 0;
        switch (w) {
            case SINE: v = sin(2 * kPi * f * t); break;
            case SAW:
                for (int k = 1; k * f < kAdcFs / 2; k++) v += sin(2 * kPi * k * f * t) / k;
                v *= 0.6;
                break;
            case STRING: {  // 기음이 2·3배음보다 약한 소리 (기타 저음현 흉내)
                const double g[4] = {0.3, 1.0, 0.7, 0.3}, ph[4] = {0, 0.4, 1.1, 2.0};
                for (int k = 1; k <= 4; k++) v += g[k - 1] * sin(2 * kPi * k * f * t + ph[k - 1]);
                v *= 0.45;
                break;
            }
        }
        double n = noise * ((rand() / (double)RAND_MAX) * 2 - 1);
        long raw = lround(1800 + amp * v + n);
        if (raw < 0) raw = 0;
        if (raw > 4095) raw = 4095;
        raw32[i] = (int16_t)(raw - 1800);
    }
    tt::FirDecimator fir;
    fir.begin(kAdcFs, kFirCutoff, kFirTaps, 2);
    static int16_t dec[kN + kFirTaps + 1];
    int m = fir.process(raw32, total, dec);
    for (int i = 0; i < kN; i++) out[i] = dec[m - kN + i];
}

static double centsErr(double est, double truth) { return 1200.0 * log2(est / truth); }

static void testSweep(Wave w, const char* label, double amp, double noise, double tolCents) {
    tt::Yin yin;
    int16_t buf[kN];
    double worst = 0;
    int unvoiced = 0;
    // 55Hz(A1)~1200Hz, 반음 간격
    for (int m = 33; m <= 86; m++) {
        double f = 440.0 * pow(2.0, (m - 69) / 12.0);
        if (f < 55 || f > 1200) continue;
        synth(buf, w, f, amp, noise, (unsigned)m);
        tt::YinResult r = yin.detect(buf, kFs);
        if (!r.voiced) {
            unvoiced++;
            printf("  [%s] %.2fHz unvoiced (ap=%.2f)\n", label, f, r.aperiodicity);
            continue;
        }
        double e = fabs(centsErr(r.freqHz, f));
        if (e > worst) worst = e;
        if (e > tolCents) printf("  [%s] %.2fHz -> %.2fHz (%.1f cents)\n", label, f, r.freqHz, centsErr(r.freqHz, f));
    }
    printf("%-22s worst %.2f cents, unvoiced %d\n", label, worst, unvoiced);
    CHECK(unvoiced == 0);
    CHECK(worst <= tolCents);
}

static void testGuitarStrings() {
    // 표준 조율 6줄 + 반음 사이 값(±20센트)으로 STRING 파형
    const double strings[6] = {82.41, 110.0, 146.83, 196.0, 246.94, 329.63};
    tt::Yin yin;
    int16_t buf[kN];
    for (double s : strings) {
        for (double off : {-20.0, 0.0, 20.0}) {
            double f = s * pow(2.0, off / 1200.0);
            synth(buf, STRING, f, 600, 30, (unsigned)(f * 10));
            tt::YinResult r = yin.detect(buf, kFs);
            CHECK(r.voiced);
            double e = centsErr(r.freqHz, f);
            if (fabs(e) > 1.0) printf("  [guitar] %.2fHz -> %.2fHz (%.2f cents)\n", f, r.freqHz, e);
            CHECK(fabs(e) <= 1.0);
        }
    }
}

static void testSilenceAndNoise() {
    tt::Yin yin;
    int16_t buf[kN];
    for (int i = 0; i < kN; i++) buf[i] = 0;
    CHECK(!yin.detect(buf, kFs).voiced);
    srand(7);
    for (int i = 0; i < kN; i++) buf[i] = (int16_t)(rand() % 401 - 200);
    tt::YinResult r = yin.detect(buf, kFs);
    printf("white noise: voiced=%d ap=%.2f\n", r.voiced, r.aperiodicity);
    CHECK(!r.voiced);
}

static void testLargeSignalShift() {
    // 2·최대값² × w 가 32비트를 넘는 큰 신호 → 시프트 경로
    tt::Yin yin;
    int16_t buf[kN];
    for (int i = 0; i < kN; i++) buf[i] = (int16_t)lround(1900 * sin(2 * kPi * 220.0 * i / kFs));
    tt::YinResult r = yin.detect(buf, kFs);
    CHECK(r.voiced && fabs(centsErr(r.freqHz, 220.0)) < 0.5);
}

static void testFsScaling() {
    // 실제 fs가 8000이 아니라 8100일 때, 실측 fs를 넘기면 맞는 주파수가 나와야 한다
    tt::Yin yin;
    int16_t buf[kN];
    double f = 220.0;
    for (int i = 0; i < kN; i++) buf[i] = (int16_t)lround(800 * sin(2 * kPi * f * i / 16200.0));
    tt::YinResult wrong = yin.detect(buf, 16000.0f);
    tt::YinResult right = yin.detect(buf, 16200.0f);
    printf("fs 1.25%% off: assumed %.2f cents, measured %.2f cents\n", centsErr(wrong.freqHz, f), centsErr(right.freqHz, f));
    CHECK(fabs(centsErr(right.freqHz, f)) < 0.5);
    CHECK(fabs(centsErr(wrong.freqHz, f)) > 15);
}

static void testFir() {
    tt::FirDecimator fir;
    fir.begin(kAdcFs, kFirCutoff, kFirTaps, 2);
    // DC 이득 1, 블록을 나눠 넣어도 결과가 같아야 한다
    int16_t in[400], a[300], b[300];
    for (int i = 0; i < 400; i++) in[i] = (int16_t)lround(1000 * sin(2 * kPi * 300 * i / kAdcFs) + 500);
    int na = fir.process(in, 400, a);
    fir.reset();
    int nb = fir.process(in, 137, b);
    nb += fir.process(in + 137, 263, b + nb);
    CHECK(na == 200 && nb == 200);
    bool same = true;
    for (int i = 0; i < 200; i++) same = same && a[i] == b[i];
    CHECK(same);
    // 통과 대역(300Hz) 진폭 유지, 저지 대역(6kHz) 감쇠
    auto gain = [&](double f) {
        int16_t x[2000], y[1100];
        for (int i = 0; i < 2000; i++) x[i] = (int16_t)lround(1000 * sin(2 * kPi * f * i / kAdcFs));
        fir.reset();
        int n = fir.process(x, 2000, y);
        int peak = 0;
        for (int i = n / 2; i < n; i++) peak = abs(y[i]) > peak ? abs(y[i]) : peak;
        return peak / 1000.0;
    };
    double g300 = gain(300), g1200 = gain(1200), g6000 = gain(6000), g10000 = gain(10000);
    printf("FIR gain: 300Hz %.3f, 1200Hz %.3f, 6kHz %.4f, 10kHz %.4f\n", g300, g1200, g6000, g10000);
    CHECK(g300 > 0.98 && g300 < 1.02);
    CHECK(g1200 > 0.95);
    CHECK(g6000 < 0.01);
    CHECK(g10000 < 0.01);
}

static void testNoteMath() {
    tt::NoteInfo n = tt::noteFromFreq(440.0f);
    CHECK(n.midi == 69 && n.octave == 4 && n.name[0] == 'A' && n.name[1] == 0 && fabsf(n.cents) < 0.01f);
    n = tt::noteFromFreq(82.41f);
    CHECK(n.midi == 40 && n.octave == 2 && n.name[0] == 'E');
    n = tt::noteFromFreq(261.63f);
    CHECK(n.midi == 60 && n.octave == 4 && n.name[0] == 'C');
    n = tt::noteFromFreq(440.0f * powf(2.0f, 30.0f / 1200.0f));
    CHECK(n.midi == 69 && fabsf(n.cents - 30.0f) < 0.05f);
    n = tt::noteFromFreq(440.0f * powf(2.0f, 60.0f / 1200.0f));  // 60센트 위 → A#4 -40
    CHECK(n.midi == 70 && fabsf(n.cents + 40.0f) < 0.05f && n.name[1] == '#');
    n = tt::noteFromFreq(432.0f, 432.0f);
    CHECK(n.midi == 69 && fabsf(n.cents) < 0.01f);
    n = tt::noteFromFreq(440.0f, 450.0f);  // A4=450 기준이면 440은 약 -39센트
    CHECK(n.midi == 69 && fabsf(n.cents + 38.9f) < 0.2f);
    CHECK(tt::noteFromFreq(0.0f).midi == 0);
    CHECK(fabsf(tt::freqFromMidi(57) - 220.0f) < 0.01f);
}

int main() {
    testNoteMath();
    testFir();
    testSweep(SINE, "sine clean", 800, 0, 0.5);
    testSweep(SINE, "sine noisy", 300, 60, 3.0);  // SNR 약 18dB, 한 프레임 (앱은 메디안·평활을 더 한다)
    testSweep(SAW, "saw (rich harmonics)", 800, 20, 1.0);
    testSweep(STRING, "weak fundamental", 600, 30, 1.5);
    testGuitarStrings();
    testSilenceAndNoise();
    testLargeSignalShift();
    testFsScaling();
    printf("%s: %d/%d checks passed\n", fails ? "FAILED" : "OK", checks - fails, checks);
    return fails ? 1 : 0;
}
