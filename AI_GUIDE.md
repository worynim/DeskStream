**English** | [한국어](AI_GUIDE.ko.md)

# AI Work Guide — New DeskStream Projects and DeskStreamCore

This is the guide an **AI should read first before creating a new sub-project or changing an existing one** in the DeskStream repository.
The key point: **do not write your own display transfer, screen auto-off, buttons, buzzer, WiFi, NTP, settings storage, web settings API or MPU-6050 driver — use `libraries/DeskStreamCore`.**
Projects used to copy this code into each sketch, and the copies drifted apart. This guide exists so that never happens again.

- Library source: [`libraries/DeskStreamCore/`](./libraries/DeskStreamCore/) (currently 0.9.0; see its README and RELEASE_NOTES)
- Hardware: [`hardware.md`](./hardware.md) — ESP32-C3 SuperMini, SSD1306 128x64 × 4, 4 buttons, buzzer.
  The physical facts you need when designing (pressing a screen presses a button, the gaps between screens, spare pins) are in §3.1
- Project list: [`firmware/projects.json`](./firmware/projects.json) — web flasher / launcher numbers 1–22 (0 = launcher)
- Examples (real projects):
  - `Hangeul_Clock` — every module (WiFi, NTP, settings storage, web settings)
  - `Universal_Timer` — event polling, auto-repeat
  - `Game_Of_Life` — writing the buffer directly, instant press response
  - `Smart_Info_Station` — WiFi, NTP, offset time zones
  - `Sound_Visualizer_4_OLEDs`, `OLED_Wide_test` — 512x64 LovyanGFX canvas (`pushCanvas`)
  - `Desk_Runner` — one-button game (3 display screens + 1 button screen), world coordinates that include the screen gaps, left-handed mode
  - `Tilt_Fluid` — MPU-6050 (`ds::Mpu6050`) sharing the display HW I2C bus, a 584x64 tank that includes the screen gaps, screen auto-off that also counts tilting as activity
  - `Tilt_Level` — MPU-6050 on the shared bus with its DMP (firmware load and read over the borrowed bus, gyro offset at start, accel → DMP handover), calibration by measuring twice turned 180° (saved in NVS), automatic standing/flat pose detection
  - `Air_Mouse` — MPU-6050 gyro on the shared bus + NimBLE HID mouse (relative + absolute reports), gravity tracking for yaw/pitch, click-jiggle guard (delay buffer)
  - `Morse_Trainer` — one screen used as a key (`isPressed`), screen auto-off that the key task's input also wakes
  - `Tune_Tempo` — continuous ADC input from an analog mic on GPIO 0
  - `Universal_Timer` — screen auto-off that stays on during a countdown or alarm

---

## 1. Rules you must follow

1. **Never copy library features into a sketch.** If a feature is missing or not good enough, extend the library (§7).
2. Every sketch (.ino) must contain **`#include <DeskStreamCore.h>`**. If you include only sub-headers (`display/ds_display.h` etc.),
   the Arduino IDE does not add the library to the build.
3. Every symbol lives in `namespace ds`. Do not `#define` pin numbers again — use the `ds_board.h` constants.
4. **Send to the screens only with `display.push()` (or `pushCanvas()`).** Calling U8g2's `sendBuffer()`/`updateDisplayArea()`
   directly makes the shadow buffer and the real screen disagree.
5. Create **only one** `DisplayCore` and one `TimeSync` per board (they wire their callbacks through static pointers).
6. The library replaces `sntp_sync_time()`. Do not define that function again in a sketch.
7. When you change a web page or a settings key, keep existing devices' **NVS keys and types unchanged** (changing them loses saved values).
8. The HW I2C bus for screens 1–2 (GPIO 5/6) is owned by the display engine. To put a sensor on the same bus, follow §3.1,
   and never reopen the bus with `Wire.begin(5, 6)`.
