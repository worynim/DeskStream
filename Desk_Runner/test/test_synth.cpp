// worynim@gmail.com
/**
 * @file test_synth.cpp
 * @brief 신디사이저 순수 로직 — 음정, 파형, 음량 버스, 감쇠, 효과음 진행, 무음 시 출력 0
 * @details 빌드·실행: bash test/run_all.sh
 */
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include "../synth.h"

using namespace dr;

static int g_pass = 0, g_fail = 0;
#define CHECK(cond, ...)                                  \
    do {                                                  \
        if (cond) { g_pass++; }                           \
        else { g_fail++; printf("  FAIL  "); printf(__VA_ARGS__); printf("\n"); } \
    } while (0)

/** n샘플을 만들어 최소·최대와 128을 가로지른 횟수(=주파수 추정)를 잰다 */
static void measure(Synth& s, int n, int& lo, int& hi, int& rises) {
    lo = 255; hi = 0; rises = 0;
    int prev = s.render();
    for (int i = 1; i < n; i++) {
        const int v = s.render();
        if (v < lo) lo = v;
        if (v > hi) hi = v;
        if (prev < 128 && v >= 128) rises++;
        prev = v;
    }
}

int main() {
    printf("test_synth\n");
    printf("  info  샘플레이트 %u Hz, 음악 버스 %d%%, 효과음 버스 %d%%\n", kSampleRate, kMusicGain * 100 / 256,
           kSfxGain * 100 / 256);
    // 음정: 1초 동안 위상이 넘친 횟수 = 주파수
    for (uint32_t hz : {131u, 440u, 1047u, 3500u}) {
        const uint32_t step = synthStep(hz);
        const uint32_t cycles = step * kSampleRate >> 16;
        CHECK(abs((int)cycles - (int)hz) <= 1, "%u Hz → 1초 %u 주기", hz, cycles);
    }

    // 무음이면 출력 0 (코일에 전류가 계속 흐르지 않게)
    {
        Synth s;
        int last = 0;
        for (int i = 0; i < 300; i++) last = s.render();
        CHECK(last == 0, "아무 소리 없으면 출력 0");
    }

    // 펄스 440Hz 한 채널: 실제 주파수와 진폭, 효과음 버스가 음악 버스보다 크다
    int sfxSwing = 0, musicSwing = 0;
    {
        Synth s;
        s.control(0);
        s.noteOn(kSfxVoice, 440, Wave::Pulse, 0x80, 2000, 255, 0);
        for (int i = 0; i < 200; i++) s.render();   // 기준값이 128까지 오르는 동안
        int lo, hi, rises;
        measure(s, kSampleRate, lo, hi, rises);
        sfxSwing = hi - lo;
        CHECK(abs(rises - 440) <= 2, "효과음 펄스 440Hz (측정 %d)", rises);
        CHECK(lo >= 0 && hi <= 255 && sfxSwing > 200, "효과음 최대 음량은 거의 전 폭 (%d~%d)", lo, hi);
    }
    {
        Synth s;
        s.control(0);
        s.noteOn(0, 440, Wave::Pulse, 0x80, 2000, 255, 0);
        for (int i = 0; i < 200; i++) s.render();
        int lo, hi, rises;
        measure(s, kSampleRate / 10, lo, hi, rises);
        musicSwing = hi - lo;
    }
    CHECK(musicSwing * 100 < sfxSwing * 55 && musicSwing * 100 > sfxSwing * 35,
          "음악 버스는 효과음의 약 45%% (음악 %d, 효과음 %d)", musicSwing, sfxSwing);

    // 다른 파형도 범위를 넘지 않는다 (5채널 최대 음량 동시: 잘려도 0~255)
    {
        Synth s;
        s.control(0);
        s.noteOn(0, 523, Wave::Pulse, 0x40, 1000, 255, 0);
        s.noteOn(1, 131, Wave::Triangle, 0, 1000, 255, 0);
        s.noteOn(2, 659, Wave::Saw, 0, 1000, 255, 0);
        s.noteOn(3, 8000, Wave::Noise, 0, 1000, 255, 0);
        s.noteOn(4, 784, Wave::Pulse, 0x80, 1000, 255, 0);
        int lo, hi, rises;
        measure(s, 20000, lo, hi, rises);
        CHECK(lo >= 0 && hi <= 255 && hi - lo > 100, "5채널 합성 범위 %d~%d", lo, hi);
    }

    // 감쇠·길이: gate 100ms, decay 100ms → 50ms에 절반쯤, gate 끝나면 release 뒤 0
    {
        Synth s;
        s.control(0);
        s.noteOn(kSfxVoice, 1000, Wave::Pulse, 0x80, 100, 200, 100, 0, 10);
        s.control(50);
        const int half = s.voiceVol(kSfxVoice);
        CHECK(half >= 90 && half <= 110, "50ms 뒤 음량 %d (약 100)", half);
        s.control(100);
        s.control(115);
        CHECK(s.voiceVol(kSfxVoice) == 0, "gate·release 뒤 0");
    }
    // 미끄러짐(킥): gate 동안 목표 음으로
    {
        Synth s;
        s.control(0);
        s.noteOn(0, 300, Wave::Pulse, 0x80, 60, 255, 0, 60);
        s.control(60);
        CHECK(abs((int)s.voiceStep(0) - (int)synthStep(60)) <= 2, "킥: 300Hz → 60Hz로 내려간다");
    }
    // 효과음 멜로디: 음·쉼 순서대로, 끝나면 멈춘다
    {
        static const SfxNote mel[] = {{1000, 50, 20}, {2000, 30, 0}};
        Synth s;
        s.control(0);
        s.playSfx(mel, 2);
        CHECK(s.sfxPlaying() && s.voiceStep(kSfxVoice) == synthStep(1000), "첫 음 1000Hz");
        s.control(60);   // 첫 음 50ms 끝, 쉼 중
        CHECK(s.voiceVol(kSfxVoice) == 0, "쉼 중엔 소리 없음");
        s.control(75);   // 쉼 20ms 끝 → 둘째 음
        CHECK(s.voiceStep(kSfxVoice) == synthStep(2000) && s.voiceVol(kSfxVoice) > 0, "둘째 음 2000Hz");
        s.control(130);
        CHECK(!s.sfxPlaying(), "효과음이 끝난다");
    }
    // 효과음은 음악 채널을 건드리지 않는다
    {
        Synth s;
        s.control(0);
        s.noteOn(0, 523, Wave::Pulse, 0x40, 1000, 200, 0);
        const uint8_t before = s.voiceVol(0);
        static const SfxNote beep[] = {{3500, 15, 0}};
        s.playSfx(beep, 1);
        s.control(10);
        CHECK(s.voiceVol(0) == before && s.voiceStep(0) == synthStep(523), "효과음 중에도 음악 채널 그대로");
    }
    printf("  %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
