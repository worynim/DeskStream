// worynim@gmail.com
/**
 * @file Screen_To_OLEDs.ino
 * @brief PC 화면 스트리밍 수신 및 4분할 OLED 출력용 펌웨어
 * @details PC로부터 전송된 비트맵 데이터를 수신하여 4개의 OLED 디스플레이에 분할 및 실시간 렌더링 처리.
 *          WiFi가 끊기면 재부팅하지 않고 화면에 알린 채 뒤에서 다시 붙는다 (ds::WifiService::loop).
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <Ticker.h>
#include <Preferences.h>
#include <LovyanGFX.hpp>
#include <DeskStreamCore.h>
#include "config.h"

// ==========================================
// [전역 상태 변수]
// ==========================================
Preferences prefs;

// 화면 플립 상태 — true = 패널 기본 방향(0xA1/0xC8) + 화면 순서 4→1 (DeskStream 설치 방향 기본값)
bool is_flipped = true;

// 밝기 (0~255)
uint8_t brightness_val = 1;

// FPS 카운터 및 타이머
Ticker fps_ticker;
bool is_streaming = false;

// ==========================================
// [UDP 수신 변수 - 더블 버퍼링]
// ==========================================
//
// [F2] 더블 버퍼: recv_buf(조립중) ⇔ ready_buf(렌더링 대기)
// pushCanvas() 32ms 블로킹 중에도 recv_buf는 새 프레임을 받을 수 있음
uint8_t  frameBufferA[CANVAS_BYTES];   // 수신 조립 버퍼 A
uint8_t  frameBufferB[CANVAS_BYTES];   // 수신 조립 버퍼 B
uint8_t* recv_buf     = frameBufferA;  // 현재 조립 중인 버퍼 (스왑 전환)
uint8_t* ready_buf    = frameBufferB;  // 렌더링 대기 중인 버퍼
volatile bool frame_ready = false;     // 캔버스 갱신 요청 플래그

WiFiUDP udp;
WiFiUDP discoveryUDP;

uint8_t  packet_buffer[MAX_PACKET_SIZE];

uint8_t  current_frame_id      = 0;
uint8_t  total_chunks_for_frame = 0;
bool     is_assembling          = false;
uint8_t  received_chunk_mask    = 0;   // 4 청크만 사용하므로 1 byte bitmask로 충분
uint16_t current_data_len       = 0;

unsigned long last_packet_time   = 0;
unsigned long last_discovery_time = 0;
unsigned long last_wifi_check_time = 0;
bool wifi_up = false;                  // 마지막으로 본 WiFi 연결 상태

// 도움말 모드
bool is_help_mode = false;

// ==========================================
// [공통 서비스] DeskStreamCore
// ==========================================
static ds::Buttons buttons;
static ds::Buzzer buzzer;
static ds::WifiService wifi;

/** 버튼 피드백 비프 (비차단 — ds::Buzzer 타이머) */
void beepAsync(int duration = 30, int freq = 2000) {
    buzzer.beep(duration, freq);
}

/**
 * @brief 512x64 캔버스 화면 — LovyanGFX 1bit 스프라이트에 그리고 ds::DisplayCore로 4화면에 보낸다
 * @details 예전 자체 디스플레이 엔진(I2C·셰도·전치)을 대체한다. 호출부가 쓰는 메서드 이름은 그대로 둔다.
 */
class CanvasDisplay {
public:
    void begin() {
        _core.begin();
        _canvas.setColorDepth(1);
        _canvas.createSprite(CANVAS_WIDTH, CANVAS_HEIGHT);
        _canvas.setBitmapColor(COLOR_WHITE, COLOR_BLACK);
    }
    LGFX_Sprite& getCanvas() { return _canvas; }
    void clearCanvas() { _canvas.clear(); }
    /**
     * @brief 캔버스를 4화면에 보낸다 (바뀐 타일만, HW·SW 병렬)
     * @param force_no_flip true면 플립 상태와 무관하게 화면 순서를 1→4로 고정한다 (도움말 화면)
     */
    void pushCanvas(bool force_no_flip = false) {
        _core.pushCanvas((const uint8_t*)_canvas.getBuffer(), is_flipped && !force_no_flip);
    }
    ds::DisplayCore& core() { return _core; }
    void incrementFrameCounter() { _frames++; }
    uint32_t getFrameCounter() const { return _frames; }
    void resetFrameCounter() { _frames = 0; }
private:
    ds::DisplayCore _core;
    LGFX_Sprite _canvas;
    volatile uint32_t _frames = 0;
};
CanvasDisplay display;

