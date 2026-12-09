// worynim@gmail.com
/**
 * @file Air_Mouse.ino
 * @brief 에어 마우스 — 보드를 손에 쥐고 흔들어 PC 커서를 움직이는 BLE 마우스 (MPU-6050 자이로)
 * @details
 *   BTN1(화면 1): 왼쪽 클릭 (누른 채 움직이면 드래그)
 *   BTN2(화면 2): 오른쪽 클릭
 *   BTN3(화면 3): 커서를 화면 가운데로
 *   BTN4(화면 4): 설정 — 화면 1 −, 화면 2 +, 화면 3 다음 항목, 화면 4 저장하고 나가기
 *                 항목: 속도(1~10), 가속(OFF/LOW/MID/HIGH), 쥐는 방향(END 1/END 4/BACK), 커서 방식(ABS 가상 커서 / REL 상대 이동)
 *
 *   쥐는 방향 END 1: 화면 1 쪽 끝을 PC로 향하게 (리모컨처럼). END 4: 화면 4 쪽 끝. BACK: 화면이 나를 보고 뒷면이 PC.
 *   좌우는 늘 수직축 회전이라 손목을 비틀어 쥐어도 커서가 기울어 움직이지 않는다 (air_math.h).
 *   클릭 흔들림: 움직임을 50ms 모았다 보내고, 버튼이 눌리거나 떼지면 안 보낸 움직임을 버리고 150ms 멈춘다.
 *   켤 때 약 1초 가만히 두면 자이로를 맞추고, 책상에 내려놓으면 커서가 멈추고 바이어스를 다시 맞춘다.
 *   버튼을 1분 안 누르면 화면을 끈다 (번인 방지). 버튼은 화면을 켜면서 그대로 동작한다.
 *   런처: BTN1을 누른 채 리셋/전원 연결 (펌웨어 안에서는 런처로 가지 않는다).
 *
 *   계산은 air_math.cpp(순수 C++, 호스트 테스트 test/)에 있고, 이 파일은 센서·버튼·BLE·그리기만 한다.
 */
#include <Arduino.h>
#include <DeskStreamCore.h>

#include "air_math.h"
#include "config.h"
#include "hid_mouse.h"
#include "mpu6050.h"

using namespace am;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;

// ---------------------------------------------------------------- 설정 (NVS "airmouse")
struct Settings {
    uint8_t speed = kSpeedDefault;
    uint8_t accel = kAccelDefault;
    uint8_t grip = (uint8_t)Grip::End1;
    uint8_t center = (uint8_t)CenterMode::Abs;
};
static Settings settings;

static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, speed, "speed", "speed", kSpeedMin, kSpeedMax, nullptr),
    DS_CFG_U8(Settings, accel, "accel", "accel", 0, 3, nullptr),
    DS_CFG_U8(Settings, grip, "grip", "grip", 0, (uint8_t)Grip::Count - 1, nullptr),
    DS_CFG_U8(Settings, center, "center", "center", 0, (uint8_t)CenterMode::Count - 1, nullptr),
};

enum Item : uint8_t { ItemSpeed, ItemAccel, ItemGrip, ItemCenter, ItemCount };
static const char* const kItemNames[ItemCount] = {"SPEED", "ACCEL", "GRIP", "CURSOR"};
static const char* const kAccelNames[] = {"OFF", "LOW", "MID", "HIGH"};
static const char* const kGripNames[] = {"END 1", "END 4", "BACK"};
static const char* const kCenterNames[] = {"ABS", "REL"};

static uint8_t* itemPtr(uint8_t item) {
    switch (item) {
        case ItemSpeed: return &settings.speed;
        case ItemAccel: return &settings.accel;
        case ItemGrip: return &settings.grip;
        default: return &settings.center;
    }
}
static void itemRange(uint8_t item, uint8_t& lo, uint8_t& hi) {
    switch (item) {
        case ItemSpeed: lo = kSpeedMin; hi = kSpeedMax; break;
        case ItemAccel: lo = 0; hi = 3; break;
        case ItemGrip: lo = 0; hi = (uint8_t)Grip::Count - 1; break;
        default: lo = 0; hi = (uint8_t)CenterMode::Count - 1; break;
    }
}
static void itemValueText(uint8_t item, char* out, size_t n) {
    const uint8_t v = *itemPtr(item);
    switch (item) {
        case ItemSpeed: snprintf(out, n, "%u", v); break;
        case ItemAccel: snprintf(out, n, "%s", kAccelNames[v]); break;
        case ItemGrip: snprintf(out, n, "%s", kGripNames[v]); break;
        default: snprintf(out, n, "%s", kCenterNames[v]); break;
    }
}

