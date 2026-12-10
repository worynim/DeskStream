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
- The tilt comes from the MPU-6050's **DMP** (it fuses gyro and accelerometer on the chip). The bubble jumps much less when you hold
  the level in your hand or tap it. When still, the value is the same as the accelerometer's (the calibration offsets still apply).
- At power-on it shows `Hold still` for about 1 s and measures the gyro offset (measures up to two more times if it moves). The DMP
  starts from a flat pose and takes a few seconds to reach the real one (about 7 s when standing), so until then the level shows the
  accelerometer filter (fast while moving, slow when still) and switches to the DMP, blending over 0.5 s, once the two agree within
  0.5° for 0.5 s (at the latest after 8 s).
- If the DMP cannot be loaded it uses the accelerometer filter only and shows `NO DMP` at the top of screen 4.
- Hysteresis on the shown digits. The bubble follows with a little spring inertia.
- Positive angle = the side the bubble moves to = the high side (left/right: right side higher is +; flat Y: top edge higher is +).
- OLED contrast is kept low at 10 (less burn-in). With no button press and no tilt change (over 1°) for 5 minutes the screens turn off — the first press after that only wakes them. They stay on during calibration.

## Controls (press a screen to press its button)

| Screen | Action |
|:--|:--|
| 1 | Switch view: bubble ↔ big numbers (saved) |
| 2 | HOLD — freeze the current value / release |
| 3 | Zero here — take the current tilt as 0 and show the difference (`REL`) / release. Released automatically when the pose (standing/flat) changes |
| 4 long | Start calibration |
| 4 short | Show how to calibrate ("Hold 1 sec / to calibrate", 1.5 s) |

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
It is read at a per-device 400 kHz, only after the screens' HW transfer finishes (DeskStreamCore `ds::Mpu6050`). Each frame (40 fps) reads the
6 accelerometer bytes and the DMP FIFO packets (42 bytes, 50 Hz); on overflow or misalignment the FIFO is cleared. The DMP firmware
(1929 bytes) is written at every start and read back to verify it. Resetting the ESP32 does not reset the MPU, so the MPU is reset first.
Every 5 s it prints fps, raw sensor values, angles and DMP status (packets/s, difference from the accelerometer filter, frame-to-frame
angle change) to serial (115200).
If the sensor axes don't match, edit `kWorldXAxis/Sign`, `kWorldYAxis/Sign`, `kWorldZAxis/Sign` in `config.h`.

## Files

| File | Contents |
|:--|:--|
| `Tilt_Level.ino` | Sensor, input, drawing, storage |
| `level_math.h/.cpp` | Angles, pose, filter, bubble, display and calibration math, DMP quaternion → gravity, start-up switch (pure C++, no Arduino) |
| `dmp_image.h` | DMP firmware image (i2cdevlib MotionApps 2.0, MIT license — notice at the top of the file) |
| `config.h` | Layout, bubble, filter, calibration, sensor and DMP constants |
| `test/` | Host tests (`bash test/run_all.sh`) |

## Build

Flash it from the [web flasher](https://worynim.github.io/DeskStream/) (number 20), or install it from the launcher list on the device. To build it yourself:

- Libraries: DeskStreamCore (`bash scripts/link-arduino-lib.sh`), U8g2
- Board: `esp32:esp32:makergo_c3_supermini`, CPU 160MHz, default partition

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Tilt_Level
```
