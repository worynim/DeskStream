// worynim@gmail.com
/**
 * @file mpu6050.h
 * @brief MPU-6050 가속도 읽기 (화면 1·2와 같은 HW I2C 버스)
 * @details 버스는 DeskStreamCore DisplayCore가 만든 I2C_NUM_0을 `i2c_master_get_bus_handle()`로 빌려 쓴다.
 *          장치 핸들은 읽을 때마다 붙였다 뗀다 — 화면 엔진이 버스 오류 때 버스를 지우고 다시 만드는데
 *          (`recoverBus()`), 남의 장치가 붙어 있으면 버스를 지우지 못하기 때문이다.
 *          화면 HW 전송과 겹치지 않게 `display.waitIdle()` 뒤에 부른다.
 */
#ifndef TILT_FLUID_MPU6050_H
#define TILT_FLUID_MPU6050_H

#include <stdint.h>

namespace tf {

struct AccelRaw {
    int16_t v[3];   ///< ax, ay, az (±2g, 16384 LSB/g)
};

/** 깨우고 ±2g·저역 필터 44Hz로 설정한다. 응답이 없으면 false. whoAmI에 0x75 값을 돌려준다 */
bool mpuBegin(uint8_t addr, uint32_t hz, uint8_t* whoAmI);
/** 이후 읽기에 쓸 SCL 속도 (장치별 속도라 화면 전송 속도와 상관없다) */
void mpuSetHz(uint32_t hz);
/** 가속도 6바이트를 읽는다. 실패하면 false */
bool mpuReadAccel(AccelRaw& out);

}  // namespace tf

#endif
