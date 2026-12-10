// worynim@gmail.com
/**
 * @file ds_ble_bonds.h
 * @brief 앱별 BLE 본딩 저장소 — 같은 보드의 BLE 앱끼리 페어링이 섞이지 않게
 * @details NimBLE는 본딩(상대 기기 키)을 NVS 네임스페이스 "nimble_bond" 하나에 저장한다. 이름이 라이브러리에 고정돼
 *          있어 앱마다 다르게 줄 수 없다. 그래서 앱이 NimBLE를 켜기 **전에** selectBleBondStore()를 불러,
 *          지금 저장소가 다른 앱 것이면 그 앱의 백업("bk_<앱>")으로 옮기고 내 백업을 꺼내 넣는다.
 *          주인은 "ds_ble" 네임스페이스의 "owner"에 적는다. 중간에 전원이 꺼져도 백업은 남는다
 *          (주인을 ""로 적은 뒤에만 저장소를 비운다).
 * @note 본딩하는 앱(Page_Turner, Air_Mouse)만 부른다. 부르지 않는 앱이 본딩하면 그 본딩은 마지막 주인 것으로 섞인다.
 */
#ifndef DS_BLE_BONDS_H
#define DS_BLE_BONDS_H

#include "ds_ble_bond_policy.h"

namespace ds {

/**
 * @brief NimBLEDevice::init() 전에 부른다
 * @param appId  앱 ID (1~8자, 앱마다 다르게)
 * @param legacy 이 기능 전 보드에서 저장소 주인으로 볼 앱 ID (nullptr이면 이 앱)
 * @return 이 앱의 저장소가 준비됐으면 true. NVS 공간이 모자라 백업을 못 하면 false — 저장소를 건드리지 않는다
 */
bool selectBleBondStore(const char* appId, const char* legacy = nullptr);

}  // namespace ds

#endif