// ---------------------------------------------------------------- 상태
static bool mpuOk = false;
static uint8_t mpuWho = 0;
static GyroCal gyroCal = {};
static Pointer pointer;
static EdgeCenter edgeCenter;
static VirtualCursor vcursor;   // CURSOR=ABS: 장치가 계산하는 커서 위치
static ImuRaw lastRaw = {};
static uint32_t mpuFails = 0;

static bool inSetup = false;     // 설정 화면
static uint8_t setupItem = 0;
static uint8_t mouseButtons = 0;
static bool wasPressed[ds::kNumButtons] = {};
static bool dirty = true;
static bool screenOn = true;
static uint32_t lastButtonMs = 0;

// 통계 (5초마다 시리얼)
static uint32_t statSamples = 0, statReports = 0;
static long statSumX = 0, statSumY = 0;

static Pointer::Settings pointerSettings() {
    Pointer::Settings s;
    s.speed = settings.speed;
    s.accel = settings.accel;
    s.grip = (Grip)settings.grip;
    return s;
}

static void beep() { buzzer.beep(25, 3000); }

// ---------------------------------------------------------------- 그리기
// 화면은 세로(U8G2_R1, 64×128)로 쓴다 — 손에 쥐고 쓰는 앱이라 세로로 쥐었을 때 화면 1 쪽이 글자의 위다 (Page_Turner와 같다).
static void centerStr(U8G2& u, int y, const char* t) { u.drawStr((u.getDisplayWidth() - u.getStrWidth(t)) / 2, y, t); }

/** 큰 글자 한 줄 + 작은 글자 두 줄까지 (세로 64px 폭에 맞춘다) */
static void drawLabel(U8G2& u, const char* big, const char* small1, const char* small2 = nullptr) {
    u.setFont(u8g2_font_helvB10_tr);
    centerStr(u, 56, big);
    u.setFont(u8g2_font_6x10_tf);
    if (small1) centerStr(u, 80, small1);
    if (small2) centerStr(u, 92, small2);
}

static void render() {
    for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
    U8G2& s1 = display.screen(0);
    U8G2& s2 = display.screen(1);
    U8G2& s3 = display.screen(2);
    U8G2& s4 = display.screen(3);
    char buf[24];
    if (inSetup) {
        drawLabel(s1, "-", "less");
        drawLabel(s2, "+", "more");
        s3.setFont(u8g2_font_6x10_tf);
        centerStr(s3, 20, kItemNames[setupItem]);
        snprintf(buf, sizeof(buf), "%u/%u", setupItem + 1, ItemCount);
        centerStr(s3, 32, buf);
        itemValueText(setupItem, buf, sizeof(buf));
        s3.setFont(u8g2_font_helvB14_tr);
        centerStr(s3, 72, buf);
        s3.setFont(u8g2_font_6x10_tf);
        centerStr(s3, 108, "press:");
        centerStr(s3, 120, "next item");
        drawLabel(s4, "DONE", "save");
    } else {
        drawLabel(s1, "LEFT", "click", "/ drag");
        drawLabel(s2, "RIGHT", "click");
        drawLabel(s3, "CENTER", "cursor");
        s4.setFont(u8g2_font_helvB10_tr);
        centerStr(s4, 24, "SETUP");
        s4.setFont(u8g2_font_6x10_tf);
        if (!mpuOk) {
            centerStr(s4, 56, "NO");
            centerStr(s4, 68, "SENSOR");
        } else if (hidm::connected()) {
            centerStr(s4, 62, "connected");
        } else {
            centerStr(s4, 56, "pair:");
            s4.setFont(u8g2_font_5x7_tf);
            centerStr(s4, 68, AM_BLE_NAME);
            s4.setFont(u8g2_font_6x10_tf);
        }
        snprintf(buf, sizeof(buf), "spd %u", settings.speed);
        centerStr(s4, 104, buf);
        snprintf(buf, sizeof(buf), "acc %s", kAccelNames[settings.accel]);
        centerStr(s4, 116, buf);
    }
    display.push();
}

static void setScreens(bool on) {
    if (screenOn == on) return;
    screenOn = on;
    display.waitIdle();
    for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).setPowerSave(on ? 0 : 1);
    if (on) dirty = true;
}

