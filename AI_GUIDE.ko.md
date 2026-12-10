[English](AI_GUIDE.md) | **한국어**

# AI 작업 가이드 — DeskStream 새 프로젝트와 DeskStreamCore

이 문서는 DeskStream 저장소에서 **새 서브 프로젝트를 만들거나 기존 프로젝트를 고치는 AI**가 먼저 읽는 안내서다.
핵심은 하나다: **화면 전송·화면 자동 꺼짐·버튼·부저·WiFi·NTP·설정 저장·웹 설정 API·MPU-6050은 직접 만들지 말고 `libraries/DeskStreamCore`를 쓴다.**
예전에는 프로젝트마다 이 코드를 복사해 써서 버전이 어긋났다. 그 상태로 되돌리지 않는 것이 이 문서의 목적이다.

- 라이브러리 원본: [`libraries/DeskStreamCore/`](./libraries/DeskStreamCore/) (현재 0.9.0, README·RELEASE_NOTES 참조)
- 하드웨어: [`hardware.md`](./hardware.md) — ESP32-C3 SuperMini, SSD1306 128x64 × 4, 버튼 4개, 부저.
  설계할 때 알아야 할 물리 구조(화면을 누르면 버튼, 화면 사이 틈, 여분 핀)는 §3.1
- 프로젝트 목록: [`firmware/projects.json`](./firmware/projects.json) — 웹 플래셔·런처 번호 1~22 (0 = 런처)
- 사용 예(실제 프로젝트):
  - `Hangeul_Clock` — 전 모듈 (WiFi·NTP·설정 저장·웹 설정)
  - `Universal_Timer` — 이벤트 조회·자동 반복
  - `Game_Of_Life` — 버퍼 직접 쓰기·누름 즉시 반응
  - `Smart_Info_Station` — WiFi·NTP·오프셋 시간대
  - `Sound_Visualizer_4_OLEDs`, `OLED_Wide_test` — 512x64 LovyanGFX 캔버스(`pushCanvas`)
  - `Desk_Runner` — 원버튼 게임(화면 3개 + 버튼 화면 1개), 화면 틈을 반영한 월드 좌표, 왼손 모드
  - `Tilt_Fluid` — MPU-6050(`ds::Mpu6050`)을 화면 HW I2C 버스에 함께 연결, 화면 틈을 반영한 584x64 수조, 기울기도 활동으로 치는 화면 자동 꺼짐
  - `Tilt_Level` — MPU-6050 공유 버스 + DMP(빌린 버스로 펌웨어 올리기·읽기, 시작 때 자이로 오프셋, 가속도 → DMP 전환), 180° 돌려 두 번 재는 보정(NVS 저장), 세움/눕힘 자세 자동 인식
  - `Air_Mouse` — MPU-6050 자이로 공유 버스 + NimBLE HID 마우스(상대·절대 리포트), 중력 추적 요·피치, 클릭 흔들림 막기(지연 버퍼)
  - `Morse_Trainer` — 화면 하나를 키로 쓰기(`isPressed`), 키 태스크 입력까지 깨우는 화면 자동 꺼짐
  - `Tune_Tempo` — GPIO 0 아날로그 마이크 연속 ADC 입력
  - `Universal_Timer` — 카운트다운·알람 중에는 끄지 않는 화면 자동 꺼짐

---

## 1. 반드시 지킬 규칙

1. **라이브러리 기능을 스케치에 복사하지 않는다.** 필요한 기능이 없거나 부족하면 라이브러리를 확장한다 (§7).
2. 스케치(.ino)는 **`#include <DeskStreamCore.h>`** 를 반드시 넣는다. 하위 헤더(`display/ds_display.h` 등)만
   include 하면 Arduino IDE가 라이브러리를 빌드에 넣지 않는다.
3. 모든 심볼은 `namespace ds` 안에 있다. 핀 번호를 다시 `#define` 하지 않는다 — `ds_board.h` 상수를 쓴다.
4. **화면은 `display.push()`(또는 `pushCanvas()`)로만 보낸다.** U8g2의 `sendBuffer()`/`updateDisplayArea()`를 직접 부르면
   셰도 버퍼와 실제 화면이 어긋난다.
5. `DisplayCore`, `TimeSync`는 **보드당 하나만** 만든다 (내부에서 정적 포인터로 콜백을 연결한다).
6. 라이브러리가 `sntp_sync_time()`을 대체한다. 스케치에서 같은 함수를 또 정의하지 않는다.
7. 웹 페이지나 설정 키를 바꾸면 기존 기기의 **NVS 키·타입을 그대로** 유지한다 (바꾸면 저장값이 사라진다).
8. 화면 1·2의 HW I2C 버스(GPIO 5/6)는 화면 엔진이 소유한다. 센서를 같은 버스에 붙일 때는 §3.1의 방법을 따르고,
   `Wire.begin(5, 6)`으로 버스를 다시 열지 않는다.
