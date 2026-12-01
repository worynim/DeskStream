// worynim@gmail.com
/**
 * @file Tilt_Fluid.ino
 * @brief 기울기 알갱이 유체 — 화면 4개를 긴 수조 하나로 쓰고 MPU-6050으로 기울기를 읽는다
 * @details 수조는 584x64 (화면 4개 + 화면 사이 틈 24px 3개). 틈은 보이지 않는 칸이라 알갱이가 지나가는 동안 사라진다.
 *          보드를 세우면 알갱이가 아래로, 좌우로 기울이면 그쪽으로 흐른다 (화면 평면 위의 중력 성분만 쓴다).
 *
 *          - 화면 1 누르기: 모드 순환 WATER → SAND → HONEY
 *          - 화면 2 누르기: 알갱이 수 순환 500 → 1000 → 2000 → 3000
 *          - 화면 3 누르기: 흔들기 (모든 알갱이에 무작위 속도)
 *          - 화면 4 누르기: 다시 뿌리기 (수조 전체에 흩뿌림)
 *          - 화면 4 길게: 기울기 보정 — 지금 자세를 0(수평)으로 저장한다 (NVS)
 *
 *          시뮬레이션은 fluid.cpp(순수 C++, 정수 연산, 호스트 테스트 test/)에 있고,
 *          이 파일은 센서·입력·그리기·저장만 한다. 화면·버튼·부저·설정 저장은 DeskStreamCore를 쓴다.
 *          MPU-6050(0x68)은 화면 1·2와 같은 HW I2C 버스(GPIO 5/6)에 400kHz로 붙는다 (mpu6050.h).
 */
#include <Arduino.h>
#include <DeskStreamCore.h>
#if __has_include(<esp_random.h>)
#include <esp_random.h>
#else
#include <esp_system.h>
#endif
#include "config.h"
#include "fluid.h"
#include "mpu6050.h"

using namespace tf;

// ---------------------------------------------------------------- 하드웨어
static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::ConfigStore store;

// ---------------------------------------------------------------- 설정 (NVS "tiltfluid")
struct Settings {
    uint8_t mode = (uint8_t)Mode::Water;
    uint8_t countLevel = kDefaultCountLevel;
};
static Settings settings;

// 기울기 보정값: 보정 때 수조 x·y 축의 센서 원시값 (NVS "offx"/"offy").
// ConfigStore 필드 타입에 16비트 부호 정수가 없어 로드·저장 훅으로 다룬다.
static int16_t offset[2] = {0, 0};
static void loadOffset(Preferences& prefs) {
    offset[0] = prefs.getShort("offx", 0);
    offset[1] = prefs.getShort("offy", 0);
}
static void saveOffset(Preferences& prefs) {
    prefs.putShort("offx", offset[0]);
    prefs.putShort("offy", offset[1]);
}

static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, mode, "mode", "mode", 0, (uint8_t)Mode::Count - 1, nullptr),
    DS_CFG_U8(Settings, countLevel, "count", "count", 0, kNumCountLevels - 1, nullptr),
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

// ---------------------------------------------------------------- 시뮬레이션·센서
static Fluid fluid;            // 약 40KB — 정적 영역
static bool mpuOk = false;
static int32_t filtQ8[2] = {0, 256};    // 저역 통과한 기울기 (Q8 g)
static int32_t accelQ8[2] = {0, 256};   // 수조 x·y 가속 (Q8 g). 센서가 없으면 아래로 1g
static AccelRaw lastRaw = {{0, 0, 0}};

/** 수조 축 i(0=x, 1=y)의 센서 원시값 (부호 적용) */
static int32_t worldRaw(const AccelRaw& a, int i) {
    return i == 0 ? a.v[kWorldXAxis] * kWorldXSign : a.v[kWorldYAxis] * kWorldYSign;
}

/** 보정값을 빼고 Q8 g로 (16384 LSB/g → 256) */
static int32_t axisQ8(int i) {
    return (worldRaw(lastRaw, i) - offset[i]) * 256 / kAccelOneG;
}

static uint32_t mpuFails = 0;   // 실행 중 읽기 실패 수 (5초마다 시리얼)

static void readAccel() {
    if (!mpuOk) return;
    display.waitIdle();        // HW 버스를 화면 전송과 나눠 쓴다
    if (!mpuReadAccel(lastRaw)) {
        mpuFails++;
        return;
    }
    const int32_t target[2] = {axisQ8(0), axisQ8(1)};
    for (int i = 0; i < 2; i++) {
        filtQ8[i] += (target[i] - filtQ8[i]) / (1 << kAccelSmoothShift);   // >>는 음수 쪽으로 치우친다
        const int32_t d = filtQ8[i] - accelQ8[i];
        if (d > kAccelDeadband || d < -kAccelDeadband) accelQ8[i] = filtQ8[i];   // 작은 떨림은 무시
    }
}

