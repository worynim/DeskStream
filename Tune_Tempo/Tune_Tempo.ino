// worynim@gmail.com
/**
 * @file Tune_Tempo.ino
 * @brief Tune & Tempo 0.1.0 — 악기 튜너 + 메트로놈
 * @details GPIO 0 마이크(ADC 32kHz → FIR → 16kHz → YIN)로 음높이를 재고,
 *          악기 프리셋(기타·베이스·우쿨렐레·바이올린·크로매틱)에 맞춰 목표 음·옥타브·줄 번호를 보여 준다.
 *          메트로놈은 esp_timer 원샷으로 절대 시각에 맞춰 울리고, 무음 모드에서는 화면·LED로 박을 보여 준다.
 *
 * 튜너 버튼
 *   BTN1 짧게: 악기 바꾸기          BTN2 짧게: 기준음 (누를 때마다 다음 줄)
 *                                   BTN2 길게: 잡음 측정 3초 (조용히)
 *   BTN3 짧게: 메트로놈 화면        BTN4 짧게: 설정   BTN4 길게: 런처로
 * 메트로놈 버튼
 *   BTN1 / BTN2: BPM -1 / +1 (누르고 있으면 빠르게)
 *   BTN3 짧게: 시작/정지            BTN3 길게: 박자 (2/4 3/4 4/4 6/8 없음)
 *   BTN4 짧게: 탭 템포 (박자에 맞춰 여러 번)   BTN4 길게: 튜너 화면
 * 설정 (튜너에서 BTN4)
 *   BTN1: 항목   BTN2 / BTN3: - / +   BTN4: 나가기 (저장)
 *   항목: A4 기준 (430~450Hz), 클릭 소리 (켜기/무음), LED 깜빡임
 */
#include <Arduino.h>
#include <DeskStreamCore.h>
#include <esp_timer.h>
#include <math.h>

#include "audio_in.h"
#include "config.h"
#include "instruments.h"
#include "metronome.h"
#include "note_math.h"
#include "note_tracker.h"
#include "pitch_yin.h"

static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;
static AudioIn audio;

// ── 설정 (NVS ns "tunetempo") ────────────────────────────────
struct Settings {
    uint8_t preset = (uint8_t)tt::Preset::Guitar;
    uint8_t a4Ofs = 40;     ///< A4 = 400 + a4Ofs Hz
    uint8_t bpm = 100;
    uint8_t meter = (uint8_t)tt::Meter::M4_4;
    bool sound = true;      ///< 메트로놈 클릭 소리 (false = 무음 모드)
    bool led = true;        ///< 박마다 보드 LED
};
static Settings cfg;
static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, preset, "preset", "preset", 0, (int)tt::Preset::Count - 1, nullptr),
    DS_CFG_U8(Settings, a4Ofs, "a4", "a4", TT_A4_MIN - 400, TT_A4_MAX - 400, nullptr),
    DS_CFG_U8(Settings, bpm, "bpm", "bpm", tt::Metronome::kMinBpm, tt::Metronome::kMaxBpm, nullptr),
    DS_CFG_U8(Settings, meter, "meter", "meter", 0, (int)tt::Meter::Count - 1, nullptr),
    DS_CFG_BOOL(Settings, sound, "click", "click", nullptr),
    DS_CFG_BOOL(Settings, led, "led", "led", nullptr),
};

static inline float a4Hz() { return 400.0f + cfg.a4Ofs; }
static inline tt::Preset preset() { return (tt::Preset)cfg.preset; }

// ── 화면 모드 ────────────────────────────────────────────────
enum class Mode : uint8_t { Tuner, Metro, Settings };
static Mode mode = Mode::Tuner;
static int settingItem = 0;
static const int kSettingItems = 3;

// ── 음높이 ───────────────────────────────────────────────────
static tt::Yin* yin = nullptr;
static tt::NoteTracker tracker;
static int16_t window[TT_YIN_WINDOW];
static uint32_t samplesSinceHop = 0;
static uint32_t hopCount = 0;

struct TunerView {
    bool active = false;        ///< 지금 소리가 있는가
    uint32_t lastActiveMs = 0;  ///< 마지막으로 소리가 있던 시각 (흐린 표시용)
    bool everActive = false;
    float freqHz = 0;
    tt::StringMatch match;      ///< 프리셋 기준 목표 줄/음
    float cents = 0;            ///< 평활한 센트
    tt::NoteInfo heard;         ///< 실제로 들린 가장 가까운 음
    float rms = 0, gate = 0;
} tv;

