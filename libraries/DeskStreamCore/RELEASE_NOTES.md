# DeskStreamCore Release Notes

## [v0.9.0] - 2026-12-11
### 💤 화면 자동 꺼짐 — `ds::ScreenSleep`, `DisplayCore::setPower()`
- `ScreenSleep`(순수 로직): 활동이 `timeoutMs`(기본 5분) 동안 없으면 `tick()`이 끌 때를 알리고, 꺼진 뒤 첫 `touch()`는 true를
  돌려줘 그 입력은 깨우기만 하게 한다. `tick(now, keepOn)`의 keepOn이 true인 동안(카운트다운·알람·보정)은 끄지 않는다.
- `DisplayCore::setPower(on)`: HW 전송이 끝난 뒤 4패널을 `setPowerSave`로 켜고 끈다 (버퍼·화면 내용은 남는다).
- 적용: Tilt_Level·Tilt_Fluid(기울기도 활동), Morse_Trainer(키 입력도 활동), Universal_Timer(카운트다운·알람 중 유지).
  Air_Mouse·Agent_Monitor의 기존 꺼짐 기능은 그대로 둔다. 호스트 테스트 `test_screen_sleep` 10건.

### 🧭 MPU-6050 공용 드라이버 — `ds::Mpu6050`
- Tilt_Level·Air_Mouse·Tilt_Fluid에 따로 있던 드라이버(`mpu6050.cpp`)를 합쳤다. 범위·필터는 앱이 `writeReg()`로 정하고,
  자이로 맞추기(`calibrateGyro`, 잔차 재기 선택)와 DMP(`dmpBegin`·`dmpRead`)를 함께 준다. 레지스터 순서·값은 예전 드라이버와 같다.
- 장치 핸들을 읽을 때마다 붙였다 떼지 않고 **한 번 붙여 둔다**. 예전에는 화면 엔진이 버스 오류 때 버스를 지우고 다시 만드는데
  (`recoverBus()`) 남의 장치가 붙어 있으면 지우지 못해 매번 뗐다. 이제 `I2CPlatform::addExtraDevice()`로 등록하면
  `recoverBus()`가 먼저 떼고 버스를 다시 만든 뒤 다시 붙인다. 핸들은 `extraDevice(id)`로 쓸 때마다 받는다.

### 🧹 `ds::returnToLauncher()` 삭제
- 쓰는 앱이 없었고, 런처 진입은 BTN1을 누른 채 리셋할 때만이라는 규칙과 맞지 않아 지웠다 (`sys/ds_launcher.*`).

## [v0.8.0] - 2026-12-10
### 🔐 앱별 BLE 본딩 저장소 — `ds::selectBleBondStore()`, `ds::bleStaticRandomAddr()`
- NimBLE-Arduino(2.5.0)는 본딩을 NVS 네임스페이스 `nimble_bond` 하나에 저장한다(이름이 라이브러리에 고정). 같은 보드에 페이지 터너와
  에어 마우스를 번갈아 올리면 한 앱의 페어링이 다른 앱에 보이고, 같은 기기를 두 앱에 페어링하면 키를 덮어썼다.
- `selectBleBondStore(app, legacy)`: NimBLE를 켜기 전에 부르면, 저장소 주인(`ds_ble/owner`)이 다른 앱일 때 지금 저장소를 그 앱의 백업
  `bk_<앱>`으로 옮기고 내 백업을 꺼내 넣는다. 주인을 ""로 적은 뒤에만 저장소를 비우므로 중간에 전원이 꺼져도 백업은 남는다.
  NVS 공간이 모자라 백업을 못 하면 저장소를 건드리지 않고 false. 이 기능 전 보드의 저장소는 `legacy` 앱 것으로 본다.
- `bleStaticRandomAddr(mac, salt, out)`: 칩 MAC과 앱별 값으로 만든 고정 랜덤 주소 (같은 보드·같은 앱이면 늘 같음).
- 결정 규칙은 순수 함수(`ds_ble_bond_policy.h`) — 호스트 테스트 `test_ble_bond` 11건. 9종 통과.

