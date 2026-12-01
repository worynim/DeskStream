// worynim@gmail.com
/**
 * @file synth.h
 * @brief Desk_Runner 칩튠 신디사이저 — 5채널 합성(멜로디·베이스·화음·드럼·효과음)과 음량 버스
 * @details 부저를 LEDC 78.125kHz 8비트 PWM으로 몰아 간이 8비트 DAC로 쓴다 (Chiptune_Buzzer와 같은 방식).
 *          하드웨어 타이머 인터럽트(kSampleRate)가 render()를 불러 한 샘플을 만들고,
 *          메인 루프가 control()로 음 길이·감쇠·음높이 미끄러짐을 1ms 단위로 진행한다.
 *          이 파일은 Arduino에 의존하지 않는다 — 호스트 테스트: test/test_synth.cpp
 *
 *          채널 0~3은 음악 버스(음량 kMusicGain), 채널 4는 효과음 버스(kSfxGain)다.
 *          음악을 효과음보다 작게 두어 효과음이 묻히지 않게 한다.
 *          ds::Buzzer와 같은 핀(GPIO 7)을 쓰므로 이 프로젝트에서는 ds::Buzzer를 쓰지 않는다.
 *          두 프로젝트 이상에서 쓰게 되면 DeskStreamCore의 ds::Synth로 옮길 후보다.
 */
#ifndef DESK_RUNNER_SYNTH_H
#define DESK_RUNNER_SYNTH_H

#include <stdint.h>

#if defined(ESP_PLATFORM)
#include <esp_attr.h>
#define SYNTH_IRAM IRAM_ATTR
#else
#define SYNTH_IRAM
#endif

namespace dr {

constexpr uint32_t kSamplePeriodUs = 63;                    ///< 1e6/63 ≈ 15873Hz
constexpr uint32_t kSampleRate = 1000000 / kSamplePeriodUs;
constexpr int kVoices = 5;
constexpr int kSfxVoice = 4;
constexpr uint8_t kMusicGain = 115;     ///< 음악 버스 음량 (256 = 100%) — 약 45%
constexpr uint8_t kSfxGain = 255;       ///< 효과음 버스 음량

enum class Wave : uint8_t { Pulse, Triangle, Saw, Noise };

/** 효과음 한 음 — freq 0이면 쉼표 */
struct SfxNote {
    uint16_t freq;
    uint16_t durMs;
    uint16_t gapMs;
};

/** Hz → 한 샘플마다 더할 위상 (16비트 위상 누산기) */
uint16_t synthStep(uint32_t hz);

class Synth {
public:
    /** 인터럽트에서 한 샘플(PWM duty 0~255)을 만든다. 소리가 없으면 출력을 0으로 천천히 내린다 */
    SYNTH_IRAM uint8_t render();

    /**
     * @brief 음 하나를 시작한다
     * @param gateMs   소리 내는 시간 (끝나면 releaseMs 동안 줄어든다)
     * @param vol      시작 음량 0~255 (버스 음량을 곱하기 전)
     * @param decayMs  gate 동안 vol에서 0까지 줄어드는 시간 (0이면 줄지 않음)
     * @param slideToHz 0이 아니면 gate 동안 이 음으로 미끄러진다 (킥 드럼)
     */
    void noteOn(int ch, uint32_t hz, Wave w, uint8_t duty, uint16_t gateMs, uint8_t vol, uint16_t decayMs,
                uint32_t slideToHz = 0, uint16_t releaseMs = 15);
    /** 음높이만 바꾼다 (아르페지오) */
    void setPitch(int ch, uint32_t hz);
    void silence(int ch);
    void silenceAll();

    /** 효과음 멜로디 (효과음 채널, 진행 중인 효과음을 끊는다). notes는 끝날 때까지 유효해야 한다 */
    void playSfx(const SfxNote* notes, uint8_t count);
    bool sfxPlaying() const { return _sfx != nullptr; }

    /** 메인 루프에서 경과 시간만큼 음 길이·감쇠·미끄러짐·효과음 진행 */
    void control(uint32_t nowMs);

    // ── 테스트용 ──
    uint8_t voiceVol(int ch) const { return _v[ch].vol; }
    uint16_t voiceStep(int ch) const { return _v[ch].step; }

private:
    struct Voice {          // 인터럽트가 읽는 값 (8·16비트 쓰기는 원자적)
        volatile uint16_t phase;
        volatile uint16_t step;
        volatile uint16_t duty;     ///< 펄스: 위상이 이 값보다 작으면 +
        volatile uint8_t vol;       ///< 버스 음량을 곱한 최종 음량
        volatile Wave wave;
        int8_t noise;               ///< 노이즈 채널의 현재 값 (위상이 넘칠 때마다 새로 뽑는다)
    };
    struct Env {            // 메인 루프만 쓰는 값
        int32_t volQ8;              ///< 음량 (Q8)
        int32_t decayQ8;            ///< ms마다 줄어드는 음량 (Q8)
        int32_t stepQ8;             ///< 위상 증가 (Q8)
        int32_t slideQ8;            ///< ms마다 더할 위상 증가 (Q8)
        int32_t gateMs;
        int32_t releaseQ8;          ///< gate가 끝난 뒤 ms마다 줄어드는 음량
    };
    void apply(int ch);
    void startSfxNote();

    Voice _v[kVoices] = {};
    Env _e[kVoices] = {};
    uint32_t _lfsr = 1;
    uint8_t _dc = 0;                ///< 출력 기준값 (소리가 있으면 128로, 없으면 0으로 천천히)
    uint32_t _lastMs = 0;
    bool _started = false;

    const SfxNote* _sfx = nullptr;
    uint8_t _sfxCount = 0, _sfxIdx = 0;
    bool _sfxInGap = false;
    int32_t _sfxLeftMs = 0;
};

}  // namespace dr

#endif