// 기준음
static uint32_t refUntilMs = 0;
static uint32_t refPressMs = 0;
static int refMidi = 0;
static int refIdx = -1;
static int refOct = 0;   ///< 부저에 맞춰 올린 옥타브 수

// 잡음 측정
static bool calActive = false;
static uint32_t calStartMs = 0;
static float calMaxRms = 0;
static uint32_t calDoneMs = 0;

// ── 메트로놈 (esp_timer 콜백과 공유) ─────────────────────────
static tt::Metronome metro;
static tt::TapTempo tapper;
static portMUX_TYPE metroMux = portMUX_INITIALIZER_UNLOCKED;
static esp_timer_handle_t metroTimer = nullptr;
static volatile int64_t lastClickUs = -10000000;
static volatile uint32_t beatSeq = 0;      ///< 박이 울릴 때마다 1 증가
static volatile int beatIndex = -1;
static volatile uint8_t beatAccent = 0;
static uint32_t seenBeatSeq = 0;
static uint32_t flashUntilMs = 0;
static uint32_t ledOffMs = 0;
static bool inverted = false;
static uint32_t lastTapMs = 0;

static void scheduleNextBeat() {
    int64_t at;
    portENTER_CRITICAL(&metroMux);
    bool run = metro.running();
    at = metro.next().atUs;
    portEXIT_CRITICAL(&metroMux);
    if (!run) return;
    int64_t d = at - esp_timer_get_time();
    if (d < 50) d = 50;
    esp_timer_stop(metroTimer);
    esp_timer_start_once(metroTimer, (uint64_t)d);
}

static void onMetroTimer(void*) {
    const int64_t now = esp_timer_get_time();
    portENTER_CRITICAL(&metroMux);
    if (!metro.running()) {
        portEXIT_CRITICAL(&metroMux);
        return;
    }
    tt::Beat b = metro.advance();
    // 늦게 깨어나 박이 여러 개 밀렸으면 (거의 없음) 지금 이후로 건너뛴다
    while (metro.next().atUs <= now) metro.advance();
    portEXIT_CRITICAL(&metroMux);

    const bool refPlaying = (int32_t)(refUntilMs - millis()) > 0;
    if (cfg.sound && !refPlaying) {
        if (b.accent == tt::Accent::Strong) buzzer.beep(30, 2000);
        else if (b.accent == tt::Accent::Medium) buzzer.beep(25, 1500);
        else buzzer.beep(20, 1000);
        lastClickUs = now;
    }
    if (cfg.led) digitalWrite(TT_LED_PIN, LOW);
    beatIndex = b.index;
    beatAccent = (uint8_t)b.accent;
    beatSeq++;
    scheduleNextBeat();
}

static void metroStart() {
    portENTER_CRITICAL(&metroMux);
    metro.start(esp_timer_get_time() + 20000);
    portEXIT_CRITICAL(&metroMux);
    scheduleNextBeat();
    Serial.printf("# metronome start %d BPM %s\n", metro.bpm(), tt::meterName(metro.meter()));
}

static void metroStop() {
    portENTER_CRITICAL(&metroMux);
    metro.stop();
    portEXIT_CRITICAL(&metroMux);
    esp_timer_stop(metroTimer);
    Serial.println("# metronome stop");
}

static void setBpm(int bpm) {
    portENTER_CRITICAL(&metroMux);
    metro.setBpm(bpm);   // 이미 잡힌 다음 박은 그대로 → 다시 예약할 필요 없음
    portEXIT_CRITICAL(&metroMux);
    cfg.bpm = (uint8_t)metro.bpm();
    store.setDirty();
}

static void setMeter(tt::Meter m) {
    portENTER_CRITICAL(&metroMux);
    metro.setMeter(m);
    if (metro.running()) metro.start(metro.next().atUs);   // 마디를 다음 박부터 새로
    portEXIT_CRITICAL(&metroMux);
    cfg.meter = (uint8_t)m;
    store.setDirty();
}

// ── 튜너 동작 ────────────────────────────────────────────────
static void nextInstrument() {
    cfg.preset = (uint8_t)tt::nextPreset(preset());
    store.setDirty();
    refIdx = -1;
    if (tv.active || tv.everActive) tv.match = tt::matchString(preset(), tv.freqHz, a4Hz());
    Serial.printf("# instrument %s\n", tt::instrument(preset()).name);
}