9. Do not touch code outside the requested scope, and commit or push only when the user asks (user's global rule).

---

## 2. Build environment

```bash
bash scripts/link-arduino-lib.sh        # once per PC — symlinks the library into your sketchbook libraries/
```

- External library needed: **U8g2** (the WiFi setup portal is built into the library — no WiFiManager).
  Some projects need more, such as LovyanGFX (512x64 canvas) or NimBLE-Arduino (BLE) — see each project's README.
- Board: `esp32:esp32:makergo_c3_supermini` (or `nologo_esp32c3_super_mini`), CPU 160MHz
- If the app may exceed 1.25MB (the default scheme's app0), copy the **shared DeskStream `partitions.csv`** into the sketch folder
  (e.g. `ENG_Clock/partitions.csv`) and choose `Partition Scheme = Huge APP` in the IDE. app0 is 2.5MB and spiffs sits at
  `0x290000` like the `default` scheme, so LittleFS data (fonts, settings files) survives flashing a different project.
  Projects using this today: the three word clocks, World_Clock, Smart_Info_Station, Wireless_Analyzer, DS_DECK, Page_Turner.
- **The practical app size limit is 1.5MB (1,572,864 B).** On a board with the launcher installed, the app goes into the launcher
  partition table's `ota_0` (0x110000, 0x180000 = 1.5MB), and the web flasher refuses larger apps. The biggest app today is
  Smart_Info_Station (about 1.43MB). Treat Huge APP's 2.5MB as headroom that only exists on boards without the launcher.

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" <sketch-folder>
```

When you build only to check a change, point `--build-path` outside the repository (a temp folder). A sketch's `build/` folder
holds the **Export result** that the web flasher collection script reads, so do not overwrite it (`build/` is in `.gitignore` and never committed).

If there is only one board, make sure several jobs never upload at the same time (an upload fails if another process holds the port).

---

## 3. Board constants (`ds_board.h`)

| Constant | Value | Notes |
|:--|:--|:--|
| `ds::kNumButtons`, `ds::kButtonPins[4]` | `4`, `{1, 4, 10, 9}` | BTN1–BTN4, INPUT_PULLUP (LOW = pressed) |
| `ds::kBuzzerPin` | `7` | Passive buzzer |
| `ds::kHwSdaPin / kHwSclPin` | `5 / 6` | Screens 0–1 (HW I2C, `I2C_NUM_0`) |
| `ds::kSwSdaPin / kSwSclPin` | `2 / 3` | Screens 2–3 (fast SW I2C) |
| `ds::kOledAddr[2]` | `{0x3C, 0x3D}` | Same address pair on each bus |
| `ds::kNumScreens`, `kScreenWidth`, `kScreenHeight` | `4`, `128`, `64` | `kScreenBufBytes` = 1024 |
| `ds::kPagesPerScreen`, `kTilesPerPage` | `8`, `16` | 8px pages, 8px-wide tiles |

Pins not in `ds_board.h` (from hardware.md): **GPIO 0** = ADC (spare, analog mic), **GPIO 20/21** = UART RX/TX (spare),
**GPIO 8** = on-board LED.

### 3.1 What the hardware means for your design

- **Pressing a screen presses the button under it.** Button index i is screen i (BTN1 = screen 1 = `buttons` index 0, screens
  numbered from the left). In user-facing text, say "press screen n" rather than "BTNn".
  - While pressing, the finger covers that screen. Never put information the user must see on the screen being pressed.
  - Games and key input that need constant pressing should use **three screens for display and one screen as the button**
    (Desk_Runner jump, Morse_Trainer key). The button screen defaults to screen 4 for right-handers; offer a left-handed mode that
    moves it to screen 1 and save it as a setting (Desk_Runner `leftHand`).
  - Use `buttons.isPressed(i)` when you need to know whether a button is held right now (§5.2).
- **There is a gap of about 4mm between screens because of the bezels.** The 0.96" SSD1306 pixel pitch is about 0.17mm, so 4mm ≈ **24px**.
  Motion that crosses screens looks natural only when computed in world coordinates that include the gap as invisible columns
  (`kBezelGapPx = 24`, screen pitch = 128 + 24; Desk_Runner's 3 screens = 432px, Tilt_Fluid's 4 screens = 584px).
  `pushCanvas()`'s 512x64 canvas has no gaps, so it suits static graphics and text but not physical motion across screens.
- **Keep brightness low (about 10)** to reduce OLED burn-in. Put `constexpr uint8_t kBrightness = 10;` in `config.h` and call
  `display.setBrightness(kBrightness)`. If users can set brightness, keep the default low. Avoid static screens that keep the same pixels lit for long.
  Even without setting it, `display.begin()` turns the screens on at 10 (`DisplayConfig::brightness`, DeskStreamCore 0.8.0+).
- **Spare pins let you add sensors and modules.** Do not limit ideas to the parts already on the board.
  - **ADC (GPIO 0)**: analog microphone module (Sound_Visualizer_4_OLEDs, Tune_Tempo). For fast sampling use continuous mode from
    `esp_adc/adc_continuous.h` (Tune_Tempo `audio_in.cpp`). The mic output is small, so tune gain and thresholds in software.
  - **UART (GPIO 20 RX / 21 TX)**: serial modules such as GPS (GPS_DASH's NEO-6M, `HardwareSerial(0)`). This is separate from the USB serial (`Serial`).
  - **HW I2C (GPIO 5/6)**: sensors share the bus with screens 1–2. 0x3C and 0x3D are taken by the screens.
    Example: MPU-6050 (accelerometer/gyro, 0x68) in Tilt_Fluid. How to connect (Tilt_Fluid `mpu6050.cpp`):
    1. Borrow the bus the display engine created with `i2c_master_get_bus_handle(I2C_NUM_0, &bus)` (IDF `driver/i2c_master.h`).
    2. Attach the device **for each read**: `i2c_master_bus_add_device()` → transfer → `i2c_master_bus_rm_device()`. The display
       engine deletes and recreates the bus after bus errors, and it cannot delete it while someone else's device is attached.
    3. Set the speed per device with `scl_speed_hz` (e.g. 400kHz). It is independent of the display transfer speed (1.1MHz).
    4. Read after `display.waitIdle()` so you never overlap a display HW transfer.
  - When you use a new module, write its wiring (pins, address) in the project README and in the projects.json `note`.

---

## 4. Minimal sketch template

```cpp
#include <Arduino.h>
#include <DeskStreamCore.h>

static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;

static constexpr uint8_t kBrightness = 10;   // low to reduce burn-in (usually in config.h)
static const ds::Note STARTUP[] = {{2093, 100, 20}, {2637, 100, 20}, {3136, 100, 20}, {4186, 100, 20}};
static int counter = 0;

static void onShort0() { buzzer.beep(50, 3000); counter++; }
static void onLong0()  { buzzer.beep(150, 2000); counter = 0; }

void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);          // keep loop() running even with no serial monitor open
#endif
    display.begin();                   // defaults = HW 1.1MHz, merged transfer, SW 100ns, U8G2_R2 (upright)
    display.setBrightness(kBrightness);
    buttons.begin();                   // short > 50ms, long > 1000ms
    buttons.setCallbacks(0, onShort0, onLong0);
    buzzer.begin();
    buzzer.playMelody(STARTUP, 4);     // non-blocking
}

