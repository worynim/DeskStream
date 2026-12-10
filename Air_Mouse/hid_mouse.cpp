// worynim@gmail.com
/**
 * @file hid_mouse.cpp
 * @brief BLE HID 마우스 구현 (hid_mouse.h 참조)
 */
#include "hid_mouse.h"

#include <Arduino.h>
#include <DeskStreamCore.h>
#include <NimBLEDevice.h>
#include <esp_mac.h>
#include <NimBLEHIDDevice.h>

#include "config.h"

namespace hidm {

enum : uint8_t { RID_MOUSE = 1, RID_ABS = 2 };

static const uint8_t kReportMap[] = {
    // 마우스 (ID 1): 버튼 3비트 + 패딩, X, Y, 휠 (상대값 int8)
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, RID_MOUSE, 0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01, 0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
    0x95, 0x01, 0x75, 0x05, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0xC0, 0xC0,
    // 절대 좌표 포인터 (ID 2): 빈 바이트, X, Y (0~32767, 주 모니터 전체). 버튼은 없다 — 버튼이 두 컬렉션에 다 있으면
    // macOS가 리포트 1의 클릭을 놓친다 (0.6.1)
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, RID_ABS, 0x09, 0x01, 0xA1, 0x00,
    0x95, 0x01, 0x75, 0x08, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x16, 0x00, 0x00, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02,
    0xC0, 0xC0,
};

static NimBLEServer* server = nullptr;
static NimBLECharacteristic* inMouse = nullptr;
static NimBLECharacteristic* inAbs = nullptr;
static volatile bool isConnected = false;
static volatile bool stateChanged = true;

class ServerCb : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* srv, NimBLEConnInfo& info) override {
        isConnected = true;
        stateChanged = true;
        // 커서가 부드럽게: 연결 간격 7.5~15ms 요청 (호스트가 정한다)
        srv->updateConnParams(info.getConnHandle(), 6, 12, 0, 200);
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        isConnected = server->getConnectedCount() > 0;
        stateChanged = true;
    }
};

void begin() {
    // 같은 보드의 페이지 터너와 본딩이 섞이지 않게: 본딩 저장소를 이 앱 것으로 바꾸고(켜기 전),
    // 페이지 터너(공용 주소)와 다른 고정 랜덤 주소를 쓴다 — 호스트도 둘을 다른 기기로 기억한다.
    ds::selectBleBondStore("am", "pt");
    NimBLEDevice::init(AM_BLE_NAME);
    uint8_t mac[6], addr[6];
    esp_read_mac(mac, ESP_MAC_BT);
    ds::bleStaticRandomAddr(mac, 0x414D0001, addr);   // "AM" + 1
    if (!NimBLEDevice::setOwnAddr(addr) || !NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM))
        Serial.println("[BLE] random static address failed — using public");
    NimBLEDevice::setSecurityAuth(true, false, true);   // 본딩, MITM 없음(Just Works), SC
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);

    server = NimBLEDevice::createServer();
    server->setCallbacks(new ServerCb());
    server->advertiseOnDisconnect(true);

    NimBLEHIDDevice* dev = new NimBLEHIDDevice(server);
    inMouse = dev->getInputReport(RID_MOUSE);
    inAbs = dev->getInputReport(RID_ABS);
    dev->setManufacturer("DeskStream");
    dev->setPnp(0x02, 0x303A, 0x8003, 0x0100);   // 0.6.1 보고서 맵이 바뀌어 제품 ID도 바꿨다 (다시 페어링)
    dev->setHidInfo(0x00, 0x01);
    dev->setReportMap((uint8_t*)kReportMap, sizeof(kReportMap));
    dev->setBatteryLevel(100);
    server->start();

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->setAppearance(0x03C2);   // HID Mouse
    adv->addServiceUUID(dev->getHidService()->getUUID());
    adv->setName(AM_BLE_NAME);
    adv->enableScanResponse(true);
    adv->start();
}

bool connected() { return isConnected; }

bool takeStateChanged() {
    bool c = stateChanged;
    stateChanged = false;
    return c;
}

bool move(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel) {
    if (!isConnected) return false;
    uint8_t r[4] = {buttons, (uint8_t)dx, (uint8_t)dy, (uint8_t)wheel};
    inMouse->setValue(r, 4);
    return inMouse->notify();
}

bool moveAbs(uint16_t x, uint16_t y) {
    if (!isConnected) return false;
    uint8_t r[5] = {0, (uint8_t)x, (uint8_t)(x >> 8), (uint8_t)y, (uint8_t)(y >> 8)};
    inAbs->setValue(r, 5);
    return inAbs->notify();
}

}  // namespace hidm