static void playRefTone() {
    const tt::Instrument& ins = tt::instrument(preset());
    const uint32_t now = millis();
    const bool again = refPressMs && now - refPressMs < 4000;
    refPressMs = now;
    if (ins.stringCount == 0) {
        refMidi = (tv.everActive && now - tv.lastActiveMs < 10000) ? tv.match.midi : 69;
    } else {
        if (again && refIdx >= 0) refIdx = (refIdx + ins.stringCount - 1) % ins.stringCount;   // 다음(높은) 줄
        else if (tv.everActive && tv.match.index >= 0 && now - tv.lastActiveMs < 10000) refIdx = tv.match.index;
        else refIdx = ins.stringCount - 1;   // 가장 낮은 줄부터
        refMidi = ins.midi[refIdx];
    }
    float f = tt::freqFromMidi(refMidi, a4Hz());
    refOct = 0;
    while (f < TT_REF_MIN_HZ) {
        f *= 2.0f;
        refOct++;
    }
    buzzer.beep(TT_REF_MS, (uint16_t)lroundf(f));
    refUntilMs = now + TT_REF_MS;
    Serial.printf("# ref %s%d %.1fHz (+%d oct)\n", tt::noteName(refMidi), tt::noteOctave(refMidi), f, refOct);
}

static void startNoiseCal() {
    calActive = true;
    calStartMs = millis();
    calMaxRms = 0;
    Serial.println("# noise cal start (keep quiet 3s)");
}

// ── 분석 ─────────────────────────────────────────────────────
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

/** 부저가 울리는 동안·직후에는 마이크가 부저를 듣는다 → 분석을 쉰다 */
static bool blanked() {
    const uint32_t now = millis();
    if ((int32_t)(refUntilMs + TT_CLICK_BLANK_MS - now) > 0 && refUntilMs) return true;
    if (esp_timer_get_time() - lastClickUs < (int64_t)TT_CLICK_BLANK_MS * 1000) return true;
    return false;
}

static void analyzeHop() {
    audio.copyLatest(window, TT_YIN_WINDOW);
    const float fs = audio.analysisFs();
    const float rms = windowRms(window, TT_YIN_WINDOW);
    audio.takeStats();
    hopCount++;

    if (calActive) {
        if (rms > calMaxRms) calMaxRms = rms;
        if (millis() - calStartMs >= TT_NOISE_CAL_MS) {
            calActive = false;
            calDoneMs = millis();
            tracker.setNoiseFloor(calMaxRms);
            Serial.printf("# noise cal done: max %.1f -> gate %.1f\n", calMaxRms, calMaxRms * 2.5f);
        }
    }

    uint32_t t0 = micros();
    tt::YinResult r = yin->detect(window, fs);
    uint32_t yinUs = micros() - t0;
    tt::TrackOut t = tracker.update(r, rms);

    tv.rms = rms;
    tv.gate = t.gate;
    tv.active = t.active;
    if (t.active) {
        tt::StringMatch m = tt::matchString(preset(), t.freqHz, a4Hz());
        if (!tv.everActive || m.midi != tv.match.midi || millis() - tv.lastActiveMs > 300) tv.cents = m.cents;
        else tv.cents += TT_CENTS_EMA * (m.cents - tv.cents);
        tv.match = m;
        tv.freqHz = t.freqHz;
        tv.heard = tt::noteFromFreq(t.freqHz, a4Hz());
        tv.lastActiveMs = millis();
        tv.everActive = true;
    }

#if TT_LOG_EVERY_HOPS > 0
    if (hopCount % TT_LOG_EVERY_HOPS == 0) {
        // T,ms,active,freq,str,target,cents,rms,gate,yin_us
        Serial.printf("T,%lu,%d,%.2f,%d,%s%d,%.1f,%.1f,%.1f,%lu\n", (unsigned long)millis(), t.active ? 1 : 0,
                      t.freqHz, tv.match.stringNo, tt::noteName(tv.match.midi), tt::noteOctave(tv.match.midi),
                      tv.cents, rms, t.gate, (unsigned long)yinUs);
    }
#else
    (void)yinUs;
#endif
}