// ==========================================
// [화면 제어 함수]
// ==========================================

/**
 * @brief 플립 상태를 모든 OLED 하드웨어에 적용 (SSD1306 세그먼트/COM 반전)
 */
void applyFlipState(bool state) {
    // state=true → 0xA1/0xC8 (U8g2 초기값 = setFlip(false)), false → 0xA0/0xC0 (setFlip(true))
    display.core().setFlip(!state);
}

/**
 * @brief 화면 플립 토글 + NVS 저장
 */
void toggleFlip() {
    is_flipped = !is_flipped;
    applyFlipState(is_flipped);
    // 스트리밍 중이 아닐 때 즉시 현재 UI 화면을 다시 그려서 순서 변경 반영
    if (is_help_mode) drawHelpScreen();
    else if (!wifi_up) drawOfflineScreen();
    else if (!is_streaming) drawWaitingScreen();
    
    prefs.begin("sto_set", false);
    prefs.putBool("flip", is_flipped);
    prefs.end();
    Serial.printf("[BTN1] Flip: %s\n", is_flipped ? "ON (180°)" : "OFF (Normal)");
}

/**
 * @brief 밝기 순환 (1 -> 50 -> 100 -> 240)
 */
void cycleBrightness() {
    if (brightness_val < 50)       brightness_val = 50;
    else if (brightness_val < 100) brightness_val = 100;
    else if (brightness_val < 240) brightness_val = 240;
    else                           brightness_val = 1;

    // 모든 OLED에 밝기 명령 전송 (SSD1306: 0x81 = Set Contrast)
    display.core().setBrightness(brightness_val);
    if (is_help_mode) drawHelpScreen();
    
    prefs.begin("sto_set", false);
    prefs.putUChar("bright", brightness_val);
    prefs.end();
    Serial.printf("[BTN] Brightness Cycled: %d\n", brightness_val);
}

/**
 * @brief 버튼 도움말 화면 렌더링 (4개 OLED 영역에 각 버튼 기능 표시)
 */
void drawHelpScreen() {
    LGFX_Sprite& canvas = display.getCanvas();
    canvas.clear();
    canvas.setFont(&fonts::Font0);  // 기본 6x8 고정폭 폰트

    // OLED 1 영역 (x: 0~127) — BTN1 (GPIO 1)
    canvas.drawCenterString("- BTN 1 -", 64, 2);
    canvas.drawLine(0, 12, 127, 12, COLOR_WHITE);
    canvas.drawString(" L: FLIP SCREEN", 4, 22);
    canvas.drawString("   (180 ROTATE)", 4, 34);

    // OLED 2 영역 (x: 128~255) — BTN2 (GPIO 4)
    canvas.drawCenterString("- BTN 2 -", 128 + 64, 2);
    canvas.drawLine(128, 12, 255, 12, COLOR_WHITE);
    canvas.drawString(" S: BRIGHT CYCLE", 132, 22);
    
    // 밝기 상태 사각형 표시 (다른 프로젝트 방식 참고)
    int level = 0;
    if (brightness_val == 50) level = 1;
    else if (brightness_val == 100) level = 2;
    else if (brightness_val == 240) level = 3;

    int boxSize = 8;
    int gap = 4;
    int startX = 128 + (128 - (boxSize * 4 + gap * 3)) / 2;
    int startY = 38;
    for (int j = 0; j < 4; j++) {
        if (j <= level) {
            canvas.fillRect(startX + j * (boxSize + gap), startY, boxSize, boxSize, COLOR_WHITE);
        } else {
            canvas.drawRect(startX + j * (boxSize + gap), startY, boxSize, boxSize, COLOR_WHITE);
        }
    }
    canvas.drawString(" L: THIS HELP", 132, 52);

    // OLED 3 영역 (x: 256~383) — BTN3 (GPIO 10)
    canvas.drawCenterString("- BTN 3 -", 256 + 64, 2);
    canvas.drawLine(256, 12, 383, 12, COLOR_WHITE);
    canvas.drawString(" (NOT USED)", 260, 22);
    canvas.drawString(" ", 260, 34);

    // OLED 4 영역 (x: 384~511) — BTN4 (GPIO 9)
    canvas.drawCenterString("- BTN 4 -", 384 + 64, 2);
    canvas.drawLine(384, 12, 511, 12, COLOR_WHITE);
    canvas.drawString(" (RESERVED)", 388, 22);

    display.pushCanvas(true); // 도움말은 플립과 무관하게 버튼 위치에 맞춰 고정 출력
    Serial.println("[HELP] Screen drawn");
}

