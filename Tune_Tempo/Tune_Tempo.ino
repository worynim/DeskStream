// worynim@gmail.com
/**
 * @file Tune_Tempo.ino
 * @brief Tune & Tempo — 0.0.2-p0 시험 펌웨어 (마이크·음높이 검출 측정용)
 * @details 설계서 §10 1단계. 완성 앱 전에 직접 만든 마이크 회로로 음높이 정확도와 신호 크기를 잰다.
 *          - ADC 32kHz(DMA) → FIR 2kHz 저역 통과 → 16kHz → YIN, 32ms마다 추정
 *          - 실제 ADC 속도를 실측해 주파수 계산에 쓴다 (1% 오차 = 약 17센트)
 *          - 시리얼(115200)에 CSV 로그, 화면 4개에 음이름·센트·Hz·원시 통계
 *          - 0.0.2: 음 추적기(잡음 바닥 자동 측정, 잦아들 때 1/k 오판 보정·멈춤), YIN 32비트 누적
 *
 * 버튼
 *   BTN1 짧게: 화면 갱신 켜기/끄기 (I2C 전송 잡음 A/B 비교)
 *   BTN2 짧게: 잡음 측정 3초 (조용히 둔 채로) → "신호 없음" 문턱값 제안
 *   BTN3 짧게: 부저로 A4 440Hz 1.5초 (부저 소리가 마이크에 어떻게 잡히는지)
 *   BTN3 길게: 메트로놈 클릭 시험 켜기/끄기 (120BPM, 1kHz 20ms)
 *   BTN4 짧게: fs 실측 다시 시작
 *   BTN4 길게: 런처로 돌아가기 (런처가 설치된 경우)
 */
#include <Arduino.h>
#include <DeskStreamCore.h>
#include <esp_timer.h>
#include <math.h>

#include "audio_in.h"
#include "config.h"
#include "note_math.h"
#include "note_tracker.h"
#include "pitch_yin.h"

static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static AudioIn audio;

static tt::YinConfig makeYinConfig() {
    tt::YinConfig c;
    c.windowSize = TT_YIN_WINDOW;
    c.minFreqHz = TT_YIN_MIN_HZ;
    c.maxFreqHz = TT_YIN_MAX_HZ;
    c.threshold = TT_YIN_THRESHOLD;
    return c;
}
static tt::Yin* yin = nullptr;
static tt::NoteTracker tracker;
static int16_t window[TT_YIN_WINDOW];

static const ds::Note CLICKS[] = {{1000, 20, 480}};   // 120BPM

// ── 상태 ─────────────────────────────────────────────────────
static bool displayOn = true;
static bool clickTest = false;
static uint32_t hopCount = 0;
static uint32_t samplesSinceHop = 0;

struct Latest {
    tt::YinResult yin;
    tt::TrackOut track;
    tt::NoteInfo note;
    float rms = 0;
    RawStats raw;
    uint32_t yinUs = 0;
    float fs = TT_FS_HZ;
} latest;

// 잡음 측정
static bool calActive = false;
static uint32_t calStartMs = 0;
static float calMaxRms = 0, calSumRms = 0;
static uint32_t calCount = 0;

// ── 버튼 ─────────────────────────────────────────────────────
static void onDisplayToggle() {
    displayOn = !displayOn;
    Serial.printf("# display %s\n", displayOn ? "ON" : "OFF");
    if (!displayOn) {
        for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
        display.screen(0).setFont(u8g2_font_6x10_tf);
        display.screen(0).drawStr(0, 12, "DISPLAY OFF");
        display.screen(0).drawStr(0, 26, "BTN1 = ON");
        display.push();
    }
}

static void onNoiseCal() {
    calActive = true;
    calStartMs = millis();
    calMaxRms = calSumRms = 0;
    calCount = 0;
    Serial.println("# noise cal start (keep quiet 3s)");
}

static void onRefTone() {
    if (clickTest) return;
    buzzer.beep(TT_REF_MS, TT_REF_HZ);
    Serial.printf("# ref tone %dHz %dms\n", TT_REF_HZ, TT_REF_MS);
}

static void onClickToggle() {
    clickTest = !clickTest;
    if (clickTest) buzzer.playMelody(CLICKS, 1, true);
    else buzzer.stop();
    Serial.printf("# click test %s\n", clickTest ? "ON" : "OFF");
}

