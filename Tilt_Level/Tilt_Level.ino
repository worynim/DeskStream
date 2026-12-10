// worynim@gmail.com
/**
 * @file Tilt_Level.ino
 * @brief 수평계 — MPU-6050으로 기울기를 읽어 막대·원형 기포와 각도(0.1°)를 보여 준다
 * @details 기울기는 MPU-6050의 DMP(칩 안에서 자이로·가속도를 합친 자세)에서 얻는다 — 손에 들고 움직여도 기포가 덜 튄다.
 *          켤 때 약 1초 가만히 두면 자이로를 맞춘다. DMP는 평평한 자세에서 출발해 맞는 자세까지 몇 초 걸리므로,
 *          그동안은 가속도 필터 값을 보여 주다가 두 값이 맞으면 DMP로 넘어간다. DMP를 못 올리면 가속도만 쓴다(NO DMP).
 *          자세를 스스로 알아본다.
 *          - 보드를 세우면 **막대 수평계**: 화면 4개 + 틈 3개(24px) = 584px 유리관 하나. 기준선은 화면 2·3 사이 틈 양쪽.
 *            기포는 틈을 지나는 동안 실제 거리만큼 가려진다.
 *          - 책상에 눕히면 **원형 수평계**: 화면 2에 원형 기포, 화면 3에 X·Y 각도.
 *          - 화면 1 누르기: 보기 바꾸기 (기포 ↔ 큰 숫자)
 *          - 화면 2 누르기: HOLD (지금 값 고정 / 풀기)
 *          - 화면 3 누르기: 기준 0 (지금 기울기를 0으로 / 풀기). 자세(세움·눕힘)가 바뀌면 저절로 풀린다.
 *          - 화면 4 길게: 보정 — 놓고 화면 4 → 180° 돌려 화면 4. 센서 오차를 NVS에 저장한다.
 *          - 화면 4 짧게: 보정 방법 안내 (1.5초)
 *          HOLD·기준 0은 누르는 손이 기기를 흔들기 전(0.4초 전) 값을 쓴다.
 *          버튼이나 기울기 변화가 5분 동안 없으면 화면을 끈다. 꺼진 화면을 깨우는 첫 누름은 깨우기만 한다.
 *
 *          계산은 level_math.cpp(순수 C++, 호스트 테스트 test/)에 있고, 이 파일은 센서·입력·그리기·저장만 한다.
 *          화면·버튼·부저·설정 저장은 DeskStreamCore를 쓴다.
 *          MPU-6050(0x68)은 화면 1·2와 같은 HW I2C 버스(GPIO 5/6)에 400kHz로 붙는다 (DeskStreamCore ds::Mpu6050).
 */
#include <Arduino.h>
#include <DeskStreamCore.h>
#include <math.h>
#include "config.h"
#include "dmp_image.h"
#include "level_math.h"

using namespace tl;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;
static ds::Mpu6050 mpu;
static ds::ScreenSleep screenSleep;   // 기본 5분
using DmpErr = ds::Mpu6050::DmpErr;

// ---------------------------------------------------------------- 설정 (NVS "tiltlevel")
enum class View : uint8_t { Bubble = 0, Number = 1, Count = 2 };

struct Settings {
    uint8_t view = (uint8_t)View::Bubble;
};
static Settings settings;

// 센서 축별 보정값 (원시값, NVS "b0"~"b2"). ConfigStore에 16비트 부호 정수 필드가 없어 로드·저장 훅으로 다룬다.
static int16_t bias[3] = {0, 0, 0};
static void loadBias(Preferences& prefs) {
    bias[0] = prefs.getShort("b0", 0);
    bias[1] = prefs.getShort("b1", 0);
    bias[2] = prefs.getShort("b2", 0);
}
static void saveBias(Preferences& prefs) {
    prefs.putShort("b0", bias[0]);
    prefs.putShort("b1", bias[1]);
    prefs.putShort("b2", bias[2]);
}

static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, view, "view", "view", 0, (uint8_t)View::Count - 1, nullptr),
};

// ---------------------------------------------------------------- 버튼 (5ms 스캔 태스크 → 플래그)
static volatile bool shortFlag[ds::kNumButtons];
static volatile bool longFlag[ds::kNumButtons];

#define BTN_CALLBACK(i)                                \
    static void onShort##i() { shortFlag[i] = true; } \
    static void onLong##i() { longFlag[i] = true; }
