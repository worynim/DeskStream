// worynim@gmail.com
/**
 * @file mpu6050.cpp
 * @brief MPU-6050 읽기 구현 (mpu6050.h 참조, Tilt_Level/mpu6050.cpp에서 가져와 줄였다)
 */
#include "mpu6050.h"
#include <Arduino.h>
#include <driver/i2c_master.h>
#include <math.h>
#include "config.h"

namespace am {

namespace {
constexpr uint8_t kRegGyroOffset = 0x13;   ///< XG_OFFS_USRH ~ ZG_OFFS_USRL (±1000°/s 단위)
constexpr uint8_t kRegSmplrtDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelXout = 0x3B;
constexpr uint8_t kRegGyroXout = 0x43;
constexpr uint8_t kRegUserCtrl = 0x6A;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegWhoAmI = 0x75;
constexpr int kTimeoutMs = 10;

uint8_t s_addr = 0x68;
uint32_t s_hz = 400000;

bool transfer(const uint8_t* tx, size_t txLen, uint8_t* rx, size_t rxLen) {
    i2c_master_bus_handle_t bus;
    if (i2c_master_get_bus_handle(I2C_NUM_0, &bus) != ESP_OK) return false;
    i2c_device_config_t cfg = {};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = s_addr;
    cfg.scl_speed_hz = s_hz;
    i2c_master_dev_handle_t dev;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) return false;
    const esp_err_t err = rxLen ? i2c_master_transmit_receive(dev, tx, txLen, rx, rxLen, kTimeoutMs)
                                : i2c_master_transmit(dev, tx, txLen, kTimeoutMs);
    i2c_master_bus_rm_device(dev);
    return err == ESP_OK;
}

bool writeReg(uint8_t reg, uint8_t val) {
    const uint8_t tx[2] = {reg, val};
    return transfer(tx, 2, nullptr, 0);
}
bool readRegs(uint8_t reg, uint8_t* rx, size_t len) { return transfer(&reg, 1, rx, len); }
int16_t be16(const uint8_t* b) { return (int16_t)((b[0] << 8) | b[1]); }

bool readGyro(int16_t g[3]) {
    uint8_t b[6];
    if (!readRegs(kRegGyroXout, b, 6)) return false;
    for (int i = 0; i < 3; i++) g[i] = be16(b + 2 * i);
    return true;
}

bool writeGyroOffsets(const int16_t off[3]) {
    uint8_t tx[7] = {kRegGyroOffset};
    for (int i = 0; i < 3; i++) {
        tx[1 + 2 * i] = (uint8_t)((uint16_t)off[i] >> 8);
        tx[2 + 2 * i] = (uint8_t)off[i];
    }
    return transfer(tx, 7, nullptr, 0);
}

bool sampleGyro(int n, float mean[3], int16_t* range) {
    int32_t sum[3] = {0, 0, 0};
    int16_t lo[3] = {INT16_MAX, INT16_MAX, INT16_MAX}, hi[3] = {INT16_MIN, INT16_MIN, INT16_MIN};
    int got = 0;
    for (int k = 0; k < n; k++) {
        int16_t g[3];
        if (readGyro(g)) {
            for (int i = 0; i < 3; i++) {
                sum[i] += g[i];
                if (g[i] < lo[i]) lo[i] = g[i];
                if (g[i] > hi[i]) hi[i] = g[i];
            }
            got++;
        }
        delay(kGyroCalIntervalMs);
    }
    if (got < n / 2) return false;
    int16_t r = 0;
    for (int i = 0; i < 3; i++) {
        mean[i] = (float)sum[i] / got;
        if (hi[i] - lo[i] > r) r = hi[i] - lo[i];
    }
    if (range) *range = r;
    return true;
}
}  // namespace

bool mpuBegin(uint8_t addr, uint32_t hz, uint8_t* whoAmI) {
    s_addr = addr;
    s_hz = hz;
    uint8_t id = 0;
    if (!readRegs(kRegWhoAmI, &id, 1)) return false;
    if (whoAmI) *whoAmI = id;
    writeReg(kRegPwrMgmt1, 0x80);   // 리셋 (다른 펌웨어가 켜 둔 DMP·오프셋을 지운다)
    delay(100);
    return writeReg(kRegPwrMgmt1, 0x01)        // 깨우기, 클럭 = 자이로 X PLL
           && writeReg(kRegUserCtrl, 0x00)     // DMP·FIFO 끔
           && writeReg(kRegConfig, 0x03)       // 저역 필터 42Hz
           && writeReg(kRegSmplrtDiv, 4)       // 1kHz / 5 = 200Hz
           && writeReg(kRegGyroConfig, 0x10)   // ±1000°/s
           && writeReg(kRegAccelConfig, 0x08); // ±4g
}

bool mpuRead(ImuRaw& out) {
    uint8_t b[14];   // accel 6, temp 2, gyro 6
    if (!readRegs(kRegAccelXout, b, 14)) return false;
    for (int i = 0; i < 3; i++) {
        out.accel[i] = be16(b + 2 * i);
        out.gyro[i] = be16(b + 8 + 2 * i);
    }
    return true;
}

GyroCal mpuCalibrateGyro() {
    GyroCal r = {};
    const int16_t zero[3] = {0, 0, 0};
    writeGyroOffsets(zero);
    delay(100);
    float best[3] = {0, 0, 0};
    int16_t bestRange = INT16_MAX;
    for (int t = 0; t < kGyroCalTries; t++) {
        float mean[3];
        int16_t range;
        r.tries = t + 1;
        if (!sampleGyro(kGyroCalSamples, mean, &range)) continue;
        if (range < bestRange) {
            bestRange = range;
            for (int i = 0; i < 3; i++) best[i] = mean[i];
        }
        if (range <= kGyroCalMaxRangeLsb) {
            r.still = true;
            break;
        }
    }
    r.range = bestRange;
    for (int i = 0; i < 3; i++) r.offset[i] = (int16_t)lroundf(-best[i]);
    writeGyroOffsets(r.offset);
    return r;
}

}  // namespace am