### 🔅 기본 밝기 10
- `DisplayConfig::brightness`(기본 10)를 `DisplayCore::begin()`이 4화면에 건다. 예전에는 U8g2 초기값(0xCF)으로 매우 밝았다.
  밝기를 직접 정하는 앱은 `begin()` 뒤 `setBrightness()`로 덮어쓰므로 그대로다. 정하지 않던 앱
  (Tune_Tempo·Universal_Timer·Game_Of_Life·GPS_DASH·Sound_Visualizer_4_OLEDs·OLED_Wide_test·DS_DECK)은 10으로 켜진다.

### 🔔 `ds::Buzzer` 스레드 안전
- `beep()`/`playMelody()`/`stop()`(부른 태스크)과 타이머 콜백(타이머 태스크)이 `_notes`·`_idx` 등을 잠금 없이 함께 썼다.
  콜백 도중 다른 태스크가 멜로디를 끊으면 `nullptr` 배열을 읽을 수 있었다 (Morse_Trainer 키 태스크 사이드톤,
  Tune_Tempo `esp_timer` 메트로놈). 이제 모든 상태 변경을 뮤텍스 안에서 한다.
- 오래된 만료 거르기: 타이머가 만료돼 콜백이 잠금을 기다리는 사이 새 소리가 시작되면, 그 콜백이 새 소리를 바로 끊었다.
  단계마다 끝날 시각을 적어 두고 그 전에 온 만료는 무시한다.
- 타이머 명령 큐가 차서 타이머를 못 걸면 소리를 바로 끈다 (예전에는 소리가 끝나지 않을 수 있었다).
- API는 그대로. ISR에서는 부르지 않는다.

### 📶 `ds::WifiService` — 저장된 AP가 있으면 포털 대신 오프라인
- 예전: 저장된 AP에 10초 안에 못 붙으면 바로 설정 포털 → 포털도 실패하면 재부팅. 정전 뒤 공유기가 늦게 켜지면
  시계가 포털에 머물거나 재부팅을 반복했다.
- 이제: 저장된 AP가 있으면 `savedAttempts`(기본 3)번 시도하고, 그래도 안 되면 **포털 없이 `false`로 반환**한다.
  앱은 오프라인으로 계속 돌고 `loop()`가 `reconnectIntervalMs`(60초)마다 재접속한다.
  포털은 저장된 AP가 없을 때만 열린다 (공장 초기화 뒤, 처음 쓰는 보드). `restartOnFail`은 이 포털 실패에만 쓴다.
- WiFi 바꾸기는 그대로: 런처의 Wi-Fi 화면, 또는 프로젝트의 초기화(`resetSettings()` → 재시작 → 포털).
- 순수 함수 `wifiStepAfterFailedAttempt()` + `test_wifi_portal` 6건 추가 (26건).

## [v0.7.0] - 2026-11-23
### 🚀 `ds::returnToLauncher()` — 런처로 돌아가기
- `sys/ds_launcher.*`: factory 파티션(런처 esp-launcher)이 있으면 다음 부팅을 런처로 정하고 재시작한다.
  런처가 없거나 부팅 파티션을 바꾸지 못하면 아무것도 바꾸지 않고 `false` 를 돌려준다.
- 라이브러리에만 추가했다 — 아직 이 함수를 부르는 스케치는 없다 (런처 진입은 BTN1 을 누른 채 리셋, 2초 유지).
- `DS_CORE_VERSION` 을 `library.properties` 와 맞췄다 (0.6.1 때 0.6.0 으로 남아 있던 것 포함).

## [v0.6.1] - 2026-11-10
### 🐛 `ds::utf8CharLen` — 남은 길이가 256 의 배수면 0 반환 (무한 루프)
- 남은 바이트 수 `remaining` 을 `(uint8_t)` 로 잘라 비교해서 **256·512·768… 이 남으면 0 을 반환**했다.
  함수 문서는 0 이 되지 않음을 보장했고 호출부가 `i += len` 으로 전진하므로, 그 지점에서 루프가 영원히 돌았다
  (Agent_Monitor 에서 340바이트 메시지의 256바이트 남은 지점에서 장치가 멈춤). `int` 로 비교하도록 고쳤다.
- 회귀 테스트 6건 추가 (`test_utf8_len` 35건 — 옛 코드에서는 5건 실패). 8종 전부 통과.