void loop() {
    buttons.update();                  // call every loop (polling)
    static int shown = -1;
    if (counter != shown) {            // draw only when something changed
        shown = counter;
        for (int i = 0; i < ds::kNumScreens; i++) {
            U8G2& u = display.screen(i);
            u.clearBuffer();
            u.setFont(u8g2_font_logisoso32_tr);
            u.setCursor(10, 50);
            u.print(counter + i);
        }
        display.push();                // sends only changed tiles, 4 screens in parallel
    }
}
```

---

## 5. Modules: usage and pitfalls

### 5.1 Display — `ds::DisplayCore`

| API | Description |
|:--|:--|
| `begin(cfg = DisplayConfig())` | Initializes the I2C buses, the HW transfer task and 4 U8G2 objects, then clears the screens |
| `screen(i)` / `screens()` | `U8G2&` / `U8G2**` — each screen has its **own 1KB buffer** (fixes U8g2's shared-buffer problem) |
| `push()` | Compares with the shadow and sends only changed tiles. Screens 0–1 on the HW task, 2–3 on the calling task, **in parallel** |
| `pushCanvas(canvas, reverseOrder)` | Transposes a 512x64 1bpp canvas per screen and sends it (see below) |
| `clearAll()` | Clears all 4 screens and invalidates the shadow to **force a full resend** (removes ghosting) |
| `invalidate(i)` | Resends screen i in full on the next `push()` |
| `waitIdle()` | Waits until the current HW bus transfer finishes (before reading a sensor on the same bus) |
| `setBrightness(0–255)`, `setInversion(bool)`, `setFlip(bool)` | Applied to all 4 screens |
| `setPower(bool)` | Turns the 4 panels on/off (buffers and screen contents stay). Sent after the HW transfer finishes |
| `runFpsBenchmark(frames, showMs)` | Full-frame FPS measurement (at boot only; removed by the linker if unused) |

- **Orientation**: `U8G2_R2` + `setFlip(false)` is upright on this board (the default). U8g2 init leaves the panel mirrored and R2
  rotates it 180° to cancel that out. `setFlip(true)` turns it 180°.
- **Writing the buffer directly** (memcpy a bitmap into `getBufferPtr()`): software rotation does not apply, so
  set `cfg.rotation = U8G2_R0` and flip with `setFlip(true)` if needed (the Game_Of_Life way).
- For the four mirror variants (horizontal/vertical), send panel commands directly with `display.screen(i).sendF("c", seg)` /
  `sendF("c", com)` (see `updateDisplayFlip()` in GPS_DASH and Smart_Info_Station).
- `push()` first waits for the previous HW transfer to finish, so redrawing the buffers right after it returns is safe.
- Measured (Hangeul_Clock): full 4-screen frame 21.9ms / **45.7fps**. The reasoning for each setting is in the `ds_display_config.h` comments.
- **One 512x64 canvas** (e.g. a LovyanGFX 1-bit sprite): `display.pushCanvas((const uint8_t*)sprite.getBuffer(), reverseOrder)`.
  It transposes the canvas per screen (`ds::canvasToScreenPages`) and writes the U8g2 buffers directly, so software rotation does not
  apply — set orientation with `setFlip()`, and screen order for 180° mounting with `reverseOrder` (see Sound_Visualizer_4_OLEDs, OLED_Wide_test).
  The canvas knows nothing about the gaps between screens (§3.1).
- **Screen auto-off** — `ds::ScreenSleep sleep;` (default 5 minutes). On each activity (button, motion, …) `if (sleep.touch(now)) { display.setPower(true); /* drop this input */ }`,
  and every `loop()` `if (sleep.tick(now, keepOn)) display.setPower(false);`. The first press that wakes the screens **only wakes** them.
  Apps whose held buttons produce repeat/long events drop input until the waking button is released (Universal_Timer, Morse_Trainer).
  `keepOn` is true while the screens must stay on (countdown, alarm, calibration). Skip drawing while off (Tilt_Level, Tilt_Fluid, Game_Of_Life).

### 5.2 Buttons — `ds::Buttons` (+ `ds::ButtonTiming`)

```cpp
ds::ButtonTiming t;            // debounceMs=50, longPressMs=1000, repeatDelayMs=0 (off), repeatIntervalMs=60, stableMs=0 (off)
t.repeatDelayMs = 300;         // while held: REPEAT after 300ms, then every 60ms
buttons.begin(t);
```

- Events are a **bitmask**: `ds::BUTTON_SHORT` (on release) · `BUTTON_LONG` (immediately once held over 1s) ·
  `BUTTON_PRESS` (at the moment of pressing) · `BUTTON_REPEAT`. LONG and REPEAT can fire in the same update.
- Callback style: `setCallbacks(idx, short, long)` or `setCallback(idx, ds::BUTTON_PRESS, fn)`.
  Callbacks run on **the task that called `update()`**.
- Polling style: after `update()`, `if (buttons.events(0) & (ds::BUTTON_SHORT | ds::BUTTON_REPEAT)) …` (the Universal_Timer way).
- Use `buttons.isPressed(idx)` to see whether a button is held right now — for sound only while held, or jump height
  (Morse_Trainer key, Desk_Runner jump).
- A press that produced LONG, or that started auto-repeat, does not produce SHORT on release (prevents double increments).
- For instant response use `stableMs = 20` + `BUTTON_PRESS` (Game_Of_Life). If long rendering could make you miss input,
  call `update()` from a separate FreeRTOS task every 5ms and only set flags in the callbacks.
- The decision logic is the pure function `ds::ButtonFsm` — host test `test/test_button_fsm.cpp`.

### 5.3 Buzzer — `ds::Buzzer`

- `beep(ms, hz)`, `playMelody(notes, count, loop=false)`, `stop()`, `isPlaying()`, `isLooping()`.
- Safe to call from any task (key task and `esp_timer` callbacks included; internal mutex). Do not call it from an ISR.
- `ds::Note = {frequency Hz (0 = rest), sound ms, pause before next note ms}`. **The array must stay alive until playback ends** —
  declare it `static const`.
- Everything is **non-blocking** (FreeRTOS one-shot timer). Never build melodies with `delay()`.
- Alarm: `playMelody(ALARM, n, true)` → `stop()` to silence it. To keep button beeps from cutting off an alarm:
  `if (!buzzer.isLooping()) buzzer.beep(...)`.
- A new `beep()`/`playMelody()` cuts off whatever is playing.
- For sounds `ds::Buzzer` cannot make, such as multi-voice background music or volume decay, keep your own synthesizer in the project
  (Desk_Runner `synth.cpp`/`bgm.cpp`, Universal_Timer `BellBuzzer` — direct LEDC control). Then do not also use `ds::Buzzer` on the same pin.

### 5.4 WiFi — `ds::WifiService` (+ `ds::WifiConfig`)

```cpp
ds::WifiConfig w;
w.apName = "MyProject_Setup";   // setup portal SSID
w.connectTimeoutMs = 10000;     // non-blocking wait for the saved AP (one try)
w.savedAttempts = 3;            // tries for the saved AP — if all fail, return offline without the portal
w.portalTimeoutS = 120;         // 0 = no limit (the portal opens only when no AP is saved)
w.restartOnFail = true;         // reboot if the portal fails (false = continue offline)
w.onConnecting = [](uint32_t tick) { /* progress every 500ms */ };
w.onPortal = [](const char* ap) { /* show AP name and 192.168.4.1 on screen, then display.push() */ };
bool ok = wifi.begin(w);        // does not return until connected (or offline, or the portal is done)
// loop(): wifi.loop();         // retries every 60s when disconnected
// status: wifi.connected()
```

- Do not use WiFiManager or other portal libraries. The setup portal (open AP + captive DNS + SSID list / password page) is built into
  `ds::WifiService` (about 70KB smaller than WiFiManager). Credentials are stored in ESP32 NVS and shared with other projects and the launcher.
- When an AP is saved, a failed connection does not open the portal — for routers that come up late after a power cut.
  If `begin()` returns `false` (offline) the app keeps running and `wifi.loop()` reconnects, so always call it in `loop()`.
- To change WiFi: the launcher's Wi-Fi screen, or the project's reset method (`resetSettings()` then restart → no saved AP, so the portal opens).
- Factory reset: `ds::WifiService::resetSettings()`.
- If the sketch uses `WiFi.localIP()` and similar, add `#include <WiFi.h>` yourself.

