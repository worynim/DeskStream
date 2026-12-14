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
    float scale = kScaleDefault;   // 맥 픽셀/카운트 — 필드 테이블에 float이 없어 훅으로 읽고 쓴다
};
static Settings settings;

static void loadScale(Preferences& p) {
    const float s = p.getFloat("scale", kScaleDefault);
    settings.scale = s >= kScaleMin && s <= kScaleMax ? s : kScaleDefault;
}
static void saveScale(Preferences& p) { p.putFloat("scale", settings.scale); }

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

enum Item : uint8_t { ItemSpeed, ItemAccel, ItemMonL, ItemMonR, ItemMain, ItemAlign, ItemScale, ItemCount };
static const char* const kItemNames[ItemCount] = {"SPEED", "ACCEL", "LEFT", "RIGHT", "MAIN", "ALIGN", "SCALE"};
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
    if (item == ItemScale) {
        snprintf(out, n, "%.2f", settings.scale);
        return;
    }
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
static Aim aim;                    // 각도 = 위치 (0.7.0)
static AimOutput aimOut;           // 목표 위치 → 절대(주 모니터)·상대(다른 모니터) 리포트
static int16_t lastAccel[3] = {}, lastGyro[3] = {};   // 원시값 (±4g, ±1000°/s)
static uint32_t mpuFails = 0;