## [v0.6.0] - 2026-11-10
### 📶 WiFiManager 제거 — 자체 설정 포털
- `ds::WifiService` 포털을 WiFiManager 대신 직접 구현했다: 열린 AP(`apName`) + 캡티브 DNS(모든 도메인 → 192.168.4.1)
  + 설정 페이지(주변 SSID 목록 — 신호 세기 순·중복 제거, 직접 입력, 비밀번호) → 그 자리에서 연결 시도 →
  실패하면 이유(네트워크 없음 / 비밀번호·거부 / 시간 초과)를 페이지에 표시.
  - API(`WifiConfig`·`begin`·`loop`·`resetSettings`)는 그대로 — 스케치 변경 없음.
  - 자격증명은 `WiFi.begin(ssid, pass)`로 ESP32 NVS에 저장 — WiFiManager와 같은 곳이라 **기존 기기 설정 유지**.
  - `resetSettings()`는 `WiFi.disconnect(true, true)`로 저장된 AP를 지운다.
- **크기**: 웹서버를 쓰는 스케치 기준 WiFiManager 약 90KB → 자체 포털 약 18KB (**약 74KB 감소**).
  `library.properties`의 `depends`에서 WiFiManager를 뺐다 — 설치하지 않아도 빌드된다.
- 보안: 페이지에 찍히는 SSID(누구나 정할 수 있는 값)는 HTML 이스케이프한다. 설정 AP는 예전과 같이 **암호 없는 열린 AP**다.
- 순수 함수 `ds_wifi_portal_util`(SSID·비밀번호 검증, HTML 이스케이프) + 호스트 테스트 `test_wifi_portal` 20건 — 8종 통과.

## [v0.5.0] - 2026-11-09
### 🧩 512x64 캔버스 지원 (3단계)
- `display/ds_canvas.*`: `ds::canvasToScreenPages(canvas, width, column, out)` — 행 우선·MSB 먼저 1bpp 캔버스
  (LovyanGFX 1bit 스프라이트·Game_Of_Life 엔진 버퍼)를 화면별 SSD1306 페이지 버퍼로 전치하는 순수 함수.
- `DisplayCore::pushCanvas(canvas, reverseOrder)`: 4화면 전치 + `push()` (180° 장착 시 화면 순서 뒤집기 옵션).
- 호스트 테스트 `test_canvas`(7건, 무작위 패턴 전 픽셀 왕복 포함) — 7종 통과.
- 사용 중인 스케치: 12개 전부 (Sound_Visualizer_4_OLEDs v3.5.0, Screen_To_OLEDs v2.3.0, OLED_Wide_test v1.3.0 추가).

## [v0.4.0] - 2026-11-09
### 🧩 U8g2 프로젝트 6종 전환에 필요한 확장 (2단계)
- **버튼** (`ds_button_fsm.h` · `ds_buttons.*`):
  - 이벤트를 **비트마스크**로 돌려준다 (`BUTTON_SHORT | BUTTON_LONG | BUTTON_PRESS | BUTTON_REPEAT`).
    한 번의 update에서 LONG과 REPEAT가 함께 날 수 있다 — Universal_Timer에서 REPEAT가 LONG을 덮어쓰던 문제가 사라졌다.
  - `ButtonTiming`에 자동 반복(`repeatDelayMs`·`repeatIntervalMs`)과 안정 디바운스(`stableMs`) 추가. 둘 다 기본 0(끔) — 시계 동작은 그대로.
  - `BUTTON_PRESS`(누르는 순간) 이벤트, `setCallback(idx, ev, fn)`, 조회 API `events(idx)`·`isPressed(idx)`.
  - (호환 깨짐: `ButtonFsm::update()` 반환형 `ButtonEvent` → `uint8_t` 비트마스크)
- **부저**: `playMelody(notes, count, loop)` — `loop=true`면 `stop()`까지 반복(알람). `stop()`·`isLooping()` 공개.
- 호스트 테스트: `test_button_fsm` 30건(자동 반복·LONG|REPEAT 동시·안정 디바운스 추가).
- 사용 중인 스케치: 시계 3종 + Game_Of_Life v1.1.0, Universal_Timer v1.1.0, Stats_Monitor v1.6.0, GPS_DASH v2.7.0,
  DS_DECK v1.6.0, Smart_Info_Station v2.10.0.