// ── 그리기 도우미 ────────────────────────────────────────────
static void drawCentered(U8G2& s, int y, const char* str) {
    int w = s.getStrWidth(str);
    s.drawStr((128 - w) / 2, y, str);
}

static void drawRight(U8G2& s, int xRight, int y, const char* str) { s.drawStr(xRight - s.getStrWidth(str), y, str); }

/** OLED2+3을 한 장(256px)처럼 써서 ±50센트 바늘을 그린다 */
static void drawNeedle(bool live, float cents) {
    char buf[24];
    const bool inTune = live && fabsf(cents) <= TT_IN_TUNE_CENTS;
    for (int k = 0; k < 2; k++) {
        U8G2& s = display.screen(1 + k);
        const int ox = k * 128;   // 이 화면의 가상 x 시작
        // 눈금: 10센트마다, 0·±50은 길게
        for (int c = -50; c <= 50; c += 10) {
            int x = 128 + c * 12 / 5 - ox;   // 2.4px/센트
            if (x < 0 || x > 127) continue;
            int h = (c == 0) ? 14 : (c % 50 == 0 ? 10 : 6);
            s.drawVLine(x, 64 - h, h);
        }
        s.drawHLine(0, 63, 128);
        // 맞음 구간 (±3센트)
        int g0 = 128 - 7 - ox, g1 = 128 + 7 - ox;
        if (g1 >= 0 && g0 <= 127) s.drawFrame(g0 < 0 ? 0 : g0, 24, (g1 > 127 ? 127 : g1) - (g0 < 0 ? 0 : g0) + 1, 26);

        if (live) {
            float c = cents;
            bool over = false;
            if (c > 50) { c = 50; over = true; }
            if (c < -50) { c = -50; over = true; }
            int x = 128 + (int)lroundf(c * 2.4f) - ox;
            if (x >= -2 && x <= 129) {
                if (over) {
                    // 범위 밖: 끝에 화살표
                    if (cents > 0) s.drawTriangle(x - 8, 26, x - 8, 46, x + 1, 36);
                    else s.drawTriangle(x + 8, 26, x + 8, 46, x - 1, 36);
                } else {
                    s.drawBox(x - 2, 22, 5, 30);
                }
            }
        }
    }
    U8G2& left = display.screen(1);
    U8G2& right = display.screen(2);
    left.setFont(u8g2_font_logisoso16_tr);
    right.setFont(u8g2_font_7x13B_tr);
    if (live) {
        snprintf(buf, sizeof(buf), "%+.1f", cents);
        left.drawStr(2, 18, buf);
        if (inTune) drawRight(right, 126, 15, "IN TUNE");
        else if (cents < 0) drawRight(right, 126, 15, "FLAT  UP>");
        else drawRight(right, 126, 15, "<DOWN  SHARP");
    } else {
        left.setFont(u8g2_font_6x10_tf);
        left.drawStr(2, 12, "cents");
        right.setFont(u8g2_font_6x10_tf);
        drawRight(right, 126, 12, "play a string");
    }
    if (inTune) {
        // 맞으면 두 화면 위쪽 띠를 반전
        for (int k = 0; k < 2; k++) {
            U8G2& s = display.screen(1 + k);
            s.setDrawColor(2);
            s.drawBox(0, 0, 128, 20);
            s.setDrawColor(1);
        }
    }
}

