// worynim@gmail.com
/**
 * @file Morse_Trainer.ino
 * @brief 모스 부호 연습기 — 화면 하나를 전신 키처럼 눌러 치면 소리가 나고 글자로 풀어 보여 준다
 * @details 화면 배치 (오른손 기본, 설정 HAND로 좌우 반전 — 키는 항상 바깥 끝 화면):
 *            화면 4 = 키 (누르는 동안 부저 = 사이드톤)
 *            화면 3 = 지금 치는 점·선, 예상 글자, 누른 길이 막대 (점/선 경계 눈금), 속도
 *            화면 1·2 = 모드에 따라 풀이 글 / 문제·점수 / 설정 목록
 *          화면 1~3 아래 띠에 그 화면(=버튼)의 역할을 적는다. 누르고 있으면 띠가 비워진다.
 *
 *          모드 (화면 1 짧게 = 다음 모드 FREE → PRACTICE → WORDS → SETUP. 길게 눌러도 아무 일 없음):
 *            FREE     자유 치기. 화면 2 = 한 글자 지우기(길게 = 모두), 화면 3 = 친 글 다시 듣기.
 *                     점 8개 이상(정정 부호)도 한 글자 지우기.
 *            PRACTICE Koch 순서 레벨만큼의 글자를 문제로 낸다. 맞히면 다음, 틀리면 정답 부호를 보여 주고 다시.
 *                     자주 틀린 글자가 더 자주 나온다. 화면 2 = 건너뛰기, 화면 3 = 문제 소리 듣기.
 *                     AUTO LV가 켜져 있으면 최근 20개 중 90% 이상 맞힐 때 레벨 +1, 새 글자를 바로 낸다.
 *            WORDS    단어를 문제로 낸다. 글자를 맞게 치면 다음 글자, 틀리면 그 단어는 틀림으로 남기고 같은 글자를 다시.
 *                     마지막 글자까지 치면 다음 단어. 화면 2 = 건너뛰기, 화면 3 = 단어 소리 듣기.
 *                     난이도 WORD LV 1~5 (2~3글자 / 4글자 / 5글자 / 6~7글자 / 무전 약어). AUTO LV가 켜져 있으면
 *                     최근 10단어 중 8개 이상 실수 없이 맞힐 때 레벨 +1.
 *            SETUP    키 = 다음 항목, 화면 2 = −, 화면 3 = + (누르고 있으면 반복).
 *                     SPEED(AUTO/5~40 WPM) · TONE · SOUND · LEVEL · AUTO LV · WORD LV · HINT · HAND
 *
 *          버튼이나 키 입력이 5분 동안 없으면 화면을 끈다. 꺼진 화면을 깨우는 첫 누름(키 포함)은 깨우기만 하고 소리도 내지 않는다.
 *
 *          런처 진입은 USB를 뺐다가 BTN1을 누른 채 연결하거나 리셋하고, BTN1을 2초 더 누르고 있기뿐이다 (앱 안에서는 가지 않는다).
 *
 *          속도 AUTO: 최근 누름 길이로 점·선 길이를 스스로 맞춘다 (keyer.h).
 *          키는 1ms 주기 태스크가 직접 읽어(5ms 안정) 눌림·놓임 시각을 큐로 보내고, 판정은 메인 루프가 한다.
 *          판정·연습·글 기록은 순수 C++(keyer/practice/text_log/morse_code, 호스트 테스트 test/).
 *          화면·버튼·부저·설정 저장은 DeskStreamCore를 쓴다.
 */
#include <Arduino.h>
#include <DeskStreamCore.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#else
#include <esp_system.h>
#endif
#include "config.h"
#include "keyer.h"
#include "morse_code.h"
#include "practice.h"
#include "text_log.h"
#include "word_list.h"
#include "word_practice.h"

using namespace mt;

// Arduino 자동 프로토타입보다 앞에 둔다
enum class Mode : uint8_t { Free = 0, Practice = 1, Setup = 2, Words = 3 };   ///< 저장값 호환: 번호는 바꾸지 않는다
enum Item : uint8_t { ItSpeed, ItTone, ItSound, ItLevel, ItAutoLevel, ItWordLevel, ItHint, ItHand, ItCount };

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;
static ds::ScreenSleep screenSleep;   // 기본 5분

// ---------------------------------------------------------------- 설정 (NVS "morse")
struct Settings {
    uint8_t mode = (uint8_t)Mode::Free;   ///< 마지막 모드 (FREE/PRACTICE/WORDS)
    uint8_t wpm = 0;                      ///< 0 = AUTO, 그 밖 = 고정 WPM
    uint8_t dotMs = 1200 / kDefaultWpm;   ///< AUTO가 마지막으로 배운 점 길이
    uint8_t tone = kDefaultTone;          ///< × 10 Hz
    bool sound = true;
    uint8_t level = kDefaultLevel;
    bool autoLevel = true;                ///< 최근 답이 좋으면 레벨 +1 (연습·단어 공통)
    uint8_t wordLevel = kDefaultWordLevel;   ///< 단어 맞추기 난이도 1~5
    bool hint = true;
    bool leftHand = false;
};
static Settings cfg;

static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, mode, "mode", "mode", 0, 3, nullptr),
    DS_CFG_U8(Settings, wpm, "wpm", "wpm", 0, kMaxWpm, nullptr),
    DS_CFG_U8(Settings, dotMs, "dot", "dot", kMinDotMs, kMaxDotMs, nullptr),
    DS_CFG_U8(Settings, tone, "tone", "tone", kMinTone, kMaxTone, nullptr),
    DS_CFG_BOOL(Settings, sound, "sound", "sound", nullptr),
    DS_CFG_U8(Settings, level, "level", "level", kMinLevel, kMaxLevel, nullptr),
    DS_CFG_BOOL(Settings, autoLevel, "autolv", "autolv", nullptr),
    DS_CFG_U8(Settings, wordLevel, "wordlv", "wordlv", 1, kWordLevels, nullptr),
    DS_CFG_BOOL(Settings, hint, "hint", "hint", nullptr),
    DS_CFG_BOOL(Settings, leftHand, "lefthand", "lefthand", nullptr),
};

