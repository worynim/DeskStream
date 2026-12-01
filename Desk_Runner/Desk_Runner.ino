// worynim@gmail.com
/**
 * @file Desk_Runner.ino
 * @brief 원버튼 러너 게임 — 책상 위 로봇 "볼트"가 문구류를 뛰어넘는다
 * @details 화면 3개(384x64)가 플레이 영역, 남은 화면 1개가 점프 버튼이다.
 *          DeskStream은 화면을 눌러 버튼을 누르므로, 누르는 화면에는 가려져도 되는 정보(점수)만 둔다.
 *
 *          - 오른손 모드(기본): 화면 1~3 플레이, 화면 4 = 점프. 로봇은 왼쪽에서 오른쪽을 보고 달린다.
 *          - 왼손 모드: 화면 2~4 플레이(좌우 반전), 화면 1 = 점프.
 *          - 대기 화면: 점프 화면 짧게 = 시작, 점프 화면 길게 = 소리 켜기/끄기,
 *                       반대쪽 끝 화면 길게 = 왼손/오른손 전환.
 *          - 플레이: 누르는 순간 점프, 누르고 있으면 더 높이 (최대 약 1.5배).
 *          - 게임 오버: 0.8초 뒤 점프 화면 짧게 = 다시 시작, 길게 = 대기 화면.
 *
 *          게임 로직은 game.cpp(순수 C++, 호스트 테스트 test/)에 있고, 이 파일은 입력·그리기·소리·저장만 한다.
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
#include "game.h"
#include "sprites.h"

using namespace dr;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;

// ---------------------------------------------------------------- 설정 (NVS "deskrunner")
struct Settings {
    bool sound = true;
    bool leftHand = false;
};
static Settings settings;
static uint32_t savedHiScore = 0;   // NVS "hiscore" (ConfigStore 필드 타입에 32비트 정수가 없어 훅으로 다룬다)

static const ds::ConfigField kFields[] = {
    DS_CFG_BOOL(Settings, sound, "sound", "sound", nullptr),
    DS_CFG_BOOL(Settings, leftHand, "lefthand", "lefthand", nullptr),
};

static void loadHiScore(Preferences& prefs) { savedHiScore = prefs.getUInt("hiscore", 0); }
static void saveHiScore(Preferences& prefs) { prefs.putUInt("hiscore", savedHiScore); }

// ---------------------------------------------------------------- 소리
static const ds::Note kStartup[] = {{2093, 80, 20}, {2637, 80, 20}, {3136, 80, 20}, {4186, 120, 0}};
static const ds::Note kMilestone[] = {{2637, 50, 10}, {3520, 70, 0}};
static const ds::Note kCrash[] = {{988, 80, 10}, {740, 80, 10}, {494, 220, 0}};
static const ds::Note kRecord[] = {{2093, 90, 20}, {2637, 90, 20}, {3136, 90, 20}, {4186, 250, 0}};
static const ds::Note kToggleOn[] = {{1568, 60, 20}, {2093, 90, 0}};

#define MELODY(m) (m), (uint8_t)(sizeof(m) / sizeof((m)[0]))

static void play(const ds::Note* notes, uint8_t count) {
    if (settings.sound) buzzer.playMelody(notes, count);
}

// ---------------------------------------------------------------- 버튼 (5ms 스캔 태스크 → 플래그)
// 콜백은 버튼 태스크에서 돈다. 메인 루프가 플래그를 읽고 지운다.
static volatile bool pressFlag[ds::kNumButtons];
static volatile bool shortFlag[ds::kNumButtons];
static volatile bool longFlag[ds::kNumButtons];

#define BTN_CALLBACKS(i)                                   \
    static void onPress##i() { pressFlag[i] = true; }      \
    static void onShort##i() { shortFlag[i] = true; }      \
    static void onLong##i() { longFlag[i] = true; }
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
    for (int i = 0; i < ds::kNumButtons; i++) pressFlag[i] = shortFlag[i] = longFlag[i] = false;
}

// ---------------------------------------------------------------- 화면 배치
/** 점프 버튼으로 쓰는 화면(=버튼) 번호 */
static uint8_t jumpIdx() { return settings.leftHand ? 0 : 3; }
/** 대기 화면에서 손 전환에 쓰는 반대쪽 끝 화면 번호 */
static uint8_t farIdx() { return settings.leftHand ? 3 : 0; }
/** 게임 세계의 128px 구간(0=로봇 쪽) → 화면 번호 */
static uint8_t segScreen(int seg) { return settings.leftHand ? (uint8_t)(3 - seg) : (uint8_t)seg; }