/**
 * @brief 연결 대기 상태 화면 (IP 표시)
 */
void drawWaitingScreen() {
    LGFX_Sprite& canvas = display.getCanvas();
    canvas.clear();
    
    // IP 주소를 4개 부분으로 나누어 각 OLED(128px 단위) 중앙에 표시
    IPAddress ip = WiFi.localIP();
    canvas.setFont(&fonts::FreeSansBold18pt7b);
    
    for (int i = 0; i < 4; i++) {
        // 각 화면의 중앙 x 좌표 계산
        int centerX = (i * 128) + 64;
        canvas.drawCenterString(String(ip[i]).c_str(), centerX, 12);
        
        // 옥텟 사이에 점(.) 표시 (선택 사항, 필요시)
        if (i < 3) {
            canvas.setFont(&fonts::Font0); // 작은 폰트로 점 표시
            canvas.drawCenterString(".", (i * 128) + 128, 30);
            canvas.setFont(&fonts::FreeSansBold18pt7b);
        }
    }
    
    canvas.setFont(&fonts::Font0);
    canvas.drawCenterString("Waiting for stream...", CANVAS_WIDTH / 2, 50);
    display.pushCanvas();
}

/**
 * @brief WiFi가 끊긴 동안 화면 — 재부팅하지 않고 뒤에서 다시 붙는다
 */
void drawOfflineScreen() {
    LGFX_Sprite& canvas = display.getCanvas();
    canvas.clear();
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.drawCenterString("WiFi lost", CANVAS_WIDTH / 2, 10);
    canvas.setFont(&fonts::Font0);
    canvas.drawCenterString("Reconnecting...", CANVAS_WIDTH / 2, 40);
    display.pushCanvas();
}

// ==========================================
// [UDP 네트워크 함수]
// ==========================================

void sendDiscoveryPacket() {
    IPAddress broadcastIP = WiFi.localIP();
    broadcastIP[3] = 255;
    discoveryUDP.beginPacket(broadcastIP, DISCOVERY_PORT);
    discoveryUDP.print(DISCOVERY_MSG);
    discoveryUDP.endPacket();
}

void reset_assembly() {
    is_assembling        = false;
    received_chunk_mask  = 0;
    current_data_len     = 0;
}

/**
 * @brief UDP 패킷 처리 루프 (큐에 있는 모든 패킷 묶음 처리)
 * 
 * [F1+F2 개선] 핵심 변경사항:
 *   이전: while 루프 내부에서 pushCanvas() 호출 → 32ms 블로킹 중 UDP 누락
 *   이후: 모든 UDP 패킷 소진 시까지 recv_buf에 조립 → 완성 시 스왑 → while 끝에서 pushCanvas()
 *   → pushCanvas() 32ms 동안 lwIP 버퍼에 쌓인 다음 프레임 패킷들을 다음 호출에서 모두 획득
 */
