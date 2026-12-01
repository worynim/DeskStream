**English** | [한국어](README.ko.md)

# DeskStream Desk Runner 🤖 - v0.1.0

A one-button runner game. A little robot called **Bolt** runs across a desk at night and jumps over erasers, pencils, cups, gaps in the desk and paper planes. No WiFi or PC needed — just power.

DeskStream buttons are pressed by pushing the screens, so a finger covers the screen it presses. Desk Runner uses three screens (384x64) as the play area and the fourth screen as the jump button, which only shows the score.

## 🎮 Controls

| | Right-handed (default) | Left-handed |
| :--- | :--- | :--- |
| Play area | Screens 1–3 | Screens 2–4 (mirrored) |
| Jump button | Screen 4 | Screen 1 |

| When | Action | Result |
| :--- | :--- | :--- |
| Title | Tap the jump screen | Start |
| Title | Hold the jump screen 1.5 s | Sound on / off |
| Title | Hold the screen at the other end 1.5 s | Switch left / right hand |
| Playing | Press the jump screen | Jump at once. Keep holding to jump higher (up to about 1.5×) |
| Game over (after 0.8 s) | Tap / hold the jump screen | Play again / back to the title |

- Pressing up to 100 ms before landing jumps again right after landing.
- The pencil is too tall for a short jump: hold the button.
- Speed rises every 5 seconds, from 100 px/s up to 250 px/s. New obstacles appear at 100, 200, 300 and 500 points.
- The best score, sound and hand setting are saved on the device.

## 🚀 Setup

Build it yourself for now (needs U8g2 and DeskStreamCore). It will be added to the [web flasher](https://worynim.github.io/DeskStream/) after the first test on a device.

```bash
bash scripts/link-arduino-lib.sh   # once per PC
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Desk_Runner
```

The serial monitor (115200) prints `[PERF] fps, draw+push us/frame` every 5 seconds.

## 🧪 Tests

The game logic (`game.cpp`) has no Arduino dependency and is tested on the PC. The tests check jump heights, scoring and speed, and simulate every pair of obstacles at the closest spacing the spawner allows to make sure each one can be cleared.

```bash
bash Desk_Runner/test/run_all.sh
```

## 📁 Files

| File | Contents |
| :--- | :--- |
| `Desk_Runner.ino` | Input, drawing, sound, saving |
| `game.h` / `game.cpp` | Jump physics, obstacles, collisions, score (pure C++) |
| `sprites.h` | Robot and obstacle pictures (`#` = pixel on) |
| `config.h` | Physics, speed and layout constants |
| `test/` | Host (g++) tests |