### 5.5 NTP time — `ds::TimeSync` (+ `ds::TimeSyncConfig`)

```cpp
static const char* currentTz() { return settings.timezone; }   // POSIX TZ, e.g. "KST-9"
ds::TimeSyncConfig t;            // defaults: 3 servers, SNTP every hour, supervision 6h/12h/30s/1min
t.tzProvider = currentTz;
timeSync.begin(t);
timeSync.applyTimezone();        // applies TZ + (re)starts SNTP — also call it when the TZ changes
// loop(): timeSync.loop();
```

- `tzProvider` must return a **validated** POSIX TZ (`ds::isValidTimezone()`).
  Projects that store only an hour offset build a string like `"UTC-9"` (= UTC+9, sign reversed) (Smart_Info_Station).
- Do not use `configTime(offset, …)` — the core overwrites TZ and you end up in UTC.
- Update once per second on second boundaries, not on a `millis()` period: `ds::localTimeIsValid(time(nullptr))`,
  `ds::secondTickDue(last, now)`, `ds::clockRenderDue(...)`. Do not call `getLocalTime()` (blocks up to 5s) in the main loop.
- Status: `everSynced()`, `syncCount()`, `lastDriftMs()`, `syncAgeSec()`.

### 5.6 Settings storage — `ds::ConfigStore` (field table)

