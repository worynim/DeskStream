// worynim@gmail.com
/**
 * @file metronome.h
 * @brief 메트로놈 박 시각 계산과 탭 템포 (Arduino 의존 없음)
 * @details 박 시각은 기준 시각 + k × 간격으로 계산해 누적 오차가 없다 (설계서 §6).
 *          BPM을 바꾸면 이미 잡힌 다음 박을 새 기준으로 삼는다.
 */
#pragma once
#include <stdint.h>

namespace tt {

enum class Meter : uint8_t { M2_4 = 0, M3_4, M4_4, M6_8, None, Count };

const char* meterName(Meter m);
int beatsPerBar(Meter m);
Meter nextMeter(Meter m);

enum class Accent : uint8_t { Normal = 0, Medium, Strong };

struct Beat {
    int64_t atUs = 0;    ///< 이 박의 시각
    int index = 0;       ///< 마디 안 박 번호 (0부터)
    Accent accent = Accent::Normal;
};

class Metronome {
public:
    static const int kMinBpm = 30;
    static const int kMaxBpm = 250;

    void setBpm(int bpm);
    int bpm() const { return _bpm; }
    void setMeter(Meter m) { _meter = m; }
    Meter meter() const { return _meter; }

    /** @brief nowUs에 첫 박(강박)을 울리도록 시작한다 */
    void start(int64_t nowUs);
    void stop() { _running = false; }
    bool running() const { return _running; }

    /** @brief 다음에 울릴 박 (running일 때만 의미) */
    Beat next() const;
    /** @brief 다음 박을 울렸다고 보고 그다음 박으로 넘어간다. 울린 박을 돌려준다. */
    Beat advance();

    int64_t intervalUs() const { return 60000000LL / _bpm; }
    /** @brief 직전 박부터 지난 비율 0~1 (화면 진자용) */
    float phase(int64_t nowUs) const;
    /** @brief 마지막으로 울린 박 번호 (-1 = 아직 없음) */
    int lastIndex() const { return _lastIndex; }

private:
    Accent accentOf(int index) const;

    int _bpm = 120;
    Meter _meter = Meter::M4_4;
    bool _running = false;
    int64_t _baseUs = 0;   ///< 기준 시각 (BPM을 바꿀 때마다 다시 잡는다)
    int64_t _k = 0;        ///< 기준 이후 몇 번째 박이 다음인가
    int _barPos = 0;       ///< 다음 박의 마디 안 번호
    int _lastIndex = -1;
};

/** 탭 템포: 탭 간격 평균(최근 4개)으로 BPM. 2초 넘게 쉬면 새로 시작한다. */
class TapTempo {
public:
    /** @return 계산된 BPM (탭이 2번 미만이면 0) */
    int tap(int64_t nowUs);
    void reset() { _n = 0; }
    int taps() const { return _n; }

private:
    int64_t _t[5] = {0, 0, 0, 0, 0};
    int _n = 0;
};

const char* tempoName(int bpm);

}  // namespace tt
