**English** | [한국어](README.ko.md)

# Tune & Tempo — Tuner & Metronome (v0.1.4)

An **instrument tuner** that measures pitch from a microphone, combined with a **metronome**.
The tuner shows the target note, octave and **which string** for the chosen instrument; the metronome has accents and a silent mode.

## ✨ Key Features

- **Instrument presets**: guitar (6 strings) · bass (4) · ukulele (4, high G) · violin (4) · chromatic (any note)
- **Tuner**: target note + octave + string number, ±50-cent needle, tuning direction (`LOW: tighten` / `HIGH: loosen`), `IN TUNE` within ±3 cents
- **Reference tone**: the buzzer plays a string's note at its real pitch for 2 s (BTN2 lower string / BTN3 higher string)
- **Metronome**: 30–250 BPM, beats 2/4 · 3/4 · 4/4 · 6/8 · no accent, silent mode (screen flash · board LED)
- A4 reference 430–450 Hz; settings are stored in NVS (`tunetempo`)

## 🎮 Buttons

The strip at the bottom of each screen names what its button does. **BTN4 = next mode** (tuner → metronome → settings). To open the launcher: unplug USB, then plug it back in (or reset) while holding BTN1, and keep holding BTN1 for 2 more seconds.

| Mode | BTN1 | BTN2 | BTN3 |
| :--- | :--- | :--- | :--- |
| Tuner | Change instrument | Reference: lower string | Reference: higher string |
| Metronome | Start/stop (hold: beat) | BPM − | BPM + |
| Settings | Next item | Value − | Value + |

- Holding a metronome BPM button repeats quickly (steps of 5 after 2.5 s).
- Settings: `A4 PITCH` · `BEAT` · `CLICK` (sound/silent) · `BEAT LED` · `NOISE CAL` (3-second noise measurement)

## 🚀 Install

1. Connect an analog microphone module to GPIO 0 (same wiring as Sound Visualizer).
2. Pick **15 Tune & Tempo** in the [web flasher](https://worynim.github.io/DeskStream/) or the launcher, or build it yourself (needs U8g2 · DeskStreamCore).

## 📖 More

Signal processing, note tracking, screen layout, serial log, tests and build settings are in [GUIDE.md](GUIDE.md).