// ---------------------------------------------------------------- 커서 가운데로
static bool absMode() { return (CenterMode)settings.center == CenterMode::Abs; }

static void centerCursor() {
    pointer.guard().clear();
    if (absMode()) {
        vcursor.center();
        vcursor.move(0, 0);
        hidm::moveAbs(mouseButtons, vcursor.absX(), vcursor.absY());
    } else {
        edgeCenter.start();
    }
}

// 버튼 상태만 보낸다. ABS 방식은 절대 좌표 리포트로 보내야 드래그가 같은 포인터로 이어진다
static void sendButtons() {
    if (absMode()) hidm::moveAbs(mouseButtons, vcursor.absX(), vcursor.absY());
    else hidm::move(mouseButtons, 0, 0);
}

// ---------------------------------------------------------------- 버튼
static void releaseMouseButtons() {
    if (!mouseButtons) return;
    mouseButtons = 0;
    sendButtons();
}

static void onPressNormal(int b, uint32_t now) {
    switch (b) {
        case 0:
            mouseButtons |= hidm::BTN_LEFT;
            sendButtons();
            break;
        case 1:
            mouseButtons |= hidm::BTN_RIGHT;
            sendButtons();
            break;
        case 2:
            centerCursor();
            break;
        case 3:
            releaseMouseButtons();
            inSetup = true;
            setupItem = 0;
            beep();
            dirty = true;
            break;
    }
    (void)now;
}

static void onReleaseNormal(int b) {
    const uint8_t bit = b == 0 ? hidm::BTN_LEFT : b == 1 ? hidm::BTN_RIGHT : 0;
    if (bit && (mouseButtons & bit)) {
        mouseButtons &= ~bit;
        sendButtons();
    }
}

static void onPressSetup(int b) {
    uint8_t* v = itemPtr(setupItem);
    uint8_t lo, hi;
    itemRange(setupItem, lo, hi);
    switch (b) {
        case 0: *v = *v > lo ? *v - 1 : hi; break;   // 끝에서 돌아간다
        case 1: *v = *v < hi ? *v + 1 : lo; break;
        case 2: setupItem = (setupItem + 1) % ItemCount; break;
        case 3:
            inSetup = false;
            store.saveNow();
            pointer.guard().clear();
            break;
    }
    beep();
    dirty = true;
}

static void handleButtons(uint32_t now) {
    buttons.update();
    for (int b = 0; b < ds::kNumButtons; b++) {
        const bool p = buttons.isPressed(b);
        if (p == wasPressed[b]) continue;
        wasPressed[b] = p;
        pointer.guard().buttonEdge(now);   // 누를 때·뗄 때 흔들림을 버린다
        lastButtonMs = now;
        if (!screenOn) setScreens(true);
        if (p) {
            if (inSetup) onPressSetup(b);
            else onPressNormal(b, now);
        } else if (!inSetup) {
            onReleaseNormal(b);
        }
    }
}

// ---------------------------------------------------------------- 센서
static void readSensor(uint32_t now, float dt) {
    if (!mpuOk) return;
    display.waitIdle();   // HW 버스를 화면 전송과 나눠 쓴다
    if (!mpuRead(lastRaw)) {
        mpuFails++;
        return;
    }
    const Vec3 gyro = {lastRaw.gyro[0] / kGyroLsbPerDps, lastRaw.gyro[1] / kGyroLsbPerDps,
                       lastRaw.gyro[2] / kGyroLsbPerDps};
    const Vec3 accel = {lastRaw.accel[0] / kAccelLsbPerG, lastRaw.accel[1] / kAccelLsbPerG,
                        lastRaw.accel[2] / kAccelLsbPerG};
    pointer.sample(gyro, accel, now, dt, pointerSettings(), inSetup || edgeCenter.active());
    statSamples++;
}