BTN_CALLBACK(0)
BTN_CALLBACK(1)
BTN_CALLBACK(2)
BTN_CALLBACK(3)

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

static bool anyFlag() {
    for (uint8_t i = 0; i < ds::kNumButtons; i++)
        if (shortFlag[i] || longFlag[i]) return true;
    return false;
}

/** 활동 — 꺼진 화면이면 켜고 true (그 입력은 동작시키지 않는다) */
static bool wakeScreen(uint32_t now) {
    if (!screenSleep.touch(now)) return false;
    display.setPower(true);
    return true;
}

// ---------------------------------------------------------------- 상태
static bool mpuOk = false;
static uint32_t mpuFails = 0;
static int16_t lastRaw[3] = {0, 0, 0};   // ax, ay, az (±2g, 16384 LSB/g)
static bool lastReadOk = false;

static bool dmpOk = false;
static DmpErr dmpErr = DmpErr::Ok;
static ds::Mpu6050::GyroCal gyroCal = {};
static SourceSwitch source;          // 시작 때 가속도 필터 → DMP
static float dmpQ[4] = {1, 0, 0, 0};
static Vec3 dmpG = {0, 1, 0};        // DMP 중력 방향 (월드 축, 보정값 반영)
static bool haveDmp = false;
static uint32_t lastPacketMs = 0;
static uint32_t dmpPackets = 0, dmpFails = 0;   // [STAT] 구간 패킷 수, 누적 읽기 실패
static Vec3 shownG = {0, 1, 0};      // 각도 계산에 쓴 중력 방향
static int16_t rawMin[3], rawMax[3];  // [STAT] 구간 가속도 원시값 범위 (가만히 있을 때 잡음 확인용)
static float stepSq = 0, accStepSq = 0;   // [STAT] 프레임 사이 좌우 각도 변화 제곱합 (쓰는 값 / 가속도 필터) — 흔들림 비교
static uint32_t stepN = 0;

static TiltFilter filter;
static Pose pose = Pose::Upright;
static Angles live = {};        // 지금 각도 (보정 반영, 기준 0 전)
static Angles wakeRef = {};     // 마지막으로 활동으로 친 각도 (화면 자동 꺼짐)
static AngleHistory history;

static bool holding = false;
static Angles held = {};
static Pose heldPose = Pose::Upright;
static bool relative = false;
static Angles ref = {};

static ShownAngle shownRoll, shownPitch, shownX, shownY;
static Spring tubeSpring, eyeSpringX, eyeSpringY;

static CalibSession calib;
static uint32_t calDoneUntil = 0;    // 보정 결과 문구를 보여 줄 때까지
static uint32_t hintUntil = 0;       // 화면 4 짧게 누름 → 보정 안내를 보여 줄 때까지
static bool calDoneOk = false;

// ---------------------------------------------------------------- 센서
static void resetRawRange() {
    for (int i = 0; i < 3; i++) {
        rawMin[i] = INT16_MAX;
        rawMax[i] = INT16_MIN;
    }
}

/** DMP 패킷을 읽어 중력 방향을 갱신한다. 새 값이 오래 없으면 false (가속도 필터 값을 쓴다) */
static bool readDmp(uint32_t now) {
    if (!dmpOk) return false;
    const int n = mpu.dmpRead(dmpQ);
    if (n < 0) dmpFails++;
    if (n > 0) {
        float gs[3];
        quatToGravity(dmpQ, gs);
        dmpG = gravityToWorld(gs, bias);
        dmpPackets += n;
        lastPacketMs = now;
        haveDmp = true;
    }
    return haveDmp && (uint32_t)(now - lastPacketMs) < kDmpStaleMs;
}