static U8G2& scr(uint8_t idx) { return display.screen(idx); }

/** 게임 세계 좌표에 점 하나. 왼손 모드면 좌우를 뒤집어 화면 2~4에 찍는다 */
static void plot(int wx, int wy) {
    if (wx < 0 || wx >= kWorldW || wy < 0 || wy >= kWorldH) return;
    const int seg = wx / 128;
    const int lx = wx % 128;
    scr(segScreen(seg)).drawPixel(settings.leftHand ? 127 - lx : lx, wy);
}

static void drawSprite(const Sprite& s, int wx, int wy, bool dotted) {
    for (int y = 0; y < s.h; y++) {
        const char* row = s.rows[y];
        for (int x = 0; x < s.w; x++) {
            if (row[x] != '#') continue;
            if (dotted && ((wx + x + wy + y) & 1)) continue;
            plot(wx + x, wy + y);
        }
    }
}

// ---------------------------------------------------------------- 게임
static Game game;

static void drawWorld() {
    const uint32_t dist = game.distancePx();

    // 배경: 모니터가 게임 속도의 1/4로 지나간다 (점선으로 그려 장애물과 구분)
    const int far = (int)((dist / 4) % 200);
    for (int k = 0; k < 3; k++) drawSprite(kMonitor, k * 200 + 60 - far, kGroundY - kMonitor.h - 4, true);

    // 바닥 선과 무늬 (책상 틈은 비운다)
    bool gapAt[kWorldW];
    for (int x = 0; x < kWorldW; x++) gapAt[x] = false;
    for (int i = 0; i < Game::kMaxObstacles; i++) {
        const Obstacle& o = game.obstacle(i);
        if (!o.active || o.type != ObstacleType::Gap) continue;
        const int gx = (int)(o.x / kQ);
        for (int x = gx; x < gx + o.w; x++) if (x >= 0 && x < kWorldW) gapAt[x] = true;
        for (int y = kGroundY; y < kWorldH; y++) { plot(gx - 1, y); plot(gx + o.w, y); }
    }
    for (int x = 0; x < kWorldW; x++) {
        if (gapAt[x]) continue;
        plot(x, kGroundY);
        const uint32_t p = (uint32_t)x + dist;
        if (p % 13 == 0) plot(x, kGroundY + 2);
        if (p % 29 == 7) plot(x, kGroundY + 4);
    }

    // 장애물
    for (int i = 0; i < Game::kMaxObstacles; i++) {
        const Obstacle& o = game.obstacle(i);
        if (!o.active) continue;
        const int ox = (int)(o.x / kQ);
        switch (o.type) {
            case ObstacleType::Eraser: drawSprite(kEraser, ox, o.y, false); break;
            case ObstacleType::Pencil: drawSprite(kPencil, ox, o.y, false); break;
            case ObstacleType::Cup: drawSprite(kCup, ox, o.y, false); break;
            case ObstacleType::PlaneLow:
            case ObstacleType::PlaneHigh: drawSprite(kPlane, ox, o.y, false); break;
            default: break;
        }
    }

    // 로봇
    const Sprite* robot = &kRobotRun0;
    if (game.state() == State::Over) robot = &kRobotCrash;
    else if (!game.onGround()) robot = &kRobotJump;
    else if (game.runFrame()) robot = &kRobotRun1;
    drawSprite(*robot, kRobotX, game.robotY(), false);
}

static void drawCentered(U8G2& u, const char* s, int y) {
    u.drawStr((128 - u.getStrWidth(s)) / 2, y, s);
}