```cpp
struct Settings {
    uint8_t brightness = 10;
    bool    flipped = false;
    String  name = "Default";
    char    timezone[ds::kTimezoneMaxLen] = "KST-9";
};
static Settings g;
static ds::ConfigStore store;

static void onBright(const void* v) { g.brightness = *(const uint8_t*)v; display.setBrightness(g.brightness); store.setDirty(); }

// order = order in which a web POST is applied (fields that must apply first go on top)
static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, brightness, "brightness", "bright", 1, 255, onBright),
    DS_CFG_BOOL(Settings, flipped, "is_flipped", "flip", nullptr),
    DS_CFG_STR(Settings, name, "name", "name", 64, nullptr, nullptr, 0),
    DS_CFG_CSTR(Settings, timezone, "timezone", "tz", ds::isValidTimezone, nullptr),
};
store.begin("myproj", &g, kFields, sizeof(kFields) / sizeof(kFields[0]));   // load from NVS
```

- Types: `U8` (min–max check) · `BOOL` · `STR` (Arduino String, max length) · `CSTR` (char array). **NVS keys and namespaces are 15 characters max**.
  Give every project its own namespace (e.g. `deskrunner`, `tiltfluid`, `morse`, `tunetempo`) — NVS is shared across projects.
- On load, values that fail range checks or validation **keep the struct default**. Saving (`setDirty()` → 5s delay) rejects the whole
  set if **any** field is invalid. To save right away (just before a restart) call `store.saveNow()`.