static void readSensor(uint32_t now) {
    if (!mpuOk) return;
    display.waitIdle();        // HW 버스를 화면 전송과 나눠 쓴다
    // 가속도: 보정 세션(원시값), 시작 때와 DMP가 없을 때 쓰는 필터
    lastReadOk = mpu.readAccel(lastRaw);
    if (lastReadOk) {
        calib.feed(now, lastRaw, true);
        filter.feed(toWorld(lastRaw, bias));
        for (int i = 0; i < 3; i++) {
            if (lastRaw[i] < rawMin[i]) rawMin[i] = lastRaw[i];
            if (lastRaw[i] > rawMax[i]) rawMax[i] = lastRaw[i];
        }
    } else {
        mpuFails++;
    }
    const bool dmpFresh = readDmp(now);
    if (!lastReadOk && !dmpFresh) return;
    Vec3 g = filter.value();
    if (dmpFresh) {
        source.feed(now, angleBetweenDeg(g, dmpG));
        g = blendDir(g, dmpG, source.weight(now));
    }
    shownG = g;
    const Pose prevPose = pose;
    pose = updatePose(g, pose);
    if (pose != prevPose) relative = false;   // 다른 자세의 기준 0은 뜻이 없다 — 저절로 푼다
    static float prevRoll = 0, prevAccRoll = 0;
    const float accRoll = computeAngles(filter.value()).roll;
    live = computeAngles(g);
    stepSq += (live.roll - prevRoll) * (live.roll - prevRoll);
    accStepSq += (accRoll - prevAccRoll) * (accRoll - prevAccRoll);
    stepN++;
    prevRoll = live.roll;
    prevAccRoll = accRoll;
    history.push(live);
    // 기울기가 kWakeDeg 넘게 바뀌면 활동으로 친다 (화면 자동 꺼짐)
    if (fabsf(live.roll - wakeRef.roll) > kWakeDeg || fabsf(live.pitch - wakeRef.pitch) > kWakeDeg ||
        fabsf(live.tiltX - wakeRef.tiltX) > kWakeDeg || fabsf(live.tiltY - wakeRef.tiltY) > kWakeDeg) {
        wakeRef = live;
        wakeScreen(now);
    }
}

/** 화면에 보일 각도 (HOLD·기준 0 반영) */
static Angles shownAngles() {
    const Angles a = holding ? held : live;
    return relative ? subtract(a, ref) : a;
}

static Pose shownPose() { return holding ? heldPose : pose; }

// ---------------------------------------------------------------- 그리기 도구 (월드 x 0~583, 틈은 그리지 않는다)
// U8g2 좌표가 8비트일 수 있어 음수·128 이상을 넘기지 않게 화면마다 잘라서 그린다.
static void worldBox(int x0, int y0, int x1, int y1) {   // 양 끝 포함
    if (y0 < 0) y0 = 0;
    if (y1 > kScreenH - 1) y1 = kScreenH - 1;
    if (y1 < y0) return;
    for (int s = 0; s < ds::kNumScreens; s++) {
        const int base = s * kScreenPitch;
        int a = x0 - base, b = x1 - base;
        if (b < 0 || a > kScreenW - 1) continue;
        if (a < 0) a = 0;
        if (b > kScreenW - 1) b = kScreenW - 1;
        display.screen(s).drawBox(a, y0, b - a + 1, y1 - y0 + 1);
    }
}

static void worldVLine(int x, int y0, int y1) { worldBox(x, y0, x, y1); }

/** 숫자 + 도 기호. 오른쪽 끝 x를 주면 오른쪽 맞춤, 아니면 왼쪽 x */
static int drawDeg(U8G2& u, int x, int baseline, float deg, bool sign, int circleR) {
    char buf[12];
    snprintf(buf, sizeof(buf), sign ? "%+.1f" : "%.1f", deg);
    if (sign && strcmp(buf, "+0.0") == 0) snprintf(buf, sizeof(buf), "0.0");
    u.drawStr(x, baseline, buf);
    const int w = u.getStrWidth(buf);
    const int asc = u.getAscent();
    u.drawCircle(x + w + circleR + 2, baseline - asc + circleR, circleR);
    return w + 2 * circleR + 3;
}

static void drawInverseTag(U8G2& u, int xRight, int y, const char* text) {
    u.setFont(u8g2_font_6x10_tr);
    const int w = u.getStrWidth(text) + 6;
    const int x = xRight - w;
    u.setDrawColor(1);
    u.drawBox(x, y, w, 11);
    u.setDrawColor(0);
    u.drawStr(x + 3, y + 9, text);
    u.setDrawColor(1);
}

/** 화면 4 위 오른쪽: HOLD / REL 표시 */
static void drawStatus() {
    U8G2& u = display.screen(3);
    int xr = kScreenW;
    if (holding) {
        drawInverseTag(u, xr, 0, "HOLD");
        xr -= 32;
    }
    if (relative) {
        drawInverseTag(u, xr, 0, "REL");
        xr -= 26;
    }
    if (!dmpOk) drawInverseTag(u, xr, 0, "NO DMP");   // DMP를 못 올려 가속도만 쓴다
}

