**English** | [한국어](README.ko.md)

# Tilt_Level — Spirit Level

A spirit level that reads the board's tilt from an MPU-6050 and shows it as a bubble and an angle (0.1° steps). It detects its own pose.

- **Standing up: tube level.** 4 screens + 3 gaps between them (24px, about 4mm) = one 584px glass tube. The two reference lines sit
  on both sides of the gap between screens 2 and 3; when level, the bubble's ends line up with them. The bubble is hidden for the real
  distance while it crosses a gap. Ticks at 0.5°, 1°, 2°, 5°. Screen 1 shows the angle and an arrow toward the high side.
  Leaning front/back does not change the left/right value.
- **Lying flat: bull's-eye level.** Round bubble on screen 2, X (left/right) and Y (up/down) angles on screen 3.
- **Big number view**: left/right and front/back when standing, X and Y when flat.
- When level (shows 0.0°), `LEVEL` appears and the reference lines (circle) get thicker.
- A filter that follows quickly while moving and slowly when still, plus hysteresis on the shown digits. The bubble follows with a little spring inertia.
- Positive angle = the side the bubble moves to = the high side (left/right: right side higher is +; flat Y: top edge higher is +).
- OLED contrast is kept low at 10 (less burn-in).

## Controls (press a screen to press its button)

| Screen | Action |
|:--|:--|
| 1 | Switch view: bubble ↔ big numbers (saved) |
| 2 | HOLD — freeze the current value / release |
| 3 | Zero here — take the current tilt as 0 and show the difference (`REL`) / release |
| 4 long | Start calibration |

HOLD and zero use the value from 0.4 s earlier, before the pressing hand shook the device.

### Calibration (measure twice, turned 180°)

The same method as commercial digital levels. It removes the sensor's own offset — the surface does not need to be level.

1. Long-press screen 4 to start.
2. Put it on a flat surface and press screen 4. After you let go it waits 1.5 s, then measures for 1.2 s (waits again if it moves).
3. Turn it 180° on the same spot (when standing, swap the ends on the same spot) and press screen 4.
4. `CALIBRATED` means done. Offsets are saved in NVS `tiltlevel` (`b0`–`b2`).

Calibrating while standing fixes the left/right and front/back axes; calibrating flat fixes X and Y (the gravity axis keeps its old value).
Pressing screens 1–3 during calibration cancels it. It fails if placed on another face, if too tilted (about 37°+), or if the offset is too large because it was not turned (about 9°+).

## Wiring

The MPU-6050 (address 0x68) shares the HW I2C bus of screens 1 and 2 (SDA GPIO 5, SCL GPIO 6) — same as [Tilt_Fluid](../Tilt_Fluid/README.md).
It is read at a per-device 400 kHz with a 10 Hz low-pass filter, only after the screens' HW transfer finishes (`mpu6050.h`).
Every 5 s it prints fps, raw sensor values and angles to serial (115200).
If the sensor axes don't match, edit `kWorldXAxis/Sign`, `kWorldYAxis/Sign`, `kWorldZAxis/Sign` in `config.h`.

## Files

| File | Contents |
|:--|:--|
| `Tilt_Level.ino` | Sensor, input, drawing, storage |
| `level_math.h/.cpp` | Angles, pose, filter, bubble, display and calibration math (pure C++, no Arduino) |
| `mpu6050.h/.cpp` | MPU-6050 accelerometer reads |
| `config.h` | Layout, bubble, filter, calibration and sensor constants |
| `test/` | Host tests (`bash test/run_all.sh`) |

## Build

Flash it from the [web flasher](https://worynim.github.io/DeskStream/) (number 19), or install it from the launcher list on the device. To build it yourself:

- Libraries: DeskStreamCore (`bash scripts/link-arduino-lib.sh`), U8g2
- Board: `esp32:esp32:makergo_c3_supermini`, CPU 160MHz, default partition

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Tilt_Level
```