/** 점프 버튼 화면: 점수·최고 점수. 누르는 동안은 반전 */
static void drawButtonScreen(bool pressed) {
    U8G2& u = scr(jumpIdx());
    u.clearBuffer();
    if (pressed) {
        u.setDrawColor(1);
        u.drawBox(0, 0, 128, 64);
        u.setDrawColor(0);
    }
    char buf[24];
    if (game.state() == State::Idle) {
        u.setFont(u8g2_font_logisoso22_tr);
        drawCentered(u, "JUMP", 34);
        u.setFont(u8g2_font_6x10_tr);
        snprintf(buf, sizeof(buf), "HI %lu", (unsigned long)game.hiScore());
        drawCentered(u, buf, 50);
        drawCentered(u, settings.sound ? "SOUND ON" : "SOUND OFF", 62);
    } else {
        u.setFont(u8g2_font_logisoso28_tn);
        snprintf(buf, sizeof(buf), "%lu", (unsigned long)game.score());
        drawCentered(u, buf, 38);
        u.setFont(u8g2_font_6x10_tr);
        snprintf(buf, sizeof(buf), "HI %lu", (unsigned long)game.hiScore());
        drawCentered(u, buf, 54);
        if (game.canRestart()) drawCentered(u, "TAP AGAIN / HOLD MENU", 64);
    }
    u.setDrawColor(1);
}

static void drawOverlayText() {
    if (game.state() == State::Idle) {
        U8G2& a = scr(segScreen(1));
        a.setFont(u8g2_font_ncenB10_tr);
        drawCentered(a, "DESK RUNNER", 16);
        a.setFont(u8g2_font_5x7_tr);
        drawCentered(a, "v" DESK_RUNNER_VERSION, 26);
        U8G2& b = scr(segScreen(2));
        b.setFont(u8g2_font_5x7_tr);
        drawCentered(b, settings.leftHand ? "<- TAP: START" : "TAP: START ->", 9);
        drawCentered(b, "HOLD THERE: SOUND", 18);
        drawCentered(b, "HOLD OTHER END: HAND", 27);
    } else if (game.state() == State::Over) {
        U8G2& a = scr(segScreen(1));
        a.setFont(u8g2_font_ncenB10_tr);
        drawCentered(a, "GAME OVER", 18);
        if (game.newRecord()) {
            U8G2& b = scr(segScreen(2));
            b.setFont(u8g2_font_ncenB10_tr);
            drawCentered(b, "NEW RECORD!", 18);
        }
    }
}

static void render(bool jumpHeld) {
    for (int seg = 0; seg < 3; seg++) scr(segScreen(seg)).clearBuffer();
    drawWorld();
    drawOverlayText();
    drawButtonScreen(jumpHeld);
    display.push();
}

/** 왼손/오른손이 바뀌면 화면 역할이 바뀌므로 전체를 다시 보낸다 */
static void applyHand() {
    display.clearAll();
    clearFlags();
}

static void handleIdleInput() {
    const uint8_t j = jumpIdx();
    if (takeFlag(longFlag, j)) {
        settings.sound = !settings.sound;
        store.setDirty();
        if (settings.sound) buzzer.playMelody(MELODY(kToggleOn));
        shortFlag[j] = false;
        return;
    }
    if (takeFlag(longFlag, farIdx())) {
        settings.leftHand = !settings.leftHand;
        store.setDirty();
        play(MELODY(kToggleOn));
        applyHand();
        return;
    }
    if (takeFlag(shortFlag, j)) {
        clearFlags();
        game.start(esp_random());
    }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);          // 시리얼 모니터를 안 열어도 loop()가 멈추지 않게
