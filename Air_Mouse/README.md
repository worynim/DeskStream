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

Setup items: SPEED 1–10, ACCEL OFF/LOW/MID/HIGH, GRIP (`END 1` / `END 4` / `BACK` — which side points at the PC), CURSOR (`ABS` virtual cursor — the device tracks the cursor and sends absolute positions; past a screen edge it keeps tracking up to 1/4 screen width so the cursor lines up with your hand when you come back / `REL` relative moves, center = push to corner then move back 960×540 px).

Pair **DS Air Mouse** from Bluetooth settings. Launcher: hold BTN1 while resetting.
Build: `arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=huge_app" Air_Mouse`. Host tests: `bash test/run_all.sh`.