static uint16_t toneHz() { return (uint16_t)(cfg.tone * kToneStepHz); }

// ---------------------------------------------------------------- 화면 배치
// 키에서 가까운 순서: P0 = 키, P1 = 옆(지금 치는 것 / "+"), P2 = 가운데("−"), P3 = 반대쪽 끝(모드)
static uint8_t pos(int p) { return cfg.leftHand ? (uint8_t)p : (uint8_t)(3 - p); }
static uint8_t keyIdx() { return pos(0); }
/** 화면 1·2 영역을 읽는 순서(왼쪽 → 오른쪽)로: 첫째, 둘째 */
static uint8_t textFirst() { return cfg.leftHand ? pos(2) : pos(3); }
static uint8_t textSecond() { return cfg.leftHand ? pos(3) : pos(2); }

// ---------------------------------------------------------------- 상태
static Mode mode = Mode::Free;
static Keyer keyer;
static Practice practice;
static WordPractice words;
static TextLog textLog;
static uint8_t setupItem = ItSpeed;

static char lastPattern[kMaxElements + 1] = {0};   ///< 마지막으로 끝난 글자의 부호 (화면 3)
static char lastChar = 0;                          ///< 그 풀이 ('?' = 표에 없음)
static bool lastErase = false;                     ///< 마지막 이벤트가 정정 부호였나

// 연습 채점 결과
static bool fbShow = false, fbOk = false;
static uint32_t nextTargetAt = 0;   ///< 0 = 없음
static uint32_t levelUpUntil = 0;   ///< "LEVEL UP!" 표시 끝 시각 (0 = 없음)

static bool dirty = true;

// ---------------------------------------------------------------- 키 (1ms 태스크 → 큐)
struct KeyEdge {
    uint32_t t;
    bool down;
};
static QueueHandle_t keyQueue;
static volatile bool keyEnabled = true;    ///< SETUP에서는 키를 치기로 쓰지 않는다
static volatile uint8_t keyPin = 9;
static volatile bool keyMuted = false;     ///< 화면이 꺼진 동안: 깨우는 누름에 사이드톤을 내지 않는다

static void sidetone(bool on) {
    if (!cfg.sound) return;
    if (on && keyMuted) return;
    if (on) buzzer.beep(60000, toneHz());
    else buzzer.stop();
}

static void keyTask(void*) {
    bool last = false, stable = false;
    uint32_t changeAt = 0;
    uint8_t pin = keyPin;
    for (;;) {
        if (pin != keyPin) {   // 손 방향이 바뀜
            pin = keyPin;
            last = stable = false;
        }
        const bool raw = digitalRead(pin) == LOW;
        const uint32_t now = millis();
        if (raw != last) {
            last = raw;
            changeAt = now;
        } else if (raw != stable && now - changeAt >= kDebounceMs) {
            stable = raw;
            if (keyEnabled || !stable) {   // 놓임은 항상 보낸다 (소리 끄기)
                if (keyEnabled) sidetone(stable);
                KeyEdge e = {changeAt, stable};
                xQueueSend(keyQueue, &e, 0);
            }
        }
        vTaskDelay(1);
    }
}

// ---------------------------------------------------------------- 버튼 (5ms 스캔 태스크 → 플래그)
static volatile bool shortFlag[ds::kNumButtons];
static volatile bool longFlag[ds::kNumButtons];
static volatile bool repeatFlag[ds::kNumButtons];

#define BTN_CALLBACKS(i)                                  \
    static void onShort##i() { shortFlag[i] = true; }     \
    static void onLong##i() { longFlag[i] = true; }       \
    static void onRepeat##i() { repeatFlag[i] = true; }
BTN_CALLBACKS(0)
BTN_CALLBACKS(1)
BTN_CALLBACKS(2)
BTN_CALLBACKS(3)

