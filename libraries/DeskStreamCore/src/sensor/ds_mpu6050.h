// worynim@gmail.com
/**
 * @file ds_mpu6050.h
 * @brief MPU-6050 공용 드라이버 (화면 1·2와 같은 HW I2C 버스)
 * @details 장치는 DisplayCore의 I2CPlatform에 **한 번** 등록해 두고(addExtraDevice) 계속 쓴다.
 *          화면 엔진이 버스 오류로 버스를 다시 만들면(recoverBus) 장치도 함께 다시 붙는다.
 *          화면 HW 전송과 겹치지 않게 `display.waitIdle()` 뒤 메인 태스크에서 부른다.
 *
 *          사용 예:
 *          @code
 *          ds::Mpu6050 mpu;
 *          if (mpu.begin(display.bus(), 0x68, 400000, &who)) {
 *              mpu.writeReg(ds::Mpu6050::kRegConfig, 0x03);        // 저역 필터 42Hz
 *              mpu.writeReg(ds::Mpu6050::kRegAccelConfig, 0x00);   // ±2g
 *          }
 *          int16_t a[3];
 *          display.waitIdle();
 *          mpu.readAccel(a);
 *          @endcode
 *          DMP 부분은 i2cdevlib MotionApps 2.0의 dmpInitialize()를 이 버스 함수 위로 옮긴 것이다.
 */
#ifndef DS_MPU6050_H
#define DS_MPU6050_H

#include <stddef.h>
#include <stdint.h>

namespace ds {

class I2CPlatform;

class Mpu6050 {
public:
    // 레지스터 (앱이 범위·필터를 직접 정할 때 쓴다)
    static constexpr uint8_t kRegSmplrtDiv = 0x19;
    static constexpr uint8_t kRegConfig = 0x1A;        ///< 저역 필터 (0x03 = 42Hz, 0x05 = 10Hz)
    static constexpr uint8_t kRegGyroConfig = 0x1B;    ///< 0x10 = ±1000°/s
    static constexpr uint8_t kRegAccelConfig = 0x1C;   ///< 0x00 = ±2g, 0x08 = ±4g
    static constexpr uint8_t kRegUserCtrl = 0x6A;
    static constexpr uint8_t kRegPwrMgmt1 = 0x6B;

    /**
     * @brief 장치를 버스에 등록하고 WHO_AM_I를 읽은 뒤 깨운다 (클럭 = 자이로 X PLL)
     * @param reset true면 먼저 리셋한다 — ESP32를 리셋해도 IMU는 리셋되지 않아 이전 부팅의 DMP·오프셋이 남아 있을 수 있다
     * @param whoAmI 0x75 값 (MPU-6050 = 0x68, 호환 칩은 0x70 등)
     * @return 응답이 없으면 false
     */
    bool begin(I2CPlatform& bus, uint8_t addr, uint32_t hz, uint8_t* whoAmI = nullptr, bool reset = true);

    bool writeReg(uint8_t reg, uint8_t val);
    bool readRegs(uint8_t reg, uint8_t* rx, size_t len);

    /** 가속도 6바이트 (단위는 kRegAccelConfig 범위를 따른다) */
    bool readAccel(int16_t a[3]);
    /** 자이로 6바이트 */
    bool readGyro(int16_t g[3]);
    /** 가속도+온도+자이로 14바이트를 한 번에 읽는다 */
    bool readAccelGyro(int16_t a[3], int16_t g[3]);

    struct GyroCalConfig {
        int samples = 100;             ///< 시도마다 표본 수
        uint32_t intervalMs = 10;      ///< 표본 간격
        int maxRangeLsb = 100;         ///< 축별 최대-최소가 이보다 크면 흔들렸다 — 다시 잰다
        int tries = 3;                 ///< 다 흔들리면 가장 덜 흔들린 시도를 쓴다
        bool measureResidual = false;  ///< 오프셋을 쓴 뒤 samples/4개를 다시 재 residual을 채운다
    };
    struct GyroCal {
        int16_t offset[3];   ///< 자이로 오프셋 레지스터에 쓴 값 (±1000°/s 단위 LSB)
        int16_t range;       ///< 고른 시도의 축별 최대-최소 중 가장 큰 값 (LSB, 흔들림 정도)
        int16_t residual;    ///< measureResidual일 때: 다시 잰 평균 중 가장 큰 절댓값 (0에 가까워야 한다)
        uint8_t tries;       ///< 시도 횟수
        bool still;          ///< 가만히 있는 동안 쟀는가 (false면 가장 덜 흔들린 시도를 썼다)
    };
    /**
     * @brief 자이로 바이어스를 재서 오프셋 레지스터에 쓴다 (가만히 둔 채, 흔들리면 다시). 블로킹
     * @details 재기 전에 저역 필터 42Hz, 자이로 ±1000°/s(오프셋 레지스터와 같은 단위)로 맞춘다.
     */
    GyroCal calibrateGyro(const GyroCalConfig& cfg);
    GyroCal calibrateGyro() { return calibrateGyro(GyroCalConfig{}); }   ///< 기본값 (100표본·10ms·100 LSB·3번)

    enum class DmpErr : uint8_t { Ok = 0, Bus = 1, Verify = 2 };
    /**
     * @brief DMP 펌웨어를 올리고(쓴 뒤 다시 읽어 확인) 설정한 뒤 켠다. 출력 = 200Hz / (1 + rateDiv)
     * @details 리셋은 begin()에서 한다 — 자이로 오프셋을 지키려고 여기선 하지 않는다.
     *          실패하면 DMP를 끄고 fallbackConfig(저역 필터 값)로 돌려 둔다.
     */
    DmpErr dmpBegin(const uint8_t* image, uint16_t imageSize, uint8_t rateDiv, uint8_t fallbackConfig);
    /**
     * FIFO에 쌓인 DMP 패킷을 모두 읽고 마지막 쿼터니언(w,x,y,z, 크기 1)을 q에 넣는다.
     * 돌려주는 값: 읽은 패킷 수 (0 = 새 패킷 없음, -1 = 읽기 실패). 넘쳤거나 어긋났으면 FIFO를 비우고 0.
     */
    int dmpRead(float q[4]);
    /** FIFO가 넘쳤거나 어긋나 비운 횟수 */
    uint32_t dmpResets() const { return _dmpResets; }

private:
    bool transfer(const uint8_t* tx, size_t txLen, uint8_t* rx, size_t rxLen);
    bool writeGyroOffsets(const int16_t off[3]);
    bool sampleGyro(int n, uint32_t intervalMs, float mean[3], int16_t* range);
    DmpErr writeMem(uint8_t bank, uint8_t addr, const uint8_t* data, uint16_t size, bool verify);

    I2CPlatform* _bus = nullptr;
    int _dev = -1;
    uint32_t _dmpResets = 0;
};

}  // namespace ds

#endif