9. 요청 범위 밖 코드는 고치지 않고, 커밋·푸시는 사용자가 지시할 때만 한다 (사용자 전역 규칙).

---

## 2. 빌드 환경

```bash
bash scripts/link-arduino-lib.sh        # PC마다 1회 — 스케치북 libraries/에 심볼릭 링크
```

- 필요한 외부 라이브러리: **U8g2** (WiFi 설정 포털은 라이브러리에 내장 — WiFiManager 불필요).
  프로젝트에 따라 LovyanGFX(512x64 캔버스), NimBLE-Arduino(BLE) 등이 더 필요하다 — 프로젝트 README 참조.
- 보드: `esp32:esp32:makergo_c3_supermini` (또는 `nologo_esp32c3_super_mini`), CPU 160MHz
- 앱이 1.25MB(default 스킴 app0)를 넘을 수 있으면 스케치 폴더에 **DeskStream 공통 `partitions.csv`** 를 복사하고
  (예: `ENG_Clock/partitions.csv`) IDE에서 `Partition Scheme = Huge APP`를 고른다. app0 2.5MB, spiffs는 `default`와 같은
  `0x290000`이라 다른 프로젝트로 바꿔 올려도 LittleFS 데이터(폰트·설정 파일)가 보존된다.
  지금 이 방식을 쓰는 프로젝트: 시계 3종, World_Clock, Smart_Info_Station, Wireless_Analyzer, DS_DECK, Page_Turner.