// ---------------------------------------------------------------- 막대 수평계 (세운 자세)
static void drawTube(bool level) {
    // 유리관: 위·아래 선과 양 끝
    worldBox(0, kTubeTop, kWorldW - 1, kTubeTop);
    worldBox(0, kTubeBottom, kWorldW - 1, kTubeBottom);
    worldVLine(0, kTubeTop, kTubeBottom);
    worldVLine(kWorldW - 1, kTubeTop, kTubeBottom);

    // 눈금: 기포 끝이 그 각도에서 닿는 자리
    U8G2* s[ds::kNumScreens];
    for (int i = 0; i < ds::kNumScreens; i++) s[i] = &display.screen(i);
    for (int t = 0; t < kNumTicks; t++) {
        const int off = (int)lroundf(bubbleOffset(kTickDeg[t], kTubeMaxOffset, kTubeScaleDeg));
        for (int side = -1; side <= 1; side += 2) {
            const int x = kWorldCenterX + side * (kBubbleHalfW + off);
            worldVLine(x, kTubeTop - 4, kTubeTop - 1);
            worldVLine(x, kTubeBottom + 1, kTubeBottom + 4);
            if (kTickDeg[t] < 1.0f) continue;
            const int scr = x / kScreenPitch, lx = x - scr * kScreenPitch;
            if (lx < 0 || lx >= kScreenW) continue;
            char buf[4];
            snprintf(buf, sizeof(buf), "%d", (int)kTickDeg[t]);
            U8G2& u = *s[scr];
            u.setFont(u8g2_font_5x7_tr);
            const int w = u.getStrWidth(buf);
            int tx = lx - w / 2;
            if (tx < 0) tx = 0;
            if (tx > kScreenW - w) tx = kScreenW - w;
            u.drawStr(tx, kTubeBottom + 13, buf);
        }
    }

    // 기준선 (수평이면 굵게)
    for (int side = -1; side <= 1; side += 2) {
        const int x = kWorldCenterX + side * kBubbleHalfW;
        if (level) worldBox(x - 1, kTubeTop - 6, x + 1, kTubeBottom + 6);
        else worldVLine(x, kTubeTop - 6, kTubeBottom + 6);
    }

    // 기포: 가운데가 가장 높은 캡슐 모양, XOR로 그려 기준선이 기포 안에서 뒤집혀 보이게
    const int cx = kWorldCenterX + (int)lroundf(tubeSpring.pos);
    const int cy = (kTubeTop + kTubeBottom) / 2;
    for (int i = 0; i < ds::kNumScreens; i++) s[i]->setDrawColor(2);
    for (int dx = -kBubbleHalfW; dx <= kBubbleHalfW; dx++) {
        const float t = (float)dx / kBubbleHalfW;
        const float k = 1.0f - t * t * t * t;       // 끝만 둥근 모양
        const int h = (int)lroundf(kBubbleHalfH * sqrtf(k > 0 ? k : 0));
        if (h <= 0) continue;
        worldBox(cx + dx, cy - h, cx + dx, cy + h);
    }
    for (int i = 0; i < ds::kNumScreens; i++) s[i]->setDrawColor(1);

    // 화면 1 위: 각도 + 높은 쪽 화살표, 수평이면 LEVEL
    U8G2& u = display.screen(0);
    u.setFont(u8g2_font_7x14B_tr);
    const float shown = shownRoll.value();
    int x = 0;
    if (!level) {   // 높은 쪽(기포 쪽)을 가리키는 삼각형
        if (shown > 0) u.drawTriangle(x + 6, 6, x, 1, x, 11);
        else u.drawTriangle(x, 6, x + 6, 1, x + 6, 11);
        x += 10;
    }
    drawDeg(u, x, 13, fabsf(shown), false, 2);
    if (level) drawInverseTag(u, kScreenW, 2, "LEVEL");
}