void processUDP() {
    unsigned long currentMillis = millis();

    // WiFi 상태 체크 (2초 주기) — 끊기면 화면에 알리고 기다린다 (재접속은 loop()의 wifi.loop())
    if (currentMillis - last_wifi_check_time >= WIFI_CHECK_INTERVAL) {
        last_wifi_check_time = currentMillis;
        const bool up = WiFi.status() == WL_CONNECTED;
        if (up != wifi_up) {
            wifi_up = up;
            is_streaming = false;
            reset_assembly();
            if (up) {   // 다시 붙음 — IP가 바뀌었을 수 있어 소켓을 다시 열고 IP를 보여 준다
                Serial.println("[WIFI] Connected: " + WiFi.localIP().toString());
                udp.stop();
                discoveryUDP.stop();
                udp.begin(UDP_PORT);
                discoveryUDP.begin(DISCOVERY_PORT);
                if (!is_help_mode) drawWaitingScreen();
            } else {
                Serial.println("[WIFI] Disconnected. Reconnecting...");
                if (!is_help_mode) drawOfflineScreen();
            }
        }
    }
    if (!wifi_up) return;

    int packetSize = udp.parsePacket();

    if (!packetSize) {
        // 패킷 없을 때: Discovery 브로드캐스트 또는 타임아웃 처리
        if (!is_streaming) {
            if (currentMillis - last_discovery_time >= DISCOVERY_INTERVAL) {
                last_discovery_time = currentMillis;
                sendDiscoveryPacket();
            }
        } else {
            if (currentMillis - last_packet_time > FRAME_RECV_TIMEOUT_MS) {
                Serial.println("[UDP] Frame timeout. Reset.");
                is_streaming = false;
                reset_assembly();
                drawWaitingScreen(); // 스트리밍 끊기면 다시 대기화면(IP) 표시
            }
        }
        return;
    }

    // 큐에 있는 모든 패킷 먼저 소진 (한 루프 안에서 묶음 수신)
    // ★ pushCanvas()는 절대 이 루프 안에서 호출하지 않음
    while (packetSize > 0) {
        int len = udp.read(packet_buffer, MAX_PACKET_SIZE);
        if (len < HEADER_SIZE) {
            packetSize = udp.parsePacket();
            continue;
        }

        last_packet_time = currentMillis;
        is_streaming     = true;

        uint8_t frame_id     = packet_buffer[0];
        uint8_t total_chunks = packet_buffer[1];
        uint8_t chunk_index  = packet_buffer[2];

        // 청크 번호 검사 — 마스크가 8비트라 청크는 8개까지. 범위를 벗어난 패킷은 버린다
        if (total_chunks == 0 || total_chunks > 8 || chunk_index >= total_chunks) {
            packetSize = udp.parsePacket();
            continue;
        }

        // 새 프레임 시작 감지
        if (current_frame_id != frame_id) {
            current_frame_id        = frame_id;
            total_chunks_for_frame  = total_chunks;
            reset_assembly();
            is_assembling = true;
        }

        if (is_assembling) {
            uint8_t chunk_bit = (1 << chunk_index);
            if (!(received_chunk_mask & chunk_bit)) {
                received_chunk_mask |= chunk_bit;
                int data_len = len - HEADER_SIZE;
                int offset   = chunk_index * CHUNK_PAYLOAD_SIZE;
                if (offset + data_len <= (int)sizeof(frameBufferA)) {
                    // recv_buf(조립 중 버퍼)에 복사
                    memcpy(&recv_buf[offset], &packet_buffer[HEADER_SIZE], data_len);
                    if (offset + data_len > current_data_len)
                        current_data_len = offset + data_len;
                }

                // 모든 청크 수신 완료 확인
                uint8_t all_mask = (total_chunks_for_frame >= 8)
                                   ? 0xFF
                                   : (uint8_t)((1 << total_chunks_for_frame) - 1);

                if (received_chunk_mask == all_mask) {
                    is_assembling = false;

                    if (!is_help_mode && current_data_len == CANVAS_BYTES) {
                        // 스왑: 완성된 recv_buf를 ready_buf로
                        // recv_buf는 즉시 다음 프레임 조립에 사용 가능
                        uint8_t* tmp = recv_buf;
                        recv_buf  = ready_buf;
                        ready_buf = tmp;
                        frame_ready = true;  // while 루프 밖에서 pushCanvas() 호출
                        display.incrementFrameCounter();
                    }
                    reset_assembly();
                }
            }
        }

        packetSize = udp.parsePacket();
    }

    // ★ [F1] UDP 패킷을 모두 소진한 후 렌더링
    // pushCanvas() 32ms 블로킹이 다음 while 루프에 영향을 주지 않음
    if (frame_ready && !is_help_mode) {
        frame_ready = false;
        uint8_t* canvas_buf = (uint8_t*)display.getCanvas().getBuffer();
        if (canvas_buf) {
            memcpy(canvas_buf, ready_buf, CANVAS_BYTES);
            display.pushCanvas();
        }
    }
}

// ==========================================
// [버튼 처리 함수]
// ==========================================

// BTN1 길게: 화면 플립
static void onFlipLong() {
    toggleFlip();
    beepAsync(20, 2000);
}

// BTN2 짧게: 밝기 순환
static void onBrightShort() {
    cycleBrightness();
    beepAsync(20, 3000);
}