- **앱 크기 상한은 사실상 1.5MB(1,572,864 B)다.** 런처가 설치된 보드에서는 앱이 런처 파티션 테이블의
  `ota_0`(0x110000, 0x180000 = 1.5MB)에 들어가고, 웹 플래셔는 이보다 큰 앱을 거부한다. 지금 가장 큰 앱은
  Smart_Info_Station(약 1.43MB). Huge APP의 2.5MB는 런처 없는 보드에서만 쓸 수 있는 여유로 본다.

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" <스케치폴더>
```

빌드 산출물로 수정 확인을 할 때는 `--build-path`를 저장소 밖(임시 폴더)으로 준다. 스케치의 `build/`는
웹 플래셔 수집 스크립트가 읽는 **Export 결과**라서 덮어쓰면 안 된다 (`build/`는 `.gitignore` 대상이라 커밋되지 않는다).

보드가 한 대뿐이면 여러 작업이 동시에 업로드하지 않게 순서를 맞춘다 (업로드 중 포트를 다른 프로세스가 잡으면 실패한다).

---

## 3. 보드 상수 (`ds_board.h`)

| 상수 | 값 | 비고 |
|:--|:--|:--|
| `ds::kNumButtons`, `ds::kButtonPins[4]` | `4`, `{1, 4, 10, 9}` | BTN1~BTN4, INPUT_PULLUP (LOW = 눌림) |
| `ds::kBuzzerPin` | `7` | 패시브 부저 |
| `ds::kHwSdaPin / kHwSclPin` | `5 / 6` | 화면 0·1 (HW I2C, `I2C_NUM_0`) |
| `ds::kSwSdaPin / kSwSclPin` | `2 / 3` | 화면 2·3 (고속 SW I2C) |
| `ds::kOledAddr[2]` | `{0x3C, 0x3D}` | 버스마다 같은 주소 쌍 |
| `ds::kNumScreens`, `kScreenWidth`, `kScreenHeight` | `4`, `128`, `64` | `kScreenBufBytes` = 1024 |
| `ds::kPagesPerScreen`, `kTilesPerPage` | `8`, `16` | 8px 페이지, 8px 폭 타일 |

`ds_board.h`에 없는 핀 (hardware.md 기준): **GPIO 0** = ADC(여분, 아날로그 마이크), **GPIO 20/21** = UART RX/TX(여분),
**GPIO 8** = 보드 LED.

### 3.1 하드웨어로 설계할 때 알아야 할 것

- **화면을 누르면 그 아래 버튼이 눌린다.** 버튼 인덱스 i가 화면 i다 (BTN1 = 화면 1 = `buttons` 인덱스 0, 화면 순서는
  왼쪽부터). 사용자 안내 문구는 "BTNn"보다 "화면 n을 누르기"로 쓴다.
  - 누르는 동안 손가락이 그 화면을 가린다. 누르는 화면에는 꼭 봐야 하는 정보를 두지 않는다.
  - 계속 눌러야 하는 게임·키 입력은 **화면 3개를 표시용, 화면 1개를 버튼 전용**으로 나눈다 (Desk_Runner 점프, Morse_Trainer 키).
    버튼 화면은 오른손 기본 화면 4, 왼손 모드는 화면 1로 바꿀 수 있게 하고 설정으로 저장한다 (Desk_Runner `leftHand`).
  - 지금 눌려 있는지가 필요하면 `buttons.isPressed(i)`를 쓴다 (§5.2).
- **화면 사이에는 베젤 때문에 약 4mm 틈이 있다.** 0.96" SSD1306 픽셀 간격이 약 0.17mm라 4mm ≈ **24px**.
  물체가 화면을 건너가는 움직임은 틈을 보이지 않는 칸으로 넣은 월드 좌표에서 계산해야 자연스럽다
  (`kBezelGapPx = 24`, 화면 간격 = 128 + 24. Desk_Runner 화면 3개 = 432px, Tilt_Fluid 화면 4개 = 584px).
  `pushCanvas()`의 512x64 캔버스는 틈이 없는 좌표라 정지 그래픽·텍스트에 맞고, 화면을 건너는 물리 움직임에는 맞지 않는다.
- **밝기는 낮게(약 10) 쓴다.** OLED 번인을 줄이기 위해서다. `config.h`에 `constexpr uint8_t kBrightness = 10;`을 두고
  `display.setBrightness(kBrightness)`. 사용자 밝기 설정이 있으면 기본값을 낮게 둔다. 같은 픽셀이 오래 켜져 있는 정지 화면은 피한다.
  밝기를 정하지 않아도 `display.begin()`이 10으로 켠다 (`DisplayConfig::brightness`, DeskStreamCore 0.8.0~).
- **여분 핀으로 센서·모듈을 더할 수 있다.** 아이디어를 지금 달린 부품에만 한정하지 않는다.
  - **ADC (GPIO 0)**: 아날로그 마이크 모듈 (Sound_Visualizer_4_OLEDs, Tune_Tempo). 고속 샘플링은 `esp_adc/adc_continuous.h`
    연속 모드를 쓴다 (Tune_Tempo `audio_in.cpp`). 마이크 출력이 작으므로 소프트웨어에서 이득·임계값을 맞춘다.
  - **UART (GPIO 20 RX / 21 TX)**: GPS 등 시리얼 모듈 (GPS_DASH의 NEO-6M, `HardwareSerial(0)`). USB 시리얼(`Serial`)과는 따로다.
  - **HW I2C (GPIO 5/6)**: 화면 1·2와 같은 버스에 센서를 붙인다. 0x3C·0x3D는 화면이 쓴다.
    예: MPU-6050(가속도·자이로, 0x68) — Tilt_Fluid. 연결 방법(Tilt_Fluid `mpu6050.cpp`):
    1. 화면 엔진이 만든 버스를 `i2c_master_get_bus_handle(I2C_NUM_0, &bus)`로 빌린다 (IDF `driver/i2c_master.h`).
    2. 장치 핸들은 **읽을 때마다** `i2c_master_bus_add_device()` → 전송 → `i2c_master_bus_rm_device()`. 화면 엔진은
       버스 오류 때 버스를 지우고 다시 만드는데, 남의 장치가 붙어 있으면 지우지 못한다.
    3. 속도는 장치별 `scl_speed_hz`(예: 400kHz)로 준다. 화면 전송 속도(1.1MHz)와 상관없다.
    4. 화면 HW 전송과 겹치지 않게 `display.waitIdle()` 뒤에 읽는다.
  - 새 모듈을 쓰면 프로젝트 README·projects.json `note`에 배선(핀·주소)을 적는다.

---

## 4. 최소 스케치 템플릿

```cpp
#include <Arduino.h>
#include <DeskStreamCore.h>

static ds::DisplayCore display;
static ds::Buttons buttons;
static ds::Buzzer buzzer;

static constexpr uint8_t kBrightness = 10;   // 번인을 줄이려고 낮게 (보통 config.h에 둔다)
static const ds::Note STARTUP[] = {{2093, 100, 20}, {2637, 100, 20}, {3136, 100, 20}, {4186, 100, 20}};
static int counter = 0;

static void onShort0() { buzzer.beep(50, 3000); counter++; }
static void onLong0()  { buzzer.beep(150, 2000); counter = 0; }

void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);          // 시리얼 모니터를 안 열어도 loop()가 멈추지 않게
#endif
    display.begin();                   // 기본값 = HW 1.1MHz·병합 전송·SW 100ns·U8G2_R2 (정방향)
    display.setBrightness(kBrightness);
    buttons.begin();                   // 짧게 > 50ms, 길게 > 1000ms
    buttons.setCallbacks(0, onShort0, onLong0);
    buzzer.begin();
    buzzer.playMelody(STARTUP, 4);     // 비차단
}