// ---------------------------------------------------------------- 원형 수평계 (눕힌 자세)
static void drawEye(bool level) {
    U8G2& u = display.screen(1);
    u.drawCircle(kEyeCx, kEyeCy, kEyeRadius);
    u.drawCircle(kEyeCx, kEyeCy, kEyeInner);
    if (level) u.drawCircle(kEyeCx, kEyeCy, kEyeInner + 1);
    u.drawHLine(kEyeCx - kEyeRadius, kEyeCy, kEyeRadius - kEyeInner - 2);
    u.drawHLine(kEyeCx + kEyeInner + 3, kEyeCy, kEyeRadius - kEyeInner - 2);
    u.drawVLine(kEyeCx, kEyeCy - kEyeRadius, kEyeRadius - kEyeInner - 2);
    u.drawVLine(kEyeCx, kEyeCy + kEyeInner + 3, kEyeRadius - kEyeInner - 2);
    // 기포: 줄마다 한 번씩 XOR (drawDisc는 가운데 줄을 두 번 그려 XOR에서 구멍이 난다)
    const int bx = kEyeCx + (int)lroundf(eyeSpringX.pos), by = kEyeCy - (int)lroundf(eyeSpringY.pos);
    u.setDrawColor(2);
    for (int dy = -kEyeBubbleR; dy <= kEyeBubbleR; dy++) {
        const int hw = (int)lroundf(sqrtf((float)(kEyeBubbleR * kEyeBubbleR - dy * dy)));
        u.drawHLine(bx - hw, by + dy, 2 * hw + 1);
    }
    u.setDrawColor(1);

    U8G2& v = display.screen(2);
    v.setFont(u8g2_font_7x14B_tr);
    v.drawStr(4, 24, "X");
    v.drawStr(4, 52, "Y");
    v.setFont(u8g2_font_logisoso16_tr);
    drawDeg(v, 24, 26, shownX.value(), true, 2);
    drawDeg(v, 24, 54, shownY.value(), true, 2);

    U8G2& w = display.screen(0);
    w.setFont(u8g2_font_6x10_tr);
    w.drawStr(0, 9, "FLAT");
    if (level) drawInverseTag(w, kScreenW, 0, "LEVEL");
}

// ---------------------------------------------------------------- 큰 숫자 보기
static void drawBigNumber(int screenIdx, const char* label, float deg) {
    U8G2& u = display.screen(screenIdx);
    u.setFont(u8g2_font_6x10_tr);
    u.drawStr(0, 9, label);
    u.setFont(u8g2_font_logisoso28_tn);
    char buf[12];
    snprintf(buf, sizeof(buf), "%+.1f", deg);
    if (strcmp(buf, "+0.0") == 0 || strcmp(buf, "-0.0") == 0) snprintf(buf, sizeof(buf), "0.0");
    const int w = u.getStrWidth(buf) + 9;
    const int x = (kScreenW - w) / 2;
    u.drawStr(x, 52, buf);
    u.drawCircle(x + w - 4, 52 - 28 + 3, 3);
}

static void drawNumbers(Pose p, bool level) {
    if (p == Pose::Upright) {
        drawBigNumber(1, "LEFT-RIGHT", shownRoll.value());
        drawBigNumber(2, "FRONT-BACK", shownPitch.value());
    } else {
        drawBigNumber(1, "X", shownX.value());
        drawBigNumber(2, "Y", shownY.value());
    }
    U8G2& u = display.screen(0);
    u.setFont(u8g2_font_6x10_tr);
    u.drawStr(0, 9, p == Pose::Upright ? "STAND" : "FLAT");
    if (level) drawInverseTag(u, kScreenW, 0, "LEVEL");
}

// ---------------------------------------------------------------- 보정 화면
static void drawLines(int screenIdx, const char* l1, const char* l2) {
    U8G2& u = display.screen(screenIdx);
    u.setFont(u8g2_font_7x14B_tr);
    if (l1) u.drawStr((kScreenW - u.getStrWidth(l1)) / 2, 26, l1);
    if (l2) u.drawStr((kScreenW - u.getStrWidth(l2)) / 2, 48, l2);
}