## [v0.3.0] - 2026-11-09
### 🧩 ENG_Clock · Chinese_Clock 전환에 필요한 확장 (1단계 ②)
- `ConfigField` 플래그 `FIELD_NO_WEB`: NVS에만 저장하고 웹 API(GET/POST)에서 건너뛴다 — 웹이 여러 필드를
  묶은 계산 키로 다루는 경우(중국어 시계 `presentation` = display_mode + script_type).
- `DS_CFG_U8_F` 매크로 (플래그 지정 U8 필드).
- `WebConfigApi::AfterPost` 훅이 POST 본문(`const char*`)을 받는다 — 테이블 밖 키를 `jsonGetInt` 등으로 처리.
  (호환 깨짐: 훅 시그니처 `void()` → `void(const char*)`. Hangeul_Clock 반영)
- 사용 중인 스케치: Hangeul_Clock v2.11.0, ENG_Clock v1.1.0, Chinese_Clock v1.1.0.

## [v0.2.0] - 2026-11-09
### 🧩 서비스 모듈 추가 (1단계: Hangeul_Clock v2.10.0에서 추출)
- **화면 엔진** `ds::DisplayCore` (+ `ds::I2CPlatform`, 고속 SW I2C): U8G2 4개 개별 버퍼, 셰도 diff,
  HW 태스크/SW 병렬 전송, 재시도 마스크·버스 복구, 밝기/반전/플립, FPS 벤치마크.
  `config.h` 매크로 → `ds::DisplayConfig` 런타임 설정(기본값 = 1.1MHz·병합 전송·SW 100ns).
  - 셰도 비교를 함수 호출 대신 포인터로 직접 한다 (같은 결과, 루프 오버헤드만 줄임).
  - SW gpio 콜백이 하드코딩 핀 대신 `u8x8->pins`를 쓴다.
  - 수정: HW 명령 패킷 콜백의 넘침 플래그가 매 호출 초기화되던 문제 (넘친 패킷이 잘린 채 전송될 수 있었다).
- **입력** `ds::Buttons` + 순수 상태 머신 `ds::ButtonFsm` (짧게 > 50ms, 길게 > 1000ms — 기존과 동일).
- **부저** `ds::Buzzer`: 비프와 멜로디를 FreeRTOS 타이머로 **비차단** 재생.
- **네트워크** `ds::WifiService`(비차단 접속·포털·재접속), `ds::TimeSync`(NTP 감독, `tzProvider` 콜백).
- **설정** `ds::ConfigStore`(필드 테이블·NVS·지연 저장·마이그레이션 훅) + `ds::WebConfigApi`(GET/POST `/api/config`).
  - 로드 때 모든 필드를 검증한다 (범위 밖·잘못된 문자열은 기본값 유지). 저장은 하나라도 무효면 전체 거부.
  - 마이그레이션 훅은 NVS 네임스페이스가 없는 첫 부팅에도 불린다.
- **유틸** `ds::Logger`(시리얼 + OLED 4줄), 순수 JSON 파서 `ds_json_lite`.
- `library.properties`: `depends=U8g2, WiFiManager`.
- 호스트 테스트 6종(151건) — `test_json_lite`, `test_button_fsm` 신설.

## [v0.1.0] - 2026-11-09
### 🏗️ 라이브러리 기반 신설 (0단계)
- Arduino 라이브러리 골격 추가: `library.properties`, 묶음 헤더 `DeskStreamCore.h`(`DS_CORE_VERSION`), `namespace ds`.
- `ds_board.h`: 공통 핀 맵(BTN 1·4·10·9, 부저 7, HW I2C 5/6, SW I2C 2/3), OLED 주소(0x3C/0x3D), 화면 치수.
- Hangeul_Clock v2.10.0 에서 순수 모듈을 옮김(로직 변경 없음, 네임스페이스만 적용):
  - `display/ds_i2c_retry_policy.h`, `net/ds_time_sync_policy.h`, `net/ds_tz_util.*`, `util/ds_utf8.h`
  - `TIMEZONE_MAX_LEN` 매크로 → `ds::kTimezoneMaxLen` 상수 (값 48 동일)
- 호스트 테스트 4종과 `test/run_all.sh` 이전 — 109건 통과.
- 이 버전을 include 하는 스케치는 없었습니다 (v0.2.0에서 Hangeul_Clock 전환).