void loop() {
    buttons.update();                  // 매 루프 호출 (폴링)
    static int shown = -1;
    if (counter != shown) {            // 바뀌었을 때만 그린다
        shown = counter;
        for (int i = 0; i < ds::kNumScreens; i++) {
            U8G2& u = display.screen(i);
            u.clearBuffer();
            u.setFont(u8g2_font_logisoso32_tr);
            u.setCursor(10, 50);
            u.print(counter + i);
        }
        display.push();                // 바뀐 타일만 4화면 병렬 전송
    }
}
```

---

## 5. 모듈별 사용법과 주의점

### 5.1 화면 — `ds::DisplayCore`

| API | 설명 |
|:--|:--|
| `begin(cfg = DisplayConfig())` | I2C 버스·HW 전송 태스크·U8G2 4개 초기화 후 화면을 지운다 |
| `screen(i)` / `screens()` | `U8G2&` / `U8G2**` — 화면마다 **독립 1KB 버퍼**(U8g2 공유 버퍼 문제 해결됨) |
| `push()` | 셰도와 비교해 바뀐 타일만 전송. 화면 0·1은 HW 태스크, 2·3은 호출 태스크에서 **병렬** |
| `pushCanvas(canvas, reverseOrder)` | 512x64 1bpp 캔버스를 화면별로 전치해 보낸다 (아래) |
| `clearAll()` | 4화면을 지우고 셰도를 무효화해 **전 화면 강제 재전송** (잔상 제거용) |
| `invalidate(i)` | 화면 i를 다음 `push()`에서 통째로 다시 보낸다 |
| `waitIdle()` | 진행 중인 HW 버스 전송이 끝날 때까지 기다린다 (같은 버스의 센서를 읽기 전에) |
| `setBrightness(0~255)`, `setInversion(bool)`, `setFlip(bool)` | 4화면 동시 적용 |
| `setPower(bool)` | 4화면 패널 켜기/끄기 (버퍼·화면 내용은 남는다). HW 전송이 끝난 뒤 보낸다 |
| `runFpsBenchmark(frames, showMs)` | 풀 프레임 FPS 측정 (부팅 중에만, 안 부르면 링커가 제거) |

- **방향**: `U8G2_R2` + `setFlip(false)`가 이 보드의 정방향이다 (기본값). U8g2 초기화가 패널을 미러로 두고 R2가
  180° 돌려 상쇄된다. `setFlip(true)`는 180° 뒤집는다.
- **버퍼에 직접 쓰는 경우**(`getBufferPtr()`에 비트맵을 memcpy): 소프트웨어 회전이 적용되지 않으므로
  `cfg.rotation = U8G2_R0`으로 두고 필요하면 `setFlip(true)`로 뒤집는다 (Game_Of_Life 방식).
- 좌우/상하 미러 같은 4가지 반전이 필요하면 `display.screen(i).sendF("c", seg)` / `sendF("c", com)`으로 패널 명령을
  직접 보낸다 (GPS_DASH·Smart_Info_Station `updateDisplayFlip()` 참조).
- `push()`는 직전 HW 전송이 끝날 때까지 먼저 기다리므로, 반환 직후 버퍼를 다시 그려도 안전하다.
- 실측 (Hangeul_Clock): 4화면 풀 프레임 21.9ms / **45.7fps**. 설정값 근거는 `ds_display_config.h` 주석.
- **512x64 한 장 캔버스**(LovyanGFX 1bit 스프라이트 등): `display.pushCanvas((const uint8_t*)sprite.getBuffer(), reverseOrder)`.
  캔버스를 화면별로 전치(`ds::canvasToScreenPages`)해 U8g2 버퍼에 직접 쓰므로 소프트웨어 회전은 적용되지 않는다 —
  방향은 `setFlip()`, 180° 장착 시 화면 순서는 `reverseOrder`로 맞춘다 (Sound_Visualizer_4_OLEDs·OLED_Wide_test 참조).
  캔버스는 화면 사이 틈(§3.1)을 모른다.
- **화면 자동 꺼짐** — `ds::ScreenSleep sleep;`(기본 5분). 활동(버튼·움직임 등)마다 `if (sleep.touch(now)) { display.setPower(true); /* 이 입력은 버린다 */ }`,
  `loop()`마다 `if (sleep.tick(now, keepOn)) display.setPower(false);`. 꺼진 화면을 깨우는 첫 누름은 **깨우기만** 한다.
  누르고 있는 동안 반복·길게 이벤트가 나오는 앱은 깨운 버튼을 뗄 때까지 입력을 버린다 (Universal_Timer·Morse_Trainer).
  `keepOn`은 끄면 안 되는 동안(카운트다운·알람·보정) true. 꺼진 동안은 그리지 않는다 (Tilt_Level·Tilt_Fluid·Game_Of_Life).

### 5.2 버튼 — `ds::Buttons` (+ `ds::ButtonTiming`)

```cpp
ds::ButtonTiming t;            // debounceMs=50, longPressMs=1000, repeatDelayMs=0(끔), repeatIntervalMs=60, stableMs=0(끔)
t.repeatDelayMs = 300;         // 누르고 있으면 300ms 후 60ms 간격으로 REPEAT
buttons.begin(t);
```

- 이벤트는 **비트마스크**: `ds::BUTTON_SHORT`(놓을 때) · `BUTTON_LONG`(누른 채 1초 초과 즉시) ·
  `BUTTON_PRESS`(누르는 순간) · `BUTTON_REPEAT`. LONG과 REPEAT가 같은 update에서 함께 날 수 있다.
- 콜백 방식: `setCallbacks(idx, short, long)` 또는 `setCallback(idx, ds::BUTTON_PRESS, fn)`.
  콜백은 **`update()`를 부른 태스크**에서 실행된다.
- 조회 방식: `update()` 뒤 `if (buttons.events(0) & (ds::BUTTON_SHORT | ds::BUTTON_REPEAT)) …` (Universal_Timer 방식).
- 지금 눌려 있는지는 `buttons.isPressed(idx)`로 본다. 누르는 동안만 소리 내기·점프 높이 조절에 쓴다
  (Morse_Trainer 키, Desk_Runner 점프).
- 길게가 난 누름, 자동 반복이 시작된 누름은 놓아도 SHORT가 나지 않는다 (증가 중복 방지).
- 즉각 반응이 필요하면 `stableMs = 20` + `BUTTON_PRESS` (Game_Of_Life). 렌더링이 길어 입력을 놓칠 수 있으면
  `update()`를 5ms 주기 별도 FreeRTOS 태스크에서 부르고 콜백에서는 플래그만 세운다.
- 판정 로직은 순수 함수 `ds::ButtonFsm` — 호스트 테스트 `test/test_button_fsm.cpp`.

### 5.3 부저 — `ds::Buzzer`

- `beep(ms, hz)`, `playMelody(notes, count, loop=false)`, `stop()`, `isPlaying()`, `isLooping()`.
- 어느 태스크에서 불러도 된다 (키 태스크·`esp_timer` 콜백 포함, 내부 뮤텍스). ISR에서는 부르지 않는다.
- `ds::Note = {주파수Hz(0=쉼표), 소리 ms, 다음 음까지 쉼 ms}`. **배열은 재생이 끝날 때까지 살아 있어야 한다** —
  `static const`로 선언한다.
- 모두 **비차단**(FreeRTOS 원샷 타이머). `delay()`로 멜로디를 만들지 않는다.
- 알람: `playMelody(ALARM, n, true)` → 끌 때 `stop()`. 알람 중 버튼 비프가 알람을 끊지 않게 하려면
  `if (!buzzer.isLooping()) buzzer.beep(...)`.
- 새 `beep()`/`playMelody()`는 진행 중인 소리를 끊는다.
- 여러 성부 배경음악·음량 감쇠처럼 `ds::Buzzer`로 안 되는 소리는 프로젝트 안에 자체 신시사이저를 둔다
  (Desk_Runner `synth.cpp`·`bgm.cpp`, Universal_Timer `BellBuzzer` — LEDC 직접 제어). 이때는 같은 핀을 쓰는 `ds::Buzzer`를 함께 쓰지 않는다.

### 5.4 WiFi — `ds::WifiService` (+ `ds::WifiConfig`)

```cpp
ds::WifiConfig w;
w.apName = "MyProject_Setup";   // 설정 포털 SSID
w.connectTimeoutMs = 10000;     // 저장된 AP 비차단 접속 대기 (한 번)
w.savedAttempts = 3;            // 저장된 AP 시도 횟수 — 다 실패하면 포털 없이 오프라인으로 반환
w.portalTimeoutS = 120;         // 0 = 무제한 (포털은 저장된 AP가 없을 때만)
w.restartOnFail = true;         // 포털이 실패하면 재부팅 (false면 오프라인으로 계속)
w.onConnecting = [](uint32_t tick) { /* 500ms마다 진행 표시 */ };
w.onPortal = [](const char* ap) { /* 화면에 AP 이름·192.168.4.1 안내 후 display.push() */ };
bool ok = wifi.begin(w);        // 접속(또는 오프라인 판정·포털)이 끝날 때까지 반환하지 않는다
// loop(): wifi.loop();         // 끊기면 60초마다 재접속 시도
// 상태: wifi.connected()
```

- WiFiManager 등 외부 포털 라이브러리를 쓰지 않는다. 설정 포털(열린 AP + 캡티브 DNS + SSID 목록·비밀번호 입력 페이지)은
  `ds::WifiService`에 내장돼 있다 (WiFiManager 대비 약 70KB 작다). 자격증명은 ESP32 NVS에 저장돼 다른 프로젝트·런처와 공유된다.
- 저장된 AP가 있으면 접속에 실패해도 포털을 열지 않는다 — 정전 뒤 공유기가 늦게 켜지는 경우를 위해서다.
  `begin()`이 `false`(오프라인)로 반환해도 앱은 계속 돌고, `wifi.loop()`가 재접속한다. 그래서 `loop()`에서 꼭 부른다.
- WiFi를 바꾸는 방법: 런처의 Wi-Fi 화면, 또는 프로젝트의 초기화 방법(`resetSettings()` 후 재시작 → 저장된 AP가 없으니 포털).
- 공장 초기화: `ds::WifiService::resetSettings()`.
- 스케치에서 `WiFi.localIP()` 등을 쓰면 `#include <WiFi.h>`를 직접 넣는다.