- If `onChange` is `nullptr`, a web change writes the value and calls `setDirty()` for you. If you set it, **that function also writes the value**
  (for side effects such as applying to hardware — let it use the same setter as the button path).
- Flags: `ds::FIELD_APPLY_ALWAYS` (call onChange even if the value is unchanged), `ds::FIELD_NO_WEB` (NVS only, hidden from the web) —
  a U8 with flags uses `DS_CFG_U8_F`. Projects without a web server (games etc.) use the same table just for NVS.
- Migration: `store.begin(ns, &g, fields, n, 5000, afterLoad, beforeSave)` — hooks that receive `Preferences&`
  (see `flip_mig` in Hangeul_Clock `config_manager.cpp`). afterLoad is also called on first boot (no namespace yet).
- When moving a project that already stored unsupported types (int etc.), **keep its existing Preferences code** (Stats_Monitor).

### 5.7 Web settings API — `ds::WebConfigApi`

```cpp
WebServer server(80);                     // the sketch owns the server
static ds::WebConfigApi api;
api.begin(server, store,
          [](String& json) { json += ",\"extra\":1"; },   // append to the GET response (optional)
          [](const char* body) { /* handle keys outside the table, refresh the screens */ });
server.on("/", HTTP_GET, [] { server.send_P(200, PSTR("text/html"), PAGE_HTML); });  // project-specific routes
server.begin();
// loop(): server.handleClient();
```

