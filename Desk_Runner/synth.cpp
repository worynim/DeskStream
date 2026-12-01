// worynim@gmail.com
/**
 * @file synth.cpp
 * @brief Desk_Runner 칩튠 신디사이저 구현 (Arduino 의존 없음)
 */
#include "synth.h"

namespace dr {

uint16_t synthStep(uint32_t hz) { return (uint16_t)(((uint64_t)hz << 16) / kSampleRate); }

SYNTH_IRAM uint8_t Synth::render() {
    int32_t acc = 0;
    bool any = false;
    for (int i = 0; i < kVoices; i++) {
        Voice& v = _v[i];
        const uint8_t vol = v.vol;
        if (!vol) continue;
        any = true;
        const uint16_t ph = v.phase;
        const uint16_t next = (uint16_t)(ph + v.step);
        int32_t val;   // -32..31
        switch (v.wave) {
            case Wave::Pulse: val = ph < v.duty ? 31 : -32; break;
            case Wave::Triangle: val = ph < 0x8000 ? -32 + (ph >> 9) : 31 - ((ph - 0x8000) >> 9); break;
            case Wave::Saw: val = -32 + (ph >> 10); break;
            default:   // Noise: 위상이 한 바퀴 돌 때마다 새 값 → 음높이가 있는 노이즈 (하이햇·스네어)
                if (next < ph) {
                    const uint32_t x = _lfsr;
                    const uint32_t bit = ((x >> 31) ^ (x >> 24) ^ (x >> 6) ^ (x >> 9)) & 1;
                    _lfsr = (x << 1) | bit;
                    v.noise = (int8_t)((_lfsr & 63) - 32);
                }
                val = v.noise;
                break;
        }
        v.phase = next;
        acc += val * vol;   // 한 채널 최대 ±8160
    }
    // 기준값: 소리가 있으면 128, 없으면 0 (코일에 50% duty가 계속 걸리지 않게). 1샘플에 1씩 움직여 딸깍 소리를 줄인다
    if (any && _dc < 128) _dc++;
    else if (!any && _dc > 0) _dc--;
    int32_t s = _dc + (acc >> 6);   // 한 채널 최대 음량 = 거의 전 폭
    if (s < 0) s = 0;
    if (s > 255) s = 255;
    return (uint8_t)s;
}

void Synth::apply(int ch) {
    Env& e = _e[ch];
    int32_t vol = e.volQ8 >> 8;
    if (vol < 0) vol = 0;
    if (vol > 255) vol = 255;
    const uint8_t gain = ch == kSfxVoice ? kSfxGain : kMusicGain;
    _v[ch].vol = (uint8_t)((vol * gain) >> 8);
    int32_t step = e.stepQ8 >> 8;
    if (step < 0) step = 0;
    if (step > 0xFFFF) step = 0xFFFF;
    _v[ch].step = (uint16_t)step;
}

void Synth::noteOn(int ch, uint32_t hz, Wave w, uint8_t duty, uint16_t gateMs, uint8_t vol, uint16_t decayMs,
                   uint32_t slideToHz, uint16_t releaseMs) {
    Env& e = _e[ch];
    e.volQ8 = (int32_t)vol << 8;
    e.decayQ8 = decayMs ? e.volQ8 / decayMs : 0;
    e.stepQ8 = (int32_t)synthStep(hz) << 8;
    e.slideQ8 = (slideToHz && gateMs) ? (((int32_t)synthStep(slideToHz) << 8) - e.stepQ8) / gateMs : 0;
    e.gateMs = gateMs;
    e.releaseQ8 = releaseMs ? e.volQ8 / releaseMs + 1 : e.volQ8;
    _v[ch].wave = w;
    _v[ch].duty = (uint16_t)duty << 8;
    apply(ch);
}

void Synth::setPitch(int ch, uint32_t hz) {
    _e[ch].stepQ8 = (int32_t)synthStep(hz) << 8;
    apply(ch);
}

void Synth::silence(int ch) {
    _e[ch].volQ8 = 0;
    _e[ch].gateMs = 0;
    apply(ch);
}

void Synth::silenceAll() {
    for (int i = 0; i < kVoices; i++) silence(i);
    _sfx = nullptr;
}

void Synth::playSfx(const SfxNote* notes, uint8_t count) {
    if (!notes || !count) return;
    _sfx = notes;
    _sfxCount = count;
    _sfxIdx = 0;
    startSfxNote();
}

void Synth::startSfxNote() {
    const SfxNote& n = _sfx[_sfxIdx];
    _sfxInGap = false;
    _sfxLeftMs = n.durMs;
    if (n.freq) noteOn(kSfxVoice, n.freq, Wave::Pulse, 0x80, n.durMs, 255, 0, 0, 5);
    else silence(kSfxVoice);
}

void Synth::control(uint32_t nowMs) {
    if (!_started) { _started = true; _lastMs = nowMs; }
    int32_t dt = (int32_t)(nowMs - _lastMs);
    if (dt <= 0) return;
    if (dt > 100) dt = 100;
    _lastMs = nowMs;

    for (int ch = 0; ch < kVoices; ch++) {
        Env& e = _e[ch];
        if (e.volQ8 <= 0) continue;
        const int32_t inGate = e.gateMs < dt ? e.gateMs : dt;
        e.volQ8 -= e.decayQ8 * inGate + e.releaseQ8 * (dt - inGate);
        e.stepQ8 += e.slideQ8 * inGate;
        e.gateMs -= inGate;
        if (e.volQ8 < 0) e.volQ8 = 0;
        apply(ch);
    }

    // 효과음 멜로디 진행: 음 → 쉼 → 다음 음
    while (_sfx) {
        _sfxLeftMs -= dt;
        if (_sfxLeftMs > 0) break;
        dt = -_sfxLeftMs;   // 남은 시간은 다음 단계로 넘긴다
        const SfxNote& n = _sfx[_sfxIdx];
        if (!_sfxInGap && n.gapMs) {
            _sfxInGap = true;
            _sfxLeftMs = n.gapMs;
            continue;
        }
        if (++_sfxIdx < _sfxCount) startSfxNote();
        else _sfx = nullptr;
    }
}

}  // namespace dr