static void onFsReset() {
    audio.resetFsMeasure();
    Serial.println("# fs measure reset");
}

static void onLauncher() {
    Serial.println("# return to launcher");
    if (!ds::returnToLauncher()) Serial.println("# launcher not installed");
}

// ── 계산 ─────────────────────────────────────────────────────
static float windowRms(const int16_t* x, int n) {
    int64_t sum = 0, sq = 0;
    for (int i = 0; i < n; i++) sum += x[i];
    int32_t mean = (int32_t)(sum / n);
    for (int i = 0; i < n; i++) {
        int32_t d = x[i] - mean;
        sq += (int64_t)d * d;
    }
    return sqrtf((float)((double)sq / n));
}

static void analyzeHop() {
    audio.copyLatest(window, TT_YIN_WINDOW);
    latest.fs = audio.analysisFs();
    latest.rms = windowRms(window, TT_YIN_WINDOW);
    uint32_t t0 = micros();
    latest.yin = yin->detect(window, latest.fs);
    latest.yinUs = micros() - t0;
    latest.track = tracker.update(latest.yin, latest.rms);
    latest.note = latest.track.active ? tt::noteFromFreq(latest.track.freqHz, 440.0f) : tt::NoteInfo();
    latest.raw = audio.takeStats();
    hopCount++;

    if (calActive) {
        calSumRms += latest.rms;
        calCount++;
        if (latest.rms > calMaxRms) calMaxRms = latest.rms;
        if (millis() - calStartMs >= TT_NOISE_CAL_MS) {
            calActive = false;
            tracker.setNoiseFloor(calMaxRms);
            Serial.printf("# noise cal done: mean %.1f max %.1f -> noise floor %.1f, gate %.1f (rms, 16kHz LSB)\n",
                          calCount ? calSumRms / calCount : 0.0f, calMaxRms, calMaxRms, calMaxRms * 2.5f);
        }
    }

    if (hopCount % TT_LOG_EVERY_HOPS == 0) {
        // CSV: ms,voiced,freq,note,cents,aperiod,rms,dc,min,max,clip,yin_us,fs_adc,ovf,disp,buzz,active,tfreq,corr,gate
        const bool act = latest.track.active;
        Serial.printf("P,%lu,%d,%.2f,%s%d,%.1f,%.3f,%.1f,%lu,%u,%u,%lu,%lu,%.1f,%lu,%d,%d,%d,%.2f,%d,%.1f\n",
                      (unsigned long)millis(), latest.yin.voiced ? 1 : 0, latest.yin.freqHz,
                      act ? latest.note.name : "-", act ? latest.note.octave : 0,
                      latest.note.cents, latest.yin.aperiodicity, latest.rms, (unsigned long)latest.raw.dc,
                      latest.raw.minRaw, latest.raw.maxRaw, (unsigned long)latest.raw.clipped,
                      (unsigned long)latest.yinUs, audio.measuredAdcFs(), (unsigned long)audio.overflows(),
                      displayOn ? 1 : 0, buzzer.isPlaying() ? 1 : 0, act ? 1 : 0, latest.track.freqHz,
                      latest.track.corrected ? 1 : 0, latest.track.gate);
    }
}

