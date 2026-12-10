// worynim@gmail.com
/**
 * @file Air_Mouse.ino
 * @brief 에어 마우스 — 보드를 손에 쥐고 흔들어 PC 커서를 움직이는 BLE 마우스 (MPU-6050 자이로)
 * @details
 *   BTN1(화면 1): 왼쪽 클릭 (누른 채 움직이면 드래그)
 *   BTN2(화면 2): 오른쪽 클릭
 *   BTN3(화면 3): 커서를 화면 가운데로
 *   BTN4(화면 4): 설정 — 화면 1 −, 화면 2 +, 화면 3 다음 항목, 화면 4 저장하고 나가기
 *                 항목: 속도(1~20), 가속(OFF/LOW/MID/HIGH), 왼쪽·오른쪽 모니터 해상도, 주 모니터, 세로 정렬
 *
 *   커서는 이동량으로 보내고, 장치가 바탕화면(왼쪽·오른쪽 모니터) 위 커서 위치를 추정한다. 커서가 갈 수 없는 곳으로 간
 *   만큼은 보내지 않고 쌓아 두었다가 되돌아올 때 그만큼 지난 뒤부터 움직인다 (air_math.h CursorEstimate).
 *   화면 3은 절대 좌표로 주 모니터 가운데에 보내고 추정 위치를 다시 맞춘다.
 *
 *   쥐는 방향: 화면 1 쪽 끝을 PC로 향하게 (리모컨처럼).
 *   좌우는 늘 수직축 회전이라 손목을 비틀어 쥐어도 커서가 기울어 움직이지 않는다 (air_math.h).
 *   클릭 흔들림: 움직임을 50ms 모았다 보내고, 버튼이 눌리거나 떼지면 안 보낸 움직임을 버리고 150ms 멈춘다.
 *   켤 때 약 1초 가만히 두면 자이로를 맞추고, 책상에 내려놓으면 커서가 멈추고 바이어스를 다시 맞춘다.
 *   켤 때 흔들려 자이로를 제대로 못 맞추면 화면 4에 5초 동안 MOVED를 보여 준다 (책상에 내려놓으면 다시 맞춘다).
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

using namespace am;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;
static ds::Mpu6050 mpu;

// ---------------------------------------------------------------- 설정 (NVS "airmouse")
struct Settings {
    uint8_t speed = kSpeedDefault;
    uint8_t accel = kAccelDefault;
    uint8_t monL = kMonLeftDefault;
    uint8_t monR = kMonRightDefault;
    uint8_t main = kMainDefault;
    uint8_t align = kAlignDefault;
};
static Settings settings;

static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, speed, "speed", "speed", kSpeedMin, kSpeedMax, nullptr),
    // 0.5.0에서 기본값을 OFF로 바꾸며 키를 새로 했다 — 이전에 저장된 "accel"은 읽지 않는다
    DS_CFG_U8(Settings, accel, "accel2", "accel2", 0, 3, nullptr),
    // 이전 "grip"·"center"·"screens" 키는 쓰지 않는다
    DS_CFG_U8(Settings, monL, "monL", "monL", 0, kMonitorPresetCount - 1, nullptr),
    DS_CFG_U8(Settings, monR, "monR", "monR", 0, kMonitorPresetCount - 1, nullptr),
    DS_CFG_U8(Settings, main, "main", "main", 0, 1, nullptr),
    DS_CFG_U8(Settings, align, "align", "align", 0, (uint8_t)MonAlign::Count - 1, nullptr),
};

enum Item : uint8_t { ItemSpeed, ItemAccel, ItemMonL, ItemMonR, ItemMain, ItemAlign, ItemCount };
static const char* const kItemNames[ItemCount] = {"SPEED", "ACCEL", "LEFT", "RIGHT", "MAIN", "ALIGN"};
static const char* const kAccelNames[] = {"OFF", "LOW", "MID", "HIGH"};
static const char* const kMainNames[] = {"L", "R"};
static const char* const kAlignNames[] = {"TOP", "MID", "BOT"};

static uint8_t* itemPtr(uint8_t item) {
    switch (item) {
        case ItemSpeed: return &settings.speed;
        case ItemAccel: return &settings.accel;
        case ItemMonL: return &settings.monL;
        case ItemMonR: return &settings.monR;
        case ItemMain: return &settings.main;
        default: return &settings.align;
    }
}
static void itemRange(uint8_t item, uint8_t& lo, uint8_t& hi) {
    switch (item) {
        case ItemSpeed: lo = kSpeedMin; hi = kSpeedMax; break;
        case ItemAccel: lo = 0; hi = 3; break;
        case ItemMonL:
        case ItemMonR: lo = 0; hi = kMonitorPresetCount - 1; break;
        case ItemMain: lo = 0; hi = 1; break;
        default: lo = 0; hi = (uint8_t)MonAlign::Count - 1; break;
    }
}
static void itemValueText(uint8_t item, char* out, size_t n) {
    const uint8_t v = *itemPtr(item);
    switch (item) {
        case ItemSpeed: snprintf(out, n, "%u", v); break;
        case ItemAccel: snprintf(out, n, "%s", kAccelNames[v]); break;
        case ItemMonL:
        case ItemMonR: snprintf(out, n, "%s", kMonitorPresets[v].name); break;
        case ItemMain: snprintf(out, n, "%s", kMainNames[v]); break;
        default: snprintf(out, n, "%s", kAlignNames[v]); break;
    }
}

// ---------------------------------------------------------------- 상태
static bool mpuOk = false;
static uint8_t mpuWho = 0;
static ds::Mpu6050::GyroCal gyroCal = {};
static uint32_t calWarnUntil = 0;   // 켤 때 흔들려 자이로를 제대로 못 맞췄다는 안내를 이때까지 보여 준다
static Pointer pointer;
static CursorEstimate cursorEst;   // 장치가 추정하는 커서 위치 (바탕화면 좌표)
static int16_t lastAccel[3] = {}, lastGyro[3] = {};   // 원시값 (±4g, ±1000°/s)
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
        } else if ((int32_t)(calWarnUntil - millis()) > 0) {   // 켤 때 흔들렸다 — 커서가 조금 흐를 수 있다
            centerStr(s4, 50, "MOVED");
            centerStr(s4, 62, "at start");
            s4.setFont(u8g2_font_5x7_tf);
            centerStr(s4, 76, "rest it on");
            centerStr(s4, 86, "a desk");
            s4.setFont(u8g2_font_6x10_tf);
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
static void applyLayout() {
    const MonitorPreset &l = kMonitorPresets[settings.monL], &r = kMonitorPresets[settings.monR];
    cursorEst.setLayout(l.w, l.h, r.w, r.h, (MonAlign)settings.align, settings.main);
}

// ---------------------------------------------------------------- 리포트 보내기
// notify는 BLE 송신 버퍼가 차 있으면 실패한다. 버튼·가운데로는 성공할 때까지 다음 리포트 때 다시 보내고
// (버튼 > 가운데로 > 이동 순), 이동은 실패하면 확정하지 않아 다음에 다시 보낸다 (sendReport)
static uint8_t btnQueue[8];          // 보낼 버튼 상태 (누르고 떼기가 빨라도 순서대로 다 보낸다)
static uint8_t btnHead = 0, btnCount = 0;
static uint8_t sentButtons = 0;      // 호스트에 보낸 버튼 상태 — 이동 리포트에도 싣는다 (드래그)
static bool centerPending = false;
static uint16_t centerNudge = 0;     // 가운데 좌표를 번갈아 0·1 바꾼다 — 맥은 절대 좌표가 지난번과 같으면 커서를 옮기지 않는다
static uint32_t dragReports = 0;     // 버튼을 누른 채 보낸 이동 리포트 수 (시리얼 확인용)
static uint32_t notifyFails = 0;     // notify 실패 수 (5초마다 [STAT])

// 절대 좌표 리포트 한 번으로 주 모니터 가운데에 보낸다 (맥·윈도우는 절대 좌표를 주 모니터에 맞춘다)
static void centerCursor() {
    pointer.guard().clear();
    centerPending = true;
}

static void sendButtons() {
    if (btnCount == sizeof(btnQueue)) {   // 가득 차면 가장 오래된 것을 버린다
        btnHead = (btnHead + 1) % sizeof(btnQueue);
        btnCount--;
    }
    btnQueue[(btnHead + btnCount) % sizeof(btnQueue)] = mouseButtons;
    btnCount++;
}

static void clearPending() {
    btnHead = btnCount = 0;
    sentButtons = 0;
    centerPending = false;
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
            applyLayout();   // 모니터 설정이 바뀌었을 수 있다 — 추정 위치는 주 모니터 가운데로 본다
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
    if (!mpu.readAccelGyro(lastAccel, lastGyro)) {
        mpuFails++;
        return;
    }
    const Vec3 gyro = {lastGyro[0] / kGyroLsbPerDps, lastGyro[1] / kGyroLsbPerDps, lastGyro[2] / kGyroLsbPerDps};
    const Vec3 accel = {lastAccel[0] / kAccelLsbPerG, lastAccel[1] / kAccelLsbPerG, lastAccel[2] / kAccelLsbPerG};
    pointer.sample(gyro, accel, now, dt, pointerSettings(), inSetup);
    statSamples++;
}

static void sendReport(uint32_t now) {
    if (!hidm::connected()) {
        pointer.guard().clear();
        clearPending();
        return;
    }
    int8_t dx, dy;
    pointer.guard().take(now, dx, dy);
    if (dx || dy) {
        cursorEst.move(dx, dy);
        statSumX += dx;
        statSumY += dy;
    }
    // 1) 버튼 상태
    if (btnCount) {
        const uint8_t b = btnQueue[btnHead];
        const bool ok = hidm::move(b, 0, 0);
        Serial.printf("[BTN] buttons=0x%02X %s (drag reports %lu)\n", b, ok ? "sent" : "retry", (unsigned long)dragReports);
        if (!ok) {
            notifyFails++;
            return;
        }
        btnHead = (btnHead + 1) % sizeof(btnQueue);
        btnCount--;
        sentButtons = b;
        dragReports = 0;
        return;
    }
    // 2) 가운데로
    if (centerPending) {
        const uint16_t c = kAbsCenter + centerNudge;
        const bool ok = hidm::moveAbs(c, c);
        Serial.printf("[CENTER] %s\n", ok ? "sent" : "retry");
        if (!ok) {
            notifyFails++;
            return;
        }
        centerPending = false;
        centerNudge ^= 1;
        cursorEst.center();
        return;
    }
    // 3) 이동. 모니터를 넘어가는 큰 이동은 여러 리포트로 나눠 한 번에 kMaxReportsPerTick개씩
    int8_t ox, oy;
    for (int i = 0; i < kMaxReportsPerTick && cursorEst.peek(ox, oy); i++) {
        if (!hidm::move(sentButtons, ox, oy)) {
            notifyFails++;
            break;   // 확정하지 않았으니 다음에 다시 보낸다
        }
        cursorEst.commit(ox, oy);
        statReports++;
        if (sentButtons) dragReports++;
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
    applyLayout();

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

    // 리셋 → 깨우기 → DMP·FIFO 끔, 저역 필터 42Hz, 200Hz, ±1000°/s, ±4g
    using M = ds::Mpu6050;
    mpuOk = mpu.begin(display.bus(), kMpuAddr, kMpuI2cHz, &mpuWho) && mpu.writeReg(M::kRegUserCtrl, 0x00) &&
            mpu.writeReg(M::kRegConfig, 0x03) && mpu.writeReg(M::kRegSmplrtDiv, 4) &&
            mpu.writeReg(M::kRegGyroConfig, 0x10) && mpu.writeReg(M::kRegAccelConfig, 0x08);
    Serial.printf("[MPU] %s (WHO_AM_I 0x%02X)\n", mpuOk ? "OK" : "NOT FOUND", mpuWho);
    if (mpuOk) {
        M::GyroCalConfig cc;
        cc.samples = kGyroCalSamples;
        cc.intervalMs = kGyroCalIntervalMs;
        cc.maxRangeLsb = kGyroCalMaxRangeLsb;
        cc.tries = kGyroCalTries;
        gyroCal = mpu.calibrateGyro(cc);
        Serial.printf("[GYRO] offset %d %d %d, range %d LSB, %u tries, %s\n", gyroCal.offset[0], gyroCal.offset[1],
                      gyroCal.offset[2], gyroCal.range, gyroCal.tries, gyroCal.still ? "still" : "MOVED");
        if (!gyroCal.still) calWarnUntil = millis() + kCalWarnMs;
        delay(30);
        if (mpu.readAccelGyro(lastAccel, lastGyro)) {
            const Vec3 a = {lastAccel[0] / kAccelLsbPerG, lastAccel[1] / kAccelLsbPerG, lastAccel[2] / kAccelLsbPerG};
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
        else cursorEst.center();   // 새로 붙으면 커서 위치를 모른다 — 주 모니터 가운데로 본다 (화면 3으로 맞춘다)
    }
    if (calWarnUntil && (int32_t)(calWarnUntil - now) <= 0) {   // 안내가 끝나면 원래 화면으로
        calWarnUntil = 0;
        dirty = true;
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
                      "mpu fail %lu | notify fail %lu\n",
                      statSamples / sec, hidm::connected() ? "on" : "off", pointer.rest().resting(), up.x, up.y,
                      up.z, b.x, b.y, b.z, pointer.lastYawDps(), pointer.lastPitchDps(), (unsigned long)statReports,
                      statSumX, statSumY, (unsigned long)pointer.guard().dropped(), lastAccel[0],
                      lastAccel[1], lastAccel[2], lastGyro[0], lastGyro[1], lastGyro[2],
                      (unsigned long)mpuFails, (unsigned long)notifyFails);
        Serial.printf("[CUR] hand %ld %ld, cursor %ld %ld (L %s, R %s, main %s, align %s)\n", cursorEst.x(), cursorEst.y(),
                      cursorEst.cursorX(), cursorEst.cursorY(), kMonitorPresets[settings.monL].name,
                      kMonitorPresets[settings.monR].name, kMainNames[settings.main], kAlignNames[settings.align]);
        statStart = now;
        statSamples = statReports = notifyFails = 0;
        statSumX = statSumY = 0;
    }
    delay(1);
}
