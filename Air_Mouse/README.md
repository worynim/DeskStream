**English** | [한국어](README.ko.md)

# Air_Mouse

Hold the board and wave it to move the PC cursor — a BLE HID mouse driven by the MPU-6050 gyro.

- **Angle = position (0.7.0)**: the cursor goes where the front of the board (screen-1 end, roll axis) points, like a laser pointer. Pointing the same way always gives the same spot, so errors do not add up. A twisted grip (roll) does not matter.
  - Up/down (pitch) is an absolute angle from gravity (accelerometer).
  - Left/right (yaw) is the gyro rotation around the up axis. There is no compass, so it can slowly drift over long use — press screen 3.
- **Screen 3** makes the direction you point at right now the center of the main monitor.
- Over the **main monitor** the cursor is sent as absolute reports. Pointing toward the **other monitor** (LEFT/RIGHT/MAIN/ALIGN settings) switches to relative motion from the edge; coming back to the main monitor snaps it to the exact spot again (macOS and Windows map absolute reports to the main monitor only).
- **Drag**: while a button is held, motion is sent as relative reports carrying the buttons, also over the main monitor (the absolute report has no buttons). On release it snaps back with an absolute report.
- **Laid on the desk** (still 0.8 s) nothing is sent — use your other mouse meanwhile; pick it up and the cursor returns to where it points.
- Jitter and click shake: yaw/pitch go through a One Euro filter and are used 50 ms late; a button press or release holds the position from just before it for 150 ms.
- Gyro: calibrated at boot (hold still ~1 s). After that the bias is re-learned only when truly still (below 0.4°/s for 2 s, as on a desk), so slow hand turns are not learned as drift (0.7.1). If it was moved during the boot calibration, screen 4 shows `MOVED` for 5 s — lay it on the desk to re-learn.
- Screen text is portrait (screen 1 end is the top when held).
- Screens turn off after 1 minute without a button press (burn-in). OLED contrast 10.
- Pairing uses its own static random BLE address and its own bond store, so pairing the same PC with Page Turner on the same board does not mix them up. **Upgrading from 0.6.0 or earlier**: remove the old DS Air Mouse on the PC/phone and pair again (address and report map changed in 0.6.1).

| Screen | Normal | Setup |
|:--|:--|:--|
| 1 | Left click (hold to drag) | value − |
| 2 | Right click | value + |
| 3 | Cursor to screen center | next item |
| 4 | Open setup | save & exit |

Setup items: SPEED 1–20 (default 5; 1° = 12 px × SCALE), ACCEL OFF/LOW/MID/HIGH (not used since 0.7.0), LEFT / RIGHT monitor (NONE, FHD 1920×1080, 2K 2560×1440, 4K 3840×2160, `V` = portrait; default NONE / FHD), MAIN monitor L/R (default R), ALIGN of the two monitors TOP/MID/BOT (default MID), SCALE (pixels macOS moves per relative count; screen 1 = 1.00, screen 2 = MEAS: put the cursor at the top of the main monitor, press screen 3, move slowly down until it touches the bottom, press screen 3, then SAVE with screen 3; about 2.5 at the default macOS tracking speed). On a Mac pick the logical ("looks like") resolution. Example: portrait FHD on the left, 2K main on the right → LEFT `FHD V`, RIGHT `2K`, MAIN `R`. Grip is fixed: the screen-1 end points at the PC.

Pair **DS Air Mouse** from Bluetooth settings. Launcher: hold BTN1 while resetting.
Build: `arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=huge_app" Air_Mouse`. Host tests: `bash test/run_all.sh`.