/** |a|²이 0.7g~1.3g 범위인가 (정지 상태에서 값이 깨지지 않았는지) */
static bool plausible(const AccelRaw& a) {
    int64_t m2 = 0;
    for (int i = 0; i < 3; i++) m2 += (int64_t)a.v[i] * a.v[i];
    const int64_t g2 = (int64_t)kAccelOneG * kAccelOneG;
    return m2 > g2 * 49 / 100 && m2 < g2 * 169 / 100;
}

/** 부팅 때 속도별 MPU 읽기 시험 — 실패 수, 1g에서 벗어난 값 수, 1회 시간 */
static void mpuSpeedTest() {
    for (uint32_t hz : kMpuTestHz) {
        mpuSetHz(hz);
        int fails = 0, odd = 0;
        AccelRaw a;
        const uint32_t t0 = micros();
        for (int i = 0; i < kMpuTestReads; i++) {
            if (!mpuReadAccel(a)) fails++;
            else if (!plausible(a)) odd++;
        }
        const uint32_t us = (micros() - t0) / kMpuTestReads;
        Serial.printf("[MPU TEST] %4lu kHz: fail %d/%d, odd %d, %lu us/read, last %d %d %d\n",
                      (unsigned long)(hz / 1000), fails, kMpuTestReads, odd, (unsigned long)us, a.v[0], a.v[1], a.v[2]);
    }
    mpuSetHz(kMpuI2cHz);
}

/** 지금 자세를 수평(0)으로: kCalibReads번 평균을 보정값으로 저장한다 */
static bool calibrate() {
    if (!mpuOk) return false;
    int32_t sum[2] = {0, 0};
    int got = 0;
    display.waitIdle();
    for (int k = 0; k < kCalibReads; k++) {
        AccelRaw a;
        if (!mpuReadAccel(a)) continue;
        for (int i = 0; i < 2; i++) sum[i] += worldRaw(a, i);
        got++;
        delay(2);
    }
    if (got < kCalibReads / 2) return false;
    for (int i = 0; i < 2; i++) {
        offset[i] = (int16_t)(sum[i] / got);
        accelQ8[i] = filtQ8[i] = 0;
    }
    store.setDirty();
    Serial.printf("[CALIB] offset x %d y %d (%d reads)\n", offset[0], offset[1], got);
    return true;
}

// ---------------------------------------------------------------- 그리기
// 알갱이는 U8g2 버퍼에 직접 쓴다 (drawPixel보다 빠름). DisplayConfig 기본 회전 U8G2_R2와 같게
// (x, y) → 버퍼 (127-x, 63-y)로 돌려 쓴다. 글자는 U8g2 함수로 그리므로 회전이 자동으로 맞는다.
static uint8_t* screenBuf[ds::kNumScreens];

static inline void plotWorld(int wx, int wy) {
    const int seg = wx / kScreenPitch;
    const int lx = wx - seg * kScreenPitch;
    if (lx >= kScreenW) return;   // 화면 사이 틈
    const int bx = kScreenW - 1 - lx, by = kScreenH - 1 - wy;
    screenBuf[seg][(by >> 3) * kScreenW + bx] |= (uint8_t)(1 << (by & 7));
}

static uint32_t labelUntil[ds::kNumScreens];
static char labelText[ds::kNumScreens][24];

/** 누른 화면 위쪽에 잠깐 글자 상자 */
static void showLabel(uint8_t idx, const char* text) {
    snprintf(labelText[idx], sizeof(labelText[idx]), "%s", text);
    labelUntil[idx] = millis() + 1200;
}

static void drawLabels(uint32_t now) {
    for (int i = 0; i < ds::kNumScreens; i++) {
        if ((int32_t)(labelUntil[i] - now) <= 0) continue;
        U8G2& u = display.screen(i);
        u.setFont(u8g2_font_6x10_tr);
        const int w = u.getStrWidth(labelText[i]) + 8;
        const int x = (kScreenW - w) / 2;
        u.setDrawColor(0);
        u.drawBox(x, 0, w, 13);
        u.setDrawColor(1);
        u.drawFrame(x, 0, w, 13);
        u.drawStr(x + 4, 10, labelText[i]);
    }
}

static void render(uint32_t now) {
    for (int i = 0; i < ds::kNumScreens; i++) display.screen(i).clearBuffer();
    // 칸 비트맵으로 그린다 (물은 알갱이 사이 한 픽셀 틈을 채운 것 — Fluid::drawMask)
    static uint8_t mask[kWorldH][Fluid::kRowBytes];
    fluid.drawMask(mask);
    for (int y = 0; y < kWorldH; y++) {
        for (int b = 0; b < Fluid::kRowBytes; b++) {
            uint8_t v = mask[y][b];
            while (v) {
                const int bit = __builtin_ctz(v);
                plotWorld(b * 8 + bit, y);
                v &= (uint8_t)(v - 1);
            }
        }
    }
    drawLabels(now);
    display.push();
}

// ---------------------------------------------------------------- 입력
static void beep() { buzzer.beep(30, 3000); }

