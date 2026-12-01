// worynim@gmail.com
/**
 * @file bgm.cpp
 * @brief Desk_Runner 배경음악 — 곡 데이터와 시퀀서 (Arduino 의존 없음)
 */
#include "bgm.h"
#include "config.h"

namespace dr {

namespace {
// 음 높이 (Hz)
constexpr uint16_t R = 0;
constexpr uint16_t C3 = 131, F3 = 175, G3 = 196, A3 = 220;
constexpr uint16_t F4 = 349, G4 = 392, A4 = 440, B4 = 494;
constexpr uint16_t C5 = 523, D5 = 587, E5 = 659, F5 = 698, G5 = 784, A5 = 880, B5 = 988;
constexpr uint16_t C6 = 1047, D6 = 1175;

// 새로 지은 곡 — 한 줄이 한 마디(8분음표 8개)
const BgmNote kSong[] = {
    // A: 밝게 뛰어오르는 주제
    {C5, 1}, {E5, 1}, {G5, 1}, {C6, 1}, {G5, 1}, {E5, 1}, {G5, 2},
    {F5, 1}, {A5, 1}, {C6, 1}, {A5, 1}, {F5, 1}, {A5, 1}, {G5, 2},
    {E5, 1}, {G5, 1}, {A5, 1}, {G5, 1}, {E5, 1}, {D5, 1}, {C5, 2},
    {D5, 1}, {E5, 1}, {F5, 1}, {D5, 1}, {G5, 2}, {R, 2},
    // A': 끝을 높여 한 번 더
    {C5, 1}, {E5, 1}, {G5, 1}, {C6, 1}, {G5, 1}, {E5, 1}, {G5, 2},
    {F5, 1}, {A5, 1}, {C6, 1}, {D6, 1}, {C6, 1}, {A5, 1}, {G5, 2},
    {E5, 1}, {G5, 1}, {F5, 1}, {D5, 1}, {C5, 2}, {R, 2},
    {G4, 1}, {B4, 1}, {D5, 1}, {F5, 1}, {G5, 1}, {R, 1}, {G5, 2},
    // B: 아르페지오 (Am - F - G - C)
    {A4, 1}, {C5, 1}, {E5, 1}, {A5, 1}, {E5, 1}, {C5, 1}, {A4, 1}, {C5, 1},
    {F4, 1}, {A4, 1}, {C5, 1}, {F5, 1}, {C5, 1}, {A4, 1}, {F4, 1}, {A4, 1},
    {G4, 1}, {B4, 1}, {D5, 1}, {G5, 1}, {D5, 1}, {B4, 1}, {G4, 1}, {B4, 1},
    {C5, 1}, {E5, 1}, {G5, 1}, {C6, 1}, {G5, 1}, {E5, 1}, {C5, 2},
    // C: 마무리하고 처음으로
    {A5, 1}, {A5, 1}, {G5, 1}, {E5, 1}, {G5, 2}, {E5, 1}, {D5, 1},
    {C5, 1}, {D5, 1}, {E5, 1}, {G5, 1}, {A5, 2}, {G5, 2},
    {F5, 1}, {F5, 1}, {E5, 1}, {D5, 1}, {E5, 2}, {C5, 1}, {D5, 1},
    {G5, 1}, {A5, 1}, {B5, 1}, {C6, 2}, {R, 2}, {G5, 1},
};
constexpr int kSongLen = sizeof(kSong) / sizeof(kSong[0]);

// 화음 (아르페지오용 3음)
const uint16_t kChC[3] = {C5, E5, G5};
const uint16_t kChF[3] = {F4, A4, C5};
const uint16_t kChG[3] = {G4, B4, D5};
const uint16_t kChAm[3] = {A4, C5, E5};
struct Bar {
    const uint16_t* chord;
    uint16_t root;      ///< 베이스 근음 (3옥타브)
};
// 마디별 화음: C F C G | C F C G | Am F G C | Am C F G
const Bar kBars[] = {
    {kChC, C3}, {kChF, F3}, {kChC, C3}, {kChG, G3},
    {kChC, C3}, {kChF, F3}, {kChC, C3}, {kChG, G3},
    {kChAm, A3}, {kChF, F3}, {kChG, G3}, {kChC, C3},
    {kChAm, A3}, {kChC, C3}, {kChF, F3}, {kChG, G3},
};
constexpr int kBarCount = sizeof(kBars) / sizeof(kBars[0]);
// 베이스: 근음과 한 옥타브 위를 번갈아 (통통 튀는 8비트 베이스)
const uint8_t kBassOctave[8] = {0, 1, 0, 1, 0, 1, 0, 1};
// 드럼: 1·3박 킥, 2·4박 스네어, 엇박 하이햇
const Drum kDrums[8] = {Drum::Kick, Drum::Hat, Drum::Snare, Drum::Hat, Drum::Kick, Drum::Hat, Drum::Snare, Drum::Hat};
}  // namespace

const BgmNote* bgmSong() { return kSong; }
int bgmSongLength() { return kSongLen; }
int bgmBars() { return kBarCount; }

int bgmSongEighths() {
    int sum = 0;
    for (const auto& n : kSong) sum += n.eighths;
    return sum;
}

int bgmEighthMs(int32_t speedQ8) {
    if (speedQ8 <= kSpeedStart) return kBgmEighthMsSlow;
    if (speedQ8 >= kSpeedMax) return kBgmEighthMsFast;
    return kBgmEighthMsSlow -
           (int)((int64_t)(kBgmEighthMsSlow - kBgmEighthMsFast) * (speedQ8 - kSpeedStart) / (kSpeedMax - kSpeedStart));
}

const uint16_t* bgmChord(int bar) { return kBars[bar % kBarCount].chord; }

uint16_t arpPitch(const uint16_t* chord, uint32_t msIntoStep) { return chord[(msIntoStep / kArpMs) % 3]; }

void Bgm::start(uint32_t nowMs) {
    _playing = true;
    _eighth = 0;
    _noteIdx = 0;
    _noteAt = 0;
    _nextAt = nowMs;
}

bool Bgm::update(uint32_t nowMs, int eighthMs, MusicStep& out) {
    if (!_playing || (int32_t)(nowMs - _nextAt) < 0) return false;
    // 오래 멈췄다 돌아오면(1초 넘게 밀림) 몰아서 내지 않고 지금부터 다시 맞춘다
    if (nowMs - _nextAt > 1000) _nextAt = nowMs;
    _nextAt += (uint32_t)eighthMs;

    const int e = _eighth;
    const Bar& bar = kBars[e / 8];
    out.eighth = e;
    out.melodyHz = 0;
    out.melodyEighths = 0;
    if (e == _noteAt) {
        const BgmNote& n = kSong[_noteIdx];
        out.melodyHz = n.freq;
        out.melodyEighths = n.eighths;
        _noteAt += n.eighths;
        _noteIdx++;
    }
    out.bassHz = (uint16_t)(bar.root << kBassOctave[e % 8]);
    out.chord = bar.chord;
    out.drum = kDrums[e % 8];

    if (++_eighth >= bgmSongEighths()) {   // 한 바퀴 → 처음으로
        _eighth = 0;
        _noteIdx = 0;
        _noteAt = 0;
    }
    return true;
}

}  // namespace dr