- `GET /api/config` → field table as JSON; `POST /api/config` → parses, validates and applies only the keys in the body, **in table order**; 400 if there is no body.
- Send large PROGMEM pages with `send_P` (`send()` copies the whole page to the heap and you get a blank page).
- Read keys outside the table with `ds::jsonGetInt/jsonGetBool/jsonGetString(body, "key", …)` (Chinese clock `presentation`).
- Use `ds::jsonEscape()` when putting user strings into response JSON.

### 5.8 Entering the launcher

- The launcher (esp-launcher) lives in the factory partition and apps are installed into `ota_0`.
- **The only way into the launcher: unplug USB, then plug it back in (or reset) while holding BTN1, and keep holding BTN1 for 2 more seconds** (a rule for every project). The bootloader handles it, so app code is not involved.
- Apps have no in-app way to the launcher (no long press, no menu item). That is why DeskStreamCore 0.9.0 removed `ds::returnToLauncher()`.

### 5.9 Other

- Apps that bond over BLE (NimBLE `setSecurityAuth(true, …)`) call `ds::selectBleBondStore("appId")` before `NimBLEDevice::init()` — the bond store (NVS `nimble_bond`) is shared between apps, so pairings would mix. To make hosts remember each app as a different device, use a per-app address from `ds::bleStaticRandomAddr()` (Page_Turner, Air_Mouse).
- **MPU-6050** — `ds::Mpu6050 mpu; mpu.begin(display.bus(), 0x68, 400000, &who);`, then set range and filter with `writeReg()`
  and read with `readAccel()`/`readAccelGyro()`. The device is attached once to the display HW bus (re-attached when the bus recovers),
  so **call `display.waitIdle()` before reading**. Gyro calibration `calibrateGyro()`, DMP `dmpBegin(image, size, rateDiv, fallback)`/`dmpRead()` (Tilt_Level, Air_Mouse, Tilt_Fluid).
- `ds::Logger`: `attachDisplay(&display, 0, u8g2_font_6x10_tf)`, then `addLog()`/`updateLastLog()` — 4-line boot log on serial + screen 0.
- `ds::utf8CharLen(p, remaining)`: UTF-8 character length (never returns 0 — safe in `i += len` loops).
- `ds::isValidTimezone(tz)`: whitelist check before passing a value to `setenv("TZ")`.
- For Korean text, add the Galmuri7 U8g2 font (`u8g2_font_galmuri7_kr.h`) to the project (Agent_Monitor, Wireless_Analyzer, World_Clock).

---

## 6. New project checklist

1. Folder `<ProjectName>/<ProjectName>.ino`; first line of each file `// worynim@gmail.com` + Doxygen `@file/@brief/@details` header.
2. `#include <DeskStreamCore.h>` — display, buttons, buzzer, WiFi, NTP, settings and launcher return come from the §5 modules.
3. Project-specific constants go in `config.h` (`kBrightness = 10`, screen gap `kBezelGapPx = 24`, etc.); board-wide values come from `ds_board.h` (never duplicate them).
4. Design the controls around §3.1 — no important information on the pressed screen, a left-handed mode if needed, launcher only by holding BTN1 at reset (§5.8).
5. If the app approaches 1.25MB, use the shared `partitions.csv` + `Huge APP` (§2). Stay at or under 1.5MB in every case.
6. Split pure logic with no Arduino dependency into separate `.h/.cpp` files, put host (g++) tests in `test/`, and run them all with `test/run_all.sh`.
7. Write the docs twice — English `README.md` and Korean `README.ko.md` (features, controls, wiring, file layout, build settings; same content).
   Put a link to the other at the top of each: English `**English** | [한국어](README.ko.md)`, Korean `[English](README.md) | **한국어**`.
   Links from the Korean version to other docs point at their `README.ko.md`. If the usage notes are long, add a separate `GUIDE.md`/`GUIDE.ko.md`.
   Also write the project's `RELEASE_NOTES.md`.
