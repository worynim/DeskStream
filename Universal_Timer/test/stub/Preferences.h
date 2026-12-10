// worynim@gmail.com
/** @file Preferences.h @brief 호스트 테스트용 NVS 대역 — 프로세스 안 메모리에 저장한다 */
#pragma once
#include <map>
#include <string>
#include <stdint.h>
class Preferences {
public:
    bool begin(const char*, bool) { return true; }
    void end() {}
    uint8_t getUChar(const char* k, uint8_t def) { auto it = store().find(k); return it == store().end() ? def : it->second; }
    size_t putUChar(const char* k, uint8_t v) { store()[k] = v; return 1; }
private:
    static std::map<std::string, uint8_t>& store() { static std::map<std::string, uint8_t> m; return m; }
};
