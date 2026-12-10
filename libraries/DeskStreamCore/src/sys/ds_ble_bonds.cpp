// worynim@gmail.com
/**
 * @file ds_ble_bonds.cpp
 * @brief 앱별 BLE 본딩 저장소 구현 (ds_ble_bonds.h 참조) — ESP-IDF NVS API만 쓴다 (NimBLE 의존 없음)
 */
#include "ds_ble_bonds.h"

#include <Arduino.h>
#include <nvs.h>
#include <stdlib.h>
#include <array>
#include <vector>

namespace ds {

static const char* kLiveNs = "nimble_bond";   // NimBLE-Arduino ble_store_nvs.c 의 NIMBLE_NVS_NAMESPACE
static const char* kMetaNs = "ds_ble";
static const char* kOwnerKey = "owner";

static void backupNs(const char* app, char* out) { snprintf(out, 16, "bk_%s", app); }

/** src 네임스페이스의 blob을 dst로 복사한다 (dst는 먼저 비운다). NimBLE 저장소는 blob만 쓴다.
 *  쓰기가 페이지 정리를 부를 수 있어, 키 목록을 먼저 다 읽고 반복자를 놓은 뒤 복사한다. */
static bool copyNs(const char* src, const char* dst) {
    std::vector<std::array<char, NVS_KEY_NAME_MAX_SIZE>> keys;
    nvs_iterator_t it = nullptr;
    for (esp_err_t e = nvs_entry_find(NVS_DEFAULT_PART_NAME, src, NVS_TYPE_BLOB, &it); e == ESP_OK; e = nvs_entry_next(&it)) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        keys.emplace_back();
        strlcpy(keys.back().data(), info.key, NVS_KEY_NAME_MAX_SIZE);
    }
    nvs_release_iterator(it);

    nvs_handle_t hd;
    if (nvs_open(dst, NVS_READWRITE, &hd) != ESP_OK) return false;
    bool ok = nvs_erase_all(hd) == ESP_OK;
    nvs_handle_t hs;
    if (ok && !keys.empty()) ok = nvs_open(src, NVS_READONLY, &hs) == ESP_OK;
    if (ok && !keys.empty()) {
        for (const auto& k : keys) {
            size_t len = 0;
            ok = nvs_get_blob(hs, k.data(), nullptr, &len) == ESP_OK;
            void* buf = ok ? malloc(len ? len : 1) : nullptr;
            ok = ok && buf && nvs_get_blob(hs, k.data(), buf, &len) == ESP_OK && nvs_set_blob(hd, k.data(), buf, len) == ESP_OK;
            free(buf);
            if (!ok) break;
        }
        nvs_close(hs);
    }
    ok = ok && nvs_commit(hd) == ESP_OK;
    nvs_close(hd);
    return ok;
}

static bool eraseNs(const char* ns) {
    nvs_handle_t h;
    if (nvs_open(ns, NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_erase_all(h) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

static bool setOwner(const char* owner) {
    nvs_handle_t h;
    if (nvs_open(kMetaNs, NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_str(h, kOwnerKey, owner) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
}

bool selectBleBondStore(const char* appId, const char* legacy) {
    if (!appId || !appId[0] || strlen(appId) > kBleAppIdMaxLen) return false;

    char owner[kBleAppIdMaxLen + 1] = "";
    bool hasOwner = false;
    nvs_handle_t h;
    if (nvs_open(kMetaNs, NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(owner);
        hasOwner = nvs_get_str(h, kOwnerKey, owner, &len) == ESP_OK;
        nvs_close(h);
    }
    const BleBondPlan plan = planBleBondSwap(hasOwner ? owner : nullptr, appId, legacy);
    if (!plan.swap) {
        if (!hasOwner) setOwner(appId);
        return true;
    }

    char ns[16];
    if (plan.backupOwner) {   // 1) 지금 저장소를 주인의 백업으로
        backupNs(plan.backupOwner, ns);
        if (!copyNs(kLiveNs, ns)) {
            Serial.printf("[BLE] bond backup for '%s' failed (NVS full?) — store unchanged\n", plan.backupOwner);
            return false;
        }
    }
    if (!setOwner("")) return false;   // 2) 이제부터 저장소 내용은 버려도 된다
    backupNs(appId, ns);               // 3) 내 백업을 저장소로
    if (!copyNs(ns, kLiveNs)) {
        Serial.printf("[BLE] bond restore for '%s' failed\n", appId);
        return false;
    }
    if (!setOwner(appId)) return false;   // 4) 주인 = 나
    eraseNs(ns);                          // 5) 저장소에 옮겼으니 백업은 지워 NVS 공간을 아낀다
    Serial.printf("[BLE] bond store: %s -> %s\n", hasOwner ? owner : "(legacy)", appId);
    return true;
}

}  // namespace ds
