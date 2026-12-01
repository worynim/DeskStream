// worynim@gmail.com
/**
 * @file Desk_Runner.ino
 * @brief 원버튼 러너 게임 — 책상 위 로봇 "볼트"가 문구류를 뛰어넘는다
 * @details 화면 3개(세계 432x64, 화면 사이 틈 포함)가 플레이 영역, 남은 화면 1개가 점프 버튼이다.
 *          DeskStream은 화면을 눌러 버튼을 누르므로, 누르는 화면에는 가려져도 되는 정보(점수)만 둔다.
 *
 *          - 오른손 모드(기본): 화면 1~3 플레이, 화면 4 = 점프. 로봇은 왼쪽에서 오른쪽을 보고 달린다.
 *          - 왼손 모드: 화면 2~4 플레이(좌우 반전), 화면 1 = 점프.
 *          - 대기 화면: 점프 화면 짧게 = 시작, 점프 화면 길게 = 소리 3단계(ALL 효과음+음악 / SFX 효과음만 / OFF),
 *                       반대쪽 끝 화면 길게 = 왼손/오른손 전환.
 *          - 플레이: 누르는 순간 점프, 누르고 있으면 더 높이 (최대 약 1.5배).
 *          - 게임 오버: 0.8초 뒤 점프 화면 짧게 = 다시 시작, 길게 = 대기 화면.
 *
 *          게임 로직은 game.cpp(순수 C++, 호스트 테스트 test/)에 있고, 이 파일은 입력·그리기·소리·저장만 한다.
 *          화면·버튼·설정 저장은 DeskStreamCore를 쓴다. 소리는 이 프로젝트 전용 칩튠 신디사이저(synth.cpp)로 낸다:
 *          부저(GPIO 7)를 LEDC 78.125kHz 8비트 PWM으로 몰고, 타이머 인터럽트(약 15.9kHz)가 5채널을 합성한다.
 *          같은 핀을 쓰는 ds::Buzzer는 쓰지 않는다.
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
#include "background.h"
#include "bgm.h"
#include "synth.h"
#include "hal/ledc_ll.h"

using namespace dr;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::ConfigStore store;

// ---------------------------------------------------------------- 설정 (NVS "deskrunner")
struct Settings {
    bool sound = true;      ///< 효과음 (끄면 음악도 꺼진다)
    bool leftHand = false;
    bool music = true;      ///< 플레이 중 배경음악
};
static Settings settings;
static uint32_t savedHiScore = 0;   // NVS "hiscore" (ConfigStore 필드 타입에 32비트 정수가 없어 훅으로 다룬다)

static const ds::ConfigField kFields[] = {
    DS_CFG_BOOL(Settings, sound, "sound", "sound", nullptr),
    DS_CFG_BOOL(Settings, leftHand, "lefthand", "lefthand", nullptr),
    DS_CFG_BOOL(Settings, music, "music", "music", nullptr),
};

static void loadHiScore(Preferences& prefs) { savedHiScore = prefs.getUInt("hiscore", 0); }
static void saveHiScore(Preferences& prefs) { prefs.putUInt("hiscore", savedHiScore); }

// ---------------------------------------------------------------- 소리
static const SfxNote kStartup[] = {{2093, 80, 20}, {2637, 80, 20}, {3136, 80, 20}, {4186, 120, 0}};
static const SfxNote kMilestone[] = {{2637, 50, 10}, {3520, 70, 0}};
static const SfxNote kCrash[] = {{988, 80, 10}, {740, 80, 10}, {494, 220, 0}};
static const SfxNote kRecord[] = {{2093, 90, 20}, {2637, 90, 20}, {3136, 90, 20}, {4186, 250, 0}};
static const SfxNote kToggleOn[] = {{1568, 60, 20}, {2093, 90, 0}};
static const SfxNote kStarGet[] = {{2637, 60, 10}, {3136, 60, 10}, {4186, 100, 0}};
static const SfxNote kShieldUsed[] = {{784, 70, 10}, {523, 120, 0}};
static const SfxNote kJump[] = {{1800, 25, 0}};
static const SfxNote kNutGet[] = {{3500, 15, 0}};
static const SfxNote kLevelUp[] = {{1568, 40, 5}, {2093, 40, 5}, {2637, 40, 5}, {3136, 40, 5}, {4186, 90, 0}};

#define MELODY(m) (m), (uint8_t)(sizeof(m) / sizeof((m)[0]))

static Synth synth;
static Bgm bgm;
static hw_timer_t* sampleTimer = nullptr;
constexpr uint8_t kPwmChannel = 0;      // LEDC 채널 (인터럽트에서 레지스터를 직접 갱신)
constexpr uint32_t kPwmFreq = 78125;    // 80MHz / 256 / 4 — 들리지 않는 캐리어

/** 샘플 인터럽트: 한 샘플을 합성해 PWM duty로 낸다 (IRAM, 정수 연산만) */
static void IRAM_ATTR onSample() {
    const uint8_t duty = synth.render();
    ledc_ll_set_duty_int_part(&LEDC, LEDC_LOW_SPEED_MODE, (ledc_channel_t)kPwmChannel, duty);
    ledc_ll_set_duty_start(&LEDC, LEDC_LOW_SPEED_MODE, (ledc_channel_t)kPwmChannel);
    ledc_ll_ls_channel_update(&LEDC, LEDC_LOW_SPEED_MODE, (ledc_channel_t)kPwmChannel);
}