static void drawCalib(uint32_t now) {
    using S = CalibSession::Step;
    const S st = calib.step();
    const bool second = st == S::Place2 || st == S::Settle2 || st == S::Measure2;
    drawLines(0, "CALIBRATE", second ? "2 / 2" : "1 / 2");
    if (st == S::Place1) {
        drawLines(1, "Put on a", "flat surface");
        drawLines(2, "then press", "screen 4");
    } else if (st == S::Place2) {
        drawLines(1, "Turn 180 deg", "same spot");
        drawLines(2, "then press", "screen 4");
    } else {
        const bool measuring = st == S::Measure1 || st == S::Measure2;
        drawLines(1, "Hands off", measuring ? "measuring" : (calib.sawMotion() ? "moving..." : "wait"));
        U8G2& u = display.screen(2);
        u.drawFrame(8, 26, kScreenW - 16, 12);
        const int w = (int)((kScreenW - 20) * calib.progress());
        if (w > 0) u.drawBox(10, 28, w, 8);
    }
    // 화면 4: 버튼 안내 (누르면 가려지는 화면이라 짧게)
    U8G2& u = display.screen(3);
    u.setFont(u8g2_font_6x10_tr);
    u.drawStr(4, 24, "4: next");
    u.drawStr(4, 40, "1-3: cancel");
    (void)now;
}

static void drawCalResult() {
    if (calDoneOk) {
        drawLines(1, "CALIBRATED", nullptr);
        char buf[24];
        snprintf(buf, sizeof(buf), "%d %d %d", bias[0], bias[1], bias[2]);
        U8G2& u = display.screen(2);
        u.setFont(u8g2_font_6x10_tr);
        u.drawStr((kScreenW - u.getStrWidth("bias (raw)")) / 2, 20, "bias (raw)");
        u.drawStr((kScreenW - u.getStrWidth(buf)) / 2, 36, buf);
    } else {
        using F = CalibSession::Fail;
        const F f = calib.fail();
        drawLines(1, "CAL FAILED", nullptr);
        drawLines(2, f == F::NotLevel ? "too tilted" : (f == F::AxisChanged ? "other side?" : "not turned?"),
                  "try again");
    }
}

// ---------------------------------------------------------------- 그리기
static void render(uint32_t now) {
    for (int i = 0; i < ds::kNumScreens; i++) {
        display.screen(i).clearBuffer();
        display.screen(i).setDrawColor(1);
    }
    if (!mpuOk) {
        drawLines(1, "NO MPU-6050", "check I2C");
        display.push();
        return;
    }
    if (calib.active()) {
        drawCalib(now);
        display.push();
        return;
    }
    if ((int32_t)(calDoneUntil - now) > 0) {
        drawCalResult();
        display.push();
        return;
    }

    const Angles a = shownAngles();
    const Pose p = shownPose();
    // 표시 숫자 (떨림 방지) — 보기와 상관없이 늘 갱신해 바꿔도 바로 맞는 값
    shownRoll.update(a.roll);
    shownPitch.update(a.pitch);
    shownX.update(a.tiltX);
    shownY.update(a.tiltY);
    // 기포는 걸러진 각도를 그대로 따라간다 (숫자 떨림 방지와 별개로 부드럽게)
    tubeSpring.step(bubbleOffset(a.roll, kTubeMaxOffset, kTubeScaleDeg));
    eyeSpringX.step(bubbleOffset(a.tiltX, kEyeMaxOffset, kEyeScaleDeg));
    eyeSpringY.step(bubbleOffset(a.tiltY, kEyeMaxOffset, kEyeScaleDeg));
    // 원형 기포는 원 밖으로 나가지 않게
    const float r = sqrtf(eyeSpringX.pos * eyeSpringX.pos + eyeSpringY.pos * eyeSpringY.pos);
    const float rMax = kEyeRadius - kEyeBubbleR - 1;
    if (r > rMax) {
        eyeSpringX.pos *= rMax / r;
        eyeSpringY.pos *= rMax / r;
    }

    const bool level = p == Pose::Upright ? isLevelShown(shownRoll.value())
                                          : (isLevelShown(shownX.value()) && isLevelShown(shownY.value()));
    if ((View)settings.view == View::Number) drawNumbers(p, level);
    else if (p == Pose::Upright) drawTube(level);
    else drawEye(level);
    drawStatus();
    if ((int32_t)(hintUntil - now) > 0) {   // 화면 4 짧게: 길게 누르면 보정된다고 알려 준다
        display.screen(3).clearBuffer();
        drawLines(3, "Hold 1 sec", "to calibrate");
    }
    display.push();
}

// ---------------------------------------------------------------- 입력
static void beep() { buzzer.beep(30, 3000); }

