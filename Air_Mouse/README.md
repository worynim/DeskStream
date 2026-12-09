**English** | [한국어](README.ko.md)

# Air_Mouse

Hold the board and wave it to move the PC cursor — a BLE HID mouse driven by the MPU-6050 gyro.

- Left/right = yaw around the vertical axis, up/down = pitch. Gravity is tracked, so a twisted grip still moves the cursor level.
- Click shake guard: motion is delayed 50 ms; when a button is pressed or released, unsent motion is dropped and the cursor freezes for 150 ms.
- Drift: gyro calibrated at boot (hold still ~1 s), soft deadzone below 1°/s, and when laid on the desk (still 0.8 s) the cursor stops and gyro bias is re-learned.
- Screen text is portrait (screen 1 end is the top when held).
- Screens turn off after 1 minute without a button press (burn-in). OLED contrast 10.

| Screen | Normal | Setup |
|:--|:--|:--|
| 1 | Left click (hold to drag) | value − |
| 2 | Right click | value + |
| 3 | Cursor to screen center | next item |
| 4 | Open setup | save & exit |

Setup items: SPEED 1–20 (default 5), ACCEL OFF/LOW/MID/HIGH (default OFF), SCREENS 1–3 monitors side by side (default 2). Grip is fixed: the screen-1 end points at the PC.

The cursor moves with relative reports, so it can cross between monitors. The device estimates the cursor position on the desktop (SCREENS × 1920×1080 assumed); motion past a desktop edge is not sent but kept in the estimate without limit, so when you come back the cursor waits until it lines up with your hand again. OS mouse acceleration can make the estimate drift — screen 3 pushes the cursor to the top-left corner, moves it back to the desktop center and re-syncs the estimate.

Pair **DS Air Mouse** from Bluetooth settings. Launcher: hold BTN1 while resetting.
Build: `arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=huge_app" Air_Mouse`. Host tests: `bash test/run_all.sh`.