static bool inSetup = false;     // 설정 화면
// 배율 재기 (설정 SCALE → MEAS): 맨 위에 붙이고 누름 → 천천히 내려 맨 아래에 닿으면 누름
enum class Meas : uint8_t { Off, Top, Down, Done };
static Meas meas = Meas::Off;
static long measCounts = 0;      // 맨 위에서 누른 뒤 보낸 세로 카운트
static int rawPendX = 0, rawPendY = 0;   // 배율 재기: 아직 못 보낸 이동 (실패하면 다음에 다시)
static float measResult = 0;     // 0이면 실패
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
    if (meas != Meas::Off) {
        s1.setFont(u8g2_font_6x10_tf);
        s2.setFont(u8g2_font_6x10_tf);
        if (meas == Meas::Top) {
            centerStr(s1, 40, "move");
            centerStr(s1, 52, "cursor to");
            centerStr(s1, 64, "MAIN TOP");
            centerStr(s1, 76, "edge");
            centerStr(s2, 52, "past it");
            centerStr(s2, 64, "is OK");
            drawLabel(s3, "PRESS", "at top");
        } else if (meas == Meas::Down) {
            centerStr(s1, 40, "now move");
            centerStr(s1, 52, "SLOWLY");
            centerStr(s1, 64, "down to");
            centerStr(s1, 76, "BOTTOM");
            centerStr(s2, 52, "stop when");
            centerStr(s2, 64, "it touches");
            drawLabel(s3, "PRESS", "touching", "bottom");
        } else {
            if (measResult > 0) {
                snprintf(buf, sizeof(buf), "%.2f", measResult);
                drawLabel(s1, buf, "scale");
                drawLabel(s3, "SAVE", "use it");
            } else {
                drawLabel(s1, "FAIL", "try", "again");
            }
        }
        drawLabel(s4, "CANCEL", nullptr);
    } else if (inSetup) {
        if (setupItem == ItemScale) {
            drawLabel(s1, "1.00", "reset");
            drawLabel(s2, "MEAS", "measure");
        } else {
            drawLabel(s1, "-", "less");
            drawLabel(s2, "+", "more");
        }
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
            centerStr(s4, 56, "connected");
            centerStr(s4, 80, "angle");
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

// ---------------------------------------------------------------- 모니터 배치
// 주 모니터 왼쪽 위 기준으로 다른 모니터 자리(px). 다른 모니터 쪽 이동량은 SCALE(맥이 1카운트에 옮기는 픽셀)로 나눈다
static void applyLayout() {
    const MonitorPreset &l = kMonitorPresets[settings.monL], &r = kMonitorPresets[settings.monR];
    const MonitorPreset &m = settings.main ? r : l, &o = settings.main ? l : r;
    const int mw = m.w > 0 ? m.w : 1920, mh = m.h > 0 ? m.h : 1080;
    const int oy = settings.align == (uint8_t)MonAlign::Top ? 0
                   : settings.align == (uint8_t)MonAlign::Mid ? (mh - o.h) / 2 : mh - o.h;
    aimOut.setDesk(mw, mh, settings.main ? -o.w : mw, oy, o.w, o.h);
    aimOut.setScale(settings.scale);
}

// ---------------------------------------------------------------- 리포트 보내기
// notify는 BLE 송신 버퍼가 차 있으면 실패한다. 버튼은 성공할 때까지 다음 리포트 때 다시 보내고(버튼 > 이동 순),
// 이동은 실패하면 확정하지 않아 다음에 다시 보낸다 (sendReport)
static uint8_t btnQueue[8];          // 보낼 버튼 상태 (누르고 떼기가 빨라도 순서대로 다 보낸다)
static uint8_t btnHead = 0, btnCount = 0;
static uint8_t sentButtons = 0;      // 호스트에 보낸 버튼 상태 — 이동 리포트에도 싣는다 (드래그)
static uint32_t dragReports = 0;     // 버튼을 누른 채 보낸 이동 리포트 수 (시리얼 확인용)
static uint32_t notifyFails = 0;     // notify 실패 수 (5초마다 [STAT])
static float aimTx = 0, aimTy = 0;   // 마지막 목표 위치 (px, 주 모니터 왼쪽 위 기준)

// 화면 3: 누른 순간 가리키는 방향을 주 모니터 가운데로 정한다 (맥·윈도우는 절대 좌표를 주 모니터에 맞춘다)
static void centerCursor() {
    aim.center();       // 지금 가리키는 방향 = 주 모니터 가운데
    aimOut.forget();    // 다음에 절대 좌표를 꼭 보낸다
    Serial.printf("[CENTER] yaw %.2f pitch %.2f\n", aim.yaw(), aim.pitch());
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

static void startMeasure() {
    meas = Meas::Top;
    measCounts = 0;
    rawPendX = rawPendY = 0;
    pointer.guard().clear();
}

static void onPressMeasure(int b) {
    switch (b) {
        case 2:
            if (meas == Meas::Top) {   // 맨 위에 붙었다 — 여기서부터 센다
                meas = Meas::Down;
                measCounts = 0;
            } else if (meas == Meas::Down) {
                const MonitorPreset& m = kMonitorPresets[settings.main ? settings.monR : settings.monL];
                measResult = scaleFromMeasure(m.h, measCounts);
                Serial.printf("[SCALE] main h %d px / %ld counts = %.3f\n", m.h, measCounts, measResult);
                meas = Meas::Done;
            } else {
                if (measResult > 0) settings.scale = measResult;
                meas = Meas::Off;
            }
            break;
        case 3: meas = Meas::Off; break;   // 취소
        default: break;
    }
    pointer.guard().clear();
}

static void onPressSetup(int b) {
    if (meas != Meas::Off) {
        onPressMeasure(b);
        beep();
        dirty = true;
        return;
    }
    if (setupItem == ItemScale && b < 2) {
        if (b == 0) settings.scale = kScaleDefault;
        else startMeasure();
        beep();
        dirty = true;
        return;
    }
    uint8_t* v = itemPtr(setupItem);
    uint8_t lo, hi;
    itemRange(setupItem, lo, hi);
    switch (b) {
        case 0: *v = *v > lo ? *v - 1 : hi; break;   // 끝에서 돌아간다
        case 1: *v = *v < hi ? *v + 1 : lo; break;
        case 2: setupItem = (setupItem + 1) % ItemCount; break;
        case 3:
            inSetup = false;
            store.setDirty();   // 값을 직접 바꿨으니 알려야 저장된다 (0.6.3까지 빠져 있어 재부팅하면 기본값이었다)
            store.saveNow();
            pointer.guard().clear();
            applyLayout();   // 모니터 설정이 바뀌었을 수 있다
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
        // 누를 때·뗄 때 흔들림을 버린다. 가운데로는 누른 순간 방향이 기준이라 멈추지 않는다
        if (inSetup || b != 2) {
            pointer.guard().buttonEdge(now);
            aim.buttonEdge(now);
        }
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
    pointer.sample(gyro, accel, now, dt, pointerSettings(), inSetup && meas != Meas::Top && meas != Meas::Down);
    // 피치 = 앞(롤) 축이 수평에서 들린 각도 (중력 기준 절대값)
    float sp = dot(kForwardAxis, pointer.up());
    sp = sp > 1 ? 1 : sp < -1 ? -1 : sp;
    aim.sample(pointer.lastYawDps(), asinf(sp) * 57.29578f, dt, now, pointer.rest().resting());
    statSamples++;
}

// 쌓아 둔 이동(rawPend)을 ±127까지 한 번 보낸다. 보냈으면 true와 보낸 양
static bool sendRaw(uint8_t btn, int8_t& ox, int8_t& oy) {
    ox = rawPendX > 127 ? 127 : rawPendX < -127 ? -127 : rawPendX;
    oy = rawPendY > 127 ? 127 : rawPendY < -127 ? -127 : rawPendY;
    if (!ox && !oy) return false;
    if (!hidm::move(btn, ox, oy)) {
        notifyFails++;
        return false;
    }
    rawPendX -= ox;
    rawPendY -= oy;
    statSumX += ox;
    statSumY += oy;
    return true;
}

static void sendReport(uint32_t now) {
    if (!hidm::connected()) {
        pointer.guard().clear();
        clearPending();
        rawPendX = rawPendY = 0;
        return;
    }
    int8_t dx, dy;
    pointer.guard().take(now, dx, dy);
    const bool measuring = meas == Meas::Top || meas == Meas::Down;
    if (measuring) {   // 배율 재기: 그대로 보내고 세로 카운트를 센다
        rawPendX += dx;
        rawPendY += dy;
        int8_t ox, oy;
        if (sendRaw(0, ox, oy) && meas == Meas::Down) measCounts += oy;
        return;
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
    // 2) 각도 = 위치. 가만히 있으면(책상 위) 아무것도 보내지 않는다 — 그 사이 원래 마우스를 쓸 수 있다
    if (inSetup || pointer.rest().resting()) return;
    float oyaw, opitch;
    if (!aim.offset(now, oyaw, opitch)) return;
    const MonitorPreset& m = kMonitorPresets[settings.main ? settings.monR : settings.monL];
    const float mw = m.w > 0 ? m.w : 1920, mh = m.h > 0 ? m.h : 1080;
    const float g = speedToPx(1.0f, settings.speed, 0) * settings.scale;   // 맥 픽셀/°
    // 요 +(위에서 볼 때 반시계) = 왼쪽, 피치 + = 위
    aimTx = mw / 2 - oyaw * g;
    aimTy = mh / 2 - opitch * g;
    for (int i = 0; i < kMaxReportsPerTick; i++) {
        AimOutput::Out o;
        if (!aimOut.plan(aimTx, aimTy, sentButtons != 0, o)) break;
        const bool ok = o.abs ? hidm::moveAbs(o.ax, o.ay) : hidm::move(sentButtons, o.dx, o.dy);
        if (!ok) {
            notifyFails++;
            break;
        }
        aimOut.commit(o);
        statReports++;
        if (sentButtons) dragReports++;
        if (o.abs) break;   // 절대 좌표는 한 번이면 된다
    }
}

// [AIM] 기준(화면 3)에서 돈 각도, 목표 위치, 보내는 방식 — 바뀌었을 때만
static void logAim() {
    float y = 0, p = 0;
    aim.offset(millis(), y, p);
    static float lastY = 1e9f, lastP = 0;
    if (fabsf(y - lastY) < 0.05f && fabsf(p - lastP) < 0.05f) return;
    lastY = y;
    lastP = p;
    Serial.printf("[AIM] yaw %.2f pitch %.2f deg (raw yaw %.2f pitch %.2f) | target %.0f %.0f | %s%s\n", y, p, aim.yaw(),
                  aim.pitch(), aimTx, aimTy, aimOut.inRel() ? "rel" : "abs", pointer.rest().resting() ? " rest" : "");
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    Serial.printf("Air_Mouse %s\n", AIR_MOUSE_VERSION);

    store.begin("airmouse", &settings, kFields, sizeof(kFields) / sizeof(kFields[0]), 1000, loadScale, saveScale);
    Serial.printf("[SCALE] %.3f px/count\n", settings.scale);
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
    static uint32_t lastSample = millis(), lastReport = millis(), statStart = millis(), aimLog = millis();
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

    if ((uint32_t)(now - aimLog) >= kAimLogMs) {
        aimLog = now;
        logAim();
    }

    if (hidm::takeStateChanged()) {
        dirty = true;
        if (!hidm::connected()) mouseButtons = 0;
        else aimOut.forget();   // 새로 붙으면 다음에 절대 좌표를 꼭 보낸다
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
        Serial.printf("[CUR] target %.0f %.0f %s (L %s, R %s, main %s, align %s, scale %.2f)\n", aimTx, aimTy,
                      aimOut.inRel() ? "rel" : "abs", kMonitorPresets[settings.monL].name,
                      kMonitorPresets[settings.monR].name, kMainNames[settings.main], kAlignNames[settings.align],
                      settings.scale);
        statStart = now;
        statSamples = statReports = notifyFails = 0;
        statSumX = statSumY = 0;
    }
    delay(1);
}
