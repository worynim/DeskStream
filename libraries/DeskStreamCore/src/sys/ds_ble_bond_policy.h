// worynim@gmail.com
/**
 * @file ds_ble_bond_policy.h
 * @brief 앱별 BLE 본딩 저장소 바꾸기의 결정 규칙·고정 랜덤 주소 (순수 함수 — Arduino 의존 없음)
 * @details 호스트 테스트 대상(test/test_ble_bond.cpp). 실제 NVS 복사는 ds_ble_bonds.cpp.
 */
#ifndef DS_BLE_BOND_POLICY_H
#define DS_BLE_BOND_POLICY_H

#include <stdint.h>
#include <string.h>

namespace ds {

/** 앱 ID 최대 길이 — 백업 네임스페이스 "bk_<id>"가 NVS 이름 한도(15자) 안에 들어가게 */
constexpr size_t kBleAppIdMaxLen = 8;

/** 지금 본딩 저장소(nimble_bond)를 이 앱 것으로 만들려면 할 일 */
struct BleBondPlan {
    const char* backupOwner;   ///< 지금 저장소를 이 앱의 백업으로 옮긴다 (nullptr = 옮기지 않음)
    bool swap;                 ///< 저장소를 비우고 내 백업을 넣는다
};

/**
 * @param owner  저장소 주인 표시. nullptr = 표시 없음(이 기능 전 보드), "" = 바꾸던 중 끊김(저장소 내용은 버린다)
 * @param self   이 앱 ID
 * @param legacy 표시가 없을 때 저장소 주인으로 볼 앱 ID (nullptr이면 self)
 */
inline BleBondPlan planBleBondSwap(const char* owner, const char* self, const char* legacy) {
    if (!owner) owner = legacy ? legacy : self;
    if (strcmp(owner, self) == 0) return {nullptr, false};
    if (owner[0] == '\0') return {nullptr, true};
    return {owner, true};
}

/**
 * @brief 칩 MAC과 앱별 값으로 고정 랜덤(static random) 주소를 만든다
 * @details 같은 보드·같은 앱이면 늘 같은 주소, 앱이 다르면 다른 주소. 위 두 비트는 11(static random 규칙),
 *          나머지 46비트가 모두 0이거나 모두 1이면 안 되므로 그때는 맨 아래 비트를 뒤집는다.
 * @param mac  6바이트 (esp_read_mac 순서 그대로)
 * @param salt 앱마다 다른 값
 * @param out  NimBLE 순서(out[5]가 최상위 바이트) 6바이트
 */
inline void bleStaticRandomAddr(const uint8_t mac[6], uint32_t salt, uint8_t out[6]) {
    for (int i = 0; i < 6; i++) out[i] = (uint8_t)(mac[5 - i] ^ (uint8_t)(salt >> ((i % 4) * 8)) ^ (uint8_t)(i * 0x3B));
    out[5] |= 0xC0;
    bool allZero = (out[5] & 0x3F) == 0, allOne = (out[5] & 0x3F) == 0x3F;
    for (int i = 0; i < 5; i++) {
        allZero = allZero && out[i] == 0x00;
        allOne = allOne && out[i] == 0xFF;
    }
    if (allZero || allOne) out[0] ^= 0x01;
}

}  // namespace ds

#endif
