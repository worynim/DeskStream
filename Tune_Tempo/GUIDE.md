**English** | [한국어](GUIDE.ko.md)

# Tune & Tempo Detailed Guide - v0.1.4

Detailed notes for the [README](README.md).

## 🛠 Hardware

| Part | Connection | Use |
| :--- | :--- | :--- |
| Analog microphone module | GPIO 0 (ADC1 CH0) | Tuner input (same wiring as Sound Visualizer) |
| Buzzer | Board standard (`ds::Buzzer`) | Reference tone, metronome click |
| Board LED | GPIO 8 (LOW = on) | Metronome beat |

No circuit changes are needed. Without a microphone only the metronome is usable.

## 🎚 Signal Path

```
GPIO0 mic → ADC continuous 32kHz (DMA, 12bit, 11dB) → DC removal → 63-tap FIR 2kHz low-pass
→ decimate to 16kHz → ring buffer → every 32ms (512 samples) YIN on the latest 1,446 samples (~90ms) → note tracker → screens
```

- **32kHz → 16kHz**: sampling at 8kHz directly gave 10–25 cent errors above 1kHz and aliased the mic's content above 4kHz. This path stays within 0.5 cents in the host tests.
- **YIN**: 38–1,300 Hz (down to bass E1, 41 Hz), threshold 0.15. 32-bit accumulation with 4× unrolling takes about 22 ms per estimate.
- **Measured ADC rate**: the real ADC rate is measured and used for the frequency (1% error ≈ 17 cents). Stretches where the DMA pool overflowed and samples were lost are dropped and the last good value is used (0.1.3).
- **ADC stall guard**: if no samples arrive for over 200 ms the ADC is restarted (0.1.3). The metronome screen redraws every 50 ms so the ADC buffer does not overflow.
- **Buzzer blanking**: analysis pauses while the buzzer sounds and for 150 ms after (the mic hears the buzzer).

## 🎯 Note Tracker (`note_tracker`)

Fixes for problems seen when using raw YIN results on the real board:

- **1/k errors on a decaying string**: as the string fades YIN picks 1/2–1/5 of the frequency → if the value is exactly 1/k of the note caught at the pluck, it is multiplied back by k. A different note is accepted only after 2 consecutive hops.
- **Noise when quiet**: the noise floor is measured as the minimum over 1-second blocks; anything below 2.5× that (at least 20) is ignored. `NOISE CAL` in settings measures it directly for 3 seconds.
- **End of note**: display stops when the level falls below 20% of the pluck level; the last note stays dimmed for 1.2 s.
- **First frame of a pluck**: it can carry the previous string's note, so it is shown only when the next frame agrees. The displayed frequency is the median of the last 3.

## 🎸 Instrument Presets and String Numbers

BTN1 cycles chromatic → guitar → bass → ukulele → violin. As is customary, **the thinnest (highest) string is string 1**.

| Instrument | Strings (1 → last) |
| :--- | :--- |
| Guitar | E4 · B3 · G3 · D3 · A2 · E2 |
| Bass | G2 · D2 · A1 · E1 |
| Ukulele | A4 · E4 · C4 · G4 (high G) |
| Violin | E5 · A4 · D4 · G3 |
| Chromatic | No strings, nearest semitone |

The tuner picks the string closest to the heard note and shows cents relative to it. Beyond ±50 cents OLED4 also shows the note actually heard (`heard …`).

**Reference tone** (BTN2/BTN3): the first press plays the string played in the last 10 s (or the lowest string) for 2 s. Pressing again within 5 s moves to a lower string (BTN2) or a higher one (BTN3); chromatic moves by semitones. The buzzer plays the string's **real pitch** (0.1.2).

## 🥁 Metronome

- A one-shot `esp_timer` fires at the absolute time of each beat, so beats do not drift. A BPM change takes effect from the next beat.
- **BPM vs. beat**: BPM is the number of beats per minute; the beat setting does not subdivide the beat — it groups beats into a bar (where the accent falls). So at the same BPM the click interval is the same whatever the beat. There is no subdivision (2/3/4 clicks per beat) feature.
- Accents: first beat of the bar strong (2,000 Hz), 6/8 medium on beat 4 (1,500 Hz), others 1,000 Hz. `--` means no accent. In 6/8 the BPM counts eighth notes.
- **Silent mode** (`CLICK` = `SILENT`): instead of sound, the whole screen inverts on the strong beat and the top strip flashes on the others. With `BEAT LED` on, the board LED lights on each beat.
- Switching to the tuner stops the metronome (its click would be picked up by the microphone).