static void drawTuner() {
    char buf[32];
    const uint32_t now = millis();
    const tt::Instrument& ins = tt::instrument(preset());
    const bool refPlaying = (int32_t)(refUntilMs - now) > 0;
    const bool live = tv.active && !refPlaying;
    const bool hold = !live && tv.everActive && now - tv.lastActiveMs < TT_HOLD_MS && !refPlaying;
    for (int i = 0; i < 4; i++) display.screen(i).clearBuffer();

    // ── OLED1: 목표 음 + 옥타브 + 줄 번호 ──
    U8G2& s0 = display.screen(0);
    int showMidi = -1, showString = 0;
    if (refPlaying) {
        showMidi = refMidi;
        showString = (ins.stringCount && refIdx >= 0) ? refIdx + 1 : 0;
    } else if (live || hold) {
        showMidi = tv.match.midi;
        showString = tv.match.stringNo;
    }
    if (showMidi >= 0) {
        const char* nm = tt::noteName(showMidi);
        s0.setFont(u8g2_font_logisoso42_tr);
        int w = s0.getStrWidth(nm);
        s0.drawStr(2, 52, nm);
        s0.setFont(u8g2_font_logisoso20_tr);
        snprintf(buf, sizeof(buf), "%d", tt::noteOctave(showMidi));
        s0.drawStr(4 + w, 62, buf);
        if (showString > 0) {
            // 줄 번호 배지
            s0.drawRBox(92, 14, 34, 42, 4);
            s0.setDrawColor(0);
            s0.setFont(u8g2_font_6x10_tf);
            s0.drawStr(100, 25, "STR");
            s0.setFont(u8g2_font_logisoso24_tr);
            snprintf(buf, sizeof(buf), "%d", showString);
            s0.drawStr(109 - s0.getStrWidth(buf) / 2, 52, buf);
            s0.setDrawColor(1);
        }
        if (hold) {
            // 소리가 멈춘 뒤: 점무늬로 흐리게
            s0.setDrawColor(0);
            for (int y = 0; y < 64; y += 2)
                for (int x = (y / 2) & 1; x < 128; x += 2) s0.drawPixel(x, y);
            s0.setDrawColor(1);
        }
    } else {
        s0.setFont(u8g2_font_logisoso32_tr);
        drawCentered(s0, 48, "--");
    }
    if (refPlaying) {
        s0.setFont(u8g2_font_6x10_tf);
        s0.drawStr(2, 9, "REF");
    }

    // ── OLED2+3: 센트 바늘 ──
    if (refPlaying) {
        U8G2& s1 = display.screen(1);
        s1.setFont(u8g2_font_7x13B_tr);
        snprintf(buf, sizeof(buf), "REF %s%d", tt::noteName(refMidi), tt::noteOctave(refMidi));
        drawCentered(s1, 30, buf);
        s1.setFont(u8g2_font_6x10_tf);
        if (refOct) {
            snprintf(buf, sizeof(buf), "buzzer +%d oct", refOct);
            drawCentered(s1, 48, buf);
        }
        U8G2& s2 = display.screen(2);
        s2.setFont(u8g2_font_6x10_tf);
        drawCentered(s2, 30, "BTN2 = next string");
    } else {
        drawNeedle(live, tv.cents);
    }

    // ── OLED4: 악기 · A4 · 줄 목록 · Hz ──
    U8G2& s3 = display.screen(3);
    s3.setFont(u8g2_font_7x13B_tr);
    s3.drawStr(0, 11, ins.name);
    s3.setFont(u8g2_font_6x10_tf);
    snprintf(buf, sizeof(buf), "A%d", (int)a4Hz());
    drawRight(s3, 127, 10, buf);
    if (ins.stringCount) {
        // 낮은 줄(큰 번호)부터 왼쪽에
        const int n = ins.stringCount;
        const int cw = 128 / n;
        for (int j = 0; j < n; j++) {
            int idx = n - 1 - j;
            int x0 = j * cw;
            bool sel = (showMidi >= 0) && (showString == idx + 1);
            const char* nm = tt::noteName(ins.midi[idx]);
            snprintf(buf, sizeof(buf), "%d", idx + 1);
            if (sel) s3.drawBox(x0 + 1, 15, cw - 2, 26);
            s3.setDrawColor(sel ? 0 : 1);
            int w = s3.getStrWidth(nm);
            s3.drawStr(x0 + (cw - w) / 2, 26, nm);
            w = s3.getStrWidth(buf);
            s3.drawStr(x0 + (cw - w) / 2, 38, buf);
            s3.setDrawColor(1);
        }
    } else {
        drawCentered(s3, 30, "any note");
    }
    // 아랫줄: 상태
    if (calActive) {
        snprintf(buf, sizeof(buf), "quiet... %lus", (unsigned long)((TT_NOISE_CAL_MS - (now - calStartMs)) / 1000 + 1));
    } else if (calDoneMs && now - calDoneMs < 2500) {
        snprintf(buf, sizeof(buf), "noise %.0f gate %.0f", calMaxRms, tv.gate);
    } else if (live && ins.stringCount && fabsf(tv.cents) > 50.0f) {
        snprintf(buf, sizeof(buf), "heard %s%d %.1fHz", tv.heard.name, tv.heard.octave, tv.freqHz);
    } else if (live || hold) {
        snprintf(buf, sizeof(buf), "%.2f Hz", tv.freqHz);
    } else {
        buf[0] = 0;
    }
    s3.drawStr(0, 62, buf);
    if (metro.running()) {
        snprintf(buf, sizeof(buf), "%c%d", (beatSeq & 1) ? '*' : ' ', metro.bpm());
        if (!(live || hold)) drawRight(s3, 127, 62, buf);
    }
}

