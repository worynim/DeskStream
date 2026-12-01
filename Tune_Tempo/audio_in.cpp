// worynim@gmail.com
/**
 * @file audio_in.cpp
 * @brief GPIO 0 마이크 ADC continuous 입력 구현
 * @details ADC 설정은 Sound_Visualizer_4_OLEDs/AudioAnalyzer.cpp 와 같다 (ADC1 CH0, 12bit, 11dB).
 */
#include "audio_in.h"

#include <esp_adc/adc_continuous.h>
#include <esp_timer.h>

bool IRAM_ATTR AudioIn::onOverflow(adc_continuous_handle_t, const adc_continuous_evt_data_t*, void* user) {
    static_cast<AudioIn*>(user)->_ovf++;
    return false;
}

bool AudioIn::begin() {
    _fir.begin((float)TT_ADC_FS_HZ, TT_FIR_CUTOFF_HZ, TT_FIR_TAPS, TT_DECIM);

    adc_continuous_handle_cfg_t hcfg = {};
    hcfg.max_store_buf_size = TT_ADC_FRAME * 4 * 8;   // 프레임 8개(64ms) 여유
    hcfg.conv_frame_size = TT_ADC_FRAME * 4;
    adc_continuous_handle_t h = nullptr;
    if (adc_continuous_new_handle(&hcfg, &h) != ESP_OK) return false;
    _handle = h;

    adc_digi_pattern_config_t pat = {};
    pat.atten = ADC_ATTEN_DB_11;
    pat.channel = ADC_CHANNEL_0;
    pat.unit = ADC_UNIT_1;
    pat.bit_width = ADC_BITWIDTH_12;

    adc_continuous_config_t cfg = {};
    cfg.sample_freq_hz = TT_ADC_FS_HZ;
    cfg.conv_mode = ADC_CONV_SINGLE_UNIT_1;
    cfg.format = ADC_DIGI_OUTPUT_FORMAT_TYPE2;   // ESP32-C3 형식 (하위 12비트가 값)
    cfg.pattern_num = 1;
    cfg.adc_pattern = &pat;
    if (adc_continuous_config(h, &cfg) != ESP_OK) return false;

    adc_continuous_evt_cbs_t cbs = {};
    cbs.on_pool_ovf = onOverflow;
    adc_continuous_register_event_callbacks(h, &cbs, this);

    if (adc_continuous_start(h) != ESP_OK) return false;
    resetFsMeasure();
    _lastDataUs = esp_timer_get_time();
    return true;
}

void AudioIn::resetFsMeasure() {
    _fsStartUs = esp_timer_get_time();
    _fsSamples = 0;
}

float AudioIn::measuredAdcFs() const {
    int64_t el = esp_timer_get_time() - _fsStartUs;
    if (el < (int64_t)TT_FS_WARMUP_MS * 1000 || _fsSamples == 0) return _fsGood;
    return (float)((double)_fsSamples * 1e6 / (double)el);
}

float AudioIn::analysisFs() const {
    float m = measuredAdcFs();
    return m > 0 ? m / TT_DECIM : (float)TT_FS_HZ;
}

int AudioIn::poll() {
    if (!_handle) return 0;
    // DMA 풀이 넘쳐 샘플을 잃으면 "받은 샘플 수 / 시간"으로 잰 fs가 낮게 잡혀 음높이가 틀어진다
    // → 넘친 구간은 버리고 마지막으로 제대로 잰 값을 쓰며 다시 잰다
    const uint32_t ovf = _ovf;
    if (ovf != _ovfSeen) {
        _ovfSeen = ovf;
        resetFsMeasure();   // _fsGood은 넘치기 전 값 그대로
    }
    int produced = 0;
    for (;;) {
        uint32_t got = 0;
        esp_err_t e = adc_continuous_read((adc_continuous_handle_t)_handle, _raw, sizeof(_raw), &got, 0);
        if (e != ESP_OK || got == 0) break;
        int n = got / 4;
        const uint32_t* w = (const uint32_t*)_raw;
        for (int i = 0; i < n; i++) {
            uint16_t v = w[i] & 0x0FFF;
            if (v < _stats.minRaw) _stats.minRaw = v;
            if (v > _stats.maxRaw) _stats.maxRaw = v;
            if (v <= TT_CLIP_LOW || v >= TT_CLIP_HIGH) _stats.clipped++;
            _raw64Sum += v;
            // 느린 DC 추적: 시정수 1024샘플(32ms) → 약 5Hz 고역 통과라 50Hz 이상 음에는 영향 없음
            _dcQ8 += (((int32_t)v << 8) - _dcQ8) >> 10;
            _ac[i] = (int16_t)((int32_t)v - (_dcQ8 >> 8));
        }
        _stats.samples += n;
        _fsSamples += n;
        int m = _fir.process(_ac, n, _dec);
        for (int i = 0; i < m; i++) {
            _ring[_head] = _dec[i];
            _head = (_head + 1) & (kRing - 1);
        }
        _totalOut += m;
        produced += m;
    }
    const int64_t now = esp_timer_get_time();
    if (produced > 0) {
        _lastDataUs = now;
        // 넘침 없이 웜업을 지난 구간의 실측값을 기억해 둔다
        int64_t el = now - _fsStartUs;
        if (el >= (int64_t)TT_FS_WARMUP_MS * 1000 && _fsSamples > 0) _fsGood = (float)((double)_fsSamples * 1e6 / (double)el);
    } else if (now - _lastDataUs > 200000) {
        // 200ms 넘게 샘플이 없으면 ADC가 멈춘 것 → 다시 시작한다
        adc_continuous_handle_t h = (adc_continuous_handle_t)_handle;
        adc_continuous_stop(h);
        adc_continuous_flush_pool(h);
        adc_continuous_start(h);
        _restarts++;
        _lastDataUs = now;
        resetFsMeasure();
    }
    return produced;
}

void AudioIn::copyLatest(int16_t* dst, int n) const {
    if (n > kRing) n = kRing;
    int start = (_head - n) & (kRing - 1);
    for (int i = 0; i < n; i++) dst[i] = _ring[(start + i) & (kRing - 1)];
}

RawStats AudioIn::takeStats() {
    RawStats s = _stats;
    s.dc = s.samples ? (uint32_t)(_raw64Sum / s.samples) : 0;
    _stats = RawStats();
    _raw64Sum = 0;
    return s;
}