static void handleCalibInput(uint32_t now) {
    for (int i = 0; i < 3; i++) {
        if (takeFlag(shortFlag, i) || takeFlag(longFlag, i)) {
            calib.cancel();
            beep();
            return;
        }
    }
    takeFlag(longFlag, 3);
    if (takeFlag(shortFlag, 3)) {
        calib.press(now);
        beep();
    }
}

static void finishCalib(uint32_t now) {
    using S = CalibSession::Step;
    if (calib.step() == S::Done) {
        int16_t nb[3];
        calib.result(bias, nb);
        for (int i = 0; i < 3; i++) bias[i] = nb[i];
        store.setDirty();
        filter.reset();
        relative = false;
        calDoneOk = true;
        Serial.printf("[CALIB] bias %d %d %d (gravity axis %d)\n", bias[0], bias[1], bias[2], calib.gravityAxis());
        static const ds::Note kOk[] = {{2000, 60, 30}, {3000, 90, 0}};
        buzzer.playMelody(kOk, 2);
    } else {
        calDoneOk = false;
        Serial.printf("[CALIB] failed (%d)\n", (int)calib.fail());
        buzzer.beep(200, 600);
    }
    calDoneUntil = now + 2500;
    calib.cancel();   // Idle로
}

static void handleInput(uint32_t now) {
    if (anyFlag() && wakeScreen(now)) {   // 꺼진 화면: 첫 누름은 깨우기만
        for (uint8_t i = 0; i < ds::kNumButtons; i++) shortFlag[i] = longFlag[i] = false;
        return;
    }
    if (calib.active()) {
        handleCalibInput(now);
        return;
    }
    if (takeFlag(longFlag, 3)) {
        shortFlag[3] = false;
        if (mpuOk) {
            holding = false;
            calib.start();
            calDoneUntil = 0;
            hintUntil = 0;
        }
        beep();
        return;
    }
    if (takeFlag(shortFlag, 0)) {
        settings.view = (uint8_t)((settings.view + 1) % (uint8_t)View::Count);
        store.setDirty();
        beep();
    }
    if (takeFlag(shortFlag, 1)) {
        holding = !holding;
        if (holding) {
            held = history.ago(kLookbackFrames);
            heldPose = pose;
        }
        beep();
    }
    if (takeFlag(shortFlag, 2)) {
        relative = !relative;
        if (relative) ref = holding ? held : history.ago(kLookbackFrames);
        beep();
    }
    if (takeFlag(shortFlag, 3)) {   // 짧게는 기능이 없어 안내만 (예전엔 아무 반응이 없어 고장처럼 보였다)
        hintUntil = now + kHintMs;
        beep();
    }
    for (int i = 0; i < 3; i++) takeFlag(longFlag, i);
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);          // 시리얼 모니터를 안 열어도 loop()가 멈추지 않게
#endif
    Serial.printf("Tilt_Level %s\n", TILT_LEVEL_VERSION);

    store.begin("tiltlevel", &settings, kFields, sizeof(kFields) / sizeof(kFields[0]), 1000, loadBias, saveBias);

    display.begin();
    display.setBrightness(kBrightness);

    buttons.begin();
    buttons.setCallbacks(0, onShort0, onLong0);
    buttons.setCallbacks(1, onShort1, onLong1);
    buttons.setCallbacks(2, onShort2, onLong2);
    buttons.setCallbacks(3, onShort3, onLong3);
    xTaskCreate(buttonTask, "ButtonTask", 2048, nullptr, 5, nullptr);
    buzzer.begin();

    uint8_t who = 0;
    display.waitIdle();
    // 리셋 → 깨우기 → 저역 필터 10Hz(수평계는 느려도 잡음이 적은 쪽)·±2g
    mpuOk = mpu.begin(display.bus(), kMpuAddr, kMpuI2cHz, &who) &&
            mpu.writeReg(ds::Mpu6050::kRegConfig, 0x05) && mpu.writeReg(ds::Mpu6050::kRegAccelConfig, 0x00);
    Serial.printf("[MPU] %s (WHO_AM_I 0x%02X), bias %d %d %d\n", mpuOk ? "OK" : "NOT FOUND", who, bias[0], bias[1],
                  bias[2]);
    if (mpuOk) {
        // 자이로 맞추기 (가만히 약 1초, 흔들리면 다시) → DMP 올리기
        for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
        drawLines(1, "Hold still", "gyro check");
        display.push();
        display.waitIdle();
        ds::Mpu6050::GyroCalConfig cc;
        cc.samples = kGyroCalSamples;
        cc.intervalMs = kGyroCalIntervalMs;
        cc.maxRangeLsb = kGyroCalMaxRangeLsb;
        cc.tries = kGyroCalTries;
        cc.measureResidual = true;
        gyroCal = mpu.calibrateGyro(cc);
        Serial.printf("[GYRO] offset %d %d %d, range %d LSB, residual %d LSB, %u tries, %s\n", gyroCal.offset[0],
                      gyroCal.offset[1], gyroCal.offset[2], gyroCal.range, gyroCal.residual, gyroCal.tries,
                      gyroCal.still ? "still" : "MOVED (used least moving try)");
        const uint32_t t0 = millis();
        dmpErr = mpu.dmpBegin(kDmpImage, kDmpImageSize, kDmpRateDiv, 0x05);   // 실패하면 저역 필터 10Hz로
        dmpOk = dmpErr == DmpErr::Ok;
        Serial.printf("[DMP] %s (%lu ms)\n",
                      dmpOk ? "OK, firmware verified" : (dmpErr == DmpErr::Verify ? "VERIFY FAILED" : "BUS ERROR"),
                      (unsigned long)(millis() - t0));
        resetRawRange();
        delay(50);   // 저역 필터가 자리 잡게
        source.start(millis());
        readSensor(millis());
        pose = updatePose(filter.value(), pose);
        tubeSpring.snap(bubbleOffset(live.roll, kTubeMaxOffset, kTubeScaleDeg));
        wakeRef = live;
    }
    screenSleep.touch(millis());
    Serial.printf("[BOOT] ready at %lu ms\n", (unsigned long)millis());
}

