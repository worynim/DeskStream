// worynim@gmail.com
/**
 * @file audio_in.h
 * @brief GPIO 0 마이크 입력: ADC continuous(DMA) 32kHz → FIR → 16kHz 링 버퍼, 원시 통계·fs 실측
 * @details 나중에 DeskStreamCore `ds::MicInput`으로 옮길 후보 (설계서 §8).
 */
#pragma once
#include <Arduino.h>
#include <esp_adc/adc_continuous.h>

#include "config.h"
#include "fir_decimator.h"

struct RawStats {
    uint16_t minRaw = 4095;
    uint16_t maxRaw = 0;
    uint32_t dc = 0;        ///< 원시 평균 (0~4095)
    uint32_t clipped = 0;   ///< 클리핑 샘플 수
    uint32_t samples = 0;
};

class AudioIn {
public:
    bool begin();
    /** @brief DMA에 쌓인 것을 모두 읽어 링 버퍼에 넣는다. 새 16kHz 샘플 수를 돌려준다. */
    int poll();

    /** @brief 최근 n개(16kHz)를 시간 순서대로 dst에 복사 (n ≤ 링 크기) */
    void copyLatest(int16_t* dst, int n) const;

    /** @brief 지난 호출 이후 원시 통계를 꺼내고 초기화 */
    RawStats takeStats();

    /** @brief 실측 분석 속도(Hz, 16kHz 근처). 웜업 전이면 명목값 */
    float analysisFs() const;
    float measuredAdcFs() const;   ///< 실측 ADC 속도 (웜업 전 0)
    void resetFsMeasure();

    uint32_t overflows() const { return _ovf; }
    uint32_t totalOut() const { return _totalOut; }

private:
    static bool IRAM_ATTR onOverflow(adc_continuous_handle_t handle, const adc_continuous_evt_data_t* edata,
                                     void* user);

    static const int kRing = 4096;  // 16kHz 약 256ms
    int16_t _ring[kRing];
    int _head = 0;           ///< 다음에 쓸 위치
    uint32_t _totalOut = 0;

    tt::FirDecimator _fir;
    void* _handle = nullptr;
    uint8_t _raw[TT_ADC_FRAME * 4];
    int16_t _ac[TT_ADC_FRAME];
    int16_t _dec[TT_ADC_FRAME];
    int32_t _dcQ8 = 2048 << 8;   ///< 느린 DC 추적 (Q8)

    RawStats _stats;
    uint64_t _raw64Sum = 0;

    volatile uint32_t _ovf = 0;
    uint32_t _ovfSeen = 0;        ///< 지난 poll까지 본 넘침 횟수
    int64_t _fsStartUs = 0;
    uint64_t _fsSamples = 0;
    float _fsGood = 0.0f;         ///< 넘침 없이 잰 마지막 실측값
    int64_t _lastDataUs = 0;      ///< 마지막으로 샘플을 받은 시각
    uint32_t _restarts = 0;
public:
    uint32_t restarts() const { return _restarts; }
};
