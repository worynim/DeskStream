// worynim@gmail.com
/**
 * @file pitch_yin.h
 * @brief YIN 음높이 검출 (Arduino 의존 없음, 호스트 테스트 가능)
 * @details 차분 함수 d(τ) → 누적 평균 정규화 d'(τ) → 문턱값 아래 첫 극소 → 포물선 보간.
 *          입력은 DC를 뺀 int16 샘플. 계산은 uint32 누적이며, 넘칠 만큼 큰 신호는 미리 시프트한다.
 */
#pragma once
#include <stdint.h>

namespace tt {

struct YinConfig {
    int windowSize = 1344;     ///< 분석 창 길이 (샘플). 16kHz에서 적분 1024 + 최대 τ 320(50Hz)
    float minFreqHz = 50.0f;   ///< 최저 검출 주파수 → 최대 τ
    float maxFreqHz = 1300.0f; ///< 최고 검출 주파수 → 최소 τ
    float threshold = 0.15f;   ///< d'(τ) 문턱값 (작을수록 엄격)
};

struct YinResult {
    bool voiced = false;   ///< 주기 신호로 판단했는가
    float freqHz = 0.0f;   ///< 추정 주파수 (voiced일 때만 의미)
    float tau = 0.0f;      ///< 보간된 주기 (샘플)
    float aperiodicity = 1.0f; ///< 고른 τ의 d'(τ) (0 = 완전 주기, 1 이상 = 잡음)
};

class Yin {
public:
    /** 작업 버퍼 2개(각 (최대 τ 512 + 2) × float ≈ 2KB)를 new로 잡는다. */
    explicit Yin(const YinConfig& cfg = YinConfig());
    ~Yin();

    /** @brief x[0..windowSize-1]에서 음높이를 구한다. fs = 실제 샘플링 속도(Hz). */
    YinResult detect(const int16_t* x, float fs);

    int maxTau(float fs) const;
    int minTau(float fs) const;
    const YinConfig& config() const { return _cfg; }

private:
    YinConfig _cfg;
    float* _dprime;  ///< 누적 평균 정규화 d'(τ)
    float* _d;       ///< 차분 함수 d(τ)
    int16_t* _scaled; ///< 큰 신호일 때 시프트한 입력 사본
    Yin(const Yin&) = delete;
    Yin& operator=(const Yin&) = delete;
};

}  // namespace tt