static void handleInput() {
    if (takeFlag(longFlag, 3)) {
        shortFlag[3] = false;
        const bool ok = calibrate();
        showLabel(3, ok ? "LEVEL SET" : "CALIB FAIL");
        beep();
    }
    if (takeFlag(shortFlag, 0)) {
        settings.mode = (uint8_t)((settings.mode + 1) % (uint8_t)Mode::Count);
        fluid.setMode((Mode)settings.mode);
        store.setDirty();
        showLabel(0, kModes[settings.mode].name);
        beep();
    }
    if (takeFlag(shortFlag, 1)) {
        settings.countLevel = (uint8_t)((settings.countLevel + 1) % kNumCountLevels);
        fluid.setCount(kCountLevels[settings.countLevel]);
        store.setDirty();
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", kCountLevels[settings.countLevel]);
        showLabel(1, buf);
        beep();
    }
    if (takeFlag(shortFlag, 2)) {
        fluid.shake(256);
        showLabel(2, "SHAKE");
        beep();
    }
    if (takeFlag(shortFlag, 3)) {
        fluid.pour();
        showLabel(3, "POUR");
        beep();
    }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);          // 시리얼 모니터를 안 열어도 loop()가 멈추지 않게
#endif
    Serial.printf("Tilt_Fluid %s\n", TILT_FLUID_VERSION);

    store.begin("tiltfluid", &settings, kFields, sizeof(kFields) / sizeof(kFields[0]), 1000, loadOffset,
                saveOffset);

    display.begin();
    display.setBrightness(kBrightness);
    for (int i = 0; i < ds::kNumScreens; i++) screenBuf[i] = display.screen(i).getBufferPtr();

    buttons.begin();
    buttons.setCallbacks(0, onShort0, onLong0);
    buttons.setCallbacks(1, onShort1, onLong1);
    buttons.setCallbacks(2, onShort2, onLong2);
    buttons.setCallbacks(3, onShort3, onLong3);
    xTaskCreate(buttonTask, "ButtonTask", 2048, nullptr, 5, nullptr);
    buzzer.begin();

    uint8_t who = 0;
    display.waitIdle();
    mpuOk = mpuBegin(kMpuAddr, kMpuI2cHz, &who);
    Serial.printf("[MPU] %s (WHO_AM_I 0x%02X)\n", mpuOk ? "OK" : "NOT FOUND", who);
    if (mpuOk) {
        const uint32_t t0 = millis();
        while (!Serial && millis() - t0 < 2000) delay(10);   // USB 시리얼이 열릴 때까지 잠깐 (시험 결과를 놓치지 않게)
        mpuSpeedTest();
    }
    else showLabel(0, "NO MPU-6050");

    // 물리 속도 측정: 고정 씨앗·아래 1g로 1000개를 40프레임 돌린다 (부팅 때 약 0.5초)
    fluid.seed(1);
    fluid.setCount(1000);
    fluid.pour();
    const uint32_t b0 = micros();
    for (int f = 0; f < 40; f++)
        fluid.update(0, 256);
    Serial.printf("[BENCH] %s 1000 particles: %lu us/frame\n", kModes[(int)fluid.mode()].name, (unsigned long)((micros() - b0) / 40));
    fluid.clear();

    fluid.seed(esp_random());
    fluid.setMode((Mode)settings.mode);
    fluid.setCount(kCountLevels[settings.countLevel]);
    fluid.pour();
}

void loop() {
    static uint32_t lastFrame = millis();
    static uint32_t fpsFrames = 0, fpsStart = millis(), simUsSum = 0, drawUsSum = 0;
    const uint32_t now = millis();
    if ((uint32_t)(now - lastFrame) < kFrameMs) {
        delay(1);
        return;
    }
    lastFrame = ((uint32_t)(now - lastFrame) > 3 * kFrameMs) ? now : lastFrame + kFrameMs;

    handleInput();
    readAccel();

    const uint32_t t0 = micros();
    fluid.update(accelQ8[0], accelQ8[1]);
    const uint32_t t1 = micros();
    render(now);
    simUsSum += t1 - t0;
    drawUsSum += micros() - t1;

    // 5초마다 fps·시간·센서 원시값 (축 방향 맞추기용)
    fpsFrames++;
    if ((uint32_t)(millis() - fpsStart) >= 5000) {
        Serial.printf("[PERF] %.1f fps, sim %lu us, draw+push %lu us, %s n=%d | raw ax %d ay %d az %d -> g(Q8) %ld,%ld"
                      " | mpu fail %lu\n",
                      fpsFrames * 1000.0f / (millis() - fpsStart), (unsigned long)(simUsSum / fpsFrames),
                      (unsigned long)(drawUsSum / fpsFrames), kModes[settings.mode].name, fluid.count(), lastRaw.v[0], lastRaw.v[1],
                      lastRaw.v[2], (long)accelQ8[0], (long)accelQ8[1], (unsigned long)mpuFails);
        fpsFrames = 0;
        simUsSum = drawUsSum = 0;
        fpsStart = millis();
    }
}