8. Update the root docs too (both English and Korean files):
   - `README.md`, `README.ko.md` — add a row to the project table (number = `order`, inside the right category group) and update the "N programs" count above it
   - `GUIDE.md`, `GUIDE.ko.md` — the "all N projects use the library" count, and the project count and list in the web flasher section
   - `RELEASE_NOTES.md` — a new repository version `vX.Y.Z` entry (bump Y for a new project or feature, Z for a fix)
   - the "Sketches using it" list in `libraries/DeskStreamCore/README.md` and `README.ko.md`
9. To publish on the web flasher and the launcher, add an entry to `firmware/projects.json`:
   `id`, `name`/`nameEn`, `version`, `icon`, `order`, `sourcePath`, `description`/`descriptionEn`, `note`/`noteEn`
   (put controls, wiring and the NVS namespace in `note`).
   `order` is the number in the web flasher and launcher lists — 0 is the launcher; keep similar projects next to each other and shift later numbers.
   → Arduino IDE `Export Compiled Binary` (creates the sketch's `build/`) → `node tools/collect-firmware.mjs` → make sure `--check` passes.
   - A full run regenerates both `firmware/manifest.json` and the launcher list `firmware/manifest.launcher.json`.
   - **Caution**: a full run SKIPs every project that has no local `build/` export, deletes its `firmware/<id>/` and drops it from the manifest.
     Only do a full run on a PC that has every project's export, and check `git status` afterwards that no other project's release files were deleted.
   - `--project <id>` **overwrites manifest.json with that one project** and does not build the launcher list. If you use it, merge the result into the
     existing manifest, bring the launcher list in line, and confirm with `--check` (it also checks that the launcher list matches the manifest).
10. Bump `web/RELEASE_NOTES.md` and the `web/package.json` version only when you change the web flasher app (`web/`).
    Pushing to `main` makes `.github/workflows/deploy-web.yml` deploy the web flasher automatically.

---

## 7. When the library needs changing

- If a new feature is likely to serve two or more projects, **put it in the library.** If only one project needs it, keep it in that sketch.
- Take settings as **config struct fields**, not macros (the library cannot see a sketch's `config.h`).
  Default new options to "off" so existing behavior does not change.
- Pure logic goes in `src/` with no Arduino dependency; add tests in `test/` and register them in the `test/run_all.sh` table.
- Bump `version` in `library.properties` and `DS_CORE_VERSION` in `DeskStreamCore.h` together, and record the change in
  `libraries/DeskStreamCore/RELEASE_NOTES.md` (say so explicitly if compatibility breaks).
- **Rebuild every sketch that uses the library** (currently all 22 projects in the repository). Check app sizes in particular (§2, 1.5MB).
  `tools/collect-firmware.mjs` flags a sketch for re-export when the library is newer than its binary.

```bash
bash libraries/DeskStreamCore/test/run_all.sh     # library host tests
node tools/collect-firmware.mjs --check           # verify release manifests
```

- The three word clocks have harnesses that check the web page JS against the firmware (`Hangeul_Clock/test/js/run_all.sh`,
  `ENG_Clock/test/js/run_all.sh`, `Chinese_Clock/test/run_all.sh`). Some checks read library source paths, so run them too
  when you change web settings or NTP code.
