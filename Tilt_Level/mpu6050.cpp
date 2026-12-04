// worynim@gmail.com
/**
 * @file mpu6050.cpp
 * @brief MPU-6050 가속도 읽기 구현 (mpu6050.h 참조)
 */
#include "mpu6050.h"
#include <driver/i2c_master.h>

namespace tl {

namespace {
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelXout = 0x3B;
constexpr uint8_t kRegWhoAmI = 0x75;
constexpr int kTimeoutMs = 10;

uint8_t s_addr = 0x68;
uint32_t s_hz = 400000;

/** 버스를 빌려 장치를 잠시 붙이고 쓰기(+읽기) 한 번 */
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
}  // namespace

bool mpuBegin(uint8_t addr, uint32_t hz, uint8_t* whoAmI) {
    s_addr = addr;
    s_hz = hz;
    uint8_t reg = kRegWhoAmI, id = 0;
    if (!transfer(&reg, 1, &id, 1)) return false;
    if (whoAmI) *whoAmI = id;
    return writeReg(kRegPwrMgmt1, 0x01)       // 깨우기, 클럭 = 자이로 X PLL
        && writeReg(kRegConfig, 0x05)         // 저역 필터 10Hz (수평계는 느려도 잡음이 적은 쪽)
        && writeReg(kRegAccelConfig, 0x00);   // ±2g
}

void mpuSetHz(uint32_t hz) { s_hz = hz; }

bool mpuReadAccel(AccelRaw& out) {
    uint8_t reg = kRegAccelXout, b[6];
    if (!transfer(&reg, 1, b, 6)) return false;
    for (int i = 0; i < 3; i++) out.v[i] = (int16_t)((b[2 * i] << 8) | b[2 * i + 1]);
    return true;
}

}  // namespace tl