static void drawMetro() {
    char buf[24];
    const uint32_t now = millis();
    for (int i = 0; i < 4; i++) display.screen(i).clearBuffer();
    const bool run = metro.running();
    const tt::Meter m = metro.meter();

    // OLED1: BPM
    U8G2& s0 = display.screen(0);
    s0.setFont(u8g2_font_logisoso42_tr);
    snprintf(buf, sizeof(buf), "%d", metro.bpm());
    drawCentered(s0, 50, buf);
    s0.setFont(u8g2_font_6x10_tf);
    drawCentered(s0, 63, "BPM");
    if (lastTapMs && now - lastTapMs < 2000) {
        snprintf(buf, sizeof(buf), "TAP %d", tapper.taps());
        s0.drawStr(0, 9, buf);
    }

    // OLED2: 빠르기말 + 박자
    U8G2& s1 = display.screen(1);
    s1.setFont(u8g2_font_logisoso20_tr);
    drawCentered(s1, 28, tt::tempoName(metro.bpm()));
    s1.setFont(u8g2_font_7x13B_tr);
    snprintf(buf, sizeof(buf), "%s  %s", tt::meterName(m), run ? "PLAY" : "STOP");
    drawCentered(s1, 52, buf);
    s1.setFont(u8g2_font_6x10_tf);
    drawCentered(s1, 63, cfg.sound ? "sound" : "silent");

    // OLED3: 진자 (박마다 좌우로 오간다)
    U8G2& s2 = display.screen(2);
    s2.drawHLine(4, 60, 120);
    s2.drawVLine(64, 56, 8);
    if (run) {
        float p = metro.phase(esp_timer_get_time());
        // 가속감: 끝에서 느리게 (코사인)
        float e = 0.5f - 0.5f * cosf(p * (float)M_PI);
        bool even = (beatSeq & 1) == 0;
        float pos = even ? e : 1.0f - e;
        int x = 8 + (int)lroundf(pos * 112.0f);
        s2.drawLine(64, 0, x, 48);
        s2.drawDisc(x, 48, 6);
    } else {
        s2.drawLine(64, 0, 64, 48);
        s2.drawDisc(64, 48, 6);
    }

    // OLED4: 박 점
    U8G2& s3 = display.screen(3);
    int n = tt::beatsPerBar(m);
    int bi = run ? beatIndex : -1;
    int gap = 128 / n;
    for (int i = 0; i < n; i++) {
        int cx = gap / 2 + i * gap;
        int r = (i == 0 && m != tt::Meter::None) ? 11 : ((m == tt::Meter::M6_8 && i == 3) ? 9 : 7);
        if (i == bi) s3.drawDisc(cx, 30, r);
        else s3.drawCircle(cx, 30, r);
    }
    s3.setFont(u8g2_font_6x10_tf);
    s3.drawStr(0, 63, run ? "BTN3 stop" : "BTN3 start");
    drawRight(s3, 127, 63, "BTN4 tap");

    // 무음 모드: 강박마다 반전, 그 외 박마다 위쪽 띠
    if (run && !cfg.sound && (int32_t)(flashUntilMs - now) > 0 && beatAccent != (uint8_t)tt::Accent::Strong) {
        for (int i = 0; i < 4; i++) {
            display.screen(i).setDrawColor(2);
            display.screen(i).drawBox(0, 0, 128, 6);
            display.screen(i).setDrawColor(1);
        }
    }
}