## ⚙ Settings (NVS `tunetempo`)

| Item | Values | Default |
| :--- | :--- | :--- |
| `A4 PITCH` | 430–450 Hz | 440 |
| `BEAT` | 2/4 · 3/4 · 4/4 · 6/8 · `--` | 4/4 |
| `CLICK` | `SOUND` / `SILENT` | SOUND |
| `BEAT LED` | ON / OFF | ON |
| `NOISE CAL` | start with BTN2/BTN3, keep quiet for 3 s | — |

Instrument and BPM are stored too. Settings are saved when you leave the settings screen and 3 s after a change.

## 📺 Screen Layout

The strip at the bottom of each screen names its button's role and inverts while pressed. OLED4's strip shows the next mode. To open the launcher: unplug USB, then plug it back in (or reset) while holding BTN1, and keep holding BTN1 for 2 more seconds.

| Mode | OLED1 (BTN1) | OLED2 (BTN2) | OLED3 (BTN3) | OLED4 (BTN4) |
| :--- | :--- | :--- | :--- | :--- |
| Tuner | Instrument, target note + octave, string badge | ±50-cent needle (inverts when in tune) | Large cents, tuning direction, Hz | String list (current highlighted), A4, metronome indicator |
| Metronome | Playing state, sound/silent, beat dots | BPM | Tempo name + beat, pendulum | Mode list |
| Settings | Item name (n/5) | Value | Description | Mode list |

## 🎤 Microphone Check

When first wiring the mic, or when notes read oddly, open the serial monitor (115200):

1. **Stay quiet for 10 s after boot**: `fs` should be near 16,000 and `ovf`·`restart` 0. Run `NOISE CAL` in settings.
2. **Pluck each string** (tuned first with a phone tuner): compare the cents on screen with the phone tuner.
3. **Play reference tones** (BTN2/BTN3): the buzzer should rise in string order.

Serial log format (about 8 lines/s on the tuner screen):

```
# T,ms,active,freq,string,target,cents,rms,gate,yin_us,fs,ovf,restart
```

`freq` is after the note tracker, `string` is the string number (0 = chromatic/none), `gate` the current threshold, `fs` the measured analysis rate, `ovf` DMA overflows, `restart` ADC restarts. Lines starting with `#` are events (metronome start/stop, instrument change, reference tone, noise calibration result).

First real-board result (0.0.2-p0, 6 guitar strings): every string was read as the right note, ovf and clipping 0, YIN about 17 ms. Spread within a note was 1.8–24 cents (larger during the loud pluck).

## 🧪 Host Tests and Build

```bash
bash Tune_Tempo/test/run_all.sh     # pure-logic host tests (g++/clang, C++17)
```

- `test_pitch` (64): FIR gain, YIN accuracy (sine, noise, sawtooth, weak fundamental), white noise as unvoiced, fs error correction
- `test_tracker` (28): noise when quiet, 1/k fix on decay, new pluck, previous string in the first frame, glitches and glides, median, setting the noise floor
- `test_app_logic` (48): string matching and cents per instrument (guitar, ukulele, bass, violin, chromatic), metronome beat times, BPM change, beats, pendulum phase, tap tempo math

Build settings: board `esp32:esp32:makergo_c3_supermini`, CPU 160 MHz, default partitions (`default`), libraries U8g2 + DeskStreamCore. The app is about 490 KB, so it fits the launcher's app slot (1.5 MB).

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" \
  --libraries libraries --build-path /tmp/tt_build Tune_Tempo
```

| File | Contents |
| :--- | :--- |
| `Tune_Tempo.ino` | Modes, buttons, screens, metronome timer, settings |
| `audio_in.*` | ADC continuous input, fs measurement, overflow/stall handling |
| `fir_decimator.*` | FIR low-pass + decimation |
| `pitch_yin.*` | YIN pitch detection |
| `note_tracker.*` | Note tracker |
| `note_math.*` | Frequency ↔ note name, octave, cents |
| `instruments.*` | Instrument presets, nearest-string matching |
| `metronome.*` | Beat times and accents, tempo names |
| `config.h` | Project constants |