static void sendReport(uint32_t now) {
    if (!hidm::connected()) {
        pointer.guard().clear();
        edgeCenter = EdgeCenter();
        return;
    }
    int8_t dx, dy;
    if (edgeCenter.active()) {
        if (edgeCenter.next(dx, dy)) hidm::move(mouseButtons, dx, dy);
        return;
    }
    pointer.guard().take(now, dx, dy);
    if (dx || dy) {
        if (absMode()) {
            if (vcursor.move(dx, dy)) hidm::moveAbs(mouseButtons, vcursor.absX(), vcursor.absY());
        } else {
            hidm::move(mouseButtons, dx, dy);
        }
        statReports++;
        statSumX += dx;
        statSumY += dy;
    }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    Serial.printf("Air_Mouse %s\n", AIR_MOUSE_VERSION);

    store.begin("airmouse", &settings, kFields, sizeof(kFields) / sizeof(kFields[0]), 1000);

    ds::DisplayConfig cfg;
    cfg.rotation = U8G2_R1;   // 기본 R2(가로)에서 90° 돌려 세로로 쥐었을 때 화면 1 쪽이 위 (Page_Turner와 같다)
    display.begin(cfg);
    display.setBrightness(kBrightness);

    ds::ButtonTiming t;
    t.stableMs = 8;   // 채터링으로 클릭이 두 번 나가지 않게
    buttons.begin(t);
    buzzer.begin();

    for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
    drawLabel(display.screen(1), "Hold", "still");
    drawLabel(display.screen(2), "gyro", "check");   // 세로 화면이라 각 화면 가운데에 그린다
    display.push();
    display.waitIdle();

    mpuOk = mpuBegin(kMpuAddr, kMpuI2cHz, &mpuWho);
    Serial.printf("[MPU] %s (WHO_AM_I 0x%02X)\n", mpuOk ? "OK" : "NOT FOUND", mpuWho);
    if (mpuOk) {
        gyroCal = mpuCalibrateGyro();
        Serial.printf("[GYRO] offset %d %d %d, range %d LSB, %u tries, %s\n", gyroCal.offset[0], gyroCal.offset[1],
                      gyroCal.offset[2], gyroCal.range, gyroCal.tries, gyroCal.still ? "still" : "MOVED");
        delay(30);
        if (mpuRead(lastRaw)) {
            const Vec3 a = {lastRaw.accel[0] / kAccelLsbPerG, lastRaw.accel[1] / kAccelLsbPerG,
                            lastRaw.accel[2] / kAccelLsbPerG};
            pointer.begin(a, {0, 0, 0}, millis());
        }
    }

    hidm::begin();
    lastButtonMs = millis();
    Serial.printf("[BOOT] ready at %lu ms\n", (unsigned long)millis());
}

void loop() {
    static uint32_t lastSample = millis(), lastReport = millis(), statStart = millis();
    const uint32_t now = millis();

    handleButtons(now);

    if ((uint32_t)(now - lastSample) >= kSampleMs) {
        const float dt = (uint32_t)(now - lastSample) > 50 ? kSampleMs / 1000.0f : (now - lastSample) / 1000.0f;
        lastSample = now;
        readSensor(now, dt);
    }
    if ((uint32_t)(now - lastReport) >= kReportMs) {
        lastReport = now;
        sendReport(now);
    }

    if (hidm::takeStateChanged()) {
        dirty = true;
        if (!hidm::connected()) mouseButtons = 0;
        else vcursor.center();   // 새로 붙으면 가운데에서 시작 (첫 움직임 때 커서가 가운데 근처로 온다)
    }
    if (screenOn && (uint32_t)(now - lastButtonMs) > kScreenOffMs) setScreens(false);
    if (dirty && screenOn) {
        dirty = false;
        render();
    }

    if ((uint32_t)(now - statStart) >= 5000) {
        const float sec = (now - statStart) / 1000.0f;
        const Vec3 up = pointer.up();
        const Vec3 b = pointer.rest().bias();
        Serial.printf("[STAT] %.0f Hz | ble %s | rest %d | up %.2f %.2f %.2f | bias %.2f %.2f %.2f dps | "
                      "yaw %.1f pitch %.1f dps | sent %lu (%ld,%ld) | dropped %lu | raw a %d %d %d g %d %d %d | "
                      "mpu fail %lu\n",
                      statSamples / sec, hidm::connected() ? "on" : "off", pointer.rest().resting(), up.x, up.y,
                      up.z, b.x, b.y, b.z, pointer.lastYawDps(), pointer.lastPitchDps(), (unsigned long)statReports,
                      statSumX, statSumY, (unsigned long)pointer.guard().dropped(), lastRaw.accel[0],
                      lastRaw.accel[1], lastRaw.accel[2], lastRaw.gyro[0], lastRaw.gyro[1], lastRaw.gyro[2],
                      (unsigned long)mpuFails);
        if (absMode()) Serial.printf("[CUR] virtual %.0f %.0f (screen %dx%d, overshoot %d)\n", vcursor.x(), vcursor.y(), kVirtW, kVirtH, kOvershootPx);
        statStart = now;
        statSamples = statReports = 0;
        statSumX = statSumY = 0;
    }
    delay(1);
}
