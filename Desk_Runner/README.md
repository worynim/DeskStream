**English** | [한국어](README.ko.md)

# DeskStream Desk Runner 🤖 - v0.6.0

A one-button runner game. A little robot called **Bolt** runs across a desk at night and jumps over erasers, pencils, cups, gaps in the desk and paper planes, collecting nuts and stars on the way. No WiFi or PC needed — just power.

DeskStream buttons are pressed by pushing the screens, so a finger covers the screen it presses. Desk Runner uses three screens (384x64) as the play area and the fourth screen as the jump button, which only shows the score.

## 🎮 Controls

| | Right-handed (default) | Left-handed |
| :--- | :--- | :--- |
| Play area | Screens 1–3 | Screens 2–4 (mirrored) |
| Jump button | Screen 4 | Screen 1 |

| When | Action | Result |
| :--- | :--- | :--- |
| Title | Tap the jump screen | Start |
| Title | Hold the jump screen 1.5 s | Sound: ALL (effects + music) → SFX (effects only) → OFF |
| Title | Hold the screen at the other end 1.5 s | Switch left / right hand |
| Playing | Press the jump screen | Jump at once. Keep holding to jump higher (up to about 1.5×) |
| Game over (after 0.8 s) | Tap / hold the jump screen | Play again / back to the title |

- Pressing up to 100 ms before landing jumps again right after landing.
- The pencil is too tall for a short jump: hold the button.
- **Nuts** (+10 each) come in rows at three heights: on the ground (just run), in the middle (short jump) and high up (long jump only). Some sit in an arch over an eraser. The jump screen shows `NUT n`.
- A **star** (+50) appears rarely from 300 points on. It gives a shield (dotted outline, `SHIELD` on the jump screen) that blocks one crash: the obstacle disappears, or Bolt bounces out of a desk gap, then blinks for 1 second.
- Speed keeps rising in two stages: for the first 2.5 minutes it goes up every 5 seconds from 100 px/s to 250 px/s, then a little every 10 seconds until it reaches the 350 px/s cap at about 9 min 10 s. New obstacles appear at 100, 200, 300 and 500 points.
- The **level** goes up every 1000 points of distance (when the background zone changes). The jump screen shows `LV n` at the top and blinks with a short rising sound when it goes up. Higher levels mean:
  - Less slack between obstacles (tightest from LV6). The minimum spacing that the longest jump needs at the current speed is always kept.
  - From LV2, combos: two erasers side by side (one long jump), an eraser right before a pencil, and two low planes in a row. Their chance starts at 10% on LV2 and grows 10% per level, up to 40%.
  - From LV3, desk gaps up to 48 px wide and more paper planes.
- While playing, an original upbeat 16-bar chiptune loops (about 150 BPM, speeding up with the game to about 185 BPM at top speed) in four parts: melody (25% pulse), bass (triangle), chord arpeggio (12.5% pulse) and drums (noise hi-hat and snare, pitch-drop kick). Sound effects play on their own fifth voice, so the music never stops for them, and the music bus is set to about 45% of the effects volume.
- Sound comes from a small chiptune synthesizer made for this game (`synth.cpp`): the buzzer is driven by 78.125 kHz 8-bit PWM as a simple DAC and a timer interrupt (about 15.9 kHz) mixes five voices. It uses the buzzer pin directly, so this project does not use `ds::Buzzer`. If other projects want it, it can move into DeskStreamCore as `ds::Synth`.
- The background is a night desk: twinkling stars, the moon and the odd shooting star far away, and seven kinds of desk things (monitor, lamp, books, plant, clock, pencil cup, speaker) drifting by. Every 1000 points of distance the set of things, the number of stars and the desk pattern change.
- The screens run at low brightness (contrast 10 of 255) to reduce OLED burn-in. Change `kBrightness` in `config.h`.
- The best score, sound settings and hand setting are saved on the device.

## 🚀 Setup

Flash it from the [web flasher](https://worynim.github.io/DeskStream/) (number 18), or install it from the launcher list on the device. To build it yourself (needs U8g2 and DeskStreamCore):

```bash
bash scripts/link-arduino-lib.sh   # once per PC
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Desk_Runner
```

The serial monitor (115200) prints `[PERF] fps, draw+push us/frame` every 5 seconds.

## 🧪 Tests

The game logic (`game.cpp`) has no Arduino dependency and is tested on the PC. The tests check jump heights, scoring, the speed curve (rising for nearly 10 minutes, then holding at the cap) and levels, and simulate every pair of obstacles and every combo at the closest spacing the spawner allows, up to top speed, to make sure each one can be cleared. A long random run also checks that spacing never drops below the minimum rule. The background layout (`background.cpp`), the music sequencer (`bgm.cpp`) and the synthesizer (`synth.cpp`: pitch, volume buses, envelopes) are tested the same way.

```bash
bash Desk_Runner/test/run_all.sh
```

## 📁 Files

| File | Contents |
| :--- | :--- |
| `Desk_Runner.ino` | Input, drawing, sound, saving |
| `game.h` / `game.cpp` | Jump physics, obstacles, nuts and stars, collisions, score (pure C++) |
| `sprites.h` | Robot, obstacle, nut, star and background pictures (`#` = pixel on) |
| `background.h` / `.cpp` | Background layout from distance: stars, moon, desk things, desk pattern (pure C++) |
| `bgm.h` / `.cpp` | Background music: song, chords, drum pattern and beat sequencer (pure C++) |
| `synth.h` / `.cpp` | 5-voice chiptune synthesizer: waveforms, envelopes, music/effects volume (pure C++) |
| `config.h` | Physics, speed and layout constants |
| `test/` | Host (g++) tests |
