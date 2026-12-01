// worynim@gmail.com
/**
 * @file fir_decimator.h
 * @brief 저역 통과 FIR + 정수배 솎아내기 (Arduino 의존 없음)
 * @details ADC를 32kHz로 받아 16kHz로 줄이면서 튜너에 필요 없는 고역 잡음을 걸러 낸다.
 *          계수는 해밍 창 sinc, Q15 정수. 블록 경계를 넘는 이력을 내부에 보관한다.
 */
#pragma once
#include <stdint.h>

namespace tt {

class FirDecimator {
public:
    static const int kMaxTaps = 96;

    /**
     * @param inFs 입력 샘플링 속도(Hz), @param cutoffHz 차단 주파수(-6dB),
     * @param taps 탭 수(홀수 권장, 최대 kMaxTaps), @param factor 솎아내기 배수(1 이상)
     */
    void begin(float inFs, float cutoffHz, int taps, int factor);

    /** @brief in[n]을 넣고 out에 최대 n/factor+1개를 쓴다. 쓴 개수를 돌려준다. */
    int process(const int16_t* in, int n, int16_t* out);

    void reset();
    int taps() const { return _taps; }
    int factor() const { return _factor; }

private:
    int16_t _coef[kMaxTaps];
    int16_t _hist[kMaxTaps];  ///< 원형 버퍼
    int _taps = 0;
    int _factor = 1;
    int _pos = 0;    ///< 다음에 쓸 _hist 위치
    int _phase = 0;  ///< 솎아내기 위상
};

}  // namespace tt
