// worynim@gmail.com
/**
 * @file test_ble_bond.cpp
 * @brief 앱별 BLE 본딩 저장소 결정 규칙·고정 랜덤 주소 호스트 테스트
 */
#include <stdio.h>
#include <string.h>
#include "sys/ds_ble_bond_policy.h"

using namespace ds;

static int g_pass = 0, g_fail = 0;
static void check(const char* label, bool ok) {
    if (ok) g_pass++;
    else { g_fail++; printf("  FAIL  %s\n", label); }
}

static bool samePlan(BleBondPlan p, const char* backup, bool swap) {
    if (p.swap != swap) return false;
    if (!backup || !p.backupOwner) return backup == p.backupOwner;
    return strcmp(backup, p.backupOwner) == 0;
}

int main() {
    // --- 주인 표시에 따른 할 일 ---
    check("내 저장소 → 그대로", samePlan(planBleBondSwap("pt", "pt", "pt"), nullptr, false));
    check("다른 앱 저장소 → 백업 후 교체", samePlan(planBleBondSwap("am", "pt", "pt"), "am", true));
    check("바꾸던 중 끊김(\"\") → 백업 없이 교체", samePlan(planBleBondSwap("", "am", "pt"), nullptr, true));
    check("표시 없음 + legacy=나 → 그대로 (페이지 터너 기존 본딩 유지)", samePlan(planBleBondSwap(nullptr, "pt", "pt"), nullptr, false));
    check("표시 없음 + legacy=다른 앱 → 그 앱 백업 후 교체", samePlan(planBleBondSwap(nullptr, "am", "pt"), "pt", true));
    check("표시 없음 + legacy 없음 → 그대로", samePlan(planBleBondSwap(nullptr, "am", nullptr), nullptr, false));

    // --- 고정 랜덤 주소 ---
    const uint8_t mac[6] = {0x38, 0x44, 0xBE, 0x45, 0x02, 0x48};
    uint8_t a[6], a2[6], b[6];
    bleStaticRandomAddr(mac, 0x414D0001, a);
    bleStaticRandomAddr(mac, 0x414D0001, a2);
    bleStaticRandomAddr(mac, 0x50540001, b);
    check("위 두 비트 11 (static random)", (a[5] & 0xC0) == 0xC0 && (b[5] & 0xC0) == 0xC0);
    check("같은 보드·같은 앱 → 같은 주소", memcmp(a, a2, 6) == 0);
    check("앱이 다르면 다른 주소", memcmp(a, b, 6) != 0);
    const uint8_t mac2[6] = {0x38, 0x44, 0xBE, 0x45, 0x02, 0x49};
    bleStaticRandomAddr(mac2, 0x414D0001, a2);
    check("보드가 다르면 다른 주소", memcmp(a, a2, 6) != 0);
    // 나머지 46비트가 모두 1이 되는 입력 → 맨 아래 비트를 뒤집는다
    uint8_t ones[6];
    uint8_t macOnes[6];
    for (int i = 0; i < 6; i++) macOnes[5 - i] = (uint8_t)(0xFF ^ (uint8_t)(i * 0x3B));
    bleStaticRandomAddr(macOnes, 0, ones);
    bool allOne = true;
    for (int i = 0; i < 5; i++) allOne = allOne && ones[i] == 0xFF;
    check("모두 1인 주소는 피한다", !allOne && (ones[5] & 0xC0) == 0xC0);

    printf("test_ble_bond: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