static void beginAudio() {
    if (!ledcAttachChannel(ds::kBuzzerPin, kPwmFreq, 8, kPwmChannel)) Serial.println("[AUDIO] LEDC attach failed");
    ledcWrite(ds::kBuzzerPin, 0);
    sampleTimer = timerBegin(1000000);
    timerAttachInterrupt(sampleTimer, &onSample);
    timerAlarm(sampleTimer, kSamplePeriodUs, true, 0);
}

/** 효과음 (효과음 채널 — 배경음악은 끊기지 않는다) */
static void play(const SfxNote* notes, uint8_t count) {
    if (settings.sound) synth.playSfx(notes, count);
}

/** 대기·버튼 화면에 보여 줄 소리 설정 */
static const char* soundLabel() {
    if (!settings.sound) return "SOUND OFF";
    return settings.music ? "SOUND ALL" : "SOUND SFX";
}

/** 소리 3단계 순환: ALL(효과음+음악) → SFX(효과음만) → OFF → ALL */
static void cycleSound() {
    if (settings.sound && settings.music) settings.music = false;
    else if (settings.sound) settings.sound = false;
    else settings.sound = settings.music = true;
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

/** 게임 세계 좌표에 점 하나. 화면 사이 틈(kBezelGapPx)에 떨어지면 찍지 않는다.
 *  왼손 모드면 좌우를 뒤집어 화면 2~4에 찍는다 */
static void plot(int wx, int wy) {
    if (wx < 0 || wx >= kWorldW || wy < 0 || wy >= kWorldH) return;
    const int seg = wx / kScreenPitch;
    const int lx = wx % kScreenPitch;
    if (lx >= kScreenW) return;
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

    // 밤하늘: 별(1/8 속도, 몇 개는 깜빡임) · 달(1/32) · 가끔 별똥별
    static SkyStar stars[kMaxSkyStars];
    const uint32_t twinklePhase = millis() / 400;
    const int ns = skyStarsInView(dist, kWorldW, stars, kMaxSkyStars);
    for (int i = 0; i < ns; i++) {
        if (stars[i].twinkles && ((twinklePhase + stars[i].phase) % 4) == 0) continue;
        plot(stars[i].x, stars[i].y);
    }
    drawSprite(kMoon, moonX(dist, kWorldW), kMoonY, false);
    ShootingStar shoot;
    if (shootingStarAt(dist, kWorldW, &shoot)) {
        for (int t = 0; t < 5; t++) plot(shoot.x + t * 2, shoot.y - t);   // 머리에서 오른쪽 위로 꼬리
    }

    // 책상 소품: 1/4 속도, 점선으로 그려 장애물과 구분
    static const Sprite* const kPropSprites[(int)Prop::Count] = {&kMonitor, &kLamp, &kBooks, &kPlant,
                                                                 &kDeskClock, &kPencilCupBg, &kSpeaker};
    PropPlace props[kMaxProps];
    const int np = propsInView(dist, kWorldW, props, kMaxProps);
    for (int i = 0; i < np; i++) {
        const Sprite& s = *kPropSprites[(int)props[i].type];
        drawSprite(s, props[i].x, kGroundY - s.h - 4, true);
    }

    // 바닥 선과 무늬 (책상 틈은 비운다. 무늬는 구역마다 다르다)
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
        for (int dy = 2; dy <= 5; dy++) {
            if (groundMark(p, dy)) plot(x, kGroundY + dy);
        }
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

    // 너트·별 (별은 150ms마다 두 그림을 번갈아)
    const bool twinkle = (millis() / 150) & 1;
    for (int i = 0; i < Game::kMaxPickups; i++) {
        const Pickup& p = game.pickup(i);
        if (!p.active) continue;
        const Sprite& s = (p.type == PickupType::Nut) ? kNut : (twinkle ? kStar1 : kStar0);
        drawSprite(s, (int)(p.x / kQ), p.y, false);
    }

    // 로봇 (무적 중에는 깜빡인다)
    const Sprite* robot = &kRobotRun0;
    if (game.state() == State::Over) robot = &kRobotCrash;
    else if (!game.onGround()) robot = &kRobotJump;
    else if (game.runFrame()) robot = &kRobotRun1;
    const bool blinkOff = game.state() == State::Play && (game.invincibleTicks() / 3) & 1;
    if (!blinkOff) drawSprite(*robot, kRobotX, game.robotY(), false);

    // 보호막: 로봇 둘레에 점선 테두리
    if (game.hasShield() && game.state() == State::Play) {
        const int x0 = kRobotX - 2, x1 = kRobotX + kRobotW + 1;
        const int y0 = game.robotY() - 2, y1 = game.robotY() + kRobotH + 1;
        for (int x = x0; x <= x1; x += 2) { plot(x, y0); plot(x, y1); }
        for (int y = y0; y <= y1; y += 2) { plot(x0, y); plot(x1, y); }
    }
}

static void drawCentered(U8G2& u, const char* s, int y) {
    u.drawStr((128 - u.getStrWidth(s)) / 2, y, s);
}

constexpr uint32_t kLevelFlashMs = 600;    // 레벨이 오르면 점프 화면을 이만큼 깜빡인다 (100ms마다 반전)
static uint32_t levelFlashUntil = 0;

/** 점프 버튼 화면: 점수·최고 점수·레벨. 누르는 동안은 반전 (레벨업 깜빡임 중에는 한 번 더 뒤집는다) */
static void drawButtonScreen(bool pressed) {
    U8G2& u = scr(jumpIdx());
    u.clearBuffer();
    const uint32_t now = millis();
    const bool flash = game.state() == State::Play && (int32_t)(levelFlashUntil - now) > 0 &&
                       ((levelFlashUntil - now) / 100) & 1;
    if (pressed != flash) {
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
        drawCentered(u, soundLabel(), 62);
    } else {
        u.setFont(u8g2_font_5x7_tr);
        snprintf(buf, sizeof(buf), "NUT %lu", (unsigned long)game.nuts());
        u.drawStr(2, 7, buf);
        if (game.hasShield()) u.drawStr(128 - 2 - u.getStrWidth("SHIELD"), 7, "SHIELD");
        snprintf(buf, sizeof(buf), "LV %d", game.level());
        drawCentered(u, buf, 7);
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

static void startGame() {
    game.start(esp_random());
    bgm.start(millis());
}

/**
 * 플레이 중에만 배경음악 (채널 0 멜로디 펄스 25%, 1 베이스 삼각파, 2 화음 아르페지오 펄스 12.5%, 3 드럼 노이즈).
 * 매 loop()마다 불러 박자와 아르페지오를 1ms 단위로 맞춘다.
 */
static void updateMusic(uint32_t now) {
    static const uint16_t* chord = nullptr;
    static uint32_t stepAt = 0;
    if (game.state() != State::Play || !settings.sound || !settings.music) {
        if (bgm.playing()) {
            bgm.stop();
            for (int ch = 0; ch < kSfxVoice; ch++) synth.silence(ch);
        }
        chord = nullptr;
        return;
    }
    if (!bgm.playing()) bgm.start(now);   // 플레이 중 다시 시작한 경우
    const int eighthMs = bgmEighthMs(game.speed());
    MusicStep st;
    if (bgm.update(now, eighthMs, st)) {
        if (st.melodyEighths) {
            if (st.melodyHz) {
                const uint16_t gate = (uint16_t)(st.melodyEighths * eighthMs * 85 / 100);
                synth.noteOn(0, st.melodyHz, Wave::Pulse, 0x40, gate, 200, gate * 2, 0, 20);
            } else {
                synth.silence(0);
            }
        }
        synth.noteOn(1, st.bassHz, Wave::Triangle, 0, (uint16_t)(eighthMs * 70 / 100), 160, 0, 0, 15);
        synth.noteOn(2, st.chord[0], Wave::Pulse, 0x20, (uint16_t)(eighthMs * 90 / 100), 90, (uint16_t)eighthMs, 0, 10);
        switch (st.drum) {
            case Drum::Kick: synth.noteOn(3, 300, Wave::Pulse, 0x80, 50, 200, 50, 55, 5); break;
            case Drum::Snare: synth.noteOn(3, 6000, Wave::Noise, 0, 70, 150, 70, 0, 5); break;
            case Drum::Hat: synth.noteOn(3, 14000, Wave::Noise, 0, 25, 70, 25, 0, 5); break;
            default: break;
        }
        chord = st.chord;
        stepAt = now;
    }
    if (chord) synth.setPitch(2, arpPitch(chord, now - stepAt));
}

static void handleIdleInput() {
    const uint8_t j = jumpIdx();
    if (takeFlag(longFlag, j)) {
        cycleSound();
        store.setDirty();
        play(MELODY(kToggleOn));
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
        startGame();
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
    display.setBrightness(kBrightness);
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

    beginAudio();
    play(MELODY(kStartup));

    game.reset(esp_random());
    game.setHiScore(savedHiScore);
}

void loop() {
    static uint32_t lastTick = millis();
    static uint32_t fpsFrames = 0, fpsStart = millis(), drawUsSum = 0;
    const uint32_t now = millis();
    synth.control(now);
    updateMusic(now);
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
                const uint16_t ev = game.tick(pressed, held);
                if (ev & EV_JUMP) play(MELODY(kJump));
                if (ev & EV_LEVEL_UP) {
                    play(MELODY(kLevelUp));   // 같은 틱의 100점 효과음 대신
                    levelFlashUntil = millis() + kLevelFlashMs;
                } else if (ev & EV_MILESTONE) {
                    play(MELODY(kMilestone));
                }
                if (ev & EV_NUT) play(MELODY(kNutGet));
                if (ev & EV_STAR) play(MELODY(kStarGet));
                if (ev & EV_SHIELD_USED) play(MELODY(kShieldUsed));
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
                    startGame();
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