### 5.5 NTP 시간 — `ds::TimeSync` (+ `ds::TimeSyncConfig`)

```cpp
static const char* currentTz() { return settings.timezone; }   // POSIX TZ, 예: "KST-9"
ds::TimeSyncConfig t;            // 서버 3개·SNTP 1시간·감독 6h/12h/30s/1분 기본값
t.tzProvider = currentTz;
timeSync.begin(t);
timeSync.applyTimezone();        // TZ 적용 + SNTP (재)시작 — TZ를 바꿀 때도 이 함수
// loop(): timeSync.loop();
```

- `tzProvider`는 **검증된** POSIX TZ를 돌려줘야 한다 (`ds::isValidTimezone()`).
  시간 오프셋만 저장하는 프로젝트는 `"UTC-9"`(= UTC+9, 부호 반대) 형태로 만들어 넘긴다 (Smart_Info_Station).
- `configTime(오프셋, …)`은 쓰지 않는다 — 코어가 TZ를 덮어써 UTC가 된다.
- 1초 갱신은 `millis()` 주기가 아니라 초 경계로: `ds::localTimeIsValid(time(nullptr))`,
  `ds::secondTickDue(last, now)`, `ds::clockRenderDue(...)`. 메인 루프에서 `getLocalTime()`(최대 5초 블로킹)을 쓰지 않는다.