#endif
    Serial.printf("Desk_Runner %s\n", DESK_RUNNER_VERSION);

    store.begin("deskrunner", &settings, kFields, sizeof(kFields) / sizeof(kFields[0]), 1000,
                loadHiScore, saveHiScore);

    display.begin();
    ds::ButtonTiming timing;
    timing.stableMs = 8;               // 놓을 때 튀는 신호가 새 점프로 잡히지 않게 (누름 반응 지연 약 8ms)
    timing.longPressMs = 1500;         // 대기 화면 설정 전환
    buttons.begin(timing);
    buttons.setCallback(0, ds::BUTTON_PRESS, onPress0);
    buttons.setCallback(1, ds::BUTTON_PRESS, onPress1);
    buttons.setCallback(2, ds::BUTTON_PRESS, onPress2);
    buttons.setCallback(3, ds::BUTTON_PRESS, onPress3);
    buttons.setCallbacks(0, onShort0, onLong0);
    buttons.setCallbacks(1, onShort1, onLong1);
    buttons.setCallbacks(2, onShort2, onLong2);
    buttons.setCallbacks(3, onShort3, onLong3);
    xTaskCreate(buttonTask, "ButtonTask", 2048, nullptr, 5, nullptr);

    buzzer.begin();
    play(MELODY(kStartup));

    game.reset(esp_random());
    game.setHiScore(savedHiScore);
}

void loop() {
    static uint32_t lastTick = millis();
    static uint32_t fpsFrames = 0, fpsStart = millis(), drawUsSum = 0;
    const uint32_t now = millis();
    if ((uint32_t)(now - lastTick) < kTickMs) {
        delay(1);
        return;
    }
    // 늦어도 한 번에 최대 3틱만 따라잡는다 (오래 멈췄다가 순간이동하지 않게)
    uint32_t steps = (now - lastTick) / kTickMs;
    if (steps > 3) { steps = 3; lastTick = now - 3 * kTickMs; }
    lastTick += steps * kTickMs;

    const uint8_t j = jumpIdx();
    const bool held = buttons.isPressed(j);

    for (uint32_t s = 0; s < steps; s++) {
        switch (game.state()) {
            case State::Idle:
                handleIdleInput();
                break;
            case State::Play: {
                const bool pressed = takeFlag(pressFlag, j);
                const uint8_t ev = game.tick(pressed, held);
                if (ev & EV_JUMP) { if (settings.sound) buzzer.beep(25, 1800); }
                if (ev & EV_MILESTONE) play(MELODY(kMilestone));
                if (ev & EV_CRASH) {
                    if (ev & EV_NEW_RECORD) {
                        savedHiScore = game.hiScore();
                        store.setDirty();
                        play(MELODY(kRecord));
                    } else {
                        play(MELODY(kCrash));
                    }
                }
                break;
            }
            case State::Over: {
                // 0.8초 뒤부터: 짧게 = 다시 시작, 길게 = 대기 화면(설정)으로
                game.tick(false, false);
                if (!game.canRestart()) {
                    clearFlags();           // 부딪힌 직후의 누름은 버린다
                } else if (takeFlag(longFlag, j)) {
                    clearFlags();
                    game.reset(esp_random());
                } else if (takeFlag(shortFlag, j)) {
                    clearFlags();
                    game.start(esp_random());
                }
                break;
            }
        }
    }
    // 플레이 중에 쓰지 않는 버튼 이벤트는 버린다 (게임 오버·대기 화면에서 갑자기 동작하지 않게)
    if (game.state() == State::Play) {
        for (int i = 0; i < ds::kNumButtons; i++) {
            shortFlag[i] = longFlag[i] = false;
            if (i != j) pressFlag[i] = false;
        }
    }

    const uint32_t t0 = micros();
    render(held);
    drawUsSum += micros() - t0;

    // 5초마다 fps와 그리기 시간을 시리얼로 (1단계 성능 확인용)
    fpsFrames++;
    if ((uint32_t)(millis() - fpsStart) >= 5000) {
        Serial.printf("[PERF] %.1f fps, draw+push %lu us/frame, score %lu\n",
                      fpsFrames * 1000.0f / (millis() - fpsStart),
                      (unsigned long)(drawUsSum / fpsFrames), (unsigned long)game.score());
        fpsFrames = 0;
        drawUsSum = 0;
        fpsStart = millis();
    }
}
