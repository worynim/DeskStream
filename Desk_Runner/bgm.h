// worynim@gmail.com
/**
 * @file bgm.h
 * @brief Desk_Runner 배경음악 — 곡 데이터와 4성부(멜로디·베이스·화음 아르페지오·드럼) 시퀀서
 * @details 곡은 새로 지은 16마디 장조 루프(8분음표 128개)다. update()가 8분음표마다 한 번
 *          "이번 박에 낼 것"(MusicStep)을 알려 주면 .ino가 신디사이저 채널 0~3에 음을 건다.
 *          효과음은 따로 채널 4를 쓰므로 음악은 끊기지 않는다.
 *          Arduino에 의존하지 않는다 — 호스트 테스트: test/test_bgm.cpp
 */
#ifndef DESK_RUNNER_BGM_H
#define DESK_RUNNER_BGM_H

#include <stdint.h>

namespace dr {

struct BgmNote {
    uint16_t freq;      ///< Hz, 0 = 쉼표
    uint8_t eighths;    ///< 길이 (8분음표 개수)
};

enum class Drum : uint8_t { None, Kick, Snare, Hat };

/** 8분음표 한 박에 낼 것 */
struct MusicStep {
    int eighth;             ///< 곡 안의 위치 (0..bgmSongEighths()-1)
    uint16_t melodyHz;      ///< 새로 시작하는 멜로디 음 (0이면 이번 박엔 없음 — 이어지는 중이거나 쉼표)
    uint8_t melodyEighths;  ///< 그 음의 길이
    uint16_t bassHz;
    const uint16_t* chord;  ///< 이번 마디 화음 3음 (아르페지오용)
    Drum drum;
};

constexpr int kBgmEighthMsSlow = 200;   ///< 150 BPM (시작 속도)
constexpr int kBgmEighthMsFast = 162;   ///< 약 185 BPM (최고 속도 7.0px/틱)
constexpr int kArpMs = 40;              ///< 아르페지오가 화음 음을 바꾸는 간격

const BgmNote* bgmSong();               ///< 멜로디
int bgmSongLength();                    ///< 멜로디 음 개수
int bgmSongEighths();                   ///< 곡 전체 길이 (8분음표)
int bgmBars();

/** 게임 속도(Q8 px/틱)에 맞춘 8분음표 길이(ms) — 빨라질수록 템포도 빨라진다 */
int bgmEighthMs(int32_t speedQ8);

/** 마디 bar의 화음 3음 (멜로디보다 한 옥타브 아래쪽 5옥타브) */
const uint16_t* bgmChord(int bar);
/** 박이 시작된 뒤 ms가 지났을 때 아르페지오가 낼 음 */
uint16_t arpPitch(const uint16_t* chord, uint32_t msIntoStep);

class Bgm {
public:
    /** 처음부터 재생 시작 */
    void start(uint32_t nowMs);
    void stop() { _playing = false; }
    bool playing() const { return _playing; }

    /** 8분음표 한 박이 시작될 때마다 true와 그 박의 내용 */
    bool update(uint32_t nowMs, int eighthMs, MusicStep& out);

private:
    bool _playing = false;
    int _eighth = 0;        ///< 다음 박 위치
    int _noteIdx = 0;       ///< 다음 멜로디 음 번호
    int _noteAt = 0;        ///< 그 음이 시작하는 박
    uint32_t _nextAt = 0;
};

}  // namespace dr

#endif
