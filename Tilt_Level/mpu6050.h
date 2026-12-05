// worynim@gmail.com
/**
 * @file mpu6050.h
 * @brief MPU-6050 가속도 읽기 + DMP(칩 안 자세 계산) (화면 1·2와 같은 HW I2C 버스)
 * @details 버스는 DeskStreamCore DisplayCore가 만든 I2C_NUM_0을 `i2c_master_get_bus_handle()`로 빌려 쓴다.
 *          장치 핸들은 읽을 때마다 붙였다 뗀다 — 화면 엔진이 버스 오류 때 버스를 지우고 다시 만드는데
 *          (`recoverBus()`), 남의 장치가 붙어 있으면 버스를 지우지 못하기 때문이다.
 *          화면 HW 전송과 겹치지 않게 `display.waitIdle()` 뒤에 부른다.
 *
 *          시작 순서: mpuBegin(리셋·깨우기) → mpuCalibrateGyro(가만히 1초) → mpuDmpBegin(DMP 펌웨어 올리기).
 *          DMP 부분은 i2cdevlib MotionApps 2.0의 dmpInitialize()를 이 버스 함수 위로 옮긴 것이다 (dmp_image.h).
 */
#ifndef TILT_LEVEL_MPU6050_H
#define TILT_LEVEL_MPU6050_H

#include <stdint.h>

namespace tl {

struct AccelRaw {
    int16_t v[3];   ///< ax, ay, az (±2g, 16384 LSB/g)
};

/**
 * 리셋하고 깨워 ±2g·저역 필터 10Hz로 설정한다. 응답이 없으면 false. whoAmI에 0x75 값을 돌려준다.
 * ESP32를 리셋해도 IMU는 리셋되지 않는다 — 이전 부팅에서 켠 DMP가 돌고 있을 수 있어 먼저 리셋한다.
 */
bool mpuBegin(uint8_t addr, uint32_t hz, uint8_t* whoAmI);
/** 이후 읽기에 쓸 SCL 속도 (장치별 속도라 화면 전송 속도와 상관없다) */
void mpuSetHz(uint32_t hz);
/** 가속도 6바이트를 읽는다. 실패하면 false */
bool mpuReadAccel(AccelRaw& out);

struct GyroCal {
    int16_t offset[3];   ///< 자이로 오프셋 레지스터에 쓴 값 (±1000°/s 단위 LSB)
    int16_t range;       ///< 고른 시도의 축별 최대-최소 중 가장 큰 값 (LSB, 흔들림 정도)
    int16_t residual;    ///< 오프셋을 쓴 뒤 다시 잰 평균 중 가장 큰 절댓값 (LSB, 0에 가까워야 한다)
    uint8_t tries;       ///< 시도 횟수
    bool still;          ///< 가만히 있는 동안 쟀는가 (false면 가장 덜 흔들린 시도를 썼다)
};
/** 자이로 바이어스를 재서 오프셋 레지스터에 쓴다 (가만히 둔 채 약 1초씩, 흔들리면 다시). 블로킹 */
GyroCal mpuCalibrateGyro();

enum class DmpErr : uint8_t { Ok = 0, Bus = 1, Verify = 2 };
/**
 * DMP 펌웨어를 올리고(쓴 뒤 다시 읽어 확인) 설정한 뒤 켠다. rateDiv: 출력 = 200Hz / (1 + rateDiv).
 * 실패하면 DMP를 끄고 가속도 읽기 설정(저역 필터 10Hz)으로 돌려 둔다.
 */
DmpErr mpuDmpBegin(uint8_t rateDiv);
/**
 * FIFO에 쌓인 DMP 패킷을 모두 읽고 마지막 쿼터니언(w,x,y,z, 크기 1)을 q에 넣는다.
 * 돌려주는 값: 읽은 패킷 수 (0 = 새 패킷 없음, -1 = 읽기 실패). 넘쳤거나 어긋났으면 FIFO를 비우고 0.
 */
int mpuDmpRead(float q[4]);
/** FIFO가 넘쳤거나 어긋나 비운 횟수 */
uint32_t mpuDmpResets();

}  // namespace tl

#endif