- 상태 조회: `everSynced()`, `syncCount()`, `lastDriftMs()`, `syncAgeSec()`.

### 5.6 설정 저장 — `ds::ConfigStore` (필드 테이블)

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

// 순서 = 웹 POST 적용 순서 (먼저 적용돼야 하는 필드를 위에)
static const ds::ConfigField kFields[] = {
    DS_CFG_U8(Settings, brightness, "brightness", "bright", 1, 255, onBright),
    DS_CFG_BOOL(Settings, flipped, "is_flipped", "flip", nullptr),
    DS_CFG_STR(Settings, name, "name", "name", 64, nullptr, nullptr, 0),
    DS_CFG_CSTR(Settings, timezone, "timezone", "tz", ds::isValidTimezone, nullptr),
};
store.begin("myproj", &g, kFields, sizeof(kFields) / sizeof(kFields[0]));   // NVS 로드
```

- 타입: `U8`(min~max 검사) · `BOOL` · `STR`(Arduino String, 최대 길이) · `CSTR`(char 배열). **NVS 키와 네임스페이스는 15자 이하**.
  네임스페이스는 프로젝트마다 다르게 짓는다 (예: `deskrunner`, `tiltfluid`, `morse`, `tunetempo`) — NVS가 프로젝트 간에 공유되기 때문이다.
- 로드 때 범위·검증 실패 값은 **구조체 기본값을 유지**한다. 저장(`setDirty()` → 5초 지연)은 필드가 **하나라도**
  무효면 전체를 거부한다. 바로 저장해야 하면(재시작 직전) `store.saveNow()`.
- `onChange`가 `nullptr`이면 웹 변경 시 저장소가 값을 쓰고 `setDirty()`한다. 지정하면 **값 쓰기까지 그 함수가 한다**
  (하드웨어 반영 등 부수효과가 있을 때 — 버튼 경로와 같은 setter를 쓰게 한다).
- 플래그: `ds::FIELD_APPLY_ALWAYS`(값이 같아도 onChange 호출), `ds::FIELD_NO_WEB`(NVS 전용, 웹 비노출) —
  플래그를 주는 U8은 `DS_CFG_U8_F`. 웹 서버가 없는 프로젝트(게임 등)도 같은 테이블로 NVS만 쓴다.
- 마이그레이션: `store.begin(ns, &g, fields, n, 5000, afterLoad, beforeSave)` — `Preferences&`를 받는 훅
  (Hangeul_Clock `config_manager.cpp`의 `flip_mig` 참조). 첫 부팅(네임스페이스 없음)에도 afterLoad가 불린다.
- 지원하지 않는 타입(int 등)으로 이미 저장된 프로젝트를 옮길 때는 **기존 Preferences 코드를 유지**한다 (Stats_Monitor).

### 5.7 웹 설정 API — `ds::WebConfigApi`

```cpp
WebServer server(80);                     // 서버는 스케치가 소유한다
static ds::WebConfigApi api;
api.begin(server, store,
          [](String& json) { json += ",\"extra\":1"; },   // GET 응답 끝에 덧붙이기 (선택)
          [](const char* body) { /* 테이블 밖 키 처리, 화면 갱신 */ });