// BTN2 길게: 도움말 토글
static void onHelpLong() {
    is_help_mode = !is_help_mode;
    beepAsync(30, 2000);
    if (is_help_mode) drawHelpScreen();
    else { display.clearCanvas(); display.pushCanvas(); }
}

// BTN3, BTN4: 미사용
void processButtons() {
    buttons.update();
}

// ==========================================
// [FPS 보고 콜백]
// ==========================================
void onFpsReport() {
    Serial.printf("FPS: %u\n", display.getFrameCounter());
    display.resetFrameCounter();
}

// ==========================================
// [setup()]
// ==========================================
void setup() {
    Serial.begin(115200);

    // ESP32-C3 USB CDC(HWCDC): 호스트가 포트를 읽지 않아 TX 링(256B)이 차면
    // HWCDC::write()가 호출당 최대 2초(100ms × 20회)를 블로킹해 loop()가 멈춘다.
    // 버튼·부저 등 실시간 처리가 지연되지 않도록 TX 타임아웃을 0(비차단)으로.
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    delay(500);

    // 디스플레이 엔진 초기화 (I2C, 캔버스, 백그라운드 태스크)
    display.begin();

    // NVS에서 설정값 복원
    prefs.begin("sto_set", true);
    is_flipped     = prefs.getBool("flip",   true);
    brightness_val = prefs.getUChar("bright", 128);
    prefs.end();

    applyFlipState(is_flipped);
    // 밝기 초기 적용
    display.core().setBrightness(brightness_val);

    // 버튼 초기화 (짧게 > 50ms, 길게 > BTN_LONG_PRESS_MS)
    ds::ButtonTiming timing;
    timing.longPressMs = BTN_LONG_PRESS_MS;
    buttons.begin(timing);
    buttons.setCallbacks(BTN_IDX_FLIP, nullptr, onFlipLong);
    buttons.setCallbacks(BTN_IDX_BRIGHT, onBrightShort, onHelpLong);

    // 부저 초기화
    buzzer.begin();

    // FPS 타이머
    fps_ticker.attach(1.0, onFpsReport);

    // 부팅 메시지 + AP 연결 안내문 (연결 전)
    LGFX_Sprite& canvas = display.getCanvas();
    canvas.clear();
    canvas.setFont(&fonts::FreeSansBold12pt7b);
    canvas.drawCenterString("Screen To OLEDs", CANVAS_WIDTH / 2, 10);
    canvas.setFont(&fonts::Font0);
    canvas.drawCenterString("Connecting WiFi...", CANVAS_WIDTH / 2, 34);
    canvas.drawCenterString("AP: ESP_SCREEN_OLED", CANVAS_WIDTH / 2, 48);
    display.pushCanvas();

    // WiFi 연결 — 저장된 AP 10초씩 3번 시도 → 안 되면 오프라인으로 반환(loop()의 wifi.loop()가 10초마다 다시 붙는다).
    //   저장된 AP가 없을 때만 설정 포털 120초 → 실패하면 재부팅
    ds::WifiConfig wifiCfg;
    wifiCfg.apName = "ESP_SCREEN_OLED";
    wifiCfg.portalTimeoutS = 120;
    wifiCfg.restartOnFail = true;
    wifiCfg.reconnectIntervalMs = WIFI_RECONNECT_INTERVAL;
    wifi_up = wifi.begin(wifiCfg);
    WiFi.setSleep(false);

    // 연결됐으면 IP 주소, 아니면 다시 붙는 중 안내
    if (wifi_up) {
        drawWaitingScreen();
        Serial.println("[WIFI] Connected: " + WiFi.localIP().toString());
    } else {
        drawOfflineScreen();
        Serial.println("[WIFI] Offline. Reconnecting...");
    }

    // UDP 시작
    udp.begin(UDP_PORT);
    discoveryUDP.begin(DISCOVERY_PORT);

    // 연결음 짧게
    beepAsync(30, 3000);
    delay(BOOT_MESSAGE_DELAY_MS);
}

// ==========================================
// [loop()]
// ==========================================
void loop() {
    // 버튼 처리
    processButtons();

    // 끊겨 있으면 뒤에서 다시 붙는다
    wifi.loop();

    // UDP 수신 및 화면 갱신
    processUDP();
}
