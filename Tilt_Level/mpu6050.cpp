// worynim@gmail.com
/**
 * @file mpu6050.cpp
 * @brief MPU-6050 가속도 읽기 + DMP 구현 (mpu6050.h 참조)
 */
#include "mpu6050.h"
#include <Arduino.h>
#include <driver/i2c_master.h>
#include <string.h>
#include "config.h"
#include "dmp_image.h"

namespace tl {

namespace {
constexpr uint8_t kRegGyroOffset = 0x13;   ///< XG_OFFS_USRH ~ ZG_OFFS_USRL (6바이트, ±1000°/s 단위)
constexpr uint8_t kRegSmplrtDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegSlv0Addr = 0x25;
constexpr uint8_t kRegIntEnable = 0x38;
constexpr uint8_t kRegAccelXout = 0x3B;
constexpr uint8_t kRegGyroXout = 0x43;
constexpr uint8_t kRegUserCtrl = 0x6A;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegBankSel = 0x6D;
constexpr uint8_t kRegMemStartAddr = 0x6E;
constexpr uint8_t kRegMemRw = 0x6F;
constexpr uint8_t kRegDmpCfg1 = 0x70;
constexpr uint8_t kRegDmpCfg2 = 0x71;
constexpr uint8_t kRegFifoCount = 0x72;
constexpr uint8_t kRegFifoRw = 0x74;
constexpr uint8_t kRegWhoAmI = 0x75;
constexpr uint8_t kRegOtpBank = 0x00;      ///< bit0 = OTP bank valid (i2cdevlib가 지운다)

// USER_CTRL 비트
constexpr uint8_t kDmpEn = 0x80, kFifoEn = 0x40, kDmpReset = 0x08, kFifoReset = 0x04, kI2cMstReset = 0x02;

constexpr int kTimeoutMs = 10;
constexpr int kMemChunk = 16;
constexpr int kPacketBytes = 42;
constexpr int kFifoBytes = 1024;

uint8_t s_addr = 0x68;
uint32_t s_hz = 400000;
uint32_t s_dmpResets = 0;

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

bool readRegs(uint8_t reg, uint8_t* rx, size_t len) { return transfer(&reg, 1, rx, len); }

int16_t be16(const uint8_t* b) { return (int16_t)((b[0] << 8) | b[1]); }
int32_t be32(const uint8_t* b) {
    return (int32_t)(((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3]);
}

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

/** n개 표본의 축별 평균과, 축별 최대-최소 중 가장 큰 값. 읽기 실패한 표본은 건너뛴다 */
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

/** DMP 메모리(뱅크 256바이트)에 쓴다. verify면 조각마다 다시 읽어 비교한다 */
DmpErr writeMem(uint8_t bank, uint8_t addr, const uint8_t* data, uint16_t size, bool verify) {
    uint8_t tx[1 + kMemChunk], rb[kMemChunk];
    tx[0] = kRegMemRw;
    for (uint16_t i = 0; i < size;) {
        int n = kMemChunk;
        if (i + n > size) n = size - i;
        if (n > 256 - addr) n = 256 - addr;
        memcpy(tx + 1, data + i, n);
        if (!writeReg(kRegBankSel, bank) || !writeReg(kRegMemStartAddr, addr) || !transfer(tx, 1 + n, nullptr, 0))
            return DmpErr::Bus;
        if (verify) {
            if (!writeReg(kRegBankSel, bank) || !writeReg(kRegMemStartAddr, addr) || !readRegs(kRegMemRw, rb, n))
                return DmpErr::Bus;
            if (memcmp(tx + 1, rb, n) != 0) return DmpErr::Verify;
        }
        i += n;
        addr = (uint8_t)(addr + n);
        if (addr == 0) bank++;
    }
    return DmpErr::Ok;
}
}  // namespace

bool mpuBegin(uint8_t addr, uint32_t hz, uint8_t* whoAmI) {
    s_addr = addr;
    s_hz = hz;
    uint8_t id = 0;
    if (!readRegs(kRegWhoAmI, &id, 1)) return false;
    if (whoAmI) *whoAmI = id;
    writeReg(kRegPwrMgmt1, 0x80);              // 리셋 (이전 부팅의 DMP·오프셋을 지운다)
    delay(100);
    return writeReg(kRegPwrMgmt1, 0x01)       // 깨우기, 클럭 = 자이로 X PLL
        && writeReg(kRegConfig, 0x05)         // 저역 필터 10Hz (수평계는 느려도 잡음이 적은 쪽)
        && writeReg(kRegAccelConfig, 0x00);   // ±2g
}

void mpuSetHz(uint32_t hz) { s_hz = hz; }

bool mpuReadAccel(AccelRaw& out) {
    uint8_t b[6];
    if (!readRegs(kRegAccelXout, b, 6)) return false;
    for (int i = 0; i < 3; i++) out.v[i] = be16(b + 2 * i);
    return true;
}

GyroCal mpuCalibrateGyro() {
    GyroCal r = {};
    const int16_t zero[3] = {0, 0, 0};
    writeReg(kRegConfig, 0x03);        // 저역 필터 42Hz (DMP와 같게)
    writeReg(kRegGyroConfig, 0x10);    // ±1000°/s — 오프셋 레지스터와 같은 단위
    writeGyroOffsets(zero);
    delay(100);                        // 자이로가 자리 잡게

    float best[3] = {0, 0, 0};
    int16_t bestRange = INT16_MAX;
    for (int t = 0; t < kGyroCalTries; t++) {
        float mean[3];
        int16_t range;
        r.tries = t + 1;
        if (!sampleGyro(kGyroCalSamples, mean, &range)) continue;
        if (range < bestRange) {
            bestRange = range;
            memcpy(best, mean, sizeof(best));
        }
        if (range <= kGyroCalMaxRangeLsb) {
            r.still = true;
            break;
        }
    }
    r.range = bestRange;
    for (int i = 0; i < 3; i++) r.offset[i] = (int16_t)lroundf(-best[i]);
    writeGyroOffsets(r.offset);

    float after[3];
    if (sampleGyro(kGyroCalSamples / 4, after, nullptr)) {
        for (int i = 0; i < 3; i++) {
            const int16_t a = (int16_t)lroundf(fabsf(after[i]));
            if (a > r.residual) r.residual = a;
        }
    }
    return r;
}

DmpErr mpuDmpBegin(uint8_t rateDiv) {
    // i2cdevlib MotionApps 2.0 dmpInitialize()와 같은 순서 (리셋은 mpuBegin에서 했다 — 자이로 오프셋을 지키려고 여기선 안 한다)
    bool ok = writeReg(kRegSlv0Addr, 0x7F) && writeReg(kRegUserCtrl, 0x00)   // 보조 I2C 마스터 끄기
              && writeReg(kRegSlv0Addr, 0x68) && writeReg(kRegUserCtrl, kI2cMstReset);
    delay(20);
    ok = ok && writeReg(kRegPwrMgmt1, 0x03)     // 클럭 = 자이로 Z PLL
         && writeReg(kRegIntEnable, 0x12)       // FIFO 넘침·DMP 인터럽트
         && writeReg(kRegSmplrtDiv, 4)          // 1kHz / (1+4) = 200Hz
         && writeReg(kRegConfig, 0x0B)          // 외부 동기 TEMP_OUT_L, 저역 필터 42Hz
         && writeReg(kRegGyroConfig, 0x18);     // ±2000°/s
    DmpErr err = ok ? writeMem(0, 0, kDmpImage, kDmpImageSize, true) : DmpErr::Bus;
    if (err == DmpErr::Ok) {
        const uint8_t rate[2] = {0x00, rateDiv};   // 뱅크 2, 0x16: FIFO 출력 분주
        err = writeMem(2, 0x16, rate, 2, true);
    }
    uint8_t otp = 0;
    if (err == DmpErr::Ok &&
        !(writeReg(kRegDmpCfg1, 0x03) && writeReg(kRegDmpCfg2, 0x00)   // DMP 시작 주소 0x0300
          && readRegs(kRegOtpBank, &otp, 1) && writeReg(kRegOtpBank, otp & ~0x01) &&
          writeReg(kRegUserCtrl, kFifoEn) && writeReg(kRegUserCtrl, kFifoEn | kDmpReset) &&
          writeReg(kRegUserCtrl, kFifoEn | kFifoReset) && writeReg(kRegUserCtrl, kDmpEn | kFifoEn | kFifoReset)))
        err = DmpErr::Bus;
    if (err != DmpErr::Ok) {   // 가속도만 읽는 설정으로 되돌린다
        writeReg(kRegUserCtrl, 0x00);
        writeReg(kRegPwrMgmt1, 0x01);
        writeReg(kRegConfig, 0x05);
    }
    return err;
}

int mpuDmpRead(float q[4]) {
    uint8_t c[2];
    if (!readRegs(kRegFifoCount, c, 2)) return -1;
    const uint16_t n = (uint16_t)((c[0] << 8) | c[1]);
    if (n >= kFifoBytes) {   // 넘쳤다 — 패킷 경계를 잃었으니 비운다
        writeReg(kRegUserCtrl, kDmpEn | kFifoEn | kFifoReset);
        s_dmpResets++;
        return 0;
    }
    const int packets = n / kPacketBytes;   // 쓰는 중인 패킷 조각은 다음에 읽는다
    uint8_t b[kPacketBytes];
    for (int k = 0; k < packets; k++)
        if (!readRegs(kRegFifoRw, b, kPacketBytes)) return -1;
    if (packets == 0) return 0;
    float v[4], n2 = 0;
    for (int i = 0; i < 4; i++) {
        v[i] = be32(b + 4 * i) / 1073741824.0f;   // 2^30 = 1.0
        n2 += v[i] * v[i];
    }
    if (n2 < 0.8f || n2 > 1.2f) {   // 크기가 1이 아니다 — 패킷 경계가 어긋났다
        writeReg(kRegUserCtrl, kDmpEn | kFifoEn | kFifoReset);
        s_dmpResets++;
        return 0;
    }
    const float inv = 1.0f / sqrtf(n2);
    for (int i = 0; i < 4; i++) q[i] = v[i] * inv;
    return packets;
}

uint32_t mpuDmpResets() { return s_dmpResets; }

}  // namespace tl