void loop() {
    static uint32_t lastFrame = millis();
    static uint32_t fpsFrames = 0, fpsStart = millis();
    const uint32_t now = millis();
    if ((uint32_t)(now - lastFrame) < kFrameMs) {
        delay(1);
        return;
    }
    lastFrame = ((uint32_t)(now - lastFrame) > 3 * kFrameMs) ? now : lastFrame + kFrameMs;

    handleInput(now);
    readSensor(now);
    static bool switchLogged = false;
    if (source.decided() && !switchLogged) {
        Serial.printf("[DMP] accel -> DMP after %lu ms\n", (unsigned long)source.decidedAfterMs());
        switchLogged = true;
    }
    {
        using S = CalibSession::Step;
        if (calib.step() == S::Done || calib.step() == S::Failed) finishCalib(now);
    }
    if (screenSleep.tick(now, calib.active())) display.setPower(false);   // 보정 중에는 끄지 않는다
    if (screenSleep.isOn()) render(now);

    // 5초마다 fps·센서 원시값·각도 (축 방향 확인용)·DMP 상태
    fpsFrames++;
    if ((uint32_t)(millis() - fpsStart) >= 5000) {
        const float sec = (millis() - fpsStart) / 1000.0f;
        const Vec3& g = shownG;
        const Angles acc = computeAngles(filter.value());
        Serial.printf("[STAT] %.1f fps | raw %d %d %d (range %d %d %d) | g %.3f %.3f %.3f | %s roll %.2f pitch %.2f"
                      " x %.2f y %.2f | acc roll %.2f pitch %.2f | dmp %.1f/s w %.2f diff %.2f resets %lu fail %lu"
                      " | step rms %.3f (acc %.3f) | mpu fail %lu\n",
                      fpsFrames / sec, lastRaw[0], lastRaw[1], lastRaw[2], rawMax[0] - rawMin[0],
                      rawMax[1] - rawMin[1], rawMax[2] - rawMin[2], g.x, g.y, g.z,
                      pose == Pose::Upright ? "STAND" : "FLAT", live.roll, live.pitch, live.tiltX, live.tiltY, acc.roll,
                      acc.pitch, dmpPackets / sec, source.weight(millis()), angleBetweenDeg(filter.value(), dmpG),
                      (unsigned long)mpu.dmpResets(), (unsigned long)dmpFails,
                      stepN ? sqrtf(stepSq / stepN) : 0.0f, stepN ? sqrtf(accStepSq / stepN) : 0.0f,
                      (unsigned long)mpuFails);
        fpsFrames = 0;
        fpsStart = millis();
        dmpPackets = 0;
        resetRawRange();
        stepSq = accStepSq = 0;
        stepN = 0;
    }
}