static void buttonTask(void*) {
    for (;;) {
        buttons.update();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

static bool takeFlag(volatile bool* flags, uint8_t idx) {
    if (!flags[idx]) return false;
    flags[idx] = false;
    return true;
}

static void clearFlags() {
    for (int i = 0; i < ds::kNumButtons; i++) shortFlag[i] = longFlag[i] = repeatFlag[i] = false;
}

// ---------------------------------------------------------------- 화면 자동 꺼짐
static bool wakeHold = false;   ///< 화면을 깨운 누름 — 모든 버튼·키를 뗄 때까지 입력을 버린다

static bool anyPressed() {
    for (int i = 0; i < ds::kNumButtons; i++)
        if (buttons.isPressed(i)) return true;
    return false;
}

static bool anyFlag() {
    for (int i = 0; i < ds::kNumButtons; i++)
        if (shortFlag[i] || longFlag[i] || repeatFlag[i]) return true;
    return false;
}

/** 활동 — 꺼진 화면이면 켜고, 그 누름은 뗄 때까지 버린다 */
static void wakeScreen(uint32_t now) {
    if (!screenSleep.touch(now)) return;
    display.setPower(true);
    keyMuted = false;
    wakeHold = true;
}

// ---------------------------------------------------------------- 소리
static ds::Note playBuf[200];

/** 앞에 붙일 음(pre, preN개) 뒤에 글을 모스 소리로 (지금 속도, 점은 최소 50ms) */
static void playText(const char* text, const ds::Note* pre = nullptr, int preN = 0) {
    constexpr int kMax = sizeof(playBuf) / sizeof(playBuf[0]);
    static ToneStep steps[kMax];
    uint16_t unit = keyer.unitMs();
    if (unit < 50) unit = 50;
    for (int i = 0; i < preN; i++) playBuf[i] = pre[i];
    const int n = morseToTones(text, unit, toneHz(), steps, kMax - preN);
    if (preN + n == 0) return;
    buzzer.stop();
    for (int i = 0; i < n; i++) playBuf[preN + i] = {steps[i].freq, steps[i].durMs, steps[i].gapMs};
    buzzer.playMelody(playBuf, (uint8_t)(preN + n > 255 ? 255 : preN + n));
}

static void click() {
    if (cfg.sound) buzzer.beep(20, 2500);
}

static const ds::Note kGood[] = {{1568, 50, 10}, {2093, 70, 0}};
static const ds::Note kBad[] = {{330, 160, 0}};
static const ds::Note kLevelUp[] = {{1047, 70, 10}, {1319, 70, 10}, {1568, 70, 10}, {2093, 120, 400}};

// ---------------------------------------------------------------- 모드 전환
static void applySpeed() {
    if (cfg.wpm == 0) {
        if (keyer.fixedWpm()) keyer.setFixedWpm(0);   // 고정에서 자동으로: 그 속도에서 출발
    } else {
        keyer.setFixedWpm(cfg.wpm);
    }
}

static void setMode(Mode m) {
    buzzer.stop();
    keyer.clearPattern();
    mode = m;
    keyEnabled = m != Mode::Setup;
    lastPattern[0] = 0;
    lastChar = 0;
    lastErase = false;
    fbShow = false;
    nextTargetAt = 0;
    levelUpUntil = 0;
    if (m == Mode::Practice) practice.setLevel(cfg.level);
    if (m == Mode::Words) words.setLevel(cfg.wordLevel);
    if (m != Mode::Setup && cfg.mode != (uint8_t)m) {
        cfg.mode = (uint8_t)m;
        store.setDirty();
    }
    clearFlags();
    dirty = true;
}

static Mode nextMode(Mode m) {
    switch (m) {
        case Mode::Free: return Mode::Practice;
        case Mode::Practice: return Mode::Words;
        case Mode::Words: return Mode::Setup;
        default: return Mode::Free;
    }
}
static const char* modeName(Mode m) {
    switch (m) {
        case Mode::Free: return "FREE";
        case Mode::Practice: return "PRACTICE";
        case Mode::Words: return "WORDS";
        default: return "SETUP";
    }
}

// ---------------------------------------------------------------- 그리기 도우미
static constexpr int kBandY = 54;

static void drawCentered(U8G2& s, int y, const char* str) { s.drawStr((128 - s.getStrWidth(str)) / 2, y, str); }
static void drawRight(U8G2& s, int xRight, int y, const char* str) { s.drawStr(xRight - s.getStrWidth(str), y, str); }

/**
 * @brief 글을 그리고 숫자 0마다 빗금(오른쪽 위 → 왼쪽 아래)을 긋는다 — 글자 O와 구분
 * @details 지금 그리는 색 그대로 그어 반전 칸 안에서도 맞는다. 큰 글꼴(높이 16px 이상)은 2px.
 *          0의 왼쪽 = 앞 글자들의 전진 폭 = getStrWidth("…0") − getStrWidth("0")
 *          (getStrWidth는 마지막 글자만 글리프 폭으로 재므로 앞부분만 재면 짧게 나온다).
 *          글자·단어를 보여 주는 곳에만 쓴다 (점수·속도 숫자는 그대로).
 */
static void drawStrZ(U8G2& s, int x, int y, const char* str) {
    s.drawStr(x, y, str);
    if (!strchr(str, '0')) return;
    const int asc = s.getAscent();
    const int w = s.getStrWidth("0");
    const int thick = asc >= 16 ? 2 : 1;
    const int dx = w >= 10 ? w / 5 : 1, dy = asc >= 10 ? asc / 6 : 1;
    char pre[48];
    for (int i = 0; str[i] && i + 1 < (int)sizeof(pre); i++) {
        if (str[i] != '0') continue;
        memcpy(pre, str, (size_t)i + 1);
        pre[i + 1] = 0;
        const int x0 = x + s.getStrWidth(pre) - w;
        const int shift = thick > 1 ? 1 : 0;
        for (int t = 0; t < thick; t++)
            s.drawLine(x0 + w - 1 - dx - t - shift, y - asc + dy, x0 + dx - t + shift, y - 1 - dy);
    }
}
static void drawCenteredZ(U8G2& s, int y, const char* str) { drawStrZ(s, (128 - s.getStrWidth(str)) / 2, y, str); }

/** 화면 아래 띠에 그 화면(=버튼)의 역할. 누르고 있으면 띠를 비워 눌림을 보여 준다 */
static void drawBand(uint8_t idx, const char* label, const char* hold = nullptr) {
    U8G2& s = display.screen(idx);
    const bool pressed = buttons.isPressed(idx);
    s.setFont(u8g2_font_5x8_tr);
    if (pressed) s.drawRFrame(0, kBandY, 128, 10, 3);
    else s.drawRBox(0, kBandY, 128, 10, 3);
    s.setDrawColor(pressed ? 1 : 0);
    if (hold) {
        s.drawStr(4, 62, label);
        drawRight(s, 124, 62, hold);
    } else {
        drawCentered(s, 62, label);
    }
    s.setDrawColor(1);
}

/** 점·선 그림 — (cx, cy)를 가운데로. 길면 작게 */
static void drawElements(U8G2& s, int cx, int cy, const char* p) {
    const int n = (int)strlen(p);
    if (n == 0) return;
    const bool small = n > 6;
    const int dotW = small ? 5 : 7, dashW = small ? 10 : 18, gap = small ? 2 : 4, h = small ? 5 : 7;
    int w = 0;
    for (int i = 0; i < n; i++) w += (p[i] == '-' ? dashW : dotW) + (i + 1 < n ? gap : 0);
    int x = cx - w / 2;
    for (int i = 0; i < n; i++) {
        if (p[i] == '-') {
            s.drawRBox(x, cy - h / 2, dashW, h, 2);
            x += dashW;
        } else {
            s.drawDisc(x + dotW / 2, cy, dotW / 2);
            x += dotW;
        }
        x += gap;
    }
}

// ---------------------------------------------------------------- 화면 3 (P1): 지금 치는 것
/** 누른 길이 / 쉰 길이 막대 (y 44~50) */
static void drawTimingBar(U8G2& s, uint32_t now) {
    const int y = 44, h = 7;
    const uint32_t full = (uint32_t)keyer.dashMs() * 3 / 2;   // 막대 끝 = 선 1.5배
    s.drawFrame(0, y, 128, h);
    if (keyer.isDown()) {
        const uint32_t held = now - keyer.downSince();
        const int w = (int)(held >= full ? 126 : held * 126 / full);
        s.drawBox(1, y + 1, w, h - 2);
        const int tx = 1 + (int)((uint32_t)keyer.thresholdMs() * 126 / full);
        s.setDrawColor(2);
        s.drawVLine(tx, y - 3, h + 3);   // 점/선 경계
        s.setDrawColor(1);
    } else if (keyer.patternLen() > 0) {
        // 쉰 시간이 글자 끝 경계로 다가가는 정도 (점선)
        const uint32_t idle = now - keyer.lastUp();
        const uint32_t gap = keyer.charGapMs();
        const int w = (int)(idle >= gap ? 126 : idle * 126 / gap);
        for (int x = 1; x < 1 + w; x += 2) s.drawVLine(x, y + 2, h - 4);
    }
}

static void drawSpeed(U8G2& s) {
    char buf[24];
    s.setFont(u8g2_font_5x8_tr);
    if (cfg.wpm) snprintf(buf, sizeof(buf), "%d WPM", cfg.wpm);
    else snprintf(buf, sizeof(buf), "AUTO %d WPM", keyer.wpm());
    s.drawStr(0, 7, buf);
}

static void drawCurrent(uint32_t now, const char* bandLabel) {
    const uint8_t idx = pos(1);
    U8G2& s = display.screen(idx);
    drawSpeed(s);
    s.setFont(u8g2_font_5x8_tr);
    drawRight(s, 127, 7, modeName(mode));

    const char* pat = keyer.patternLen() ? keyer.pattern() : lastPattern;
    const bool live = keyer.patternLen() > 0;
    char ch = 0;
    if (live) {
        ch = morseDecode(pat);
        if (!ch) ch = '?';
    } else {
        ch = lastChar;
    }
    drawElements(s, 64, 17, pat);

    s.setFont(u8g2_font_helvB18_tr);
    if (lastErase && !live) {
        drawCentered(s, 41, "<DEL");
    } else if (ch) {
        char buf[2] = {ch, 0};
        drawCenteredZ(s, 41, buf);
        if (live) {   // 아직 정해지지 않은 예상 글자 — 테두리
            const int w = s.getStrWidth(buf);
            s.drawFrame((128 - w) / 2 - 4, 21, w + 8, 23);
        }
    }
    if ((mode == Mode::Practice || mode == Mode::Words) && fbShow && !live) {
        s.setFont(u8g2_font_helvB18_tr);
        s.drawStr(2, 41, fbOk ? "O" : "X");
    }
    drawTimingBar(s, now);
    drawBand(idx, bandLabel);
}

// ---------------------------------------------------------------- 키 화면 (P0)
static void drawKeyScreen(const char* label) {
    const uint8_t idx = keyIdx();
    U8G2& s = display.screen(idx);
    s.setFont(u8g2_font_helvB18_tr);
    drawCentered(s, 34, label);
    s.drawRFrame(14, 8, 100, 36, 6);
    // 누르는 동안 화면 전체를 뒤집어 손가락 둘레로 보이게
    if (mode != Mode::Setup && keyer.isDown()) {
        s.setDrawColor(2);
        s.drawBox(0, 0, 128, 64);
        s.setDrawColor(1);
    }
}

// ---------------------------------------------------------------- 모드별 화면
static void drawTextArea() {
    static char lines[kTextLines][kTextCols + 1];
    const int n = textLog.tailLines(lines, kTextLines);
    const uint32_t now = millis();
    for (int k = 0; k < 2; k++) {
        U8G2& s = display.screen(k == 0 ? textFirst() : textSecond());
        s.setFont(u8g2_font_9x15_tr);
        for (int r = 0; r < kTextLinesPerScreen; r++) {
            const int li = k * kTextLinesPerScreen + r;
            if (li < n) drawStrZ(s, 0, 13 + r * 17, lines[li]);
        }
    }
    // 커서: 마지막 줄 끝에 깜빡이는 밑줄
    if ((now / 500) % 2 == 0) {
        const int li = n == 0 ? 0 : n - 1;
        const int col = n == 0 ? 0 : (int)strlen(lines[li]);
        const bool endsSpace = textLog.length() > 0 && textLog.text()[textLog.length() - 1] == ' ';
        U8G2& s = display.screen(li < kTextLinesPerScreen ? textFirst() : textSecond());
        const int x = col * 9 + (endsSpace ? 9 : 0);
        if (x < 126) s.drawHLine(x, 15 + (li % kTextLinesPerScreen) * 17, 8);
    }
}

static void renderFree(uint32_t now) {
    drawTextArea();
    drawBand(pos(3), "> PRACTICE");
    drawBand(pos(2), "DELETE", "hold:CLEAR");
    drawCurrent(now, "PLAY TEXT");
    drawKeyScreen("KEY");
}

static void renderPractice(uint32_t now) {
    const char t = practice.target();
    {   // 문제 (P3)
        U8G2& s = display.screen(pos(3));
        if (cfg.hint || (fbShow && !fbOk)) drawElements(s, 64, 5, morseEncode(t));
        s.setFont(u8g2_font_logisoso42_tr);
        char buf[2] = {t, 0};
        drawCenteredZ(s, 52, buf);
        drawBand(pos(3), "> WORDS");
    }
    {   // 점수 (P2)
        U8G2& s = display.screen(pos(2));
        char buf[32];
        s.setFont(u8g2_font_7x13B_tr);
        if (levelUpUntil) {   // 새 글자가 들어옴
            snprintf(buf, sizeof(buf), "LEVEL UP! +%c", kKochOrder[practice.level() - 1]);
            s.drawBox(0, 0, 128, 15);
            s.setDrawColor(0);
            drawCentered(s, 12, buf);
            s.setDrawColor(1);
        } else {
            snprintf(buf, sizeof(buf), "%u/%u  %u%%", practice.hits(), practice.tries(), practice.accuracy());
            s.drawStr(0, 12, buf);
        }
        s.setFont(u8g2_font_6x10_tr);
        snprintf(buf, sizeof(buf), "STREAK %u  BEST %u", practice.streak(), practice.best());
        s.drawStr(0, 27, buf);
        snprintf(buf, sizeof(buf), "LV %u  LAST%u %u/%u", practice.level(), kLevelWindow, practice.recentHits(),
                 practice.recentCount());
        s.drawStr(0, 40, buf);
        // 레벨 글자 (넘치면 뒤쪽만)
        char set[kMaxLevel + 1];
        const int n = practice.level();
        memcpy(set, kKochOrder, (size_t)n);
        set[n] = 0;
        s.setFont(u8g2_font_5x8_tr);
        const int maxChars = 25;
        drawStrZ(s, 0, 51, n > maxChars ? set + (n - maxChars) : set);
        drawBand(pos(2), "SKIP");
    }
    drawCurrent(now, "PLAY QUESTION");
    drawKeyScreen("KEY");
}

/** 단어 화면 (P3): 친 글자는 반전, 다음 칠 글자는 밑줄. 틀리면 그 자리 아래 X와 정답 부호 */
static void drawWord(U8G2& s) {
    const char* w = words.current();
    const int n = (int)strlen(w), done = words.done();
    s.setFont(u8g2_font_helvB18_tr);
    const uint8_t* font = s.getStrWidth(w) + 2 * n > 126 ? u8g2_font_helvB14_tr : u8g2_font_helvB18_tr;
    s.setFont(font);
    int width = 0;
    for (int i = 0; i < n; i++) {
        const char c[2] = {w[i], 0};
        width += s.getStrWidth(c) + 2;
    }
    int x = (128 - width) / 2;
    const char want = words.expected();
    const bool showCode = want && (cfg.hint || (fbShow && !fbOk));
    for (int i = 0; i < n; i++) {
        const char c[2] = {w[i], 0};
        const int cw = s.getStrWidth(c) + 2;
        if (i < done) {   // 친 글자
            s.drawBox(x, 17, cw, 25);
            s.setDrawColor(0);
            drawStrZ(s, x + 1, 38, c);
            s.setDrawColor(1);
        } else {
            drawStrZ(s, x + 1, 38, c);
        }
        if (i == done && want) {
            s.drawBox(x, 43, cw, 2);
            if (fbShow && !fbOk) {
                s.setFont(u8g2_font_6x10_tr);
                s.drawStr(x + (cw - 6) / 2, 53, "X");
                s.setFont(font);
            }
        }
        x += cw;
    }
    if (showCode) drawElements(s, 64, 7, morseEncode(want));
}

static void renderWords(uint32_t now) {
    {   // 문제 단어 (P3)
        U8G2& s = display.screen(pos(3));
        drawWord(s);
        drawBand(pos(3), "> SETUP");
    }
    {   // 점수 (P2)
        U8G2& s = display.screen(pos(2));
        char buf[32];
        s.setFont(u8g2_font_7x13B_tr);
        if (levelUpUntil) {
            snprintf(buf, sizeof(buf), "LEVEL UP! LV %u", words.level());
            s.drawBox(0, 0, 128, 15);
            s.setDrawColor(0);
            drawCentered(s, 12, buf);
            s.setDrawColor(1);
        } else {
            snprintf(buf, sizeof(buf), "%u/%u  %u%%", words.hits(), words.tries(), words.accuracy());
            s.drawStr(0, 12, buf);
        }
        s.setFont(u8g2_font_6x10_tr);
        snprintf(buf, sizeof(buf), "STREAK %u  BEST %u", words.streak(), words.best());
        s.drawStr(0, 27, buf);
        snprintf(buf, sizeof(buf), "LV %u  LAST%u %u/%u", words.level(), kWordWindow, words.recentHits(),
                 words.recentCount());
        s.drawStr(0, 40, buf);
        s.setFont(u8g2_font_5x8_tr);
        s.drawStr(0, 51, wordLevelName(words.level()));
        drawBand(pos(2), "SKIP");
    }
    drawCurrent(now, "PLAY WORD");
    drawKeyScreen("KEY");
}

static const char* itemName(uint8_t it) {
    static const char* kNames[ItCount] = {"SPEED", "TONE", "SOUND", "LEVEL", "AUTO LV", "WORD LV", "HINT", "HAND"};
    return kNames[it];
}

static void itemValue(uint8_t it, char* buf, size_t n) {
    switch (it) {
        case ItSpeed:
            if (cfg.wpm) snprintf(buf, n, "%d WPM", cfg.wpm);
            else snprintf(buf, n, "AUTO");
            break;
        case ItTone: snprintf(buf, n, "%u Hz", toneHz()); break;
        case ItSound: snprintf(buf, n, "%s", cfg.sound ? "ON" : "OFF"); break;
        case ItLevel: snprintf(buf, n, "%u", cfg.level); break;
        case ItAutoLevel: snprintf(buf, n, "%s", cfg.autoLevel ? "ON" : "OFF"); break;
        case ItWordLevel: snprintf(buf, n, "%u", cfg.wordLevel); break;
        case ItHint: snprintf(buf, n, "%s", cfg.hint ? "ON" : "OFF"); break;
        case ItHand: snprintf(buf, n, "%s", cfg.leftHand ? "LEFT" : "RIGHT"); break;
        default: buf[0] = 0;
    }
}

static void renderSetup() {
    char buf[24];
    {   // 항목 목록 (P3) — 띠 위에 6줄, 넘치면 고른 항목이 보이게 내린다
        U8G2& s = display.screen(pos(3));
        s.setFont(u8g2_font_5x8_tr);
        constexpr uint8_t kRows = 6;
        const uint8_t first = setupItem < kRows ? 0 : (uint8_t)(setupItem - kRows + 1);
        for (uint8_t i = first; i < ItCount && i < first + kRows; i++) {
            const int y = (i - first) * 9;
            const bool cur = i == setupItem;
            if (cur) s.drawBox(0, y, 128, 9);
            s.setDrawColor(cur ? 0 : 1);
            s.drawStr(3, y + 8, itemName(i));
            itemValue(i, buf, sizeof(buf));
            drawRight(s, 124, y + 8, buf);
            s.setDrawColor(1);
        }
        drawBand(pos(3), "> FREE");
    }
    {   // 항목 이름·설명 (P2)
        U8G2& s = display.screen(pos(2));
        s.setFont(u8g2_font_helvB12_tr);
        drawCentered(s, 18, itemName(setupItem));
        s.setFont(u8g2_font_5x8_tr);
        static const char* kHelp[ItCount][2] = {
            {"AUTO = learns your", "speed as you key"},
            {"sidetone pitch", "(beeps when changed)"},
            {"key sound and", "button beeps"},
            {"practice letters,", "Koch order"},
            {"letters: 18 of last 20", "words: 8 of last 10"},
            {"word mode difficulty", "1 short ... 5 ham abbrev"},
            {"show the code above", "the question"},
            {"RIGHT = key on 4", "LEFT = key on 1"},
        };
        drawCentered(s, 34, kHelp[setupItem][0]);
        drawCentered(s, 44, kHelp[setupItem][1]);
        drawBand(pos(2), "-");
    }
    {   // 값 (P1)
        U8G2& s = display.screen(pos(1));
        itemValue(setupItem, buf, sizeof(buf));
        s.setFont(u8g2_font_helvB18_tr);
        drawCentered(s, 34, buf);
        if (setupItem == ItLevel) {
            char set[kMaxLevel + 1];
            memcpy(set, kKochOrder, cfg.level);
            set[cfg.level] = 0;
            s.setFont(u8g2_font_5x8_tr);
            const int n = cfg.level, maxChars = 25;
            drawCenteredZ(s, 48, n > maxChars ? set + (n - maxChars) : set);
        }
        if (setupItem == ItWordLevel) {
            s.setFont(u8g2_font_5x8_tr);
            drawCentered(s, 48, wordLevelName(cfg.wordLevel));
        }
        drawBand(pos(1), "+");
    }
    drawKeyScreen("NEXT");
    drawBand(keyIdx(), "NEXT ITEM");
}

static void render(uint32_t now) {
    for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
    switch (mode) {
        case Mode::Free: renderFree(now); break;
        case Mode::Practice: renderPractice(now); break;
        case Mode::Words: renderWords(now); break;
        case Mode::Setup: renderSetup(); break;
    }
    display.push();
}

// ---------------------------------------------------------------- 키 이벤트 처리
/** 레벨 +1: 새로 들어온 글자를 바로 다음 문제로 내고 알린다 */
static void levelUp(uint32_t now) {
    cfg.level++;
    store.setDirty();
    practice.setLevel(cfg.level);
    const char c = kKochOrder[cfg.level - 1];
    practice.setTarget(c);
    keyer.clearPattern();
    nextTargetAt = 0;
    levelUpUntil = now + kLevelUpShowMs;
    if (cfg.sound) {
        const char buf[2] = {c, 0};
        playText(buf, kLevelUp, sizeof(kLevelUp) / sizeof(kLevelUp[0]));
    }
    Serial.printf("# level up %u (+%c)\n", cfg.level, c);
}

/** 단어 레벨 +1: 새 레벨의 단어를 바로 내고 알린다 */
static void wordLevelUp(uint32_t now) {
    cfg.wordLevel++;
    store.setDirty();
    words.setLevel(cfg.wordLevel);
    keyer.clearPattern();
    nextTargetAt = 0;
    levelUpUntil = now + kLevelUpShowMs;
    if (cfg.sound) playText(words.current(), kLevelUp, sizeof(kLevelUp) / sizeof(kLevelUp[0]));
    Serial.printf("# word level up %u\n", cfg.wordLevel);
}

/** 단어 모드에서 글자 하나를 채점한다 */
static void onWordChar(char ch, uint32_t now) {
    const WordPractice::Result r = words.answer(ch);
    fbOk = r != WordPractice::Wrong;
    fbShow = !fbOk;   // 틀렸을 때만 X·정답 부호 (다음 점·선을 치면 지운다)
    if (r == WordPractice::Wrong) {
        if (cfg.sound) buzzer.playMelody(kBad, 1);
    } else if (r == WordPractice::WordDone) {
        Serial.printf("# word %s %s\n", words.current(), words.lastWordOk() ? "ok" : "missed");
        if (words.lastWordOk() && cfg.autoLevel && words.levelUpDue()) {
            wordLevelUp(now);
        } else {
            nextTargetAt = now + kWordNextDelayMs;
            if (cfg.sound) {
                if (words.lastWordOk()) buzzer.playMelody(kGood, 2);
                else buzzer.playMelody(kBad, 1);
            }
        }
    }
}

static void onKeyEvent(const KeyEvent& e, uint32_t now) {
    switch (e.type) {
        case KeyEv::Element:
            lastErase = false;
            if ((mode == Mode::Practice || mode == Mode::Words) && !nextTargetAt) fbShow = false;
            break;
        case KeyEv::Char: {
            memcpy(lastPattern, e.pattern, sizeof(lastPattern));
            lastChar = e.ch ? e.ch : '?';
            lastErase = false;
            Serial.printf("C %c %s dot %u dash %u thr %u wpm %u\n", lastChar, e.pattern, keyer.dotMs(),
                          keyer.dashMs(), keyer.thresholdMs(), keyer.wpm());
            if (mode == Mode::Free) {
                textLog.add(e.ch ? e.ch : '*');
            } else if (mode == Mode::Practice && !nextTargetAt) {
                fbOk = practice.answer(e.ch);
                fbShow = true;
                if (fbOk && cfg.autoLevel && practice.levelUpDue()) {
                    levelUp(now);
                } else if (fbOk) {
                    nextTargetAt = now + kNextDelayMs;
                    if (cfg.sound) buzzer.playMelody(kGood, 2);
                } else if (cfg.sound) {
                    buzzer.playMelody(kBad, 1);
                }
            } else if (mode == Mode::Words && !nextTargetAt) {
                onWordChar(e.ch, now);
            }
            // AUTO가 배운 속도를 저장 (다음에 켤 때 출발점)
            if (!cfg.wpm && abs((int)keyer.dotMs() - (int)cfg.dotMs) >= 3) {
                cfg.dotMs = (uint8_t)keyer.dotMs();
                store.setDirty();
            }
            break;
        }
        case KeyEv::Error:
            lastPattern[0] = 0;
            lastChar = 0;
            lastErase = true;
            if (mode == Mode::Free) textLog.backspace();
            break;
        case KeyEv::Space:
            if (mode == Mode::Free) textLog.add(' ');
            break;
        default: return;
    }
    dirty = true;
}

static void handleKey(uint32_t now) {
    KeyEdge edge;
    while (xQueueReceive(keyQueue, &edge, 0) == pdTRUE) {
        if (!screenSleep.isOn() || wakeHold) {   // 깨우는 누름은 치기로 쓰지 않는다
            if (edge.down) wakeScreen(now);
            continue;
        }
        screenSleep.touch(now);
        if (mode == Mode::Setup) continue;   // SETUP: 키는 버튼(다음 항목)으로 처리
        if (edge.down) {
            keyer.down(edge.t);
        } else {
            onKeyEvent(keyer.up(edge.t), now);
        }
        dirty = true;
    }
    if (mode != Mode::Setup) onKeyEvent(keyer.poll(now), now);
}

// ---------------------------------------------------------------- 버튼 처리
static void changeSetting(int dir) {
    switch (setupItem) {
        case ItSpeed: {
            int w = cfg.wpm;
            if (dir > 0) w = w == 0 ? kMinWpm : w + 1;
            else w = w <= kMinWpm ? 0 : w - 1;
            if (w > kMaxWpm) w = kMaxWpm;
            cfg.wpm = (uint8_t)w;
            applySpeed();
            break;
        }
        case ItTone: {
            int t = cfg.tone + dir * 5;
            if (t < kMinTone) t = kMinTone;
            if (t > kMaxTone) t = kMaxTone;
            cfg.tone = (uint8_t)t;
            if (cfg.sound) buzzer.beep(150, toneHz());
            break;
        }
        case ItSound: cfg.sound = !cfg.sound; break;
        case ItLevel: {
            int l = cfg.level + dir;
            if (l < kMinLevel) l = kMinLevel;
            if (l > kMaxLevel) l = kMaxLevel;
            cfg.level = (uint8_t)l;
            break;
        }
        case ItAutoLevel: cfg.autoLevel = !cfg.autoLevel; break;
        case ItWordLevel: {
            int l = cfg.wordLevel + dir;
            if (l < 1) l = 1;
            if (l > kWordLevels) l = kWordLevels;
            cfg.wordLevel = (uint8_t)l;
            break;
        }
        case ItHint: cfg.hint = !cfg.hint; break;
        case ItHand:
            cfg.leftHand = !cfg.leftHand;
            keyPin = ds::kButtonPins[keyIdx()];
            clearFlags();
            break;
    }
    store.setDirty();
    dirty = true;
}

static void handleButtons(uint32_t now) {
    if (!screenSleep.isOn()) {
        if (anyPressed()) wakeScreen(now);
        clearFlags();
        return;
    }
    if (wakeHold) {   // 깨운 누름을 뗄 때까지 버린다
        clearFlags();
        if (!anyPressed()) {
            wakeHold = false;
            dirty = true;
        }
        return;
    }
    if (anyFlag()) screenSleep.touch(now);
    const uint8_t key = keyIdx(), p1 = pos(1), p2 = pos(2), p3 = pos(3);
    // 키 화면은 치기에 쓰므로 버튼 이벤트를 버린다 (SETUP만 다음 항목)
    const bool keyShort = takeFlag(shortFlag, key);
    longFlag[key] = repeatFlag[key] = false;

    // 길게 누름은 쓰지 않는다 (런처 진입은 부팅 때 BTN1 홀드뿐). 남은 플래그는 아래에서 버린다
    if (takeFlag(shortFlag, p3)) {
        click();
        setMode(nextMode(mode));
        return;
    }

    switch (mode) {
        case Mode::Free:
            if (takeFlag(longFlag, p2)) {
                shortFlag[p2] = false;
                textLog.clear();
                click();
                dirty = true;
            }
            if (takeFlag(shortFlag, p2)) {
                textLog.backspace();
                click();
                dirty = true;
            }
            if (takeFlag(shortFlag, p1)) playText(textLog.tail(40));
            break;
        case Mode::Practice:
            if (takeFlag(shortFlag, p2)) {   // 건너뛰기
                click();
                practice.next();
                fbShow = false;
                nextTargetAt = 0;
                keyer.clearPattern();
                lastPattern[0] = 0;
                lastChar = 0;
                dirty = true;
            }
            if (takeFlag(shortFlag, p1)) {
                const char buf[2] = {practice.target(), 0};
                playText(buf);
            }
            break;
        case Mode::Words:
            if (takeFlag(shortFlag, p2)) {   // 건너뛰기 (기록하지 않음)
                click();
                words.next();
                fbShow = false;
                nextTargetAt = 0;
                keyer.clearPattern();
                lastPattern[0] = 0;
                lastChar = 0;
                dirty = true;
            }
            if (takeFlag(shortFlag, p1)) playText(words.current());
            break;
        case Mode::Setup:
            if (keyShort) {
                click();
                setupItem = (uint8_t)((setupItem + 1) % ItCount);
                dirty = true;
            }
            if (takeFlag(shortFlag, p2) | takeFlag(repeatFlag, p2)) changeSetting(-1);
            if (takeFlag(shortFlag, p1) | takeFlag(repeatFlag, p1)) changeSetting(+1);
            break;
    }
    // 이 모드에서 쓰지 않는 플래그는 버린다
    for (int i = 0; i < ds::kNumButtons; i++) longFlag[i] = repeatFlag[i] = false;
    (void)now;
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    store.begin("morse", &cfg, kFields, sizeof(kFields) / sizeof(kFields[0]), 3000);
    if (cfg.wpm > 0 && cfg.wpm < kMinWpm) cfg.wpm = kMinWpm;

    display.begin();
    display.setBrightness(kBrightness);
    buzzer.begin();

    ds::ButtonTiming bt;
    bt.repeatDelayMs = 400;
    bt.repeatIntervalMs = 120;
    buttons.begin(bt);
    buttons.setCallbacks(0, onShort0, onLong0);
    buttons.setCallbacks(1, onShort1, onLong1);
    buttons.setCallbacks(2, onShort2, onLong2);
    buttons.setCallbacks(3, onShort3, onLong3);
    buttons.setCallback(0, ds::BUTTON_REPEAT, onRepeat0);
    buttons.setCallback(1, ds::BUTTON_REPEAT, onRepeat1);
    buttons.setCallback(2, ds::BUTTON_REPEAT, onRepeat2);
    buttons.setCallback(3, ds::BUTTON_REPEAT, onRepeat3);

    keyer.reset(cfg.dotMs);
    if (cfg.wpm) keyer.setFixedWpm(cfg.wpm);
    practice.begin(cfg.level, esp_random());
    words.begin(cfg.wordLevel, esp_random());

    // 타이틀
    U8G2& s0 = display.screen(textFirst());
    s0.setFont(u8g2_font_helvB12_tr);
    s0.drawStr(0, 20, "MORSE");
    s0.drawStr(0, 40, "TRAINER");
    s0.setFont(u8g2_font_5x8_tr);
    s0.drawStr(0, 60, MORSE_TRAINER_VERSION);
    display.push();
    if (cfg.sound) playText("HI");
    delay(900);

    keyPin = ds::kButtonPins[keyIdx()];
    keyQueue = xQueueCreate(32, sizeof(KeyEdge));
    xTaskCreate(keyTask, "key", 2048, nullptr, 3, nullptr);
    xTaskCreate(buttonTask, "btn", 3072, nullptr, 2, nullptr);

    screenSleep.touch(millis());
    setMode(cfg.mode == (uint8_t)Mode::Practice || cfg.mode == (uint8_t)Mode::Words ? (Mode)cfg.mode : Mode::Free);
    Serial.printf("# Morse_Trainer %s  %s  wpm %s%u  tone %u Hz  level %u  words %u  %s\n", MORSE_TRAINER_VERSION,
                  modeName(mode), cfg.wpm ? "" : "auto ", cfg.wpm ? cfg.wpm : keyer.wpm(), toneHz(), cfg.level, cfg.wordLevel,
                  cfg.leftHand ? "left" : "right");
}

void loop() {
    const uint32_t now = millis();
    handleKey(now);
    handleButtons(now);

    if (nextTargetAt && (int32_t)(now - nextTargetAt) >= 0) {
        nextTargetAt = 0;
        if (mode == Mode::Words) words.next();
        else practice.next();
        keyer.clearPattern();   // 채점 뒤 다음 문제 전에 친 것은 버린다
        fbShow = false;
        lastPattern[0] = 0;
        lastChar = 0;
        dirty = true;
    }
    if (levelUpUntil && (int32_t)(now - levelUpUntil) >= 0) {
        levelUpUntil = 0;
        dirty = true;
    }

    // 키를 누르고 있거나 글자가 진행 중이면 막대를 움직인다. 그 밖엔 바뀔 때와 커서 깜빡임만
    static uint32_t lastRender = 0;
    static bool lastPressed[ds::kNumButtons];
    for (int i = 0; i < ds::kNumButtons; i++) {
        const bool p = buttons.isPressed(i);
        if (p != lastPressed[i]) {
            lastPressed[i] = p;
            dirty = true;
        }
    }
    if (screenSleep.tick(now, keyer.isDown())) {
        keyMuted = true;
        display.setPower(false);
    }
    if (!screenSleep.isOn()) {
        delay(1);
        return;
    }
    const bool animating = keyer.isDown() || keyer.patternLen() > 0;
    const uint32_t interval = animating ? 30 : 250;
    if (dirty || now - lastRender >= interval) {
        if (dirty || animating || mode == Mode::Free) {   // FREE는 커서 깜빡임
            render(now);
            lastRender = now;
            dirty = false;
        }
    }
    delay(1);
}
