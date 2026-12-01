// worynim@gmail.com
/**
 * @file test_bgm.cpp
 * @brief 배경음악 시퀀서 — 곡 길이·템포·박자, 성부(멜로디·베이스·화음·드럼) 배치
 * @details 빌드·실행: bash test/run_all.sh
 */
#include <cstdio>
#include "../bgm.h"
#include "../config.h"

using namespace dr;

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

static bool inChord(const uint16_t* ch, uint16_t hz) {
    for (int i = 0; i < 3; i++) {
        // 옥타브가 달라도 같은 음으로 본다
        for (uint32_t f = ch[i]; f >= 100; f /= 2) if (f == hz || f + 1 == hz || f == hz + 1) return true;
        for (uint32_t f = ch[i]; f <= 2000; f *= 2) if (f == hz || f + 1 == hz || f == hz + 1) return true;
    }
    return false;
}

int main() {
    printf("test_bgm\n");
    const int eighths = bgmSongEighths();
    printf("  info  멜로디 %d음, 8분음표 %d개(%d마디), 시작 템포 한 바퀴 %.1f초\n", bgmSongLength(), eighths, eighths / 8,
           eighths * kBgmEighthMsSlow / 1000.0);
    CHECK(eighths == bgmBars() * 8 && eighths >= 64 && eighths <= 128, "곡 길이 %d = 마디 %d × 8", eighths, bgmBars());
    int pos = 0;
    bool barOk = true, rangeOk = true;
    for (int i = 0; i < bgmSongLength(); i++) {
        const BgmNote& n = bgmSong()[i];
        if (pos % 8 + n.eighths > 8) barOk = false;
        if (n.eighths == 0 || (n.freq && (n.freq < 300 || n.freq > 2000))) rangeOk = false;
        pos += n.eighths;
    }
    CHECK(barOk, "멜로디 음이 마디 경계를 넘지 않는다");
    CHECK(rangeOk, "멜로디 음높이·길이가 범위 안");

    CHECK(bgmEighthMs(kSpeedStart) == kBgmEighthMsSlow && bgmEighthMs(kSpeedMax) == kBgmEighthMsFast, "템포 범위");
    CHECK(bgmEighthMs((kSpeedStart + kSpeedMax) / 2) < kBgmEighthMsSlow, "속도가 오르면 템포도 빨라진다");
    const int bpmSlow = 60000 / (kBgmEighthMsSlow * 2), bpmFast = 60000 / (kBgmEighthMsFast * 2);
    CHECK(bpmSlow >= 150 && bpmFast >= 183 && bpmFast <= 187, "BPM %d~%d (150~185)", bpmSlow, bpmFast);

    // 한 바퀴: 8분음표마다 정확히 한 박, 멜로디는 곡 데이터대로, 성부 배치 확인
    {
        Bgm b;
        b.start(1000);
        MusicStep st;
        int steps = 0, melodyNotes = 0, kicks = 0, snares = 0, hats = 0;
        bool timingOk = true, bassOk = true, melodyOk = true, drumOk = true;
        uint32_t expect = 1000;
        int noteIdx = 0;
        for (uint32_t now = 1000; now < 1000 + (uint32_t)eighths * 200; now += 20) {
            if (!b.update(now, 200, st)) continue;
            if (now != expect || st.eighth != steps) timingOk = false;
            expect += 200;
            steps++;
            if (st.melodyEighths) {
                const BgmNote& n = bgmSong()[noteIdx++];
                if (st.melodyHz != n.freq || st.melodyEighths != n.eighths) melodyOk = false;
                if (st.melodyHz) melodyNotes++;
            }
            if (!inChord(st.chord, st.bassHz)) bassOk = false;
            const int p = st.eighth % 8;
            kicks += st.drum == Drum::Kick;
            snares += st.drum == Drum::Snare;
            hats += st.drum == Drum::Hat;
            if ((p == 0 && st.drum != Drum::Kick) || (p % 2 == 1 && st.drum != Drum::Hat)) drumOk = false;
        }
        CHECK(steps == eighths && timingOk, "한 바퀴 %d박이 모두 제 시각에 (기대 %d)", steps, eighths);
        CHECK(melodyOk && noteIdx == bgmSongLength(), "멜로디가 곡 데이터 순서대로 (%d음)", noteIdx);
        CHECK(bassOk, "베이스는 그 마디 화음의 음");
        CHECK(drumOk && kicks == eighths / 4 && snares == eighths / 4 && hats == eighths / 2,
              "드럼: 킥 %d, 스네어 %d, 하이햇 %d", kicks, snares, hats);
        if (b.update(1000 + (uint32_t)eighths * 200, 200, st)) {
            CHECK(st.eighth == 0 && st.melodyHz == bgmSong()[0].freq, "한 바퀴 뒤 처음으로 돌아간다");
        } else {
            CHECK(false, "한 바퀴 뒤 다음 박이 와야 한다");
        }
    }
    // 멜로디 음은 그 마디 화음과 대체로 어울린다 (강박 음은 화음 음)
    {
        int strong = 0, fit = 0, e = 0;
        for (int i = 0; i < bgmSongLength(); i++) {
            const BgmNote& n = bgmSong()[i];
            if (n.freq && e % 4 == 0) {
                strong++;
                fit += inChord(bgmChord(e / 8), n.freq);
            }
            e += n.eighths;
        }
        CHECK(fit * 100 >= strong * 70, "강박 멜로디 음 %d개 중 %d개가 화음 음 (70%% 이상)", strong, fit);
    }
    // 아르페지오는 kArpMs마다 화음 3음을 돈다
    {
        const uint16_t* ch = bgmChord(0);
        CHECK(arpPitch(ch, 0) == ch[0] && arpPitch(ch, kArpMs) == ch[1] && arpPitch(ch, 2 * kArpMs) == ch[2] &&
                  arpPitch(ch, 3 * kArpMs) == ch[0],
              "아르페지오 순서");
    }
    // 1초 넘게 밀리면 몰아서 내지 않고 다시 맞춘다
    {
        Bgm b;
        MusicStep st;
        b.start(0);
        b.update(0, 200, st);
        int burst = 0;
        for (uint32_t t = 5000; t < 5100; t += 20) burst += b.update(t, 200, st);
        CHECK(burst <= 1, "멈췄다 돌아와도 박을 몰아서 내지 않는다 (%d개)", burst);
    }
    {
        Bgm b;
        MusicStep st;
        b.start(0);
        b.stop();
        CHECK(!b.update(1000, 200, st) && !b.playing(), "stop() 뒤에는 박이 없다");
    }
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