server.on("/", HTTP_GET, [] { server.send_P(200, PSTR("text/html"), PAGE_HTML); });  // 프로젝트 전용 경로
server.begin();
// loop(): server.handleClient();
```

- `GET /api/config` → 필드 테이블 JSON, `POST /api/config` → 본문의 키만 **테이블 순서대로** 파싱·검증·적용, 본문이 없으면 400.
- 큰 PROGMEM 페이지는 `send_P`로 보낸다 (`send()`는 힙에 통째로 복사해 백지 페이지가 된다).
- 테이블 밖 키는 `ds::jsonGetInt/jsonGetBool/jsonGetString(body, "key", …)`로 읽는다 (중국어 시계 `presentation`).
- 응답 JSON에 사용자 문자열을 넣을 때는 `ds::jsonEscape()`.

### 5.8 런처 진입

- 런처(esp-launcher)는 factory 파티션에, 앱은 `ota_0`에 설치된다.
- **런처 진입은 USB를 뺐다가 BTN1을 누른 채 연결하거나 리셋하고, BTN1을 2초 더 누르고 있기뿐이다** (모든 프로젝트 공통 규칙). 부트로더가 처리하므로 앱 코드와 상관없다.
- 앱 안에서 런처로 가는 기능(버튼 길게 누르기·메뉴 등)을 넣지 않는다. 그래서 DeskStreamCore 0.9.0에서 `ds::returnToLauncher()`를 지웠다.

### 5.9 기타

- BLE 본딩(NimBLE `setSecurityAuth(true, …)`)을 쓰는 앱은 `NimBLEDevice::init()` 전에 `ds::selectBleBondStore("앱ID")`를 부른다 — 본딩 저장소(NVS `nimble_bond`)가 앱끼리 공유돼 페어링이 섞이기 때문이다. 호스트가 앱을 다른 기기로 기억하게 하려면 `ds::bleStaticRandomAddr()`로 앱별 주소를 쓴다 (Page_Turner·Air_Mouse).
- **MPU-6050** — `ds::Mpu6050 mpu; mpu.begin(display.bus(), 0x68, 400000, &who);` 뒤 `writeReg()`로 범위·필터를 정하고
  `readAccel()`/`readAccelGyro()`로 읽는다. 장치는 화면 HW 버스에 한 번 붙여 두고(버스가 복구되면 함께 다시 붙음) 쓰므로
  **읽기 전에 `display.waitIdle()`**. 자이로 맞추기 `calibrateGyro()`, DMP `dmpBegin(image, size, rateDiv, fallback)`·`dmpRead()` (Tilt_Level·Air_Mouse·Tilt_Fluid).
- `ds::Logger`: `attachDisplay(&display, 0, u8g2_font_6x10_tf)` 후 `addLog()`/`updateLastLog()` — 시리얼 + 화면 0에 4줄 부팅 로그.
- `ds::utf8CharLen(p, remaining)`: UTF-8 글자 길이 (0을 돌려주지 않음 — `i += len` 루프 안전).
- `ds::isValidTimezone(tz)`: `setenv("TZ")`에 넣기 전 화이트리스트 검증.
- 한글 표시는 갈무리7 U8g2 폰트(`u8g2_font_galmuri7_kr.h`)를 프로젝트에 넣어 쓴다 (Agent_Monitor·Wireless_Analyzer·World_Clock).

---

## 6. 새 프로젝트 체크리스트

1. 폴더 `<ProjectName>/<ProjectName>.ino`, 파일 첫 줄 `// worynim@gmail.com` + Doxygen `@file/@brief/@details` 헤더.
2. `#include <DeskStreamCore.h>` — 화면·버튼·부저·WiFi·NTP·설정·런처 복귀는 §5 모듈로.
3. 프로젝트 전용 상수는 `config.h`에 (`kBrightness = 10`, 화면 틈 `kBezelGapPx = 24` 등), 보드 공통 값은 `ds_board.h`에서 (복제 금지).
4. 조작은 §3.1에 맞춘다 — 누르는 화면에 중요한 정보 두지 않기, 필요하면 왼손 모드, 런처는 BTN1을 누른 채 리셋할 때만 (§5.8).
5. 앱 크기가 1.25MB에 가까우면 공통 `partitions.csv` + `Huge APP` (§2). 어떤 경우에도 1.5MB 이하.
6. Arduino 의존 없는 순수 로직은 별도 `.h/.cpp`로 분리해 `test/`에 호스트(g++) 테스트를 두고 `test/run_all.sh`로 한 번에 돌린다.
7. 문서는 두 벌로 쓴다 — 영문 `README.md`와 한국어 `README.ko.md`(기능·조작·배선·파일 구성·빌드 설정, 내용은 같게).
   두 파일 맨 위에 서로 가는 링크를 둔다: 영문 `**English** | [한국어](README.ko.md)`, 한국어 `[English](README.md) | **한국어**`.
   한국어판에서 다른 문서로 거는 링크는 `README.ko.md`를 가리킨다. 자세한 사용 설명이 길면 `GUIDE.md`/`GUIDE.ko.md`를 따로 둔다.
   프로젝트 `RELEASE_NOTES.md`도 작성.
