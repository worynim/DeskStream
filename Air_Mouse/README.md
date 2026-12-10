**English** | [한국어](README.ko.md)

# Air_Mouse

Hold the board and wave it to move the PC cursor — a BLE HID mouse driven by the MPU-6050 gyro.

- Left/right = yaw around the vertical axis, up/down = pitch. Gravity is tracked, so a twisted grip still moves the cursor level.
- Click shake guard: motion is delayed 50 ms; when a button is pressed or released, unsent motion is dropped and the cursor freezes for 150 ms.
- Drift: gyro calibrated at boot (hold still ~1 s), soft deadzone below 1°/s, and when laid on the desk (still 0.8 s) the cursor stops and gyro bias is re-learned. If it was moved during the boot calibration, screen 4 shows `MOVED` for 5 s — lay it on the desk to re-learn.
- Screen text is portrait (screen 1 end is the top when held).
- Screens turn off after 1 minute without a button press (burn-in). OLED contrast 10.
- Pairing uses its own static random BLE address and its own bond store, so pairing the same PC with Page Turner on the same board does not mix them up. **Upgrading from 0.6.0 or earlier**: remove the old DS Air Mouse on the PC/phone and pair again (address and report map changed in 0.6.1).

| Screen | Normal | Setup |
|:--|:--|:--|
| 1 | Left click (hold to drag) | value − |
| 2 | Right click | value + |
| 3 | Cursor to screen center | next item |
| 4 | Open setup | save & exit |

Setup items: SPEED 1–20 (default 5), ACCEL OFF/LOW/MID/HIGH (default OFF), LEFT / RIGHT monitor (NONE, FHD 1920×1080, 2K 2560×1440, 4K 3840×2160, `V` = portrait; default NONE / FHD), MAIN monitor L/R (default R), ALIGN of the two monitors TOP/MID/BOT (default MID). On a Mac pick the logical ("looks like") resolution. Example: portrait FHD on the left, 2K main on the right → LEFT `FHD V`, RIGHT `2K`, MAIN `R`. Grip is fixed: the screen-1 end points at the PC.

The cursor moves with relative reports, so it can cross between monitors. The device estimates where your hand points on the desktop (the two monitor rectangles); motion toward places the cursor cannot go is not sent but kept in the estimate without limit, so when you come back the cursor waits until it lines up with your hand again. Crossing to the other monitor happens at a height both monitors share. Screen 3 sends one absolute report that puts the cursor at the center of the main monitor and re-syncs the estimate — use it when OS mouse acceleration makes the estimate drift (turning acceleration off helps).

Pair **DS Air Mouse** from Bluetooth settings. Launcher: hold BTN1 while resetting.
Build: `arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=huge_app" Air_Mouse`. Host tests: `bash test/run_all.sh`.