// ── 화면 ─────────────────────────────────────────────────────
static void drawScreens() {
    char buf[32];
    const bool voiced = latest.track.active;

    // OLED1: 음이름
    U8G2& s0 = display.screen(0);
    s0.clearBuffer();
    if (voiced) {
        s0.setFont(u8g2_font_logisoso42_tr);
        s0.drawStr(4, 54, latest.note.name);
        s0.setFont(u8g2_font_logisoso16_tr);
        snprintf(buf, sizeof(buf), "%d", latest.note.octave);
        s0.drawStr(100, 60, buf);
    } else {
        s0.setFont(u8g2_font_logisoso32_tr);
        s0.drawStr(30, 48, "--");
    }

    // OLED2: 센트 숫자와 막대
    U8G2& s1 = display.screen(1);
    s1.clearBuffer();
    s1.drawVLine(64, 40, 24);
    if (voiced) {
        s1.setFont(u8g2_font_logisoso24_tr);
        snprintf(buf, sizeof(buf), "%+.1f", latest.note.cents);
        s1.drawStr(4, 30, buf);
        int x = 64 + (int)lroundf(latest.note.cents * 64.0f / 50.0f);
        if (x < 0) x = 0;
        if (x > 127) x = 127;
        if (x >= 64) s1.drawBox(64, 46, x - 64 + 1, 12);
        else s1.drawBox(x, 46, 64 - x, 12);
    }

    // OLED3: 주파수
    U8G2& s2 = display.screen(2);
    s2.clearBuffer();
    s2.setFont(u8g2_font_logisoso18_tr);
    snprintf(buf, sizeof(buf), "%.2f", voiced ? latest.track.freqHz : 0.0f);
    s2.drawStr(0, 24, buf);
    s2.setFont(u8g2_font_6x10_tf);
    s2.drawStr(104, 24, "Hz");
    snprintf(buf, sizeof(buf), "ap %.3f", latest.yin.aperiodicity);
    s2.drawStr(0, 42, buf);
    snprintf(buf, sizeof(buf), "rms %.0f gate %.0f", latest.rms, latest.track.gate);
    s2.drawStr(0, 56, buf);

    // OLED4: 원시 통계
    U8G2& s3 = display.screen(3);
    s3.clearBuffer();
    s3.setFont(u8g2_font_6x10_tf);
    float fsAdc = audio.measuredAdcFs();
    snprintf(buf, sizeof(buf), "fs %.0f", fsAdc);
    s3.drawStr(0, 10, fsAdc > 0 ? buf : "fs measuring");
    snprintf(buf, sizeof(buf), "dc %lu", (unsigned long)latest.raw.dc);
    s3.drawStr(0, 22, buf);
    snprintf(buf, sizeof(buf), "pp %u-%u", latest.raw.minRaw, latest.raw.maxRaw);
    s3.drawStr(0, 34, buf);
    snprintf(buf, sizeof(buf), "clip %lu ovf %lu", (unsigned long)latest.raw.clipped, (unsigned long)audio.overflows());
    s3.drawStr(0, 46, buf);
    snprintf(buf, sizeof(buf), "yin %lums %s%s", (unsigned long)(latest.yinUs / 1000), calActive ? "CAL " : "",
             clickTest ? "CLK" : "");
    s3.drawStr(0, 58, buf);

    display.push();
}

// ── setup / loop ─────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    display.begin();
    buzzer.begin();

    ds::ButtonTiming t;
    buttons.begin(t);
    buttons.setCallbacks(0, onDisplayToggle, nullptr);
    buttons.setCallbacks(1, onNoiseCal, nullptr);
    buttons.setCallbacks(2, onRefTone, onClickToggle);
    buttons.setCallbacks(3, onFsReset, onLauncher);

    U8G2& s0 = display.screen(0);
    s0.setFont(u8g2_font_6x10_tf);
    s0.drawStr(0, 12, "Tune&Tempo p0");
    s0.drawStr(0, 26, TT_VERSION);
    display.push();

    yin = new tt::Yin(makeYinConfig());
    if (!audio.begin()) {
        Serial.println("# ADC init FAILED");
        s0.drawStr(0, 40, "ADC init FAILED");
        display.push();
    }
    Serial.printf("# Tune&Tempo %s  adc %dHz -> %dHz, window %d hop %d\n", TT_VERSION, TT_ADC_FS_HZ, TT_FS_HZ,
                  TT_YIN_WINDOW, TT_YIN_HOP);
    Serial.println("# P,ms,voiced,freq,note,cents,aperiod,rms,dc,min,max,clip,yin_us,fs_adc,ovf,disp,buzz,active,tfreq,corr,gate");
}

void loop() {
    buttons.update();
    int n = audio.poll();
    samplesSinceHop += n;
    // 링이 창 길이만큼 찼고 홉이 지났을 때만 분석 (밀린 홉은 건너뛴다)
    if (samplesSinceHop >= TT_YIN_HOP && audio.totalOut() >= TT_YIN_WINDOW) {
        samplesSinceHop = 0;
        analyzeHop();
    }

    static uint32_t lastDraw = 0;
    if (displayOn && millis() - lastDraw >= TT_DISPLAY_MS) {
        lastDraw = millis();
        drawScreens();
    }
    if (n == 0) delay(1);
}