static void drawSettings() {
    char buf[24];
    for (int i = 0; i < 4; i++) display.screen(i).clearBuffer();
    const char* titles[kSettingItems] = {"A4 PITCH", "CLICK", "BEAT LED"};
    for (int i = 0; i < kSettingItems; i++) {
        U8G2& s = display.screen(i);
        s.setFont(u8g2_font_7x13B_tr);
        drawCentered(s, 14, titles[i]);
        s.setFont(u8g2_font_logisoso20_tr);
        if (i == 0) snprintf(buf, sizeof(buf), "%dHz", (int)a4Hz());
        else if (i == 1) snprintf(buf, sizeof(buf), "%s", cfg.sound ? "SOUND" : "SILENT");
        else snprintf(buf, sizeof(buf), "%s", cfg.led ? "ON" : "OFF");
        drawCentered(s, 48, buf);
        if (i == settingItem) s.drawRFrame(0, 0, 128, 64, 5), s.drawRFrame(1, 1, 126, 62, 5);
    }
    U8G2& s3 = display.screen(3);
    s3.setFont(u8g2_font_6x10_tf);
    s3.drawStr(0, 10, "BTN1 item");
    s3.drawStr(0, 22, "BTN2 -  BTN3 +");
    s3.drawStr(0, 34, "BTN4 done");
    snprintf(buf, sizeof(buf), "Tune&Tempo %s", TT_VERSION);
    s3.drawStr(0, 62, buf);
    // 4번 화면이 설정 항목이 아니므로 위 4줄은 설명
}

static void enterTuner() {
    mode = Mode::Tuner;
    tracker.reset();
    tv.active = false;
    samplesSinceHop = 0;
}

// ── 버튼 처리 (모드마다 다르게) ──────────────────────────────
static uint32_t heldSinceMs[ds::kNumButtons] = {0, 0, 0, 0};
static uint32_t lastRepeatMs[ds::kNumButtons] = {0, 0, 0, 0};

static void handleButtons() {
    buttons.update();
    uint8_t ev[ds::kNumButtons];
    for (int i = 0; i < ds::kNumButtons; i++) ev[i] = buttons.events(i);
    const uint32_t now = millis();

    switch (mode) {
        case Mode::Tuner:
            if (ev[0] & ds::BUTTON_SHORT) nextInstrument();
            if (ev[1] & ds::BUTTON_SHORT) playRefTone();
            if (ev[1] & ds::BUTTON_LONG) startNoiseCal();
            if (ev[2] & ds::BUTTON_SHORT) mode = Mode::Metro;
            if (ev[3] & ds::BUTTON_SHORT) {
                mode = Mode::Settings;
                settingItem = 0;
            }
            if (ev[3] & ds::BUTTON_LONG) {
                store.saveNow();
                metroStop();
                if (!ds::returnToLauncher()) Serial.println("# launcher not installed");
            }
            break;

        case Mode::Metro:
            // BTN1/BTN2: 누른 순간 1, 누르고 있으면 반복 (ButtonTiming 반복은 모든 버튼에 걸리므로 직접 한다)
            for (int b = 0; b < 2; b++) {
                int dir = b == 0 ? -1 : 1;
                if (ev[b] & ds::BUTTON_PRESS) {
                    heldSinceMs[b] = now;
                    lastRepeatMs[b] = now;
                    setBpm(metro.bpm() + dir);
                } else if (buttons.isPressed(b) && heldSinceMs[b] && now - heldSinceMs[b] > TT_REPEAT_DELAY_MS &&
                           now - lastRepeatMs[b] >= TT_REPEAT_MS) {
                    lastRepeatMs[b] = now;
                    int step = (now - heldSinceMs[b] > 2500) ? 5 : 1;
                    int v = metro.bpm() + dir * step;
                    if (step == 5) v = (v / 5) * 5;
                    setBpm(v);
                }
                if (!buttons.isPressed(b)) heldSinceMs[b] = 0;
            }
            if (ev[2] & ds::BUTTON_SHORT) {
                if (metro.running()) metroStop();
                else metroStart();
            }
            if (ev[2] & ds::BUTTON_LONG) setMeter(tt::nextMeter(metro.meter()));
            if (ev[3] & ds::BUTTON_PRESS) {
                // 탭 템포: 누른 순간의 시각을 쓴다 (놓는 시각은 손마다 다르다)
                lastTapMs = now;
                int bpm = tapper.tap(esp_timer_get_time());
                if (bpm > 0) setBpm(bpm);
            }
            if (ev[3] & ds::BUTTON_LONG) {
                tapper.reset();
                enterTuner();
            }
            break;

        case Mode::Settings:
            if (ev[0] & ds::BUTTON_SHORT) settingItem = (settingItem + 1) % kSettingItems;
            for (int b = 1; b <= 2; b++) {
                if (!(ev[b] & ds::BUTTON_SHORT)) continue;
                int dir = b == 1 ? -1 : 1;
                if (settingItem == 0) {
                    int v = (int)a4Hz() + dir;
                    if (v < TT_A4_MIN) v = TT_A4_MIN;
                    if (v > TT_A4_MAX) v = TT_A4_MAX;
                    cfg.a4Ofs = (uint8_t)(v - 400);
                } else if (settingItem == 1) {
                    cfg.sound = !cfg.sound;
                } else {
                    cfg.led = !cfg.led;
                }
                store.setDirty();
            }
            if (ev[3] & ds::BUTTON_SHORT) {
                store.saveNow();
                enterTuner();
            }
            break;
    }
}

