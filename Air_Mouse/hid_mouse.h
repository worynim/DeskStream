// worynim@gmail.com
/**
 * @file hid_mouse.h
 * @brief BLE HID 마우스 — 상대 이동 마우스(리포트 1) + 절대 좌표 포인터(리포트 2)
 * @details 이동·버튼은 리포트 1로 보낸다. 리포트 2(버튼 없음)는 "가운데로"(주 모니터 가운데로 한 번에)에만 쓴다.
 * @details Page_Turner hid_ble의 NimBLE 설정을 줄여 가져왔다 (기기 슬롯 없음: 본딩된 기기 아무나 다시 붙는다).
 */
#pragma once
#include <stdint.h>

namespace hidm {

enum Button : uint8_t { BTN_LEFT = 0x01, BTN_RIGHT = 0x02, BTN_MIDDLE = 0x04 };

void begin();
bool connected();
bool takeStateChanged();   ///< 연결 상태가 바뀌었으면 true를 돌려주고 지운다 (화면 갱신용)

/** 상대 이동 + 버튼 상태. 미연결이면 보내지 않고 false, 보내면 notify 결과 */
bool move(uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel = 0);
/** 절대 좌표 0~32767로 커서를 옮긴다 (가운데 = 16384). 미연결이면 false, 보내면 notify 결과 */
bool moveAbs(uint16_t x, uint16_t y);

}  // namespace hidm
