// worynim@gmail.com
/**
 * @file Tune_Tempo.ino
 * @brief Tune & Tempo 0.1.1 — 악기 튜너 + 메트로놈
 * @details GPIO 0 마이크(ADC 32kHz → FIR → 16kHz → YIN)로 음높이를 재고,
 *          악기 프리셋(기타·베이스·우쿨렐레·바이올린·크로매틱)에 맞춰 목표 음·옥타브·줄 번호를 보여 준다.
 *          메트로놈은 esp_timer 원샷으로 절대 시각에 맞춰 울리고, 무음 모드에서는 화면·LED로 박을 보여 준다.
 *
 * 버튼 규칙 (화면을 누르면 그 아래 버튼이 눌린다 → 화면마다 아래 띠에 자기 버튼 역할을 적는다)
 *   BTN1 = 이 모드의 "고르기/주 동작"   BTN2 = − / 아래   BTN3 = + / 위   BTN4 = 다음 모드
 *   BTN4 길게 = 런처로 (모든 모드 공통)
 *
 *            BTN1                    BTN2           BTN3           BTN4
 *   튜너     악기 바꾸기              기준음 낮은 줄  기준음 높은 줄  → 메트로놈
 *   메트로놈 시작/정지 (길게: 탭 템포) BPM −          BPM +          → 설정
 *   설정     다음 항목                값 −           값 +           → 튜너
 *   설정 항목: A4 (430~450Hz), 박자, 클릭 소리, LED, 잡음 측정
 *   BTN2/BTN3 누르고 있으면 BPM이 빠르게 바뀐다.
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

// ── 화면 모드 ────────────────────────────────────────────────
// 첫 함수 정의보다 앞에 둔다: Arduino가 자동 프로토타입을 첫 함수 앞에 넣는다.
enum class Mode : uint8_t { Tuner, Metro, Settings };

static inline float a4Hz() { return 400.0f + cfg.a4Ofs; }
static inline tt::Preset preset() { return (tt::Preset)cfg.preset; }

static Mode mode = Mode::Tuner;
static int settingItem = 0;
static const int kSettingItems = 5;
static bool tapMode = false;   ///< 메트로놈 탭 템포 중 (BTN1 누를 때마다 탭)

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

/** @param dir -1 = 낮은 쪽, +1 = 높은 쪽 (처음 누르면 방금 친 줄, 없으면 가장 낮은 줄) */
static void playRefTone(int dir) {
    const tt::Instrument& ins = tt::instrument(preset());
    const uint32_t now = millis();
    const bool again = refPressMs && now - refPressMs < 5000;
    const bool recent = tv.everActive && now - tv.lastActiveMs < 10000;
    refPressMs = now;
    if (ins.stringCount == 0) {
        if (again && refMidi > 0) refMidi += dir;
        else refMidi = recent ? tv.match.midi : 69;
        if (refMidi < 28) refMidi = 28;
        if (refMidi > 88) refMidi = 88;
    } else {
        const int n = ins.stringCount;
        if (again && refIdx >= 0) refIdx = (refIdx + (dir > 0 ? n - 1 : 1)) % n;   // 높은 줄 = 작은 번호
        else if (recent && tv.match.index >= 0) refIdx = tv.match.index;
        else refIdx = n - 1;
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
static const int kBodyH = 53;   ///< 버튼 이름표 띠(54~63) 위가 본문

static void drawCentered(U8G2& s, int y, const char* str) {
    int w = s.getStrWidth(str);
    s.drawStr((128 - w) / 2, y, str);
}

static void drawRight(U8G2& s, int xRight, int y, const char* str) { s.drawStr(xRight - s.getStrWidth(str), y, str); }

/**
 * 화면 아래 띠에 그 화면(=버튼)의 역할을 적는다. 모든 모드에서 같은 모양·같은 자리.
 * 누르고 있는 동안은 띠를 비워(테두리만) 눌렸다는 걸 보여 준다.
 */
static void drawKey(int idx, const char* label, const char* hold = nullptr) {
    U8G2& s = display.screen(idx);
    const bool pressed = buttons.isPressed(idx);
    s.setFont(u8g2_font_5x8_tr);
    if (pressed) s.drawRFrame(0, 54, 128, 10, 3);
    else s.drawRBox(0, 54, 128, 10, 3);
    s.setDrawColor(pressed ? 1 : 0);
    if (hold) {
        s.drawStr(4, 62, label);
        drawRight(s, 124, 62, hold);
    } else {
        drawCentered(s, 62, label);
    }
    s.setDrawColor(1);
}

static const char* modeName(Mode m) {
    return m == Mode::Tuner ? "TUNER" : (m == Mode::Metro ? "METRONOME" : "SETUP");
}
static Mode nextMode(Mode m) {
    return m == Mode::Tuner ? Mode::Metro : (m == Mode::Metro ? Mode::Settings : Mode::Tuner);
}

/** BTN4 이름표: 다음 모드 이름 + 길게 = 런처 */
static void drawModeKey() {
    char buf[20];
    snprintf(buf, sizeof(buf), "> %s", nextMode(mode) == Mode::Metro ? "METRO" : modeName(nextMode(mode)));
    drawKey(3, buf, "hold:EXIT");
}

/** 메트로놈·설정의 OLED4 본문: 세 모드 중 지금 위치 */
static void drawModeList() {
    U8G2& s = display.screen(3);
    s.setFont(u8g2_font_7x13B_tr);
    const Mode ms[3] = {Mode::Tuner, Mode::Metro, Mode::Settings};
    for (int i = 0; i < 3; i++) {
        int y = 2 + i * 17;
        bool cur = ms[i] == mode;
        if (cur) s.drawRBox(8, y, 112, 15, 3);
        s.setDrawColor(cur ? 0 : 1);
        drawCentered(s, y + 12, modeName(ms[i]));
        s.setDrawColor(1);
    }
}

/** OLED2: ±50센트 바늘 (1.2px/센트, 가운데 64) */
static void drawNeedle(bool live, float cents) {
    U8G2& s = display.screen(1);
    for (int c = -50; c <= 50; c += 10) {
        int x = 64 + c * 6 / 5;
        int h = (c == 0) ? 12 : (c % 50 == 0 ? 8 : 4);
        s.drawVLine(x, 52 - h, h);
    }
    s.drawHLine(4, 51, 121);
    s.drawFrame(64 - 5, 15, 11, 26);   // 맞음 구간 (±3센트 ≈ ±4px)
    s.setFont(u8g2_font_5x8_tr);
    s.drawStr(0, 8, "-50");
    drawRight(s, 127, 8, "+50");
    if (live) {
        float c = cents;
        if (c > 50) c = 50;
        if (c < -50) c = -50;
        int x = 64 + (int)lroundf(c * 1.2f);
        if (fabsf(cents) > 50.0f) {
            if (cents > 0) s.drawTriangle(x - 8, 18, x - 8, 38, x + 1, 28);
            else s.drawTriangle(x + 8, 18, x + 8, 38, x - 1, 28);
        } else {
            s.drawBox(x - 2, 12, 5, 34);
        }
        if (fabsf(cents) <= TT_IN_TUNE_CENTS) {
            s.setDrawColor(2);
            s.drawBox(0, 0, 128, kBodyH);
            s.setDrawColor(1);
        }
    }
}

/** OLED3: 큰 센트 숫자 + 어느 쪽으로 돌릴지 + Hz */
static void drawCentsPanel(bool live, bool hold, float cents) {
    char buf[24];
    U8G2& s = display.screen(2);
    if (!live && !hold) {
        s.setFont(u8g2_font_7x13B_tr);
        drawCentered(s, 24, "play a string");
        s.setFont(u8g2_font_6x10_tf);
        drawCentered(s, 42, "or BTN2/3 = ref");
        return;
    }
    const bool inTune = fabsf(cents) <= TT_IN_TUNE_CENTS;
    s.setFont(u8g2_font_logisoso24_tr);
    snprintf(buf, sizeof(buf), "%+.0f", cents);
    int w = s.getStrWidth(buf);
    s.drawStr(4, 28, buf);
    s.setFont(u8g2_font_6x10_tf);
    s.drawStr(8 + w, 28, "cents");
    s.setFont(u8g2_font_7x13B_tr);
    const char* dir = inTune ? "IN TUNE" : (cents < 0 ? "LOW: tighten" : "HIGH: loosen");
    s.drawStr(4, 46, dir);
    s.setFont(u8g2_font_5x8_tr);
    snprintf(buf, sizeof(buf), "%.1fHz", tv.freqHz);
    drawRight(s, 127, 8, buf);
    if (inTune && live) {
        s.setDrawColor(2);
        s.drawBox(0, 33, 128, 16);
        s.setDrawColor(1);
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

    // ── OLED1: 악기 이름 + 목표 음·옥타브 + 줄 번호 ──  [BTN1 = 악기]
    U8G2& s0 = display.screen(0);
    s0.setFont(u8g2_font_7x13B_tr);
    s0.drawStr(0, 11, ins.name);
    if (refPlaying) {
        s0.setFont(u8g2_font_6x10_tf);
        drawRight(s0, 127, 10, "REF");
    }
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
        s0.setFont(u8g2_font_logisoso32_tr);
        int w = s0.getStrWidth(nm);
        s0.drawStr(2, 50, nm);
        s0.setFont(u8g2_font_logisoso16_tr);
        snprintf(buf, sizeof(buf), "%d", tt::noteOctave(showMidi));
        s0.drawStr(5 + w, 50, buf);
        if (showString > 0) {
            s0.drawRBox(94, 15, 33, 36, 4);
            s0.setDrawColor(0);
            s0.setFont(u8g2_font_5x8_tr);
            s0.drawStr(103, 24, "STR");
            s0.setFont(u8g2_font_logisoso20_tr);
            snprintf(buf, sizeof(buf), "%d", showString);
            s0.drawStr(110 - s0.getStrWidth(buf) / 2, 47, buf);
            s0.setDrawColor(1);
        }
        if (hold) {
            s0.setDrawColor(0);
            for (int y = 14; y < kBodyH; y += 2)
                for (int x = (y / 2) & 1; x < 128; x += 2) s0.drawPixel(x, y);
            s0.setDrawColor(1);
        }
    } else {
        s0.setFont(u8g2_font_logisoso24_tr);
        drawCentered(s0, 44, "--");
    }
    drawKey(0, "INSTRUMENT");

    // ── OLED2+3: 센트 바늘 ──  [BTN2/BTN3 = 기준음 낮은/높은 쪽]
    if (refPlaying) {
        U8G2& s1 = display.screen(1);
        s1.setFont(u8g2_font_logisoso20_tr);
        snprintf(buf, sizeof(buf), "%s%d", tt::noteName(refMidi), tt::noteOctave(refMidi));
        drawCentered(s1, 36, buf);
        s1.setFont(u8g2_font_6x10_tf);
        drawCentered(s1, 10, "reference tone");
        U8G2& s2 = display.screen(2);
        s2.setFont(u8g2_font_7x13B_tr);
        if (showString > 0) {
            snprintf(buf, sizeof(buf), "string %d", showString);
            drawCentered(s2, 24, buf);
        }
        if (refOct) {
            s2.setFont(u8g2_font_6x10_tf);
            snprintf(buf, sizeof(buf), "buzzer +%d oct", refOct);
            drawCentered(s2, 42, buf);
        }
    } else {
        drawNeedle(live, tv.cents);
        drawCentsPanel(live, hold, tv.cents);
    }
    drawKey(1, ins.stringCount ? "< LOWER REF" : "< REF -1");
    drawKey(2, ins.stringCount ? "HIGHER REF >" : "REF +1 >");

    // ── OLED4: 줄 목록 · A4 · Hz ──  [BTN4 = 다음 모드]
    U8G2& s3 = display.screen(3);
    s3.setFont(u8g2_font_6x10_tf);
    if (ins.stringCount) {
        const int n = ins.stringCount;
        const int cw = 128 / n;
        for (int j = 0; j < n; j++) {
            int idx = n - 1 - j;   // 낮은 줄(큰 번호)부터 왼쪽에
            int x0 = j * cw;
            bool sel = (showMidi >= 0) && (showString == idx + 1);
            const char* nm = tt::noteName(ins.midi[idx]);
            snprintf(buf, sizeof(buf), "%d", idx + 1);
            if (sel) s3.drawRBox(x0 + 1, 0, cw - 2, 26, 2);
            s3.setDrawColor(sel ? 0 : 1);
            s3.drawStr(x0 + (cw - s3.getStrWidth(nm)) / 2, 11, nm);
            s3.drawStr(x0 + (cw - s3.getStrWidth(buf)) / 2, 23, buf);
            s3.setDrawColor(1);
        }
    } else {
        drawCentered(s3, 16, "any note");
    }
    if (calActive) {
        snprintf(buf, sizeof(buf), "quiet... %lus", (unsigned long)((TT_NOISE_CAL_MS - (now - calStartMs)) / 1000 + 1));
    } else if (live && ins.stringCount && fabsf(tv.cents) > 50.0f) {
        snprintf(buf, sizeof(buf), "heard %s%d", tv.heard.name, tv.heard.octave);
    } else {
        buf[0] = 0;
    }
    s3.drawStr(0, 41, buf);
    snprintf(buf, sizeof(buf), "A4=%d", (int)a4Hz());
    drawRight(s3, 127, 41, buf);
    if (metro.running()) {
        snprintf(buf, sizeof(buf), "%s metro %d", (beatSeq & 1) ? "*" : " ", metro.bpm());
        drawRight(s3, 127, 51, buf);
    }
    drawModeKey();
}

static void drawMetro() {
    char buf[24];
    const uint32_t now = millis();
    for (int i = 0; i < 4; i++) display.screen(i).clearBuffer();
    const bool run = metro.running();
    const tt::Meter m = metro.meter();

    // OLED1: 시작/정지 상태 + 박 점  [BTN1 = 시작/정지, 길게 = 탭]
    U8G2& s0 = display.screen(0);
    if (tapMode) {
        s0.setFont(u8g2_font_logisoso24_tr);
        drawCentered(s0, 30, "TAP");
        s0.setFont(u8g2_font_6x10_tf);
        snprintf(buf, sizeof(buf), "%d taps", tapper.taps());
        drawCentered(s0, 46, buf);
        drawKey(0, "TAP HERE");
    } else {
        s0.setFont(u8g2_font_7x13B_tr);
        s0.drawStr(0, 11, run ? "PLAYING" : "STOPPED");
        s0.setFont(u8g2_font_6x10_tf);
        drawRight(s0, 127, 10, cfg.sound ? "sound" : "silent");
        int n = tt::beatsPerBar(m);
        int bi = run ? beatIndex : -1;
        int gap = 128 / n;
        for (int i = 0; i < n; i++) {
            int cx = gap / 2 + i * gap;
            int r = (i == 0 && m != tt::Meter::None) ? 10 : ((m == tt::Meter::M6_8 && i == 3) ? 8 : 6);
            if (i == bi) s0.drawDisc(cx, 33, r);
            else s0.drawCircle(cx, 33, r);
        }
        drawKey(0, run ? "STOP" : "START", "hold:TAP");
    }

    // OLED2: BPM 숫자  [BTN2 = BPM −]
    U8G2& s1 = display.screen(1);
    s1.setFont(u8g2_font_logisoso32_tr);
    snprintf(buf, sizeof(buf), "%d", metro.bpm());
    drawCentered(s1, 40, buf);
    s1.setFont(u8g2_font_6x10_tf);
    drawCentered(s1, 51, "BPM");
    drawKey(1, "- BPM");

    // OLED3: 빠르기말·박자 + 진자  [BTN3 = BPM +]
    U8G2& s2 = display.screen(2);
    s2.setFont(u8g2_font_7x13B_tr);
    snprintf(buf, sizeof(buf), "%s %s", tt::tempoName(metro.bpm()), tt::meterName(m));
    drawCentered(s2, 11, buf);
    s2.drawHLine(14, 51, 100);
    float pos = 0.5f;
    if (run) {
        float p = metro.phase(esp_timer_get_time());
        float e = 0.5f - 0.5f * cosf(p * (float)M_PI);
        pos = ((beatSeq & 1) == 0) ? e : 1.0f - e;
    }
    int x = 16 + (int)lroundf(pos * 96.0f);
    s2.drawLine(64, 14, x, 44);
    s2.drawDisc(x, 45, 4);
    drawKey(2, "BPM +");

    // OLED4: 모드 위치  [BTN4 = 다음 모드]
    drawModeList();
    drawModeKey();

    // 무음 모드: 강박 외 박마다 위쪽 띠 깜빡임 (강박은 loop에서 화면 전체 반전)
    if (run && !cfg.sound && (int32_t)(flashUntilMs - now) > 0 && beatAccent != (uint8_t)tt::Accent::Strong) {
        for (int i = 0; i < 4; i++) {
            display.screen(i).setDrawColor(2);
            display.screen(i).drawBox(0, 0, 128, 6);
            display.screen(i).setDrawColor(1);
        }
    }
}

static const char* const kItemNames[kSettingItems] = {"A4 PITCH", "BEAT", "CLICK", "BEAT LED", "NOISE CAL"};

static void drawSettings() {
    char buf[32];
    const uint32_t now = millis();
    for (int i = 0; i < 4; i++) display.screen(i).clearBuffer();

    // OLED1: 항목 이름  [BTN1 = 다음 항목]
    U8G2& s0 = display.screen(0);
    s0.setFont(u8g2_font_6x10_tf);
    snprintf(buf, sizeof(buf), "item %d/%d", settingItem + 1, kSettingItems);
    s0.drawStr(0, 10, buf);
    s0.setFont(u8g2_font_logisoso16_tr);
    drawCentered(s0, 40, kItemNames[settingItem]);
    drawKey(0, "NEXT ITEM");

    // OLED2: 값  [BTN2 = −]   OLED3: 설명  [BTN3 = +]
    U8G2& s1 = display.screen(1);
    U8G2& s2 = display.screen(2);
    s1.setFont(u8g2_font_logisoso24_tr);
    s2.setFont(u8g2_font_6x10_tf);
    const char* hint1 = "";
    const char* hint2 = "";
    switch (settingItem) {
        case 0:
            snprintf(buf, sizeof(buf), "%d", (int)a4Hz());
            hint1 = "A4 reference (Hz)";
            hint2 = "430 - 450";
            break;
        case 1:
            snprintf(buf, sizeof(buf), "%s", tt::meterName(metro.meter()));
            hint1 = "metronome beat";
            hint2 = "-- = no accent";
            break;
        case 2:
            snprintf(buf, sizeof(buf), "%s", cfg.sound ? "SOUND" : "SILENT");
            hint1 = "metronome click";
            hint2 = "silent = screen flash";
            break;
        case 3:
            snprintf(buf, sizeof(buf), "%s", cfg.led ? "ON" : "OFF");
            hint1 = "board LED on beat";
            break;
        default:
            if (calActive)
                snprintf(buf, sizeof(buf), "%lus", (unsigned long)((TT_NOISE_CAL_MS - (now - calStartMs)) / 1000 + 1));
            else if (calDoneMs)
                snprintf(buf, sizeof(buf), "%.0f", tv.gate);
            else
                snprintf(buf, sizeof(buf), "--");
            hint1 = calActive ? "keep quiet..." : "press - or + to start";
            hint2 = calDoneMs && !calActive ? "gate (rms)" : "3 s, keep quiet";
            break;
    }
    drawCentered(s1, 38, buf);
    drawCentered(s2, 24, hint1);
    drawCentered(s2, 40, hint2);
    drawKey(1, "-");
    drawKey(2, "+");

    drawModeList();
    drawModeKey();
}

static void drawAll() {
    if (mode == Mode::Tuner) drawTuner();
    else if (mode == Mode::Metro) drawMetro();
    else drawSettings();
}

static void enterMode(Mode m) {
    if (mode == Mode::Settings) store.saveNow();
    tapMode = false;
    mode = m;
    if (m == Mode::Tuner) {
        tracker.reset();
        tv.active = false;
        samplesSinceHop = 0;
    }
    if (m == Mode::Settings) settingItem = 0;
}

// ── 버튼 처리 ────────────────────────────────────────────────
static uint32_t heldSinceMs[ds::kNumButtons] = {0, 0, 0, 0};
static uint32_t lastRepeatMs[ds::kNumButtons] = {0, 0, 0, 0};

static void handleButtons() {
    buttons.update();
    uint8_t ev[ds::kNumButtons];
    for (int i = 0; i < ds::kNumButtons; i++) ev[i] = buttons.events(i);
    const uint32_t now = millis();

    // BTN4: 모든 모드 공통 — 짧게 = 다음 모드, 길게 = 런처
    if (ev[3] & ds::BUTTON_LONG) {
        store.saveNow();
        metroStop();
        if (!ds::returnToLauncher()) Serial.println("# launcher not installed");
        return;
    }
    if (ev[3] & ds::BUTTON_SHORT) {
        enterMode(nextMode(mode));
        return;
    }

    switch (mode) {
        case Mode::Tuner:
            if (ev[0] & ds::BUTTON_SHORT) nextInstrument();
            if (ev[1] & ds::BUTTON_SHORT) playRefTone(-1);
            if (ev[2] & ds::BUTTON_SHORT) playRefTone(+1);
            break;

        case Mode::Metro:
            if (tapMode) {
                if (ev[0] & ds::BUTTON_PRESS) {
                    lastTapMs = now;
                    int bpm = tapper.tap(esp_timer_get_time());
                    if (bpm > 0) setBpm(bpm);
                }
                if (now - lastTapMs > 2500) {
                    tapMode = false;
                    if (tapper.taps() >= 2 && !metro.running()) metroStart();
                }
            } else {
                if (ev[0] & ds::BUTTON_SHORT) {
                    if (metro.running()) metroStop();
                    else metroStart();
                }
                if (ev[0] & ds::BUTTON_LONG) {
                    tapMode = true;
                    tapper.reset();
                    lastTapMs = now;
                }
            }
            // BTN2/BTN3: 누른 순간 ±1, 누르고 있으면 반복 (2.5초 넘으면 5씩)
            for (int b = 1; b <= 2; b++) {
                int dir = b == 1 ? -1 : 1;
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
            break;

        case Mode::Settings:
            if (ev[0] & ds::BUTTON_SHORT) settingItem = (settingItem + 1) % kSettingItems;
            for (int b = 1; b <= 2; b++) {
                if (!(ev[b] & ds::BUTTON_SHORT)) continue;
                int dir = b == 1 ? -1 : 1;
                switch (settingItem) {
                    case 0: {
                        int v = (int)a4Hz() + dir;
                        if (v < TT_A4_MIN) v = TT_A4_MIN;
                        if (v > TT_A4_MAX) v = TT_A4_MAX;
                        cfg.a4Ofs = (uint8_t)(v - 400);
                        break;
                    }
                    case 1: {
                        int n = (int)tt::Meter::Count;
                        setMeter((tt::Meter)(((int)metro.meter() + dir + n) % n));
                        break;
                    }
                    case 2: cfg.sound = !cfg.sound; break;
                    case 3: cfg.led = !cfg.led; break;
                    default:
                        if (!calActive) startNoiseCal();
                        break;
                }
                store.setDirty();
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
        drawAll();
        display.push();
    }
    if (n == 0) delay(1);
}