// ── setup / loop ─────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    pinMode(TT_LED_PIN, OUTPUT);
    digitalWrite(TT_LED_PIN, HIGH);

    store.begin("tunetempo", &cfg, kFields, sizeof(kFields) / sizeof(kFields[0]), 3000);
    metro.setBpm(cfg.bpm);
    metro.setMeter((tt::Meter)cfg.meter);

    display.begin();
    buzzer.begin();
    buttons.begin(ds::ButtonTiming());

    U8G2& s0 = display.screen(0);
    s0.setFont(u8g2_font_7x13B_tr);
    s0.drawStr(0, 14, "Tune & Tempo");
    s0.setFont(u8g2_font_6x10_tf);
    s0.drawStr(0, 30, TT_VERSION);
    display.push();

    esp_timer_create_args_t ta = {};
    ta.callback = onMetroTimer;
    ta.name = "metro";
    esp_timer_create(&ta, &metroTimer);

    tt::YinConfig yc;
    yc.windowSize = TT_YIN_WINDOW;
    yc.minFreqHz = TT_YIN_MIN_HZ;
    yc.maxFreqHz = TT_YIN_MAX_HZ;
    yc.threshold = TT_YIN_THRESHOLD;
    yin = new tt::Yin(yc);
    if (!audio.begin()) {
        Serial.println("# ADC init FAILED");
        s0.drawStr(0, 44, "MIC init FAILED");
        display.push();
        delay(2000);
    }
    Serial.printf("# Tune&Tempo %s  %s A4=%d  %d BPM %s %s\n", TT_VERSION, tt::instrument(preset()).name,
                  (int)a4Hz(), cfg.bpm, tt::meterName((tt::Meter)cfg.meter), cfg.sound ? "sound" : "silent");
    Serial.println("# T,ms,active,freq,string,target,cents,rms,gate,yin_us");
}

void loop() {
    handleButtons();

    int n = audio.poll();
    samplesSinceHop += n;
    if (samplesSinceHop >= TT_YIN_HOP && audio.totalOut() >= TT_YIN_WINDOW) {
        samplesSinceHop = 0;
        // 튜너 화면이 아닐 때·부저 직후에는 분석하지 않는다 (잡음 측정 중이면 계속)
        if ((mode == Mode::Tuner && !blanked()) || calActive) analyzeHop();
        else audio.takeStats();
    }

    const uint32_t now = millis();
    // 박 표시 (콜백이 올린 순번을 본다)
    if (beatSeq != seenBeatSeq) {
        seenBeatSeq = beatSeq;
        flashUntilMs = now + TT_FLASH_MS;
        ledOffMs = now + TT_LED_MS;
        if (mode == Mode::Metro && !cfg.sound && beatAccent == (uint8_t)tt::Accent::Strong && !inverted) {
            display.setInversion(true);
            inverted = true;
        }
    }
    if (ledOffMs && (int32_t)(now - ledOffMs) >= 0) {
        digitalWrite(TT_LED_PIN, HIGH);
        ledOffMs = 0;
    }
    if (inverted && (int32_t)(now - flashUntilMs) >= 0) {
        display.setInversion(false);
        inverted = false;
    }
    if (refUntilMs && (int32_t)(now - refUntilMs) > (int32_t)TT_CLICK_BLANK_MS) {
        refUntilMs = 0;
        tracker.reset();   // 부저 소리가 남긴 상태를 버린다
    }

    static uint32_t lastDraw = 0;
    const uint32_t period = mode == Mode::Metro ? TT_METRO_DISPLAY_MS : TT_DISPLAY_MS;
    if (now - lastDraw >= period) {
        lastDraw = now;
        if (mode == Mode::Tuner) drawTuner();
        else if (mode == Mode::Metro) drawMetro();
        else drawSettings();
        display.push();
    }
    if (n == 0) delay(1);
}