8. 루트 문서를 함께 고친다 (영문·한국어 두 파일 모두):
   - `README.md`·`README.ko.md` — 프로젝트 표에 행 추가(번호 = `order`, 같은 분류 묶음 안), 위의 "N programs / N가지 프로그램" 수
   - `GUIDE.md`·`GUIDE.ko.md` — "N개 프로젝트 전부가 라이브러리를 씁니다" 수, 웹 플래셔 절의 프로젝트 수·목록
   - `RELEASE_NOTES.md` — 저장소 버전 `vX.Y.Z` 새 항목 (새 프로젝트·기능은 Y, 수정은 Z를 올린다)
   - `libraries/DeskStreamCore/README.md`·`README.ko.md`의 "사용 중인 스케치" 목록
9. 웹 플래셔·런처에 올리려면 `firmware/projects.json`에 항목 추가:
   `id`, `name`/`nameEn`, `version`, `icon`, `order`, `sourcePath`, `description`/`descriptionEn`, `note`/`noteEn`
   (`note`에는 조작·배선·NVS 네임스페이스를 적는다).
   `order`가 웹 플래셔·런처 목록 번호다 — 런처 0, 같은 분류끼리 번호가 이어지게 넣고 뒤 번호를 민다.
   → Arduino IDE `Export Compiled Binary` (스케치의 `build/`에 생성) → `node tools/collect-firmware.mjs` → `--check` 통과 확인.
   - 전체 실행은 `firmware/manifest.json`과 런처 목록 `firmware/manifest.launcher.json`을 함께 다시 만든다.
   - **주의**: 전체 실행은 로컬에 `build/` Export가 없는 프로젝트를 SKIP하고 그 `firmware/<id>/`를 지우며 manifest에서도 뺀다.
     모든 프로젝트의 Export가 있는 PC에서만 전체 실행하고, 실행 뒤 `git status`로 다른 프로젝트 배포본이 지워지지 않았는지 확인한다.
   - `--project <id>`는 manifest.json을 **그 프로젝트 하나로 덮어쓰고** 런처 목록은 만들지 않는다. 쓴다면 결과를 기존 manifest에
     합치고 런처 목록도 맞춘 뒤 `--check`로 확인한다 (`--check`는 런처 목록이 manifest와 맞는지도 본다).
10. 웹 플래셔 앱(`web/`)을 고쳤을 때만 `web/RELEASE_NOTES.md`와 `web/package.json` 버전을 올린다.
    `main`에 푸시하면 `.github/workflows/deploy-web.yml`이 웹 플래셔를 자동 배포한다.

---

## 7. 라이브러리를 고쳐야 할 때

- 새 기능이 둘 이상의 프로젝트에 쓰일 만하면 **라이브러리에 넣는다.** 한 프로젝트 전용이면 스케치에 둔다.
- 설정값은 매크로가 아니라 **설정 구조체 필드**로 받는다 (라이브러리는 스케치의 `config.h`를 볼 수 없다).
  기존 동작이 바뀌지 않도록 새 옵션의 기본값은 "끔"으로 둔다.
- 순수 로직이면 `src/`에 Arduino 의존 없이 두고 `test/`에 테스트를 추가한 뒤 `test/run_all.sh` 표에 등록한다.
- `library.properties`의 `version`과 `DeskStreamCore.h`의 `DS_CORE_VERSION`을 함께 올리고,
  `libraries/DeskStreamCore/RELEASE_NOTES.md`에 기록한다 (호환이 깨지면 명시).
- **이 라이브러리를 쓰는 모든 스케치를 다시 빌드한다** (지금은 저장소의 22개 프로젝트 전부). 특히 앱 크기를 확인한다 (§2, 1.5MB).
  `tools/collect-firmware.mjs`는 라이브러리가 바이너리보다 새로우면 그 스케치를 "다시 export" 대상으로 알려 준다.

```bash
bash libraries/DeskStreamCore/test/run_all.sh     # 라이브러리 호스트 테스트
node tools/collect-firmware.mjs --check           # 배포본 manifest 검증
```

- 시계 3종은 웹 페이지 JS와 펌웨어를 대조하는 하네스가 있다(`Hangeul_Clock/test/js/run_all.sh`,
  `ENG_Clock/test/js/run_all.sh`, `Chinese_Clock/test/run_all.sh`). 라이브러리 소스 경로를 읽는 검사가 있으므로
  웹 설정·NTP 쪽을 고치면 함께 돌린다.
