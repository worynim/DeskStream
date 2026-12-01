// worynim@gmail.com
/**
 * @file metronome.cpp
 * @brief 메트로놈 박 시각·탭 템포 구현
 */
#include "metronome.h"

namespace tt {

static const char* const kMeterNames[(int)Meter::Count] = {"2/4", "3/4", "4/4", "6/8", "--"};
static const int kBeats[(int)Meter::Count] = {2, 3, 4, 6, 1};

const char* meterName(Meter m) { return kMeterNames[(int)m < (int)Meter::Count ? (int)m : 2]; }
int beatsPerBar(Meter m) { return kBeats[(int)m < (int)Meter::Count ? (int)m : 2]; }
Meter nextMeter(Meter m) {
    int i = (int)m + 1;
    return (Meter)(i >= (int)Meter::Count ? 0 : i);
}

void Metronome::setBpm(int bpm) {
    if (bpm < kMinBpm) bpm = kMinBpm;
    if (bpm > kMaxBpm) bpm = kMaxBpm;
    if (bpm == _bpm) return;
    if (_running) {
        // 이미 잡힌 다음 박은 그대로 두고, 그 박부터 새 간격으로 센다
        _baseUs = next().atUs;
        _k = 0;
    }
    _bpm = bpm;
}

void Metronome::start(int64_t nowUs) {
    _running = true;
    _baseUs = nowUs;
    _k = 0;
    _barPos = 0;
    _lastIndex = -1;
}

Accent Metronome::accentOf(int index) const {
    if (_meter == Meter::None) return Accent::Normal;
    if (index == 0) return Accent::Strong;
    if (_meter == Meter::M6_8 && index == 3) return Accent::Medium;
    return Accent::Normal;
}

Beat Metronome::next() const {
    Beat b;
    b.atUs = _baseUs + _k * intervalUs();
    b.index = _barPos;
    b.accent = accentOf(_barPos);
    return b;
}

Beat Metronome::advance() {
    Beat b = next();
    _lastIndex = b.index;
    _k++;
    _barPos++;
    if (_barPos >= beatsPerBar(_meter)) _barPos = 0;
    return b;
}

float Metronome::phase(int64_t nowUs) const {
    if (!_running || _lastIndex < 0) return 0.0f;
    int64_t last = _baseUs + (_k - 1) * intervalUs();
    float p = (float)(nowUs - last) / (float)intervalUs();
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    return p;
}

int TapTempo::tap(int64_t nowUs) {
    if (_n > 0 && nowUs - _t[(_n - 1) % 5] > 2000000LL) _n = 0;
    if (_n < 5) {
        _t[_n++] = nowUs;
    } else {
        for (int i = 0; i < 4; i++) _t[i] = _t[i + 1];
        _t[4] = nowUs;
    }
    if (_n < 2) return 0;
    int64_t span = _t[_n - 1] - _t[0];
    int64_t avg = span / (_n - 1);
    if (avg <= 0) return 0;
    int bpm = (int)((60000000LL + avg / 2) / avg);
    if (bpm < Metronome::kMinBpm) bpm = Metronome::kMinBpm;
    if (bpm > Metronome::kMaxBpm) bpm = Metronome::kMaxBpm;
    return bpm;
}

const char* tempoName(int bpm) {
    if (bpm < 60) return "Largo";
    if (bpm < 76) return "Adagio";
    if (bpm < 108) return "Andante";
    if (bpm < 120) return "Moderato";
    if (bpm < 168) return "Allegro";
    return "Presto";
}

}  // namespace tt
