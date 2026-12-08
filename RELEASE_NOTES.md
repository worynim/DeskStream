## [v4.68.0] - 2026-12-09
### 🔄 DeskStream V2의 변경 반영 — 수평계 0.2.1, AI 에이전트 모니터 펌웨어 0.7.2
- 수평계 0.2.1(V2 0.3.1에서): 화면 4를 짧게 누르면 아무 반응이 없어 고장처럼 보이던 문제. 이제 삐 소리와 함께 화면 4에 `Hold 1 sec / to calibrate`를 1.5초 보여 줍니다(길게 = 보정 시작은 그대로). 호스트 테스트 95개 통과.
- AI 에이전트 모니터 펌웨어 0.7.2(V2 펌웨어 0.8.1에서): BLE로 연결됐는데 장치에 서명 키가 없으면 화면 1·2 아래에 `USB로 키 등록 필요` · `보안: 버튼 잠김`을 늘 보여 줍니다(승인 화면은 화면 1만). PC 클라이언트는 0.8.6 그대로.
- 두 앱 모두 버튼·핀 변경은 없습니다(V2 전용 MPU 배선·화면 계층은 넣지 않음). 실기 확인 대기.
- 웹 플래셔·런처 배포본 `firmware/Tilt_Level/`(20번, 앱 458,640 → 458,784 B)·`firmware/Agent_Monitor/`(11번, 906,784 → 906,864 B) 갱신, manifest 병합·런처 목록 항목 갱신, `--check` 통과(23개).

## [v4.67.1] - 2026-12-07
### 🐛 모스 부호 연습기 0.3.1 — 숫자 0과 글자 O 구분
- 숫자 0을 빗금 0(오른쪽 위 → 왼쪽 아래 사선, 큰 글꼴은 2px)으로 그려 글자 O와 구분합니다. 연습 문제 글자, 단어, 화면 3의 풀이 글자, FREE 풀이 글, 레벨 글자 목록, 설정 LEVEL 미리보기에 적용했고 점수·속도 숫자는 그대로입니다.
- 웹 플래셔·런처 21번 배포본 `firmware/Morse_Trainer/`를 0.3.1로 갱신했습니다(앱 463,920 → 464,736 B), `--check` 통과(23개). 이력은 `Morse_Trainer/RELEASE_NOTES.md`.

## [v4.67.0] - 2026-12-07
### ✨ 에어 마우스 0.3.0 — DeskStream V2의 변경 반영: 세로 화면, 커서 위아래 방향 수정
- 화면 글자를 세로로 돌렸습니다(세로로 쥐었을 때 화면 1 쪽이 위, Page_Turner와 같음). 64px 폭에 맞게 줄을 나눴습니다.
- 커서 위아래가 반대로 움직이던 문제를 고쳤습니다(V2 실기 피드백): 쥐는 방향 END 1·END 4의 앞 방향 센서 축을 바꿨습니다. 좌우와 BACK 쥐기는 그대로입니다.
- V2 전용 배선·I2C 버스 코드는 넣지 않았습니다(V1은 화면 1·2의 HW I2C 버스 공유 그대로). 호스트 테스트 통과.
- 웹 플래셔·런처 14번 배포본 `firmware/Air_Mouse/`를 0.3.0으로 갱신했습니다(앱 727,456 → 728,464 B), `--check` 통과(23개). 이력은 `Air_Mouse/RELEASE_NOTES.md`.

## [v4.66.0] - 2026-12-06
### ✨ 에어 마우스 0.1.0 — 새 프로젝트, 웹 플래셔·런처 14번 등록
- 보드를 손에 쥐고 흔들어 PC 커서를 움직이는 BLE HID 마우스 `Air_Mouse`를 추가했습니다. MPU-6050 자이로(화면 1·2와 같은 HW I2C, 0x68)로 손 회전을 읽고, 중력을 추적해 비틀어 쥐어도 좌우가 수평입니다. PC·폰 블루투스에서 **DS Air Mouse**를 연결합니다.
- 화면 1 왼쪽 클릭(드래그) / 2 오른쪽 클릭 / 3 커서 가운데로 / 4 설정(속도·가속·쥐는 방향·가운데 방식, NVS `airmouse`). 움직임을 50ms 모았다가 보내고 버튼을 누르거나 뗄 때 버리고 150ms 멈춰 클릭 때 커서가 흔들리지 않습니다. 켤 때 자이로 보정, 내려놓으면 멈추고 바이어스를 다시 맞춥니다.
- 호스트 테스트 `Air_Mouse/test/run_all.sh`. 웹 플래셔·런처 목록 14번(블루투스 입력, 페이지 터너 뒤)으로 넣고 사운드 비주얼라이저~초광폭 OLED 테스트를 15~22번으로 밀었습니다. 배포본 `firmware/Air_Mouse/`(앱 727,456 B, Page_Turner와 같은 `partitions.csv`·`build_opt.h`), manifest 병합·런처 목록 번호 갱신, `--check` 통과(23개). 루트 README·GUIDE·AI_GUIDE·라이브러리 README 프로젝트 수 22, 밀린 프로젝트 README 번호 갱신. 이력은 `Air_Mouse/RELEASE_NOTES.md`.

## [v4.65.0] - 2026-12-06
### ✨ 런처 0.4.1 — 목록 화면 Prev 버튼·누르고 있으면 계속 넘기기
- 런처 목록 화면(Firmware 등)에서 BTN1이 **Prev**(이전 항목)가 되어 네 버튼이 Prev · Next · Select · Back입니다. 패널 아래 반전 막대에 "Prev"가 표시됩니다(목록 줄은 한 줄 줄어듦).
- Prev·Next를 누르고 있으면 0.4초 뒤부터 150ms 간격으로 계속 넘어가고 60ms까지 빨라집니다. 목록의 끝과 처음은 이어집니다. 메인 메뉴·메시지 화면은 그대로이고, 앞 화면에서 누른 채 들어온 버튼이나 BTN1을 누른 채 부팅해 들어온 경우에는 넘어가지 않습니다.
- `firmware/Launcher/`: esp-launcher 0.4.1 번들(esp-launcher d7eeed6, 런처 865,760 B, factory 여유 17.4%). 기기에서 **Info → Update** 로 받습니다(설치된 앱은 지워짐). `projects.json` 런처 버전 0.4.1, manifest·런처 목록의 런처 항목 갱신, `--check` 통과(22개). GUIDE 런처 버튼 설명 추가.

## [v4.64.0] - 2026-12-06
### ✨ 모스 부호 연습기 0.3.0 — 단어 맞추기 모드
- 새 모드 WORDS: 단어가 나오면 앞 글자부터 하나씩 칩니다. 맞으면 다음 글자, 틀리면 그 자리에 X와 정답 부호를 보여 주고 같은 글자를 다시 치게 합니다(그 단어는 틀림). 모드 순서는 FREE → PRACTICE → WORDS → SETUP.
- 난이도 WORD LV 1~5: 2~3글자 / 4글자 / 5글자 / 6~7글자 / 무전 약어·Q부호. AUTO LV가 켜져 있으면 최근 10단어 중 8개 이상 실수 없이 맞힐 때 한 단계 오릅니다.
- 호스트 테스트 `test_words` 추가. 웹 플래셔·런처 20번 배포본 `firmware/Morse_Trainer/`를 0.3.0으로 갱신했습니다(앱 456,576 → 463,920 B), `--check` 통과(22개). 이력은 `Morse_Trainer/RELEASE_NOTES.md`.

## [v4.63.0] - 2026-12-06
### ✨ 수평계 0.2.0 — MPU-6050 DMP로 기울기 읽기
- 수평계가 MPU-6050의 DMP(칩 안에서 자이로·가속도를 합친 자세, i2cdevlib MotionApps 2.0 펌웨어, MIT)로 기울기를 읽습니다. 손에 들고 움직이거나 툭 쳐도 기포가 거의 튀지 않습니다(실기: 툭 친 구간 프레임 사이 각도 변화 0.013°, 이전 가속도 필터 0.536°). 가만히 있을 때 값은 가속도로 잰 값과 0.1° 안에서 같고, 180° 보정값도 그대로 반영됩니다.
- 켤 때 약 1초 `Hold still` — 자이로 오프셋을 잽니다. DMP가 맞는 자세에 이를 때까지(세운 자세에서 약 7초) 이전과 같은 가속도 필터 값을 보여 주다가 두 값이 맞으면 DMP로 넘어갑니다. DMP를 못 올리면 가속도만 쓰고 `NO DMP`를 띄웁니다.
- 웹 플래셔·런처 배포본 갱신: `firmware/Tilt_Level/`(앱 450,544 → 458,640 B), manifest 두 개 반영, `--check` 통과(22개). 호스트 테스트 95개. 이력은 `Tilt_Level/RELEASE_NOTES.md`.

## [v4.62.0] - 2026-12-05
### 🔄 Stats Monitor · Screen To OLEDs PC 앱도 자동 업데이트
- Agent Monitor(0.8.6)와 같은 `updater.py` 를 Stats Monitor PC 클라이언트 2.5.0, Screen To OLEDs PC 클라이언트 2.4.0 에 넣었습니다. 켤 때와 하루에 한 번 웹 플래셔 최신 버전을 확인해 받아서 바꾸고 다시 시작합니다(Screen To OLEDs 는 스트리밍을 멈춘 뒤). 세 복사본이 같은지는 Agent_Monitor 테스트가 확인합니다.
- `firmware/clients.json`: Stats Monitor 2.4.2 → 2.5.0, Screen To OLEDs 2.3.4 → 2.4.0 (릴리스 `Stats_Monitor-client-v2.5.0`, `Screen_To_OLEDs-client-v2.4.0`).

## [v4.61.1] - 2026-12-05
### 🔄 AI 에이전트 모니터 PC 앱 자동 업데이트 (0.8.6)
- Agent Monitor PC 앱이 켤 때와 하루에 한 번 웹 플래셔의 `firmware/clients.json` 에서 최신 버전을 확인해, 더 높으면 GitHub Release 실행 파일을 받아 바꾸고 다시 시작합니다. 트레이 메뉴 **업데이트 확인** 추가, 설정 `[update] auto = false` 로 끔. 이력은 `Agent_Monitor/RELEASE_NOTES.md`.
- `firmware/clients.json` 의 Agent Monitor 버전 0.8.4 → 0.8.6 (릴리스 `Agent_Monitor-client-v0.8.6`, 0.8.5 태그는 이미 빌드됨).

## [v4.61.0] - 2026-12-05
### ✨ 수평계 0.1.0 — 새 프로젝트, 웹 플래셔·런처 19번 등록
- MPU-6050(화면 1·2와 같은 HW I2C, 0x68)으로 기울기를 재는 디지털 수평계 `Tilt_Level`을 추가했습니다. 세우면 화면 4개(+틈 24px×3 = 584px)를 긴 유리관으로 쓰는 막대 수평계, 눕히면 원형 기포(화면 2)와 X·Y 각도(화면 3)로 자세를 저절로 바꿉니다. 0.1° 단위 표시, 큰 숫자 보기.
- 화면 1 보기 바꾸기 / 2 HOLD / 3 기준 0 / 4 길게 보정. 보정은 시판 수평계처럼 놓고 한 번, 180° 돌려 한 번 재서 센서 축별 오차를 NVS(`tiltlevel`)에 저장합니다. HOLD·기준 0은 누르는 손 흔들림을 빼려고 0.4초 전 값을 씁니다.
- 호스트 테스트 49개(`Tilt_Level/test/run_all.sh`). 실기에서 40fps, MPU 읽기 실패 0을 확인했습니다.
- 웹 플래셔·런처 목록 19번으로 넣고(같은 MPU-6050 센서 프로젝트인 기울기 유체 18번 뒤) 모스 부호 연습기를 20번, 초광폭 OLED 테스트를 21번으로 밀었습니다. 배포본 `firmware/Tilt_Level/`(앱 450,544 B, 파티션 `default`), manifest 병합·런처 목록 재생성, `--check` 통과(22개). 루트 README·GUIDE·AI_GUIDE·라이브러리 README 프로젝트 수 21. 이력은 `Tilt_Level/RELEASE_NOTES.md`.
- `firmware/clients.json`의 AI 에이전트 모니터 PC 클라이언트 버전을 0.8.2 → 0.8.4로 맞췄습니다(릴리스 `Agent_Monitor-client-v0.8.4`). 앞선 커밋에서 빠져 웹 플래셔 배포 검사(`--check`)가 실패하던 문제입니다.

## [v4.60.2] - 2026-12-02
### 🔧 앱 안에서 런처로 가는 버튼 없앰 — 튜너 & 메트로놈 0.1.5, 모스 부호 연습기 0.2.1
- 런처는 USB를 뺐다가 BTN1을 누른 채 연결하거나 리셋하고, BTN1을 2초 더 누르고 있기로만 들어갑니다(모든 프로젝트 공통 규칙). 버튼 길게 누르기로 런처에 가던 두 프로젝트를 고쳤습니다: 튜너 & 메트로놈은 BTN4 길게, 모스 부호 연습기는 모드 버튼(오른손 화면 1) 길게. 길게 눌러도 이제 아무 일도 없고, 띠의 `hold:EXIT` 표시도 뺐습니다.
- AI_GUIDE §5.8과 GUIDE의 런처 안내를 새 규칙으로 고쳤습니다. 앱은 버튼으로 `ds::returnToLauncher()`를 부르지 않습니다(라이브러리 함수는 그대로).
- 웹 플래셔·런처 배포본 갱신: `firmware/Tune_Tempo/`(앱 490,288 → 489,920 B), `firmware/Morse_Trainer/`(앱 456,960 → 456,576 B), `--check` 통과(21개). 이력은 각 프로젝트 `RELEASE_NOTES.md`.

## [v4.60.1] - 2026-12-02
### 📝 AI_GUIDE 보강 · 영문판
- `AI_GUIDE.md`를 영문판으로 바꾸고 한국어판을 `AI_GUIDE.ko.md`로 옮겼습니다 (README·GUIDE와 같은 이름 규칙). 한국어 README·GUIDE 링크는 한국어판을 가리킵니다.
- 하드웨어 설계 메모(§3.1) 추가: 화면을 누르면 그 아래 버튼(버튼 i = 화면 i), 원버튼 게임은 화면 3개 + 버튼 화면 1개, 화면 사이 약 4mm(≈24px) 틈을 넣은 월드 좌표, 밝기 약 10, 여분 핀(GPIO 0 ADC·GPIO 20/21 UART·HW I2C) 활용과 MPU-6050을 화면 HW I2C 버스에 함께 붙이는 방법.
- 앱 크기 상한을 바로잡았습니다: 런처가 있는 보드에서는 앱이 `ota_0` 1.5MB에 들어가므로 Huge APP이어도 1.5MB 이하.
- 빠진 API 추가: `waitIdle()`, `isPressed()`, `connected()`, `saveNow()`, 런처 복귀 `ds::returnToLauncher()`(§5.8).
- 새 프로젝트 체크리스트 보강: 루트 GUIDE·라이브러리 README 목록·저장소 버전 갱신, projects.json 필드, 수집 스크립트 전체 실행이 Export 없는 프로젝트 배포본을 지우는 점과 `--project`가 manifest를 덮어쓰는 점.
- 루트 README 두 벌의 프로젝트 수를 19 → 20으로, DeskStreamCore README 두 벌의 "사용 중인 스케치"에 Tune_Tempo·Desk_Runner·Tilt_Fluid·Morse_Trainer를 더해 20개로 고쳤습니다.

## [v4.60.0] - 2026-12-02
### ✨ 모스 부호 연습기 0.2.0 — 새 프로젝트, 웹 플래셔·런처 등록
- 화면 하나(오른손 기본 화면 4)를 전신 키처럼 눌러 모스 부호를 치는 `Morse_Trainer`를 추가했습니다. 누르는 동안 사이드톤이 울리고 친 점·선을 글자로 풀어 보여 줍니다. 속도 AUTO는 최근 누름 길이로 점·선 길이를 스스로 맞추고, 고정 5~40 WPM도 고를 수 있습니다. 점 8개 이상은 정정 부호(한 글자 지우기)입니다.
- 연습 모드는 Koch 순서의 앞 n글자(레벨)를 문제로 내고 채점하며, 자주 틀린 글자가 더 자주 나옵니다. 0.2.0부터 AUTO LV(기본 켬): 지금 레벨에서 최근 20개 중 90% 이상 맞히면 레벨이 1 오르고 새 글자를 바로 냅니다.
- 순수 로직은 호스트 테스트(`Morse_Trainer/test/run_all.sh`)로 확인하고, 실기에서 업로드·부팅을 확인했습니다.
- 웹 플래셔·런처 목록 19번으로 넣고 초광폭 OLED 테스트를 20번으로 밀었습니다. 18번과 v4.59.0은 병합 전인 기울기 유체(`Tilt_Fluid`) 작업 몫으로 비워 두었습니다. 배포본 `firmware/Morse_Trainer/`(앱 456,960 B, 파티션 `default`), `--check` 통과(20개). 루트 README·GUIDE 프로젝트 수 19. 이력은 `Morse_Trainer/RELEASE_NOTES.md`.

## [v4.59.0] - 2026-12-01
### ✨ 기울기 유체 0.1.0 — 새 프로젝트, 웹 플래셔·런처 등록
- 화면 4개를 긴 수조 하나(584x64, 화면 사이 4mm 틈은 24px 보이지 않는 칸)로 쓰고, MPU-6050(화면 1·2와 같은 HW I2C, 0x68)으로 기울기를 읽어 알갱이를 흘리는 `Tilt_Fluid`를 추가했습니다. 모드는 물·모래·꿀, 알갱이 500~3000개(기본 1000), 화면 1 모드 / 2 개수 / 3 흔들기 / 4 다시 뿌리기 / 4 길게 수평 보정.
- 물은 FLIP/PIC(Matthias Müller의 Ten Minute Physics 방식)를 고정소수점으로 옮겨 4px 격자에서 압력을 풀어, 한 덩어리로 출렁이고 벽을 타고 오릅니다. 모래·꿀은 한 픽셀에 하나인 알갱이 규칙. ESP32-C3에 FPU가 없어 모두 정수 연산입니다.
- MPU-6050을 화면 버스(1.1MHz) 위에서 장치별 400kHz로 읽습니다. 실기에서 400k~1.1MHz 각 200회 읽기 실패 0을 확인했습니다.
- 호스트 테스트 16개(`Tilt_Fluid/test/run_all.sh`). 웹 플래셔·런처 목록에서 비워 둔 18번으로 넣었습니다. 배포본 `firmware/Tilt_Fluid/`(앱 446,608 B, 파티션 `default`), `--check` 통과(21개). 루트 README·GUIDE 프로젝트 수 20. 이력은 `Tilt_Fluid/RELEASE_NOTES.md`.

## [v4.58.0] - 2026-12-01
### ✨ 데스크 러너 0.5.0 — 계속 빨라지는 난이도(350px/s 상한), 1000점마다 레벨, 조합 장애물, 웹 플래셔 배포본 갱신
- 전에는 약 2분 30초에 250px/s에서 속도가 멈추고 500점 뒤로는 난이도가 그대로였습니다. 이제 그 뒤로도 10초마다 조금씩 빨라져 약 9분 10초에 350px/s(상한)에 닿습니다.
- 거리 점수 1000점마다 레벨이 오릅니다(배경 구역 전환과 같은 시점, 점프 화면 `LV n`, 상승음과 깜빡임). 장애물 사이 여유가 레벨마다 줄고(LV6에서 가장 좁음), LV2부터 조합 장애물(지우개 2개, 지우개+연필, 낮은 비행기 2대), LV3부터 넓은 책상 틈(최대 48px)과 더 잦은 비행기가 나옵니다. 가장 긴 점프로 넘을 수 있는 최소 간격은 늘 지킵니다.
- 배경음악 템포가 속도를 따라 약 185 BPM까지 올라갑니다.
- 호스트 테스트 352개 통과(최고 속도에서 모든 장애물 쌍·조합을 피할 수 있는지 포함), 실기 50fps 확인. 웹 플래셔·런처 17번 배포본 `firmware/Desk_Runner/`를 0.5.0으로 갱신했습니다(앱 454,496 → 455,520 B), `--check` 통과(19개). 이력은 `Desk_Runner/RELEASE_NOTES.md`.

## [v4.57.1] - 2026-12-01
### 🚀 데스크 러너 0.4.0 — 웹 플래셔·런처 등록
- 원버튼 러너 게임 `Desk_Runner`를 웹 플래셔·런처 목록 17번으로 넣고 초광폭 OLED 테스트를 18번으로 밀었습니다. 배포본 `firmware/Desk_Runner/`(앱 454,496 B, 파티션 `default`), `--check` 통과(19개). 루트 README·GUIDE 프로젝트 수 18.

## [v4.57.0] - 2026-12-01
### ✨ 데스크 러너 0.4.0 — 화면 틈 · 너트와 별 · 배경 · 칩튠 배경음악
- 0.1.1: 화면 사이 4mm 틈을 24px 보이지 않는 칸으로 반영해 장애물이 화면 경계에서 순간 이동하지 않습니다.
- 0.2.0: 너트(+10점, 바닥·중간·높은 곳)와 별(+50점, 보호막 1회)을 모으는 요소를 넣었습니다.
- 0.3.0: OLED 밝기를 대비 10으로 낮춰 번인을 줄이고, 밤하늘(별·달·별똥별)과 책상 소품 7종으로 배경을 꾸몄습니다. 거리 점수 1000점마다 분위기가 바뀝니다. 소리 설정은 ALL/SFX/OFF 3단계.
- 0.4.0: 이 프로젝트 전용 5채널 칩튠 신디사이저(부저를 78.125kHz PWM DAC로, 약 15.9kHz 타이머 인터럽트 합성)로 새로 지은 16마디 배경음악을 멜로디·베이스·화음·드럼 4성부로 내고, 효과음은 전용 채널로 냅니다(음악은 효과음의 약 45% 음량). 같은 핀을 쓰는 `ds::Buzzer`는 이 프로젝트에서만 쓰지 않습니다.
- 호스트 테스트 210개 통과, 실기에서 50fps 확인. 웹 플래셔 등록은 아직입니다. 이력은 `Desk_Runner/RELEASE_NOTES.md`.

## [v4.56.1] - 2026-12-01
### 🔧 튜너 & 메트로놈 0.1.4 — 튜너로 가면 메트로놈 정지
- 튜너 모드로 넘어가면 메트로놈을 멈춥니다. 전에는 튜너에서도 계속 울려 클릭 뒤마다 음높이 분석을 쉬었습니다. 쓰지 않던 탭 템포 화면 코드도 지웠습니다(동작 변화 없음).
- 웹 플래셔 배포본 `firmware/Tune_Tempo/`를 0.1.4로 갱신했습니다(앱 490,496 → 490,288 B), `--check` 통과(18개). 이력은 `Tune_Tempo/RELEASE_NOTES.md`.

## [v4.56.0] - 2026-12-01
### ✨ 튜너 & 메트로놈 0.1.3 — 새 프로젝트, 웹 플래셔·런처 등록
- 마이크(GPIO 0)로 음높이를 재는 악기 튜너와 메트로놈 `Tune_Tempo`를 추가했습니다. 기타·베이스·우쿨렐레(하이 G)·바이올린·크로매틱 프리셋에서 목표 음·옥타브와 **몇 번 줄인지**를 보여 주고, 부저로 줄의 기준음을 들려줍니다. 메트로놈은 30~250 BPM, 박자 2/4·3/4·4/4·6/8·강세 없음, 무음 모드(화면 반전·LED)를 지원합니다.
- 버튼은 모든 모드에서 BTN1 = 고르기/주 동작, BTN2 = −, BTN3 = +, BTN4 = 다음 모드(길게 런처)이고, 화면 아래 띠에 버튼 역할을 적었습니다.
- 신호 경로는 ADC 32kHz → FIR → 16kHz → YIN이고, 순수 로직은 호스트 테스트 140개(`Tune_Tempo/test/run_all.sh`)로 확인합니다.
- 웹 플래셔·런처 목록 15번으로 넣고 게임 오브 라이프 16번, 초광폭 OLED 테스트 17번으로 밀었습니다. 배포본 `firmware/Tune_Tempo/`(앱 490,496 B, 파티션 `default`), `--check` 통과(18개). 이력은 `Tune_Tempo/RELEASE_NOTES.md`.

## [v4.55.0] - 2026-12-01
### ✨ 데스크 러너 0.1.0 — 새 원버튼 러너 게임
- 책상 위 로봇 "볼트"가 지우개·연필·컵·책상 틈·종이비행기를 뛰어넘는 게임 `Desk_Runner`를 추가했습니다. 화면 1~3이 플레이 영역, 화면 4를 눌러 점프합니다(왼손 모드는 화면 1). 누르고 있으면 더 높이 뜁니다.
- 게임 로직은 순수 C++이고 호스트 테스트(`Desk_Runner/test/run_all.sh`)로 모든 장애물 쌍을 피할 수 있는지 확인합니다. 실기 시험 전이라 웹 플래셔에는 아직 올리지 않았습니다. 이력은 `Desk_Runner/RELEASE_NOTES.md`.

## [v4.54.3] - 2026-11-27
### 🔧 GPS 대시보드 2.8.0 — 웹 OTA 제거
- 런처로 설치하면 GPS 대시보드의 웹 OTA 업로드가 항상 실패했습니다(앱 칸이 하나뿐이라 자기 자신을 덮어쓸 수 없음). 다른 프로젝트와 같이 웹 OTA를 빼고, 업데이트는 웹 플래셔·런처로 합니다. WiFi AP 웹 디버그 로그 뷰어는 그대로입니다.
- 웹 플래셔 배포본 `firmware/GPS_DASH/`를 2.8.0으로 갱신했습니다(앱 1,116,496 → 1,107,728 B). 이력은 `GPS_DASH/RELEASE_NOTES.md`.

## [v4.54.2] - 2026-11-27
### 🐛 스마트 정보 스테이션 2.14.1 — 런처에서 "too big"으로 설치되지 않던 문제
- 2.14.0 앱이 런처의 앱 칸(1.5MB)보다 커서 런처에서 설치되지 않았습니다. 갈무리7·갈무리11 한글 글꼴을 상용 한글 2,350자로 줄이고, 한글 YouTube 채널 이름도 갈무리11로 그려 unifont 한글 글꼴을 뺐습니다. 2,350자에 없는 음절은 화면에 그려지지 않습니다.
- 웹 플래셔 배포본 `firmware/Smart_Info_Station/`를 2.14.1로 갱신했습니다(앱 1,862,496 → 1,425,712 B). 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.

## [v4.54.1] - 2026-11-27
### 📝 README 정리 — 짧은 README와 자세한 GUIDE로 나눔
- 루트와 16개 프로젝트 README(한·영)를 소개 · 핵심 기능 · 버튼 · 설치만 남기도록 줄이고, 기존 본문은 각 폴더의 `GUIDE.md`·`GUIDE.ko.md`로 옮겼습니다(내용은 그대로).
- 루트 README의 프로젝트 목록을 분류별 한 줄 표로 바꾸고 버전을 `firmware/projects.json`과 맞췄습니다. DeskStreamCore 설정·웹 플래셔·런처·펌웨어 배포 절차는 루트 `GUIDE.md`로 옮겼습니다.
- GitHub에서 `1~5, … 6~8`처럼 물결표 두 개가 취소선으로 보이던 곳을 `\~`로 고치고, 깨진 문서 안 링크(Agent_Monitor 설정 파일, DeskStreamCore → 최초 설정)를 바로잡았습니다.

## [v4.54.0] - 2026-11-27
### ✨ 스마트 정보 스테이션 2.14.0 — 기온 그래프 · 관심 종목 · 동네 날씨 수집 수정
- 새 위젯 기온 그래프(화면별 도시의 오늘 시간별 예보 기온, Open-Meteo)와 관심 종목(화면마다 국내·해외 종목 하나, 네이버 증권). 관심 종목은 웹에서 이름으로 검색해 고르고, 장이 열려 있을 때 1분마다 갱신합니다.
- 동네 날씨를 가져오지 못하던 문제를 고쳤습니다. 기상청 날씨누리 디지털 예보 페이지가 개편되어 페이지 안의 JSON에서 읽도록 바꿨고, 기본 동네 코드를 강원특별자치도 새 코드(`5111054500`)로 바꿨습니다. 옛 `42…` 코드가 저장된 기기는 웹에서 동네를 다시 골라야 합니다.
- D-day 이름을 갈무리11(12px) 글꼴로 크게 표시합니다.
- 웹 플래셔 배포본 `firmware/Smart_Info_Station/`를 2.14.0으로 갱신했습니다(앱 1,556,544 → 1,862,496 B), `--check` 통과(17개). 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.

## [v4.53.1] - 2026-11-26
### 📝 런처 복귀 안내 — RESET 대신 USB 연결
- 런처로 돌아가는 방법을 "BTN1을 누른 채 USB를 연결하고 2초 유지"로 바꿔 안내합니다. 케이스에 넣으면 RESET 버튼을 누를 수 없기 때문입니다.
- README(한·영)와 웹 플래셔의 런처 설명(`firmware/projects.json`·`manifest.json`)을 고쳤습니다. 펌웨어 동작은 그대로입니다.

## [v4.53.0] - 2026-11-26
### ✨ 스마트 정보 스테이션 2.12.0 · 2.13.0 — 웹 영문 페이지 · 일출·일몰 · 주간 날씨 · 설정 저장 수정
- 2.12.0: 웹 설정 페이지를 한국어·영어로 바꿔 볼 수 있습니다(오른쪽 위 `한국어 | EN`, 브라우저에 기억, 처음엔 브라우저 언어).
- 2.13.0: 새 위젯 일출·일몰(달 모양 그림·위상)과 주간 날씨(5일). 세계 시계·일출일몰·주간 날씨는 웹 "화면별 도시"에서 화면마다 도시를 고릅니다(기본 New York / Seoul). Open-Meteo, API 키 없음.
- 2.13.0: 설정이 재시작 후 사라지던 문제를 고쳤습니다. 보드 NVS(20KB, 다른 펌웨어와 공유)가 개발 중 버전의 옛 키로 가득 차 새 설정 쓰기가 조용히 실패했습니다. 부팅 때 옛 키를 지우고, 칸별 설정을 칸마다 문자열 하나로 줄여 저장하며, 저장에 실패하면 웹에 알립니다.
- 웹 플래셔 배포본 `firmware/Smart_Info_Station/`를 2.13.0으로 갱신했습니다(앱 1,532,432 → 1,556,544 B), `--check` 통과(17개). 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.

## [v4.52.0] - 2026-11-26
### ✨ 스마트 정보 스테이션 2.11.0 — 새 위젯 5종 · 이름 검색 · YouTube 빠른 수집
- 새 위젯: 해외 날씨, 세계 시계(화면마다 도시, 기본 New York), 환율(엔·유로·위안), 이더리움, D-day(화면마다 이름·날짜). 모두 API 키 없이 동작합니다. 한국 시계·세계 시계는 12/24시간제를 고를 수 있습니다.
- 웹 설정: 화면 배치에 놓인 위젯의 설정 칸만 보이고, 동네 날씨는 동 이름으로, 해외 날씨·세계 시계는 도시 이름으로 검색해 고릅니다. 입력 칸에서 엔터로 저장되지 않습니다. 자동 페이지 전환 간격을 고를 수 있습니다.
- YouTube 구독자 수를 YouTube 웹 페이지의 내부 요청(채널 "검색" 탭)으로 받아 약 2.5MB 대신 약 10KB만 읽습니다. 환율은 외환시장 기준 평일 24시간 갱신합니다.
- OLED에 동네 이름·발표 시각·미세먼지 지역 이름을 갈무리7(SIL OFL 1.1)로 표시하고, 날씨 3칸을 가운데 정렬했습니다.
- 웹 플래셔 배포본 `firmware/Smart_Info_Station/`를 2.11.0으로 갱신했습니다. 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.

## [v4.51.2] - 2026-11-26
### 🐛 스마트 정보 스테이션 2.10.3 — YouTube 구독자 수집·장 시간·웹 입력·미수신 표시
- 날씨·미세먼지·YouTube 응답을 줄 단위 `String` 대신 고정 크기 버퍼로 훑는 스캐너(`stream_scanner.h`)로 읽습니다. YouTube 구독자 문구는 1.65MB짜리 한 줄 안에 있어 예전 방식으로는 힙에 올릴 수 없었습니다.
- 장 시간을 각 시장의 현지 시각으로 판단합니다(국내 UTC+9, 미국 동부 서머타임 반영, 월~금 04:00~20:00 ET). 웹에서 시간대를 바꿔도 영향이 없습니다.
- 웹 설정 페이지 입력값 HTML 이스케이프, 시간대 부호 표시(`+9`/`-5`), 범위 밖 위젯 값은 "사용 안 함", 부팅 시 NVS 값 범위 검사.
- 값을 받기 전 미세먼지·날씨 시간대를 "--"로 표시합니다. 미사용 `isWidgetVisible()` 제거.
- 웹 플래셔 배포본 `firmware/Smart_Info_Station/`를 2.10.3으로 갱신(앱 1,331,600 → 1,333,120 B), `--check` 통과(17개). 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.

## [v4.51.1] - 2026-11-25
### 📦 웹 플래셔 배포본 — 스마트 정보 스테이션 2.10.2
- `firmware/Smart_Info_Station/`를 2.10.2(데이터 경합·갱신 요청 유실·실패 재시도 수정, v4.50.1) 빌드로 바꿨습니다. 앱 이미지 1,330,368 → 1,331,600 B.
- `firmware/projects.json` 버전, `manifest.json`·런처 목록 `manifest.launcher.json`의 해당 항목만 갱신했습니다(다른 프로젝트 그대로). `--check` 통과(17개).

## [v4.51.0] - 2026-11-25
### 📜 라이선스 명시 — 소프트웨어 MIT · 하드웨어 CERN-OHL-S-2.0
- 루트에 `LICENSE`(MIT)와 `LICENSE-HARDWARE`(CERN-OHL-S-2.0 원문)를 추가했습니다. 하드웨어 설계(회로도 `DeskStream_Schematic.pdf`, `hardware.md`)는 CERN-OHL-S-2.0, 그 밖의 펌웨어·라이브러리·PC 클라이언트·웹 플래셔·스크립트는 MIT입니다.
- 루트 README(영문·한국어) 끝에 라이선스 절을 추가했습니다. 포함된 외부 글꼴 데이터는 각 글꼴의 원래 라이선스를 따르고(갈무리7은 SIL OFL 1.1), 보드를 만들어 배포할 때는 설계 소스 위치를 표기해야 한다고 적었습니다.

## [v4.50.1] - 2026-11-25
### 🐛 스마트 정보 스테이션 2.10.2 — 데이터 경합·갱신 요청 유실·실패 처리
- 수집 태스크가 시세·날씨 등 `String`을 바꾸는 동안 화면이 같은 값을 읽던 경합을 뮤텍스(`DataLock`)로 막았습니다. 웹 설정 변경도 같은 잠금을 씁니다.
- 수집 도중 들어온 강제 갱신(BTN4 길게·웹 저장) 요청이 사라지던 문제를 고쳤습니다.
- 수집이 실패하면 30분을 기다리지 않고 60초 뒤 다시 시도합니다. 날씨는 3개 시간대를 모두 받았을 때만 반영합니다. 이력은 `Smart_Info_Station/RELEASE_NOTES.md`.
- 웹 플래셔 배포본(`firmware/`)은 아직 2.10.1입니다.

## [v4.50.0] - 2026-11-25
### 🔢 웹 플래셔 1.10.0 · 런처 목록 — 프로젝트 번호
- 웹 플래셔 프로젝트에 번호를 붙였습니다. 런처 `00`, 시계·시간 `01`~`05`(한글·영어·중국어·세계 시계, 범용 타이머), 정보·측정 `06`~`08`(스마트 정보 스테이션, GPS 대시보드, 무선 환경 분석기), PC 연동 `09`~`11`(시스템 상태 모니터, 화면 스트리머, AI 에이전트 모니터), 블루투스 입력 `12`~`13`(DS DECK, 페이지 터너), 그래픽·데모 `14`~`16`(사운드 비주얼라이저, 게임 오브 라이프, 초광폭 OLED 테스트).
- 번호는 `firmware/projects.json` 의 `order` 이고, 웹 플래셔 목록도 이 순서입니다. `tools/collect-firmware.mjs` 가 런처 목록(`manifest.launcher.json`) 이름 앞에 같은 번호를 붙여 런처 Firmware 목록에도 보입니다(런처 펌웨어 변경 없음). 펌웨어 바이너리는 그대로입니다. 이력은 `web/RELEASE_NOTES.md`.
- 웹 플래셔에서 런처를 맨 위 별도 묶음으로 나눠 보여 주고, 프로젝트 수에서 뺐습니다.
- 루트 README(영문·한국어)의 프로젝트 목록을 같은 번호·순서로 다시 정렬했습니다.

## [v4.49.0] - 2026-11-25
### 🌐 README 영문판 — 영문 `README.md` · 한국어 `README.ko.md`
- 루트·16개 프로젝트·Chiptune_Buzzer·`ENG_Clock/test`·`Hangeul_Clock/test`·`libraries/DeskStreamCore` 의 README 21개를 두 벌로 나눴습니다. `README.md` 는 영문, 기존 한국어 내용은 `README.ko.md` 로 옮겼고, 두 파일 맨 위에 서로 가는 링크를 두었습니다.
- 한국어판 안에서 다른 프로젝트·라이브러리로 거는 링크는 `README.ko.md` 를 가리킵니다.
- 웹 플래셔 1.9.1: 프로젝트 카드의 **README ↗** 링크가 화면 언어를 따라 `README.ko.md`(한국어) / `README.md`(English)를 엽니다. 이력은 `web/RELEASE_NOTES.md`.
- `AI_GUIDE.md` 새 프로젝트 체크리스트에 README 두 벌 작성 규칙을 추가했습니다.

## [v4.48.1] - 2026-11-23
### ✨ 런처 0.2.1 — 기다리는 동안 움직이는 막대
- Wi-Fi 연결·목록 불러오기·설치 시작·Run처럼 시간이 걸리는 화면에서 화면 아래 막대 안을 덩어리가 좌우로 오갑니다. 멈춘 것처럼 보이던 대기 화면을 고쳤습니다(실기 확인).
- 웹 플래셔 배포본 `firmware/Launcher/`를 esp-launcher 0.2.1(9a7b59b) 번들로 갱신했습니다. 런처 0.2.0을 쓰는 기기는 런처 **Info → Update** 로 받을 수 있습니다(설치돼 있던 앱은 다시 설치).

## [v4.48.0] - 2026-11-23
### 🔄 런처 0.2.0 — 기기에서 런처 업데이트
- 런처 **Info** 메뉴에서 카탈로그에 더 새 런처가 있으면 **Update** 로 바로 업데이트합니다. 새 런처를 앱 칸(ota_0)에 받아 부팅한 뒤 스스로 factory로 옮겨 앉습니다. **설치돼 있던 앱은 지워지므로 다시 설치**해야 하고, Wi-Fi 설정·글꼴은 남습니다. 어느 단계에서 전원이 끊겨도 런처가 뜹니다(실기 확인).
- 런처 0.1.x는 Firmware 목록에 "Launcher"가 보이고, 설치하면 같은 방식으로 0.2.0이 됩니다.
- `tools/collect-firmware.mjs`: 런처 목록 `manifest.launcher.json` 끝에 런처 항목(`"type": "launcher"`)을 번들에서 자동으로 넣습니다. `--check`도 검사합니다.
- 웹 플래셔 배포본 `firmware/Launcher/`를 esp-launcher 0.2.0(ad9bf00) 번들로 갱신했습니다. 웹 플래셔 앱은 바뀌지 않았습니다.

## [v4.47.1] - 2026-11-23
### 🐛 런처 0.1.1 — 런처에서 연결한 Wi-Fi를 앱이 쓰지 못하던 문제
- 런처에서 Wi-Fi에 연결해도 그 AP가 Wi-Fi 드라이버 저장소(`nvs.net80211`)에 남지 않아, 런처로 설치·실행한 앱이 저장된 AP 없이 시작해 설정 포털을 열었습니다. 런처가 시험용 RAM 저장소에서 연결한 뒤 같은 설정을 다시 넣으면 드라이버가 flash에 쓰지 않았기 때문입니다.
- 런처 0.1.1은 드라이버 저장소에 바로 설정하며 연결을 시도합니다(모두 실패하면 시도 전 값으로 되돌림). 실기 확인: 전체 지우기 → 런처 Wi-Fi 연결 → World_Clock 설치 시 앱이 바로 연결.
- 웹 플래셔 배포본 `firmware/Launcher/`를 esp-launcher 0.1.1(08b0dc7) 번들로 갱신했습니다. 이미 0.1.0을 설치한 보드는 웹 플래셔에서 런처를 다시 굽고(전체 지우기 끔) 런처에서 Wi-Fi → Connect를 한 번 해 주세요.

## [v4.47.0] - 2026-11-23
### 🚀 런처(esp-launcher) 연동 — 웹 플래셔 1.9.0 · DeskStreamCore 0.7.0
- 웹 플래셔에 **런처 (esp-launcher)** 항목을 추가했습니다. 보드 화면에서 펌웨어 목록을 골라 Wi-Fi로 설치하고, BTN1을 누른 채 리셋해 2초 유지하면 런처로 돌아옵니다. 사용법은 README "런처 (esp-launcher)".
- 웹 플래셔가 보드의 파티션 테이블을 읽어 런처가 있으면 **앱만 ota_0에 설치**하고 런처를 남깁니다. 전체 지우기를 켜면 예전처럼 4개 이미지를 모두 써서 런처가 지워집니다. 이력은 `web/RELEASE_NOTES.md`.
- `tools/collect-firmware.mjs`: `kind: "launcher"` 항목은 esp-launcher 번들(`firmware/Launcher/bundle.json`)을 그대로 쓰고, 전체 수집 때 런처용 목록 `firmware/manifest.launcher.json` 을 manifest 에서 자동으로 만듭니다(목록이 같으면 날짜도 그대로). `--check` 가 이 목록이 manifest 와 맞는지도 검사합니다.
- DeskStreamCore 0.7.0: `ds::returnToLauncher()` 추가(라이브러리에만, 스케치 변경 없음). 이력은 `libraries/DeskStreamCore/RELEASE_NOTES.md`.

## [v4.46.1] - 2026-11-22
### 🔗 웹 플래셔 다운로드 — Agent_Monitor PC 앱 0.8.2
- 웹 플래셔 다운로드 목록(`firmware/clients.json`)의 Agent_Monitor 를 0.8.1 → 0.8.2 로 갱신했습니다 (Release `Agent_Monitor-client-v0.8.2`, macOS arm64 · Windows x64). 펌웨어는 0.7.1 그대로입니다.

## [v4.46.0] - 2026-11-22
### 🪟 Agent_Monitor 0.8.2 — 사용량 직접 조회를 Windows · Linux 에서도
- `[usage] poll = true` 가 Windows · Linux 에서도 동작합니다 (로그인 토큰을 `~/.claude/.credentials.json` 에서 읽기만 함 — 터미널 `claude` 로 구독 계정 로그인 필요). PC 클라이언트만 변경, 펌웨어 그대로. 이력은 `Agent_Monitor/RELEASE_NOTES.md`.

## [v4.45.1] - 2026-11-22
### 🔗 웹 플래셔 다운로드 — Agent_Monitor PC 앱 0.8.1
- 웹 플래셔 다운로드 목록(`firmware/clients.json`)의 Agent_Monitor 를 0.8.0 → 0.8.1 로 갱신했습니다 (Release `Agent_Monitor-client-v0.8.1`, macOS arm64 · Windows x64). 펌웨어는 0.7.1 그대로입니다.

## [v4.45.0] - 2026-11-22
### 🔔 Agent_Monitor 0.8.1 — 트레이 메뉴에서 부저 켜기/끄기
- PC 클라이언트 트레이 메뉴에 **부저 소리** 체크 항목을 추가했습니다. 누르면 설정 파일 `[device] mute` 를 바꾸고 장치에 바로 반영합니다 (재시작 불필요). PC 클라이언트만 변경, 펌웨어 그대로. 이력은 `Agent_Monitor/RELEASE_NOTES.md`.

## [v4.44.0] - 2026-11-20
### 🌙 Page_Turner 1.1.0 — 밝기 최저 · 테두리로만 그리는 화면
- 어두운 곳에서 눈부시지 않고 OLED 전력을 줄이도록 밝기를 최저(contrast 1)로 고정하고, 화살표·아이콘·버튼 이름표·선택 표시를 채움/반전 없이 테두리로만 그립니다. 고른 항목은 테두리 두 겹으로 표시합니다.
- OLED3의 `Change mode` 설명이 화면 폭에서 잘려 두 줄로 나눴습니다. 이력은 `Page_Turner/RELEASE_NOTES.md`.
- 웹 플래셔 배포본 갱신: `firmware/projects.json` 1.1.0 · `firmware/Page_Turner/` · `manifest.json`(다른 항목 그대로 병합), `--check` 통과.

## [v4.43.0] - 2026-11-20
### 📖 Page_Turner 신규 — BLE 페이지 터너 (v1.0.0)
- 장치를 세로로 쥐고 엄지로 웹소설·웹툰·유튜브 쇼츠를 넘기는 블루투스 리모컨을 추가했습니다 (16번째 프로젝트). 카메라 셔터(BTN2는 몇 초 뒤 찍는 딜레이 셔터)와 PPT 넘김도 지원합니다.
- 키보드 · 미디어 키 · 마우스 휠을 합친 BLE HID(NimBLE-Arduino 2.5.0). 앱 이름별 모드 7개의 신호와 이동량은 Android 실기 시험으로 정했습니다 (웹소설·카메라 = 볼륨 키, 카카오 웹툰 = 방향키, 시리즈 웹툰·유튜브 = 1칸씩 나눠 보내는 휠).
- 연결 기기 슬롯 3개(폰·PC 등을 다시 페어링 없이 전환), 설정·마지막 모드·슬롯 NVS 저장, 1분 화면 끄기 · 5분 딥슬립(BTN1·BTN2로 깨움). 시험판(0.1.0)부터의 이력과 실기에서 찾은 BLE 버그 2건(끊긴 뒤 광고 멈춤, 구독 저장 한도 초과로 페어링 삭제)은 `Page_Turner/RELEASE_NOTES.md`, 설계는 `Page_Turner/DESIGN.md`.
- 웹 플래셔 배포본 추가: `firmware/projects.json`(order 16)·`firmware/Page_Turner/`·`manifest.json`(다른 15개 항목은 그대로 병합), 공통 파티션(app0 2.5MB), `--check` 통과(16개 프로젝트).
- 루트 README 프로젝트 목록·개수, DeskStreamCore README 사용 중인 스케치에 추가.

## [v4.42.0] - 2026-11-19
### 💾 Universal_Timer 1.3.0 — 마지막 설정 시간 기억 · 알람 후 복원 시간 수정
- 시/분/초 버튼으로 바꾼 시간을 START할 때 NVS에 저장하고, 다시 켜면 그 시간으로 시작합니다. 일시정지 후 그대로 재개할 때는 저장하지 않습니다.
- 중간에 일시정지했다가 재개하면 TIME OVER 해제 시 일시정지한 시간으로 돌아가던 문제를 고쳐, 처음 START한 시간으로 돌아갑니다. 실제 보드에서 확인했습니다. 이력은 `Universal_Timer/RELEASE_NOTES.md`.
- 웹 플래셔 배포본 갱신: `firmware/projects.json` 1.3.0 · `firmware/Universal_Timer/` · `manifest.json`(다른 항목 그대로 병합), `--check` 통과(15개 프로젝트).

## [v4.41.1] - 2026-11-18
### 🔗 웹 플래셔 다운로드 — Agent_Monitor PC 앱 0.8.0
- 웹 플래셔 다운로드 목록(`firmware/clients.json`)의 Agent_Monitor 를 0.7.0 → 0.8.0 으로 갱신했습니다 (Release `Agent_Monitor-client-v0.8.0`, macOS arm64 · Windows x64). 펌웨어는 0.7.1 그대로입니다.

## [v4.41.0] - 2026-11-18
### 📊 Agent_Monitor 0.8.0 — Claude 사용량 직접 조회
- 설정 `[usage] poll = true` 면 PC 데몬이 5분마다 Claude 사용량(5시간 · 주간)을 직접 조회합니다. Claude 데스크톱 앱만 써서 상태줄로 값이 들어오지 않을 때를 위한 기능입니다 (macOS 만, 기본 꺼짐 — Claude Code 가 쓰는 비공개 주소와 키체인 로그인 토큰을 읽기 전용으로 사용). PC 클라이언트만 변경, 펌웨어 그대로. 이력은 `Agent_Monitor/RELEASE_NOTES.md`.

## [v4.40.2] - 2026-11-17
### 🩹 Agent_Monitor 0.7.1 — 상세 화면에서 닫은 세션이 다시 나타나던 문제
- 상세 화면 BTN2(CLOSE)로 닫은 세션이 다음 훅 이벤트에 같은 슬롯으로 돌아와 BACK 처럼 보였습니다. 이제 새 질문 · 승인 요청 · 세션 시작 때만 다시 보입니다 (PC 클라이언트만 변경, 펌웨어 그대로). 이력은 `Agent_Monitor/RELEASE_NOTES.md`.

## [v4.40.1] - 2026-11-15
### ▶ 웹 플래셔 1.8.1 — 프로젝트 영상 링크
- 웹 플래셔 상단 칩 줄에 프로젝트 영상 YouTube 재생목록 링크를 추가했습니다(한국어/영어). 이력은 `web/RELEASE_NOTES.md`.

## [v4.40.0] - 2026-11-15
### 🌍 World_Clock 신규 — 세계 4곳 시계 (v0.1.0)
- OLED 화면 하나에 도시 하나의 현지 시각을 보여주는 시계를 추가했습니다 (15번째 프로젝트). 큰 AM/PM 글자 · 해/달 아이콘 · 하루 막대로 오전/오후와 낮/밤을 구분합니다.
- 웹 페이지 없이 화면을 눌러 장소를 고릅니다: 화면을 길게 누르면 그 화면이 미리보기, 나머지 세 화면이 세계 지도(취소) · 서쪽 · 동쪽 버튼이 됩니다.
- 도시 113개(한글·영문), 서머타임 자동 반영. 시간대 규칙은 tzdata 2026f 기준이며 호스트 테스트가 시스템 zoneinfo와 대조합니다.
- 화면 1~4 짧게 누르기로 12/24시 · 밝기 · 정보 카드 · 한글/영문을 바꿉니다. 설정은 NVS에 저장됩니다.
- **실제 보드에서는 아직 확인하지 않은 배포본입니다** (PC 화면 미리보기 · 호스트 테스트 · 빌드까지 확인). 이력은 `World_Clock/RELEASE_NOTES.md`.
- 웹 플래셔 배포본 추가: `firmware/projects.json`(order 15)·`firmware/World_Clock/`·`manifest.json`(다른 14개 항목은 그대로 병합), 공통 파티션(app0 2.5MB), `--check` 통과(15개 프로젝트).
- 루트 README 프로젝트 목록·개수, DeskStreamCore README 사용 중인 스케치에 추가.

## [v4.39.0] - 2026-11-15
### 🎵 Universal_Timer 1.2.0 — 오르골 알람 · 종소리 여운 / 🔔 Wireless_Analyzer 0.5.1 — 버튼음
- 종료 알람을 2500Hz 단음 반복에서 오르골 아르페지오(C → F → G → C, 16음, 한 사이클 약 2.5초)로 바꿨습니다. 버튼을 누를 때까지 반복합니다.
- 패시브 부저의 PWM duty를 50 → 30 → 18 → 10 → 6 → 3%로 60ms마다 낮춰, 알람·부팅 멜로디의 긴 음이 종소리처럼 사라집니다. 버튼 비프는 그대로입니다.
- `ds::Buzzer`는 `tone()`이라 duty가 50%로 고정되어, 프로젝트 안에 LEDC를 직접 쓰는 `BellBuzzer`를 두었습니다 (DeskStreamCore 변경 없음). 이력은 `Universal_Timer/RELEASE_NOTES.md`.
- 루트 README 버전·특징, AI_GUIDE 사용 예, DeskStreamCore README의 `ds_buzzer` 사용처를 고쳤습니다.
- **Wireless_Analyzer 0.5.1**: 버튼을 누르는 순간 짧은 버튼음(20ms · 3000Hz)을 냅니다. 이전에는 부저를 AP 추적 알림에만 써서 버튼을 눌러도 소리가 없었습니다. 이력은 `Wireless_Analyzer/RELEASE_NOTES.md`.
- 웹 플래셔 배포본을 Universal_Timer 1.2.0 · Wireless_Analyzer 0.5.1로 갱신했습니다 (`firmware/projects.json` 버전, manifest 두 항목 병합, `--check` 통과 14개).

## [v4.38.0] - 2026-11-11
### 📡 Wireless_Analyzer 신규 — 2.4GHz 무선 환경 분석기 (v0.5.0)
- ESP32-C3의 WiFi·BLE 무선부로 주변 무선 환경을 재는 단독 장치를 추가했습니다 (14번째 프로젝트). 공유기에 접속하지 않습니다.
- 화면 6개: 채널 스펙트럼 · 채널 혼잡도(비용 막대 + 실측 활동량 막대, 추천 채널과 이유) · AP 목록(RSSI 스파크라인) · AP 추적(그 채널만 빠르게 스캔, 부저 안내) · BLE 기기(수·거리 구간·이름·제조사, 주소는 표시 안 함) · 요약.
- 추천 채널: 같은 채널의 센 AP는 시간 나눠 쓰기, 옆 채널·약한 AP는 잡음(2배)으로 비용을 계산하고 1·6·11 밖 채널에 3dB, 실측 활동량 100프레임/s마다 3dB를 더합니다.
  ESP32-C3(1스트림)는 2스트림 데이터 프레임을 해독하지 못해, 전송 시간 대신 초당 제어·데이터 프레임으로 바쁜 정도를 잽니다 (부하 시험: 스트리밍 채널 153/s, 나머지 0~6).
- 측정 검증·설계 근거는 `Wireless_Analyzer/p0_spike/RESULTS.md`, 이력은 `Wireless_Analyzer/RELEASE_NOTES.md`.
- 웹 플래셔 배포본 추가: `firmware/projects.json`(order 14)·`firmware/Wireless_Analyzer/`·`manifest.json`(다른 13개 항목은 그대로 병합), 공통 파티션(app0 2.5MB), `node tools/collect-firmware.mjs --check` 통과(14개 프로젝트).
- 루트 README 프로젝트 목록·개수, DeskStreamCore README 사용 중인 스케치에 추가.

## [v4.37.2] - 2026-11-11
### 🖥️ Screen_To_OLEDs 2.3.4 — Windows 디스플레이 배율 적용
- 4K·200% 같은 고배율 Windows 에서 화면 스트리머 창과 글꼴이 배율 없이 작게 보이던 문제를 고쳤습니다. 창을 만들기 전에 DPI 인식을 켜고, 창 크기와 캡처 영역 핸들을 배율만큼 키웁니다 (macOS 변경 없음, 펌웨어 변경 없음).
- 웹 플래셔 다운로드 목록(`firmware/clients.json`) 2.3.4 갱신 — 실행 파일은 `Screen_To_OLEDs-client-v2.3.4` 태그로 빌드합니다.

## [v4.37.1] - 2026-11-11
### 📊 Agent_Monitor 펌웨어 0.7.1 — 사용량을 빈 슬롯 중 뒤쪽 두 화면에
- OLED 3·4 가 세션으로 차 있으면 사용량이 보이지 않던 것을, 빈 슬롯 중 뒤쪽 두 화면에 5시간 · 주간 순으로 보여주도록 바꿨습니다 (하나만 비면 5시간).
- README 에 구독 계정 로그인일 때만 사용량이 들어온다는 안내를 추가했습니다. 웹 플래셔 배포본 0.7.1 갱신.

## [v4.37.0] - 2026-11-11
### 📊 Agent_Monitor 0.7.0 — Claude Code 사용량 표시 · 승인 화면 정리 (펌웨어 0.7.0)
- OLED 3·4 가 빈 슬롯일 때 Claude Code 5시간 · 주간 사용량과 리셋까지 남은 시간을 보여줍니다. 상태줄(statusLine) 연동이 필요해 **업데이트 후 훅 설치를 한 번 다시 눌러야 합니다** (기존 statusLine 은 덮어쓰지 않음).
- 빈 슬롯의 길게 누르기 안내를 뺐습니다 (길게 눌러 PC 명령을 실행하는 기능은 그대로).
- 질문에 터미널에서 답하거나 터미널에서 거절했을 때 장치에 승인 화면이 남던 문제를 고쳤습니다.
- 웹 플래셔 배포본 0.7.0 · 다운로드 목록(`firmware/clients.json`) 0.7.0 갱신 — 실행 파일은 `Agent_Monitor-client-v0.7.0` 태그로 빌드합니다.

## [v4.36.1] - 2026-11-11
### 🩹 Agent_Monitor 펌웨어 0.6.3 — 화면 오른쪽 글자 잘림 · DONE 표시 반전
- 줄바꿈 위치 계산에서 글자 사이 여백이 빠져 줄 끝 한두 글자가 화면 오른쪽에서 잘리던 문제를 고쳤습니다 (한 줄 한글 16자 · 영문 약 25자).
- DONE 상태의 굵은 테두리가 글자를 가려서, 구분선 아래 영역을 반전해 표시하도록 바꿨습니다. 웹 플래셔 배포본 0.6.3 갱신.

## [v4.36.0] - 2026-11-11
### 🎨 PC 앱 아이콘 — Agent_Monitor 0.6.3 · Screen_To_OLEDs 2.3.3 · Stats_Monitor 2.4.2
- PC 클라이언트 3종의 실행 파일에 전용 아이콘을 넣었습니다. 아래쪽 OLED 4장을 공통으로 두고 위쪽 그림과 색으로 구분합니다 (그래프·청록 / 에이전트 얼굴·주황 / 모니터·보라). 각 spec 옆 `icons/` 에 `.icns` · `.ico` · 원본 SVG 가 있습니다.
- 동작 변경은 없습니다. 웹 플래셔 다운로드 목록(`firmware/clients.json`)도 새 버전으로 맞췄습니다 — 실행 파일은 `<프로젝트>-client-v<버전>` 태그로 빌드해야 합니다.

## [v4.35.1] - 2026-11-11
### 🩹 Agent_Monitor 펌웨어 0.6.2 — BLE 연결 간격 요청 제거
- 펌웨어 0.6.1 의 연결 간격 15~30ms 요청을 Windows 가 레지스트리에 저장해 다음 연결부터 적용했고, 노트북 내장 Bluetooth 에서 연결 시간 초과 · BT 마우스 멈춤이 생겼습니다. 데이터 길이 확장만 남겼습니다 (2KB 상세 줄 0.6.0 4.9초 → 2.7초).
- 0.6.1 을 쓴 Windows PC 는 저장된 `LERemoteConnParams*` 값을 지우고 재부팅해야 합니다 (Agent_Monitor RELEASE_NOTES 참고). 웹 플래셔 배포본 0.6.2 갱신.

## [v4.35.0] - 2026-11-11
### 🔑 Agent_Monitor 0.6.2 — BLE 모드 키 자동 등록 · Windows BLE 속도 (펌웨어 0.6.1)
- 데몬 기본이 BLE 전용이라 새 PC 에서 키를 등록할 기회가 없어, 상세 화면·승인·PC 명령 버튼이 모두 거부되던 문제를 고쳤습니다. 키가 다르면 USB 포트를 잠깐 열어 키만 등록합니다 (USB 가 없으면 30초마다 재시도).
- 펌웨어: BLE 연결 직후 연결 간격 15~30ms · 데이터 길이 확장 요청 — Windows 에서 2KB 상세 줄 2.46초 → 0.97초.
- Windows 콘솔(cp949)에서 로그 글자 때문에 장치 줄 처리가 멈추던 문제 수정.
- Windows 11 에서 키 자동 재등록·BLE 전송 시간 실기 확인. 실행 파일은 `Agent_Monitor-client-v0.6.2` 태그로 빌드해야 합니다.

## [v4.34.0] - 2026-11-10
### 📦 PC 클라이언트 실행 파일 — Agent_Monitor 0.6.1 · Screen_To_OLEDs 2.3.2
- 두 클라이언트에 PyInstaller spec 을 추가하고 웹 플래셔 다운로드 목록(`firmware/clients.json`)에 넣었습니다. 펌웨어는 바뀌지 않았습니다.
- Agent_Monitor: 트레이 메뉴에 Claude Code 훅 설치/제거 추가, Windows `shell` 명령 콘솔 창 억제.
- Screen_To_OLEDs: 실행 파일 설정 위치 `~/.deskstream/screen_to_oleds.json`, 실행 파일에서 Numba 캐시 끔, `requirements.txt` 추가.
- Agent_Monitor: 훅 포트가 사용 중이면 빨간 트레이 아이콘으로 이유 표시(조용히 꺼지던 문제).
- Screen_To_OLEDs: macOS 화면 기록 권한 확인·요청, 없으면 창 위에 안내.
- 웹 플래셔 v1.8.0: 클라이언트별 권한 설정 안내(설정 위치·권한이 없을 때 증상), Agent_Monitor "처음 한 번만 할 설정"(훅 설치) 안내. `clients.json` 에 `permissions` 추가.
- macOS 에서 두 앱 빌드·실행(Screen_To_OLEDs 는 Numba·tkinter 로드) 확인. Windows 는 미검증.

## [v4.33.0] - 2026-11-10
### 💻 웹 플래셔 v1.7.0 — PC 클라이언트 다운로드
- PC 클라이언트가 필요한 프로젝트(현재 Stats_Monitor)에 macOS·Windows 다운로드 버튼과 처음 실행 안내를 표시합니다. 목록은 새 파일 `firmware/clients.json` 이고, `collect-firmware.mjs --check` 가 spec 과의 버전 일치를 검증합니다.

## [v4.32.0] - 2026-11-10
### 📦 PC 클라이언트 단독 실행 파일 배포 — Stats_Monitor 파일럿
- 태그 `<프로젝트>-client-v<버전>` 을 푸시하면 `Build PC clients` 워크플로가 PyInstaller 로 macOS(arm64 .app zip)·Windows(x64 .exe)를 빌드해 GitHub Release 에 올립니다. 서명하지 않은 앱이라 처음 실행 시 보안 경고 안내가 필요합니다.
- Stats_Monitor 클라이언트 2.4.1 에 빌드 스펙(`stats_monitor.spec`)을 추가했습니다. macOS 메뉴 막대 전용 앱·BLE 연결·OLED 표시를 실기로 확인했고, Windows 는 실기 미검증입니다.
- Windows GPU 수집용 powershell 호출이 콘솔 창을 띄우지 않도록 했습니다.

## [v4.31.0] - 2026-11-10
### 🤖 Agent_Monitor v0.6.0 — 한글 표시(갈무리7), 상세 마지막 답변 4페이지, 데몬 기본 BLE · DeskStreamCore 0.6.1
- 화면 글꼴을 갈무리7(8px, OFL-1.1) 하나로 통일해 한글을 `?` 없이 표시합니다. 상세 화면 마지막 답변을 BTN3/BTN4 로 4페이지(한글 약 576자)까지 넘겨 봅니다. 데몬은 그냥 실행하면 BLE 로 연결합니다.
- **DeskStreamCore 0.6.1**: `ds::utf8CharLen` 이 남은 길이가 256 의 배수일 때 0 을 반환해 호출부가 무한 루프에 빠지던 버그를 고쳤습니다 (회귀 테스트 추가). 다른 프로젝트 바이너리는 다시 빌드하지 않았습니다.
- 웹 플래셔 배포본 Agent_Monitor 0.6.0 갱신 (`--check` 통과).

## [v4.30.0] - 2026-11-10
### 🤖 Agent_Monitor v0.5.0 — 설정 파일로 음소거·OLED 밝기, 상세 화면 BTN2 = 세션 닫기
- 설정 파일 `[device]` 의 `mute` · `brightness`(%) 로 음소거와 OLED 밝기(번인 완화)를 정하고 장치에 저장합니다. 장치 버튼 음소거는 제거하고, 상세 화면 BTN2 는 세션 닫기가 됐습니다.
- 웹 플래셔 배포본 Agent_Monitor 0.5.0 갱신 (`--check` 통과).

## [v4.29.0] - 2026-11-10
### 🔧 Agent_Monitor v0.4.3 — 데몬을 명령 없이 실행해도 동작
- `agent_bridge.py` 를 명령 없이 실행하면 오류로 멈추던 것을 트레이 모드로 시작하도록 바꿨습니다 (트레이 패키지가 없으면 아이콘 없이 실행). 펌웨어 변경 없음.

## [v4.28.0] - 2026-11-10
### 📦 웹 플래셔 배포본 갱신 — Sound_Visualizer 3.6.0
- Sound_Visualizer_4_OLEDs 3.5.1 → 3.6.0 재빌드(489,728 → 493,440 B): 시각화 모드 6종(미러·스펙트로그램·도트 매트릭스·파티클 추가). 웹 플래셔 설명도 갱신.
- Agent_Monitor 0.4.2 포함 13종 구성 확인 (`firmware/Agent_Monitor`, 소스 변경 없어 재빌드 안 함).
- `firmware/`·`manifest.json`·`projects.json` 갱신, `node tools/collect-firmware.mjs --check` 통과.

## [v4.27.0] - 2026-11-10
### 🤖 Agent_Monitor v0.4.2 — 빈 슬롯에 길게 누르기 명령 표시
- 빈 슬롯 화면에 그 버튼을 길게 눌렀을 때 실행되는 PC 명령 이름과 종류를 표시합니다. 웹 플래셔 배포본 0.4.2 갱신 (`--check` 통과).

## [v4.26.0] - 2026-11-10
### 🔇 Agent_Monitor v0.4.1 — 음소거 정리 · 무음 시간대 제거
- 음소거를 켜면 버튼음·알림음·부팅음이 모두 꺼지고, 끌 때만 확인음이 납니다. 무음 시간대 기능은 빼고 장치 음소거 켜기·끄기만 남겼습니다.
- 웹 플래셔 배포본 Agent_Monitor 0.4.1 갱신 (`--check` 통과).

## [v4.25.0] - 2026-11-10
### 🤖 Agent_Monitor v0.4.0 — BLE 무선 · 서명 · 트레이 앱 · 웹 플래셔 (P4)
- USB 우선, 없으면 BLE("DeskStream Agent")로 연결합니다. BLE 로 오는 버튼·승인 신호는 USB 로 등록한 키의 HMAC 서명·카운터가 맞을 때만 받습니다(가짜 장치·재전송 거부).
- 메뉴 막대 트레이 앱(`agent_bridge.py tray`), Windows 이식성 점검(실기 미검증), 데스크톱 앱(Code 탭) 세션 훅 수신 확인.
- 웹 플래셔 배포본에 13번째 프로젝트로 추가 (`firmware/Agent_Monitor`, `--check` 통과).

## [v4.24.0] - 2026-11-10
### 🎛️ Sound_Visualizer_4_OLEDs v3.6.0 — 시각화 모드 4종 추가
- 미러 스펙트럼·스펙트로그램·도트 매트릭스·파티클 추가. BTN4 짧게 누름으로 6개 모드를 순환한다.
- 파티클은 스펙트럼 막대 세기에 비례한 확률로 그 주파수 위치에서 떨어지고 바닥에서 옆으로도 튕긴다.
- 조용할 때 막대가 솟던 문제 완화: AGC 최대 게인 제한(`AGC_MIN_AMPLITUDE` 512), 노이즈 캘리브레이션 약 5초·마진 +25%. I2C 잡음 진단용 `DEBUG_MODE` 4·5 추가.
- 컴파일 확인만 했고 실기 최종 확인은 미완.

## [v4.23.0] - 2026-11-10
### 🤖 Agent_Monitor v0.3.0 — 세션 상세 화면 · 음소거 · PC 명령 (P3)
- 슬롯 버튼 짧게 = 세션 상세(최근 도구·마지막 답변·권한 모드), 길게 = 설정 파일(`~/.deskstream/agent_monitor.toml`)의 PC 명령(앱 앞으로·셸 명령·키 입력). 음소거(보드 저장)와 무음 시간대 추가.
- 실기 확인: 상세 화면·음소거, focus/shell 명령. keys 명령은 실기 미확인.

## [v4.22.0] - 2026-11-10
### 🤖 Agent_Monitor v0.2.0 — 장치 버튼으로 권한 승인/거절 (P2)
- 권한 요청이 오면 4-OLED가 승인 화면으로 바뀌고 BTN1 승인 · BTN2 다음 · BTN3 거절 · BTN4 나중에(터미널에 맡김)로 결정합니다. 데몬은 최대 290초 기다리며, 장치 미연결·시간 초과면 터미널에서 결정합니다(자동 허용 없음).
- 실기 확인: 실제 Claude Code 세션에서 승인·거절·나중에 3가지.

## [v4.21.0] - 2026-11-10
### 🤖 Agent_Monitor v0.1.0 신규 — AI 개발 에이전트 모니터 (P1 상태 표시)
- Claude Code 세션 상태를 4-OLED에 세션별로 표시하고 상태 변화를 부저로 알립니다. PC 데몬(`Agent_Monitor/bridge_py`)이 Claude Code 훅을 받아 USB 시리얼로 보냅니다.
- P0 훅 동작 검증(`Agent_Monitor/p0_spike`): 권한 요청 훅은 터미널 대화상자와 동시에 대기하고 먼저 답한 쪽이 이김, SessionStart 는 command 훅만 실행 등.
- 실기 확인: 데모 세션 4개 화면·버튼, 실제 Claude Code 세션. 웹 플래셔 배포본에는 아직 넣지 않았습니다.

## [v4.20.0] - 2026-11-10
### 📦 웹 플래셔 배포본 갱신 — DeskStreamCore v0.6.0 (12종 전체 재빌드)
- **WiFi 설정 포털 교체(6종)**: Hangeul_Clock 2.11.1 · ENG_Clock 1.1.1 · Chinese_Clock 1.1.1 · DS_DECK 1.6.1 · Smart_Info_Station 2.10.1 · Screen_To_OLEDs 2.3.1 — WiFiManager 대신 자체 포털, 각각 약 71~74KB 감소. 저장된 WiFi 정보는 그대로 씁니다.
- **재빌드만(6종, 동작 변경 없음)**: Game_Of_Life 1.1.1 · Universal_Timer 1.1.1 · Stats_Monitor 1.6.1 · GPS_DASH 2.7.1 · Sound_Visualizer_4_OLEDs 3.5.1 · OLED_Wide_test 1.3.1.
- `firmware/`·`manifest.json`·`projects.json` 갱신, `node tools/collect-firmware.mjs --check` 통과.
- ⚠️ 설정 포털은 휴대폰 실기 확인 전에 배포했습니다.

## [v4.19.0] - 2026-11-10
### 📶 WiFiManager 제거 — DeskStreamCore v0.6.0 자체 설정 포털
- WiFi 설정 포털(열린 AP + 캡티브 DNS + 주변 SSID 목록·비밀번호 입력 + 실패 이유 표시)을 `ds::WifiService` 안에 직접 구현해 WiFiManager 의존을 없앴습니다. 스케치 코드와 저장된 WiFi 정보(ESP32 NVS)는 그대로입니다.
- **크기 감소 (약 74KB)**: Hangeul_Clock 1,295,285 → 1,221,599 B · ENG_Clock 1,310,579 → 1,236,901 B · Chinese_Clock 1,307,021 → 1,233,335 B · DS_DECK 1,493,225 → 1,420,091 B · Smart_Info_Station 1,401,723 → 1,330,209 B · Screen_To_OLEDs 1,173,734 → 1,101,160 B. 12개 프로젝트 모두 빌드 확인.
- 새 PC 설정에서 WiFiManager 설치가 필요 없어졌습니다 (README "최초 설정" 반영).

## [v4.18.0] - 2026-11-09
### 🧩 캔버스 프로젝트 3종 전환 (3단계) · 보안 수정 · 웹 플래셔 배포본 갱신
- **DeskStreamCore v0.5.0**: 512x64 캔버스 전치 `ds::canvasToScreenPages()`(순수 함수, 호스트 테스트 7건)와 `DisplayCore::pushCanvas()` 추가. 호스트 테스트 7종 통과.
- **전환**: Sound_Visualizer_4_OLEDs **v3.5.0**, Screen_To_OLEDs **v2.3.0**, OLED_Wide_test **v1.3.0** — 자체 `DisplayEngine`·SW I2C 콜백·버튼·부저 코드를 지우고 라이브러리를 씁니다(LovyanGFX 그리기는 그대로). Game_Of_Life의 엔진 비트맵 전치도 같은 함수로 바꿨습니다. **이로써 12개 프로젝트 전부**가 DeskStreamCore를 씁니다.
- **보안 수정**: DS_DECK `/upload` 저장 경로를 버튼 번호로만 정하고 파일 제공을 아이콘 4개로 제한, Smart_Info_Station `tz_offset`을 -12~+14로 제한(웹 입력·NVS 로드 모두).
- **웹 플래셔 배포본 갱신**: 12개 프로젝트를 다시 빌드해 `firmware/`·`manifest.json`·`projects.json`을 갱신했습니다(`--check` 통과). 시계 3종은 공통 파티션 레이아웃(app0 2.5MB)으로 바뀌었고 배포 파티션 테이블에서 app0 2560K를 확인했습니다. 한글 시계 `FPS_BENCH_ON_BOOT`는 0으로 되돌렸습니다.
  - 버전: Smart_Info_Station 2.10.0 · GPS_DASH 2.7.0 · Sound_Visualizer 3.5.0 · OLED_Wide_test 1.3.0 · Stats_Monitor 1.6.0 · DS_DECK 1.6.0 · Screen_To_OLEDs 2.3.0 · Game_Of_Life 1.1.0 · Hangeul_Clock 2.11.0 · ENG_Clock 1.1.0 · Chinese_Clock 1.1.0 · Universal_Timer 1.1.0
  - ⚠️ 한글 시계 외에는 실기 확인 전 빌드입니다.

## [v4.17.0] - 2026-11-09
### 🧩 U8g2 프로젝트 6종 DeskStreamCore 전환 (2단계) · 라이브러리 v0.4.0
- **전환**: Game_Of_Life **v1.1.0**, Universal_Timer **v1.1.0**, Stats_Monitor **v1.6.0**, GPS_DASH **v2.7.0**, DS_DECK **v1.6.0**, Smart_Info_Station **v2.10.0**.
  - 화면 전송: 프로젝트마다 달랐던 Wire 400k~1MHz 전체 프레임 동기 전송·자체 SW I2C 콜백을 지우고 `ds::DisplayCore`(HW 1.1MHz·고속 SW I2C·바뀐 타일만 병렬 전송)로 통일했습니다. Game_Of_Life의 전송 실패 페이지 유실 결함도 함께 사라졌습니다.
  - 버튼·부저: 5가지 변종 버튼 구조체와 `ToneNote` 큐·부저 타이머를 `ds::Buttons`·`ds::Buzzer`로 통일했습니다(부팅 멜로디 비차단). 버튼 판정·비프음·회전/반전 방식은 프로젝트별로 그대로입니다.
  - DS_DECK·Smart_Info_Station의 WiFi는 `ds::WifiService`, Smart_Info_Station의 NTP 감독은 `ds::TimeSync`(저장 형식인 시간 오프셋은 그대로, `"UTC-9"` 형태로 변환)입니다.
- **DeskStreamCore v0.4.0**: 버튼 이벤트 비트마스크(Universal_Timer의 LONG/REPEAT 덮어쓰기 해결)·자동 반복·안정 디바운스·누름 즉시 이벤트, 부저 반복 재생(알람)·`stop()`. 호스트 테스트 6종 통과.
- 보안 점검 메모: DS_DECK `/upload` 파일명 미정제, Smart_Info_Station `/set`의 `tz_offset` 범위 미검사 → v4.18.0에서 수정.
- **시계 3종 파티션 확장**: `default` 스킴(app0 1.25MB)으로는 ENG 여유 141 B, 한글·중국어도 99%라 세 스케치 폴더에 DeskStream 공통 레이아웃 `partitions.csv`(app0 2.5MB, spiffs `0x290000` 그대로 — 폰트 보존)를 추가했습니다. Export 시 `Partition Scheme`은 **Huge APP**를 선택합니다.
- **`AI_GUIDE.md` 신설**: 새 프로젝트를 만들 때 AI가 DeskStreamCore를 쓰도록 안내하는 문서(규칙·빌드 환경·보드 상수·템플릿·모듈별 API와 주의점·체크리스트·라이브러리 수정 절차). 문서의 예제 코드는 ESP32-C3 빌드로 확인했습니다.
- ⚠️ **웹 플래셔 배포본은 아직 이전 버전**입니다. 실기 확인 뒤 Export → `node tools/collect-firmware.mjs`로 함께 갱신합니다.

## [v4.16.0] - 2026-11-09
### 🧩 DeskStreamCore v0.2.0 · 한글 시계 v2.11.0 전환 (1단계 ①)
- **`libraries/DeskStreamCore` v0.2.0**: 한글 시계 v2.10.0에서 화면 엔진(`ds::DisplayCore`)·버튼·부저(비차단 멜로디)·WiFi·NTP 감독·설정 저장(필드 테이블)·웹 설정 API·로거를 추출했습니다. 호스트 테스트 6종(151건) 통과.
- **Hangeul_Clock v2.11.0**: 복사본 15개 파일을 지우고 라이브러리를 사용합니다. 설정 JSON·NVS 키는 그대로라 기존 설정이 유지됩니다. 시작·시보 멜로디가 비차단이 됐고, 신규 기기 FLIP 표식 누락·HW 명령 패킷 넘침 플래그 버그를 고쳤습니다. 앱 크기 1,292,487 → 1,294,675 B (98%).
- **ENG_Clock v1.1.0 · Chinese_Clock v1.1.0** (DeskStreamCore v0.3.0): 같은 방식으로 복사본 13개 파일을 지우고 라이브러리를 사용합니다. 한글 시계의 화면 전송 개선(HW 1.1MHz·병합 전송·고속 SW I2C — 한글 시계 실측 4화면 45.7fps)과 비차단 WiFi 접속(최대 60초 블로킹 제거)이 함께 들어왔습니다. 방향 기본값·설정 키는 그대로입니다. 크기: ENG 1,310,047 B(여유 673 B), Chinese 1,306,489 B.
- 한글 시계 실기 확인: 4화면 풀 프레임 21.90ms / **45.7fps** (v2.10.0의 44.6fps보다 소폭 향상), SW 버스 오류 0.
- ⚠️ **웹 플래셔 배포본은 아직 이전 버전**입니다. 영어·중국어 시계 실기 확인 뒤 세 시계를 Export → `node tools/collect-firmware.mjs`로 함께 갱신합니다.

## [v4.15.0] - 2026-11-09
### 🧩 공통 라이브러리 DeskStreamCore 신설 (0단계: 기반)
- **배경**: 화면 전송·버튼·부저·WiFi·NTP·설정 저장 코드를 프로젝트마다 복사(`[SYNC]` 주석)해 쓰다 보니 버전이 서로 어긋났습니다. 이를 Arduino 라이브러리 하나로 모아 모든 스케치가 공유하도록 단계적으로 전환합니다.
- **`libraries/DeskStreamCore` v0.1.0**: 공통 핀 맵(`ds_board.h`)과 Hangeul_Clock v2.10.0 의 순수 모듈(`ds_tz_util`, `ds_time_sync_policy`, `ds_i2c_retry_policy`, `ds_utf8`)을 `namespace ds`로 옮겼습니다. 로직은 바꾸지 않았습니다. 호스트 테스트 4종(109건) 통과.
- **`scripts/link-arduino-lib.sh`**: 라이브러리를 Arduino 스케치북 `libraries/`에 심볼릭 링크합니다(PC마다 1회).
- **`tools/collect-firmware.mjs`**: `DeskStreamCore.h`를 include 하는 스케치는 라이브러리 `src/` 변경도 "소스가 바이너리보다 최신" 판정에 포함합니다.
- 아직 라이브러리를 사용하는 스케치는 없어 펌웨어·웹 플래셔 배포본 변경은 없습니다.

## [v4.14.3] - 2026-11-09
### ⚡ Performance (Hangeul_Clock v2.10.0) — 4화면 풀 프레임 34 → 44.6 fps
- **HW I2C(화면 0·1)**: 800kHz → **1.1MHz**. 1.2MHz에서는 화면 0이 NACK를 돌려줘서 1.1MHz로 정했습니다. 실효는 710 → 904kHz입니다.
- **HW 페이지 전송 합치기**: SSD1306 Co 비트로 명령과 데이터를 한 트랜잭션에 보냅니다. 화면당 16 → 8회이고, `HW_MERGED_PAGE_TX 0`이면 이전 방식으로 돌아갑니다.
- **SW I2C(화면 2·3)**: U8g2 `u8x8_byte_sw_i2c`를 전용 고속 루틴(`sw_i2c_fast`)으로 교체했습니다. 레지스터를 직접 쓰고, 보정한 NOP 지연을 쓰며, 매 비트 SCL HIGH를 기다립니다. 실효는 763 → 1188kHz입니다.
- **실측**: 4화면 29.8ms → **22.4ms**, 오류·노이즈 없음. 자세한 단계별 측정은 `Hangeul_Clock/RELEASE_NOTES.md`에 있습니다.
- **웹 플래셔 배포본 갱신**: 한글 시계 바이너리와 `firmware/manifest.json`·`firmware/projects.json` 버전(2.10.0)을 갱신했습니다. `node tools/collect-firmware.mjs --check` 통과(12개 프로젝트).

## [v4.14.2] - 2026-11-08
### 🐛 Bug Fix (Hangeul_Clock · ENG_Clock · Chinese_Clock · Smart_Info_Station) — 상시 가동 시 누적 시각 오차
- **증상**: 시계·정보 스테이션을 계속 켜 두면 실제 시각과의 차이가 조금씩 벌어져 수일~수주 뒤 **십여 초**가 됩니다. 전원을 껐다 켜면 다시 맞습니다(부팅 때 NTP로 한 번 맞추므로).
- **원인**: 네 프로젝트 모두 NTP 동기화를 **부팅 시 1회**(정보 스테이션은 웹 시간대 변경 시 추가)만 수행하고, SNTP 백그라운드 폴링의 성공 여부를 확인하거나 다시 무장하지 않았습니다. ESP32-C3의 시스템 시각은 40MHz 크리스털 기반 free-running 카운터(전형 ±10~30ppm = 하루 1~3초)라, WiFi 재접속·DNS 실패 등으로 재폴링이 한 번 끊기면 오차가 그대로 누적됩니다.
- **공통 수정 — NTP 재동기화 감독 서비스 신설**: `time_sync.h`·`time_sync.cpp`(판정 규칙은 순수 모듈 `time_sync_policy.h`).
  - 6시간마다 강제 재동기화 + 마지막 성공 후 12시간이면 즉시(감독 실패 감지) → 누적 오차 상한 ≈ 0.2초.
  - WiFi 복구 즉시 재동기화, 끊긴 동안 60초 간격 `WiFi.reconnect()`, 미동기 30초 재시도, 연속 요청은 1분 간격 제한.
  - SNTP 내부 재요청 주기를 코어 기본 3시간 → 1시간으로 낮춰 안전망 이중화.
  - IDF `sntp_sync_time()`(weak)을 대체해 **보정 직전 드리프트를 기록**: `[NTP] sync #3 drift=+842ms gap=21605s` (부호 **+ = 보정 전 로컬이 느렸다**).
  - 시각 적용 방식은 각 프로젝트 그대로 유지 — 세 시계는 POSIX TZ(`configTzTime`), 정보 스테이션은 오프셋(`configTime(offset)`).
  - 세 시계는 1초 렌더 트리거도 `millis()` 주기 → **초 경계(epoch 초) 감지**로 교체(비차단 조회, `getLocalTime()`의 최대 5초 블로킹 제거).
- **버전**: Hangeul_Clock **v2.9.8** · ENG_Clock **v1.0.5** · Chinese_Clock **v1.0.3** · Smart_Info_Station **v2.9.3**.
- **검증**: ESP32-C3 컴파일 통과 — Hangeul 1,290,711B(98%), ENG 1,309,825B(99%), Chinese 1,307,013B(99%), Smart_Info_Station 1,397,951B(44%, huge_app). 네이티브 단위 테스트(신설 정책 30건 포함) 및 `ENG_Clock` JS 교차 검증 전체 통과. `node tools/collect-firmware.mjs --check` 통과(12개 프로젝트).
  - ⚠️ ENG_Clock 앱 이미지는 default app0 한계(1,310,720B) 대비 여유가 약 0.9KB뿐입니다. 이후 기능을 추가할 때는 용량·파티션 검토가 필요합니다.
- **웹 플래셔 배포본 갱신**: 네 프로젝트 바이너리와 `firmware/manifest.json`·`firmware/projects.json` 버전을 재생성했습니다.

## [v4.14.1] - 2026-11-04
### 🛠️ 파티션 레이아웃 통합 (DS_DECK · Smart_Info_Station)
- **huge_app 계열 두 프로젝트의 spiffs 주소를 `default`와 동일하게 고정**: DS DECK(v1.5.2)과 스마트 정보 스테이션(v2.9.2)의 스케치 폴더에 `partitions.csv`를 추가했습니다.
  - app0 3MB → **2.5MB**(`0x280000`, OTA 없음 유지), spiffs `0x310000` 0.875MB → **`0x290000` 1.375MB**.
  - 문제: 두 스킴의 app0 시작 주소(`0x10000`)는 같지만 spiffs 위치가 달라, huge_app ↔ default를 오갈 때 파일시스템이 초기화되고 **DS DECK의 경우 이전 spiffs가 새 spiffs 영역 한가운데에 남아** 메타데이터가 겹칠 수 있었습니다.
  - 해결: spiffs를 `0x290000`으로 통일해 어느 프로젝트로 전환해도 LittleFS 파일(한글 시계 폰트, DS DECK 매크로 설정)이 보존됩니다.
- **적용 방식**: `platform.txt`의 prebuild 훅(`build.partitions < variant < source`)이 스케치 폴더 CSV를 최우선 적용하므로, Arduino IDE에서 `Partition Scheme`을 `Huge App`으로 두어도 이 테이블이 사용됩니다.
  - ⚠️ Arduino IDE 빌드 로그의 "최대 3145728 바이트"는 huge_app 메뉴값이라 실제 app0(2,621,440 B)보다 큽니다. 앱이 2.5MB를 넘으면 IDE는 통과시키지만 `tools/collect-firmware.mjs`의 `app0SizeOf()` 가드가 수집 시점에 차단합니다.
- **웹 플래셔 배포본 갱신**: 두 프로젝트 바이너리와 `firmware/manifest.json`을 재생성했습니다(`node tools/collect-firmware.mjs --check` 통과). 앱 이미지 크기·코드는 불변이며 파티션 테이블만 교체됩니다.

## [v4.14.0] - 2026-11-04
### ✨ Major Update (Universal_Timer: 4-OLED 범용 타이머 신규 프로젝트)
- **신규 서브 프로젝트 Universal_Timer v1.0.0**: 4개의 OLED 디스플레이와 하단 버튼을 활용한 하드웨어 인터랙티브 카운트다운 타이머.
- **4채널 독립 인터페이스 레이아웃**:
  - OLED 1 (시 / 00H): BTN 1로 시간 조절 (0~99H)
  - OLED 2 (분 / 00M): BTN 2로 분 조절 (0~59M)
  - OLED 3 (초 / 00S): BTN 3로 초 조절 (0~59S)
  - OLED 4 (제어): BTN 4로 시작/일시정지(START/PAUSE), 1초 길게 누름 시 전체 리셋(00:00:00)
- **지능형 더티 체킹 (Dirty-Checking) 렌더링**:
  - 변경된 단 하나의 화면만 선별적으로 I2C 전송하여 불필요한 전체 화면 갱신에 따른 CPU 블로킹을 배제하고 즉각적인 버튼/부저 반응성 확보.
- **자동 가속 반복 입력 (Auto-Repeat)**:
  - 버튼을 누르고 있으면 300ms 후 60ms 간격으로 고속 연속 증가.
- **타임아웃 자동 복원 메모리**:
  - 카운트다운 시작 시 설정한 시간을 자동 백업하여, 타임아웃 종료 후 알람을 해제하면 직전에 설정했던 시간으로 자동 복원.
- **웹 플래셔(Web Flasher) 12번째 프로젝트 정식 등록**:
  - `firmware/Universal_Timer/` 바이너리 수집 및 `firmware/manifest.json` 갱신 완료. 브라우저에서 보드로 원클릭 플래시 가능.

## [v4.13.4] - 2026-11-01
### 🐛 Bug Fix (Hangeul_Clock / Hangeul_Clock BB)
- **24시간제 첫 화면 날짜의 "일"만 우측 정렬되지 않던 문제 수정 (v2.9.6 / v1.0.12)**: 24시간제에서 첫 번째 OLED가 날짜(예: `13일`)를 보여줄 때, 마지막 "일"만 시·분·초 화면의 단위 글자보다 왼쪽에 남아 정렬이 어긋나 보이던 문제입니다. 원인은 **제목 화면만 항상 가운데 정렬**이었던 것 — 시·분·초는 `layoutCharX()`가 마지막 글자를 우측 고정 열(x=96)에 붙입니다. 2자(`1일` → `[32, 64]`)·3자(`20일` → `[16, 48, 80]`) 날짜에서 "일"이 x=96에 오지 않았습니다.
  - **공통 수정**: 날짜 판정을 Arduino 비의존 순수 모듈 `layoutIsDayText()`(UTF-8 접미사 "일") 한 곳에 두고, `DisplayManager::isCenteredText()`가 제목 화면의 날짜만 새 우측 정렬 갈래(`isRightAlignedText()`)로 보냅니다. 12시간제 `오전`/`오후`는 라벨이라 가운데 정렬 유지. 정적·애니메이션·`refreshNow()` 경로가 같은 함수를 씁니다.
  - **웹 미리보기 동기화**: `web_pages.h`의 `isDayText()`/`isCenteredPreview()`/`getCharPositions()`도 같은 규칙을 미러합니다.
  - **검증**: `test_layout.cpp` 10건 추가(24 passed), `test/js/day_align_test.mjs` 20건 신설(한글판 JS 전체 78 passed / 0 failed), ESP32-C3 컴파일 통과.
- **웹 플래셔 배포본 갱신**: Hangeul_Clock v2.9.6 바이너리와 `firmware/manifest.json`을 재생성했습니다(`node tools/collect-firmware.mjs --check` 통과). 한글 BB는 플래셔 대상에서 제외됩니다.

## [v4.13.3] - 2026-10-21
### 🐛 Bug Fix (Hangeul_Clock / Chinese_Clock / Hangeul_Clock BB)
- **IP 화면 도트가 숫자 아래 줄처럼 보이던 문제 수정 (v2.9.5 / v1.0.2 / v1.0.11)**: BTN4 IP 화면에서 숫자는 세로 중앙인데 점(.)만 아래에 찍혀 "줄바꿈"처럼 보이던 문제를 한글·중국어 계열 세 프로젝트에 동일하게 수정했습니다. 원인은 각기 달랐지만 본질은 같습니다 — **도트를 래스터/화면 하단에 맞췄는데 래스터라이저는 잉크를 세로 중앙에 둔다**는 것.
  - **Hangeul_Clock v2.9.5**: 도트가 화면 오른쪽 아래(`120,56`) 고정 — 숫자와 분리. 마지막 숫자 뒤 **인라인**으로 옮기고 캐시 글리프의 실제 잉크 하단(baseline)에 정렬(폴백은 `TEXT_Y_POS`).
  - **Chinese_Clock v1.0.2**: 래스터 하단 정렬 — 32px 폰트 5px, 22px 폰트 10px 낮았음. `inkBottomY`로 잉크 하단 정렬.
  - **Hangeul_Clock BB v1.0.11**: v2.9.5와 동일.
  - 각 프로젝트에 `Renderer::inkBottomY()` 신설, `test/js/ip_dot_test.mjs` 회귀 13·12·13건 추가, ESP32-C3 컴파일 통과.
- **웹 플래셔 배포본 갱신**: Hangeul_Clock v2.9.5 · Chinese_Clock v1.0.2 · ENG_Clock v1.0.4 바이너리와 `firmware/manifest.json`을 재생성했습니다(`node tools/collect-firmware.mjs --check` 통과). 한글 BB는 플래셔 대상에서 제외됩니다.

## [v4.13.2] - 2026-10-21
### 🐛 Bug Fix (ENG_Clock)
- **IP 화면에서 백의 자리가 잘리는 문제 수정 (v1.0.4)**: 폰트가 로드된 상태에서 BTN4 IP 화면이 `192.168.10.59` 대신 `9 2 / 6 8 / 1 0 / 5 9` 로 보이던 문제. 원인은 슬롯에 남은 **영어판 기하가 아닌 폰트**(한글·중국어판의 512B = 64px 피치, 256B = 32px 피치)를 IP 화면이 그 기하로 배치해 3자리+도트가 128px를 넘긴 것입니다. 이제 영어판 기하(14px 피치)이고 화면에 들어갈 때만 캐시 글리프를 쓰고, 아니면 기본 폰트로 그립니다. `Renderer::drawFallbackGlyph()` 신설. 폰트 없는(폴백) 상태의 IP 렌더링은 불변.
- **IP 도트가 숫자 아래 줄처럼 내려가던 문제 수정 (v1.0.4)**: 폰트를 넣으면 숫자는 중앙인데 점만 아래에 찍히던 문제. 도트를 래스터 하단에 맞췄지만 래스터라이저는 잉크를 세로 중앙에 두므로 384B(래스터 64px)에서 16px 낮았다. `Renderer::inkBottomY()`를 신설해 **숫자 잉크 하단(baseline)** 에 도트를 맞춘다(폴백은 기존 산식 유지). `firmware_wiring_test` 149 passed / 0 failed, ESP32-C3 컴파일 통과.
  - 참고: 폰트를 지운 뒤 단어 모드가 아니라 숫자 모드 + `Font Required!`가 뜨는 것은 설계된 동작입니다(단어 모드는 캐시 필요). 384B 영문 폰트를 업로드하면 단어 모드·모든 애니메이션이 동작합니다. 상세 `ENG_Clock/PLAN.md` §6.15.
  - ⚠️ 웹 플래셔 배포본(`firmware/ENG_Clock`, `firmware/manifest.json`)도 v1.0.4로 재생성했습니다.

## [v4.13.1] - 2026-10-21
### 🐛 Bug Fixes & Stability (Stats_Monitor)
- **버튼 비프음 2초 지연·버튼 반응 지연 수정 (근본 원인)**: ESP32-C3 USB CDC(HWCDC) TX 링버퍼(256 B)가 포화되면 `Serial` 로그 한 줄이 호출당 최대 2초(`tx_timeout_ms` 100 ms × `max_consec_timeouts` 20회)를 블로킹하여, `loop()`의 `updateTone()`이 50 ms 비프음을 끄지 못해 2초 이상 계속 울리고 버튼 입력이 지연되던 문제를 수정했습니다. `Serial.setTxTimeoutMs(0)`으로 메인 루프가 절대 블로킹되지 않도록 변경했습니다. (시리얼 모니터 미연결 상태에서 버튼 5~6회 누르면 재현, 리셋 전까지 반복)
- **부팅 멜로디 첫 음 지속 수정**: `playBootMelody()`를 `setup()` 맨 마지막(`loop()` 직전)으로 이동하여, 첫 음(80 ms)이 `BLEDevice::init()` 동안 계속 울린 뒤 나머지 음이 재생되던 문제를 해결했습니다.
- **웹 플래셔 배포본 갱신**: Stats_Monitor v1.5.1 및 아래 하드닝 대상 프로젝트의 펌웨어를 재export하고 `firmware/manifest.json`을 재생성했습니다. (`node tools/collect-firmware.mjs --check` 통과)
### 🛡️ Hardening (Global: USB CDC Serial 비차단화)
- **전 프로젝트 Serial 블로킹 방지**: ESP32-C3 USB CDC(HWCDC) TX 링버퍼(256B)가 포화된 상태에서 `Serial` 로그를 출력하면 `HWCDC::write()`가 호출당 최대 2초(`tx_timeout_ms` 100 ms × `max_consec_timeouts` 20회)를 블로킹해 메인 루프(버튼·부저·렌더링)가 멈추는 잠재 위험이 있었습니다. `Serial.begin()` 직후 `Serial.setTxTimeoutMs(0)`을 적용해 비차단(포화 시 로그 드롭)으로 전환했습니다. (`ARDUINO_USB_CDC_ON_BOOT` 가드로 CDC 부팅 보드에서만 동작)
  - **적용 프로젝트**: GPS_DASH v2.6.1, Sound_Visualizer_4_OLEDs v3.4.1, Smart_Info_Station v2.9.1, DS_DECK v1.5.1, Screen_To_OLEDs V2.2.1, Game_Of_Life v1.0.2, OLED_Wide_test v1.2.1, Hangeul_Clock v2.9.4, Hangeul_Clock BB v1.0.10
  - **웹 플래셔 반영**: 플래셔 대상 8개 프로젝트의 바이너리와 `firmware/projects.json` 버전, `firmware/manifest.json`을 재생성했습니다. (Hangeul_Clock BB는 플래셔 대상 제외)

## [v4.13.0] - 2026-10-07
### 🐛 Bug Fixes & Stability (Hangeul_Clock, Chinese_Clock, ENG_Clock)
- **JSON 파서 공백 호환성 개선 (공통)**: `WebManager::parseBool()`에서 콜론 뒤 공백/탭을 허용하도록 처리하여 서식화된 JSON 입력 처리 안정화.
- **문자열 버퍼 안전성 강화 (공통)**: `DisplayManager::showButtonHelp()` 내 `sprintf`를 `snprintf`로 전면 교체하여 버퍼 오버플로우 방지.
- **HW I2C Dirty 플래그 미초기화 수정 (Hangeul_Clock)**: `pushParallel()` 시작 시 `g_any_hw_dirty` 초기화 추가로 불필요한 RTOS 태스크 통지 차단.
- **웹 미리보기 1자 정렬 동기화 (Hangeul_Clock)**: `web_pages.h`의 `getCharPositions()`에 단일 글자 중앙 정렬 로직 동기화.

## [v4.12.0] ✅ 커밋완료 - 2026-10-02 19:10
### Major Update (ENG_Clock: English Language Clock 신규 프로젝트)
- **신규 서브 프로젝트 ENG_Clock v1.0.0**: `Hangeul_Clock` v2.6.0의 기능·품질을 100% 유지하면서 텍스트만 영어로 교체한 영어 단어 시계. 
- **2-Line Word Layout (어절 단위 2줄 레이아웃)**:
    - 영어 최장 단어 `SEVENTEEN`(9자)을 수용하기 위해 한 화면 4자 제한을 깨는 어절 단위 줄바꿈을 도입. 어절 2개 이상이면 무조건 2줄로 분리하고 줄별 가로 중앙 정렬.
    - 글자 수 기준 강제 줄바꿈은 `WEDNESDAY`를 깨뜨리므로 기각. 1줄 세로 정렬은 `LayoutChar::y`로 사전 계산해 호출부 복제를 차단.
- **POS TZ 시간대 시스템**:
    - 고정 오프셋을 POSIX TZ 문자열(`KST-9` 등)로 교체하여 DST를 자동 처리. 웹 UI에서 12개 지역 프리셋 + Custom 입력, NVS 영속 저장, 화이트리스트 입력 검증(`tz_util`).
- **Font Studio (잉크 중앙 정렬 래스터라이저)**:
    - 브라우저에서 TTF를 38개 영문 낱자의 64px 비트맵으로 변환해 기기에 직접 업로드 (폰트 슬롯 5개, LittleFS).
    - em 박스 중앙이 아닌 **실측 잉크 박스 합집합**(대문자 A–Z 기준)을 래스터 세로 중앙에 배치하여 크기와 무관하게 위·아래 여백이 균등 유지. 글자별 가로 잉크 중앙 정렬 지원.
- **호스트 테스트 인프라 (AGENTS.md 테스트 규칙 준수)**:
    - Arduino 의존 없는 순수 C++ 모듈 분리(`english_time_core`, `tz_util`, `layout_engine`, `renderer_geometry`)로 네이티브 단위 테스트 4종(263 cases) 구축.
    - 웹 페이지 JS ↔ 펌웨어 C++ 결과를 숫자로 대조하는 교차 검증 6종(3,411 cases) + `bash test/js/run_all.sh` 전체 실행 스크립트. 실제 브라우저 픽셀 검증 페이지 생성기 포함.
- **문서화**: 프로젝트 README 신설, 루트 README에 10번째 서브 프로젝트로 등록.

## [v4.11.1] ✅ 커밋완료 - 2026-04-30 11:06
### Improved & Fixed (Game_Of_Life: FreeRTOS Button Polling Engine)
- **버튼 반응성 완벽 해결 (RTOS Task)**: 
    - 메인 루프의 I2C 디스플레이 렌더링(약 50ms 소요) 도중 버튼 입력이 무시되는(Blocking) 근본적인 문제를 해결했습니다.
    - FreeRTOS를 활용한 독립적인 백그라운드 태스크(`buttonTask`)를 신설하여, 화면 렌더링 부하와 무관하게 5ms 주기마다 버튼 상태를 스캔하고 깃발(Flag)을 설정하는 논블로킹(Non-blocking) 아키텍처를 도입했습니다.
- **FPS 설정 최적화**: 사용자의 요청에 따라 시뮬레이션 속도(FPS) 단계를 5, 15, 30에서 **5, 10, 20**으로 실사용에 맞게 조정했습니다.

## [v4.11.0] ✅ 커밋완료 - 2026-04-30 11:00
### Major Update (Game_Of_Life: Standalone Simulation Engine)
- **Standalone Simulation Engine**: 외부 장치(WiFi, PC) 의존성 없는 고성능 Game of Life 엔진 구현.
- **Memory & Rendering Optimization**:
    - 1-bit 비트마스킹 연산으로 512x64 대형 그리드를 최소 메모리(8KB)로 처리.
    - U8g2 공유 버퍼 문제를 개별 버퍼 할당으로 해결하고, 병렬 I2C 전송 기술을 적용하여 렌더링 성능 극대화.
- **Interactive Controls**:
    - 물리 버튼 4개를 활용한 재생/일시정지, 수동 스텝 진행, 속도 전환(5/10/20 FPS), 무작위 리셋 기능 구현.
- **Premium UX**: 부팅 시 스타트업 멜로디 및 4-OLED 통합 스플래시 화면("Conway's GAME OF LIFE") 추가.
- **Hardware Adaptability**: 보드 물리적 방향에 맞춘 하드웨어 상하 반전(Flip) 설정 적용.

## [v4.10.0] ✅ 커밋완료 - 2026-04-21 21:06
### Improved (Global: Documentation & Video Guides)
- **프로젝트 전반 YouTube 매뉴얼 링크 추가**: DeskStream 루트 및 8개 개별 프로젝트 README 파일에 관련 유튜브 플레이리스트 링크를 추가하여 사용자의 접근성을 높였습니다.
- **문서화 일관성 확보**: 모든 하위 프로젝트의 설명란에 동일한 소스(YouTube)를 명시하여 통합된 문서 체계를 구축했습니다.

## [v4.9.0] ✅ 커밋완료 - 2026-04-21 18:12
### Performance Optimization (Screen_To_OLEDs: Static Frame Skipping)
- **정적 프레임 스킵 모드 개선 (완벽 검사)**: 화면에 변화가 없을 때 이미지 처리 및 UDP 전송을 생략하는 `Skip Static Frames` 기능을 추가했습니다.
    - Python 내장 C-코어 해시(SipHash)를 통해 초당 기가바이트 속도로 캡처 영역 전체 픽셀의 변화를 1~3ms 내에 100% 감지하여 어떠한 누락(예: 중앙만 변경됨)도 완벽하게 차단합니다.
    - 추가로 `mss` 모듈의 내부 메모리 호출(`bgra` 프로퍼티)을 캐싱하여 중복 복사 오버헤드를 약 8배 줄이는 최적화를 병행했습니다.
    - 일치할 경우 무거운 처리 파이프라인 일체를 건너뛰되, ESP32의 연결 오판(IP 출력)을 막기 위해 **1초마다 1회는 KeepAlive 프레임으로 강제 전송**하도록 설계했습니다.
    - 문서 작업, 단순 웹서핑 등 화면 변동이 적은 환경에서 Mac 호스트의 CPU 점유율을 대폭 낮추고 네트워크 부하를 절감합니다.

## [v4.8.0] ✅ 커밋완료 - 2026-04-21 17:21
### Improved (Hangeul_Clock: Brightness Control & Audio UX)
- **OLED 밝기 제어 시스템**: 웹 대시보드 슬라이더 추가 및 Flash 저장 로직 구현 (최소 밝기 1 제한으로 안정성 확보).
- **시보 멜로디 개선**: 단조로운 비프음에서 경쾌한 2음절(C7-G7) "띠링~" 소리로 업그레이드.
- **코드 무결성 패치**: 필드 누락으로 인한 컴파일 오류 해결 및 설정 동기화 강화.

## [v4.7.0] ✅ 커밋완료 - 2026-04-16 15:47
### Major Update (Screen_To_OLEDs: Network & Overlay Modularization)
- **네트워크 매니저 분리 (`network_manager.py`)**: IP 자동 검색 및 UDP 송신 루프를 독립 모듈로 추출하여 통신 계층의 결합도를 낮추었습니다.
- **오버레이 매니저 분리 (`overlay_manager.py`)**: 캡처 영역 시각화 및 드래그 제어 로직을 통합 관리하여 UI 메인 코드의 복잡성을 개선했습니다.
- **아키텍처 정밀화**: 메인 앱(`screen_streamer.py`)의 불필요한 중복 코드를 제거하고, 모듈 간 역할 분담(SOC)을 명확히 구현했습니다.

## [v4.6.0] ✅ 커밋완료 - 2026-04-16 15:00
### Major Update (Screen_To_OLEDs: Image Processor Modularization)
- **이미지 처리 엔진 모듈 파편화 해결**: `screen_streamer.py`에 집중되어 있던 모든 이미지 처리 로직을 별도의 전용 모듈(`image_processor.py`)로 분리하여 코드 가독성과 유지보수성을 극대화했습니다.
- **상태 관리 단일화**: Numba JIT 가속 커널 및 `HAS_NUMBA` 전역 상태를 모듈 내로 캡슐화하여, 메인 애플리케이션의 복잡도를 낮추었습니다.
- **코드 효율성**: 메인 스크립트의 코드량을 약 180줄 가량 절감하고, 이미지 처리 로직만 독립적으로 테스트 가능한 구조를 구축했습니다.

## [v4.5.0] ✅ 커밋완료 - 2026-04-16 14:51
### Major Update (Screen_To_OLEDs: Stability Architecture & Error Handling Refactoring)
- **프로젝트 안정성 프레임워크 구축**: `Screen_To_OLEDs` 프로젝트의 장기 구동 안정성을 확보하기 위해 로깅, 리소스 관리, 예외 처리 시스템을 전면 개편했습니다.
- **리소스 누수 방지 엔진 (Resource Safety)**: 
    - 소켓 통신부에 RAII(with문) 및 `try/finally`를 적용하여 비정상 종료 시에도 네트워크 자원이 즉시 회수되도록 보장했습니다.
    - 송신 스레드 크래시 방지를 위해 큐 카운터 중첩 예외 처리 로직을 탑재했습니다.
- **관측성 및 진단 기능 강화 (Observability)**: 
    - Python 표준 `logging` 모듈을 도입하여 실시간 상태 진단 로그를 체계화했습니다.
    - 네트워크 전송 에러 카운터 기반의 **실시간 연결 상태 UI 피드백**(`⚠ Network Error`) 기능을 추가했습니다.
- **성능 최적화 및 설정 유연성**: 
    - **Generational GC 전략**: 세대별 가비지 컬렉션을 차등 적용하여 스트리밍 중 돌발적인 프레임 드랍(GC Spike)을 최소화했습니다.
    - **설정 외부화 (config.json)**: 기기 IP 및 시스템 한계치 설정을 코드 수정 없이 파일로 관리할 수 있게 개선했습니다.

## [v4.4.0] ✅ 커밋완료 - 2026-04-13 19:22
### Improved (Global: Source Code Documentation Standardization)
- **전 소스 파일 헤더 표준화**: DeskStream 내 모든 프로젝트(8개)의 소스 파일(INO, CPP, H, PY) 상단에 작성자 이메일(`worynim@gmail.com`) 및 Doxygen 스타일의 표준 헤더 주석을 도입했습니다.
- **프로젝트 무결성 및 유지보수성 강화**: 각 파일의 역할(@file, @brief, @details)을 명시하여 코드베이스 전반의 일관성을 확보하고 전문적인 문서화 체계를 구축했습니다.
- **적용 범위**: Hangeul_Clock, DS_DECK, GPS_DASH, OLED_Wide_test, Screen_To_OLEDs, Smart_Info_Station, Sound_Visualizer_4_OLEDs, Stats_Monitor 전 프로젝트.

## [v4.3.0] ✅ 커밋완료 - 2026-04-13 18:45
### Major Update (DS_DECK: Reactive Button Engine & IP Visualizer)
- **IP 주소 분산 출력 (Long-Press BTN4)**: BTN4를 1초 이상 누르면 현재 할당된 IP를 4개의 OLED에 걸쳐 큰 글씨로 표시하여 네트워크 상태를 직관적으로 확인할 수 있게 했습니다.
- **즉시 반응형 버튼 시스템 개선**: 롱 프레스 동작이 버튼을 뗄 때가 아니라, 임계 시간(1000ms)에 도달하는 즉시 실행되도록 리팩토링하여 타 프로젝트들과의 조작감을 통일했습니다.
- **부팅 시각화 및 로그 시스템**: 시작 단계별(BLE, FS, WiFi) 진행 상황을 OLED1에 실시간으로 표시하는 로그 시스템을 도입했습니다.
- **렌더링 무결성 확보 및 버그 수정**: 
    - 부팅 로그 종료 후 발생하던 화면 잔상 문제 해결.
    - 폰트 정렬 상태 유실로 인한 아이콘 위치 어정쩡함 버그 수정.
    - 초기화 순서 최적화를 통한 블루투스 기기 검색 가시성 확보.

## [v4.2.1] ✅ 커밋완료 - 2026-04-12 22:48
### Improved (Hangeul_Clock: UI/UX Feedback Restoration)
- **업로드 진행 동기화**: Font Studio에서 '일괄 업로드' 시 각 캐릭터 배지가 전송 순서에 맞춰 하나씩 밝아지는 시각적 진행 표시 기능을 복구했습니다.
- **배지 초기화 로직**: 업로드 재시작 시 기존 활성화된 배지들을 자동으로 어둡게 초기화하여 진행 상태를 명확하게 파악할 수 있도록 개선했습니다.

## [v4.2.0] ✅ 커밋완료 - 2026-04-12 22:06
### Stable & Optimized (Hangeul_Clock: UI/UX Performance & Architectural Polish)
- **제로-스터터(Zero-Stutter) 웹 API**: 폰트 슬롯 이름 **메모리 캐싱 시스템**을 도입하여, 웹 대시보드 로딩 시 시스템이 5초간 멈추던 LittleFS I/O 병목을 근본적으로 해결했습니다.
- **애니메이션 잔상 및 멈춤 방지**: `refreshNow()` 보호 로직을 통해 폰트 전환(로딩) 중 문자가 애니메이션 중간 프레임에 멈춰있던 시각적 결함을 완벽히 수정했습니다.
- **웹 미리보기 색상 반전 연동**: '색상 반전' 설정이 웹 대시보드의 실시간 캔버스 미리보기에도 즉각 반영되도록 렌더링 스크립트를 확장했습니다.
- **설정 영속성 완결**: `is_inverted`(반전 모드) 및 `font_slot` 필드를 NVS 저장 대상에 추가하여 재부팅 후에도 모든 사용자 설정이 유지되도록 보강했습니다.
- **아키텍처 정규화**: `DisplayManager` 클래스를 생성자 기반 초기화 구조로 정돈하여 유지보수성과 컴파일 안정성을 확보했습니다.

## [v4.1.0] ✅ 커밋완료 - 2026-04-12 20:23
### Major Update (Hangeul_Clock: Storage Optimization & Reliability Engine)
- **강력한 시스템 초기화(Factory Reset)**: 부팅 시 BTN 1 롱프레스로 WiFi 설정 및 LittleFS(파일 시스템)를 일괄 포맷하는 기능을 구현했습니다.
- **렌더링 무결성 및 잔상 제거**: `invalidateShadow()` 로직을 도입하여 모드 전환 및 부팅 로그 종료 시 발생하던 미세 잔상을 완벽히 해결했습니다.
- **지능형 폰트 세이프가드(Fallback)**: 
    - 폰트 팩이 없는 상태에서도 시스템 내장 폰트(`u8g2`)로 시간을 항상 표시합니다.
    - 글자 누락 방지를 위해 폰트 팩 부재 시 자동으로 **숫자 모드로 고정**하고 전환을 차단하는 보호 로직을 탑재했습니다.
- **스토리지 및 메모리 리포트**: LittleFS 파일 목록 출력(Debug Mode) 및 실시간 Flash/RAM 점유율 모니터링 기능을 강화했습니다.

## [v4.0.1] ✅ 커밋완료 - 2026-04-12 18:31
### Improved (Hangeul_Clock: Security Hardening & Memory Integrity)
- **보안 및 안정성 고도화**: API 입력 범위 검증, 파일 업로드 보호 및 힙 메모리 누수 방지 로직 추가.

## [v4.0.0] ✅ 커밋완료 - 2026-04-12 18:16
### Major Update (Hangeul_Clock: Production-Grade Reliability & UX Overhaul)
- **하드웨어 자가 치유(I2C Self-Healing)**: 물리적 버스 복구 로직 및 섀도우 버퍼 최적화.
- **메모리 무결성(Flat Buffer)**: 비트맵 캐시 단일 할당 방식으로 힙 파편화 원천 차단.
- **비차단(Non-blocking) 엔진**: 상태 머신 기반 애니메이션 루프 개편으로 반응성 극대화.

## [v3.9.7] ✅ 커밋완료 - 2026-04-12 17:43
### Improved (Hangeul_Clock: Full Documentation & Project Mapping)
- **문서화 표준 수립**: 전 소스 파일 헤더 표준 주석 블록 도입 및 README 정교화.

## [v3.9.5] ✅ 커밋완료 - 2026-04-12 17:31
### Improved (Hangeul_Clock: System Service Unitization)
- **서비스 유닛화**: InputManager, Logger 클래스 분리 및 "정각" 렌더링 로직 고도화.
- **UI 정예화**: 화면 전환 시 잔상 제거 및 시보 아이콘 위치 고정.

## [v3.9.1] ✅ 커밋완료 - 2026-04-12 16:52
### Refactored (Hangeul_Clock: Renderer Separation & Hangeul Refinement)
- **Renderer 클래스 독립 (Step 2)**: DisplayManager에서 비트맵 캐시 및 고수준 렌더링 로직을 분리하여 그래픽 전용 파이프라인을 구축했습니다.
- **24시간제 한자어 수사 적용**: 사용자의 요청에 따라 13시 이상 시간 표기 시 "십삼 시" 등 한자어 수사를 사용하는 로직을 C++ 백엔드에 완성했습니다.
- **애니메이션 레이스 컨디션 가드**: 화면 전환 시 백그라운드 애니메이션이 렌더링 버퍼를 오염시키던 타이밍 이슈를 해결했습니다.

## [v3.9.0] ✅ 커밋완료 - 2026-04-12 15:45
### Major Update (Hangeul_Clock: Hardware Abstraction Layer (HAL) Phase 1)
- **I2C_Platform 아키텍처 도입 (Step 1)**: 하드웨어 레이어 완전 분리 및 ESP-IDF 드라이버 캡슐화.
- **빌드 안정성 강화**: GPIO 구조체 헤더 배치 및 U8g2 콜백 링킹 에러 방지.

## [v3.8.0] ✅ 커밋완료 - 2026-04-12 02:05
### Major Update (Hangeul_Clock: Hardware Self-Healing & Premium Boot UX)
- **하드웨어 자가 치유 엔진 (I2C Self-Healing)**: 실시간 전송 에러 카운팅 및 자동 버스 복구 메커니즘.
- **프리미엄 부팅 시퀀스 & UX**: 시작 멜로디 및 OLED 다중 라인 로그 시스템 도입.
- **데이터 무결성 강화**: 원자적 비트맵 로딩 및 FreeRTOS 동기화 가드 추가.

## [v3.7.0] ✅ 커밋완료 - 2026-04-12 01:15
### Major Update (Hangeul_Clock: Modular Architecture & Memory Hardening)
- **Modular File Structure**: Display/Web 매니저의 H/CPP 파일 분리.
- **Web Server 엔진 전면 리팩토링**: 클래스 기반 캡슐화 및 PROGMEM 활용 RAM 점유율 절감.
- **Dynamic Bitmap Cache 시스템 고도화**: std::vector 기반 동적 메모리 관리 및 예외 처리 로직 추가.

## [v3.6.0] ✅ 커밋완료 - 2026-04-12 00:35
### Major Update (Hangeul_Clock: Next-Gen Animation Engine & Visual FX Suite)
- **Performance Overhaul**: std::map 인덱싱 기반 고속 검색 및 애니메이션 프레임워크 통합.
- **Visual FX Expansion**: Zoom, Dithered Fade, Vertical Flip 등 신규 전환 효과 추가.

## [v3.5.1] ✅ 커밋완료 - 2026-04-11 20:45
### Added (Hangeul_Clock: 애니메이션 효과 다변화)
- **Scroll Down 모드 신규 탑재**: 위에서 아래로 내려오는 스크롤 애니메이션 및 3단계 순환 제어 시스템 구축.

## [v3.5.0] ✅ - 2026-04-11 20:25
### Improved (Hangeul_Clock: 명칭 변경 및 폰트 관리 강화)
- **프로젝트 명칭 전면적 진화**: Korean_Clock → Hangeul_Clock 리팩토링 및 폰트 이름 영속성 관리 도입.

## [v3.4.0] ✅ - 2026-04-11 06:10
### Major Update (Korean_Clock: 통합 시스템 고도화 및 정밀 UI)
- **64px 광폭 폰트 엔진**: 24시간제 지능형 레이아웃 및 실시간 웹 시뮬레이션 연동.

## [v3.3.0] - 2026-04-11 04:20
### Improved (Korean_Clock: 고도화 및 웹 시스템 표준화)
- **실시간 웹 동기화 엔진**: 물리 버튼 조작 시 웹 화면 자동 반영 및 시스템 데이터 정합성 표준화.

## [v3.2.0] - 2026-04-10
### Added (Korean_Clock: 낱자 기반 엔진 & Font Studio v2)
- **낱자(Single Character) 기반 폰트 최적화**: 134개의 단어 이미지 방식에서 28개의 고유 낱자 저장 방식으로 전환.
- **지능형 레이아웃 엔진 (Smart Alignment)**: 화면별 맞춤 정렬 알고리즘 구현.
- **Font Studio v2 (Web Dashboard)**: TTF 직접 변환 및 픽셀 정밀 미리보기 제공.
- **그래픽 품질 보정**: Horizontal MSB 인코딩 적용으로 화면 노이즈 근절.

## [v3.1.0] - 2026-04-10
### Improved (Screen_To_OLEDs: 지능형 캡처 및 실시간 제어 엔진)
- **지능형 모니터 인식**: 캡처 핸들 위치 기반 자동 모니터 감지 및 확장.
- **핸들 고정 리사이징**: 좌상단 핸들 기준 정교한 크기 변경 로직 적용.
- **경계 자유화**: 멀티 모니터 배치를 위한 경계 클램핑 해제.
- **실시간 소스 설정**: 스트리밍 중 중단 없는 제어 및 UI 시인성 강화.

## [v3.0.0] - 2026-04-09
### Major Performance Breakthrough (Screen_To_OLEDs: 시스템 안정화 및 6fps 병목 해결)
- **Python 스레드 안전 설정 캐시(Settings Cache) 엔진 도입**:
    - **병목 원인 분석**: 백그라운드 스레드에서 Tkinter 변수를 직접 읽을 때 발생하는 Tcl 뮤텍스 락과 메인 UI 렌더링 간의 경합(Contention)을 발견했습니다. (프레임당 50~200ms 지연 발생의 핵심 원인)
    - **해결 및 성능 향상**: 메인 스레드에서 50ms 주기로 설정값을 일반 Python 변수에 캐싱하고, 백그라운드 스레드는 이 캐시만 참조하도록 구조를 혁신하여 **6fps에서 30fps 이상으로 성능을 비약적으로 향상**시켰습니다.
- **ESP32 펌웨어 더블 버퍼링(Double Buffering) 및 비차단 수신**:
    - **더블 버퍼 아키텍처**: 수신용과 출력용 독립 버퍼를 구축하여 화면 데이터 전송 중에도 패킷 유실 없이 다음 프레임을 조립할 수 있습니다.
    - **수신 루틴 최적화**: 32ms가 소요되는 `pushCanvas()` 호출을 UDP 수신 루프 밖으로 이동시켜, 전력 소비와 통신 효율을 극대화했습니다.
- **macOS Retina 최적화 및 고해상도 처리 부하 경감**:
    - **지능형 다운샘플링**: Retina 디스플레이의 물리적 2x 픽셀 오버캡처 문제를 해결하기 위해 캡처 직후 즉각적인 논리 해상도 다운샘플링을 적용, 이미지 연산 부하를 **약 75% 절감**했습니다.
- **네트워크 전송 안정화 (UDP Pacing)**:
    - 데이터 전송 시 청크 사이에 500μs의 미세 지연을 삽입하는 페이싱 로직을 도입하여, ESP32 lwIP 스택의 버퍼 오버플로우와 이로 인한 화면 깨짐 현상을 근본적으로 차단했습니다.

## [v2.9.0] - 2026-04-09
### Added & Optimized (Screen_To_OLEDs: 성능 혁신 및 다중 송출 최적화)
- **Numba JIT 기반 초고속 디더링 엔진**:
    - **연산 속도 혁명**: 수치 연산 전용 JIT 컴파일러인 **Numba(njit)**를 도입하여, 기존 파이썬 루프의 한계를 극복했습니다.
    - **가속화된 알고리즘**: 복잡한 에러 확산 연산이 필요한 **Stucki, Sierra, Atkinson** 모드에서도 FPS 저하 없는 매끄러운 실시간 스트리밍을 실현했습니다. (C 수준의 실행 속도 확보)
- **Broadcast Mode (1:N 스트리밍) 기본화**:
    - **다중 기기 동시 송출**: IP 주소 끝자리 `.255`를 활용한 UDP 브로드캐스트 기능을 기본값으로 설정했습니다. 이제 별도의 IP 설정 없이도 동일 네트워크상의 모든 DeskStream 기기에 화면을 즉시 공유할 수 있습니다.
- **오버레이 UI 조작성 및 안정성 강화**:
    - **핸들 가시성 보정 (Safe Margin)**: 캡처 영역이 모니터 최상단에 위치하더라도 이동용 핸들이 가려지지 않도록 상단 40px, 좌우 10px의 안전 여백을 확보하는 지능형 클램핑 로직을 적용했습니다.
- **지능형 IP 초기화**: 프로그램 시작 시 사용자의 기본 IP 대역의 브로드캐스트 주소를 자동으로 계산하여 입력창을 채워주는 UX 편의 기능을 추가했습니다.

## [v2.8.0] - 2026-04-09
### Added (Screen_To_OLEDs: 실시간 화면 스트리밍 시스템 신규 릴리즈)
- **고성능 화면 스트리머 (`screen_streamer.py`) 고도화**:
    - **전문가용 디더링 엔진 확장**: 기존 Floyd-Steinberg 외에 **Atkinson, Stucki, Sierra, Ordered(Bayer)** 등 4종의 신규 알고리즘을 추가하여 총 6가지 B&W 변환 모드를 지원합니다.
    - **실시간 엔진 제어**: 스트리밍 중에도 중단 없이 디더링 알고리즘을 즉시 변경하고 결과물을 확인할 수 있는 실시간 파이프라인을 구축했습니다.
    - **macOS 특화 오버레이**: macOS의 투명 윈도우 캡처 버그를 우회하기 위한 '4-선 독립 윈도우' 방식의 드래그 가능한 캡처 가이드를 적용했습니다.
    - **그리드 기반 UI 최적화**: 6가지 모드를 2열 그리드 라디오 버튼으로 배치하여 조작 편의성을 높였으며, 디더링 모드 선택 시 Contrast 2.0 자동 세팅 기능을 추가했습니다.
- **OLED 최적화 펌웨어 고도화**:
    - **인터랙티브 도움말 및 비주얼 가이드**: 도움말 화면(BTN2 롱프레스)에 밝기 상태를 사각형 심볼(■■□□)로 표시하고, 보드 방향과 관계없이 항상 정방향으로 버튼 설명을 고정하는 지능형 배치를 적용했습니다.
    - **가독성 기반 IP 디스플레이**: 대기 화면 시 기기의 IP 주소를 4개의 OLED에 옥텟별로 분할 배치하여 시인성을 극대화했습니다.
    - **고정밀 비차단 부저 피드백**: Ticker 기반 인터럽트 방식을 도입하여 매우 정확하고 경쾌한 조작음을 제공합니다.
- **시스템 무결성 및 정밀도 개선**: 
    - SSD1306 페이지 모드와 LovyanGFX 메모리 구조를 매칭시키기 위한 Row-major, MSB-first 비트 패킹 로직을 전면 교정하여 화면 노이즈를 근절했습니다.
    - 밝기 조절 시 도움말 화면의 비주얼 상태가 즉시 갱신되도록 UI 동기화 로직을 보강했습니다.

## [v2.7.0] - 2026-04-08
### Added & Improved (DS_DECK: HID 매핑 표준화 및 안정성 강화)
- **16진수(`0xXX`) HID 매핑 표준화**: 웹 대시보드와 기기 간 통신 규격을 16진수로 통일하여 설정의 정확성과 개발 편의성을 대폭 향상시켰습니다.
- **기존 데이터 하위 호환성 확보**: 지능형 파싱 로직(`strtol`)을 적용하여, 사용자가 이전에 저장한 10진수 기반의 구형 설정값도 기기 재설정 없이 그대로 인식하여 완벽히 작동합니다.
- **특수키 매핑 충돌 완벽 해결**: 
  - 수학적 오프셋 방식의 불안정성을 제거하고 **1:1 명시적 매핑(Explicit Mapping)**으로 전환하여, 방향키가 ESC/Enter/Backspace 등으로 오인되던 구조적 결함을 완전히 해결했습니다.
  - F1~F12 및 F13~F24 키 매핑을 라이브러리 공식 상수와 1:1로 정규화하여 입력 정확도를 높였습니다.
- **한글 타이핑 무결성 보정**: 단축키 모드에서 언어 전환(F19/F20) 직전 `KEY_RIGHT`를 자동 전송함으로써, macOS 입력기에서 조합 중인 마지막 한글 음절이 유실되거나 영어로 덮어씌워지는 현상을 방지했습니다.
- **대시보드 UI 동기화**: 웹 UI 상의 사소한 렌더링 오류(F3 선택 상태 등)를 수정하여 실제 기기에 저장된 데이터와의 시각적 일치성을 확보했습니다.

## [v2.6.0] - 2026-04-08
### Added & Improved (DS_DECK: 한/영 강제 전환 엔진 및 OS 대응 고도화)
- **명시적 언어 전환 엔진 도입 (Karabiner-Elements 연동)**: 
  - 단순 토글 방식의 한계를 극복하고, **F19(영어), F20(한글)** 키를 활용하여 현재 OS의 언어 상태와 관계없이 원하는 언어를 즉시 확정 타이핑하는 '강제 할당' 방식을 구현했습니다.
  - 이를 위한 전용 카라비너 설정 파일(`macro_language.json`) 및 상세 가이드를 제공합니다.
- **웹 대시보드 지능형 파서**: 매크로 저장 시 입력된 문자열을 분석하여 `[#ENG#]`, `[#KOR#]` 태그를 자동으로 삽입함으로써, 타이핑 시작 시점에 최적의 언어 상태로 자동 전환됩니다.
- **브라우저 모드(Spotlight) 안정성 극대화**: 
  - URL 입력 직전 **F19(영어 모드)**로 강제 전환하여 검색창 내 한영 꼬임 현상을 완벽히 차단했습니다.
  - 시스템 및 네트워크 지연을 고려해 Spotlight 파싱 대기 시간을 **2.5초**로 최적화했습니다.
- **사용자 커스텀 범위 확장**:
  - 단축키 조합 설정에서 **L/R Modifier**(왼쪽/오른쪽 CTRL, SHIFT, ALT, CMD)를 개별적으로 구분하여 지정할 수 있도록 UI와 HID 처리 로직을 세분화했습니다.
  - 특수키 메뉴에 언어 전환용 F19, F20 키를 추가하여 사용자가 직접 테스트 및 할당할 수 있습니다.
- **문서화 및 유지보수**: 최신 HID 표준(`BLEHIDKeys.h`)에 맞춰 키코드를 정규화하고, README 내 카라비너 연동 가이드를 대폭 보강했습니다.

## [v2.5.2] - 2026-04-07
### Added & Fixed (DS_DECK: 브라우저 런처 및 Spotlight 자동화 구현)
- **브라우저 모드(Browser Mode) 신규 구현**: 기기 버튼 클릭 한 번으로 macOS의 Spotlight를 소환하여, 사용자의 **기본 브라우저**로 웹사이트 URL을 직접 실행하는 유니버설 런처 기능을 추가했습니다.
- **Spotlight 자동화 안정성 고도화**:
  - 명령어 입력 시 `KEY_RETURN` 물리 키 코드를 강제 배정하여 `Cmd+Enter` 미작동 버그 완벽 해결.
  - Spotlight 실행 직후 `KEY_BACKSPACE`를 1회 전송하여 기존 검색 잔여 검색어를 깨끗이 삭제하는 무결성 로직 추가.
  - URL 입력 시 기기 내부에 저장된 한영 전환 찌꺼기(`[#CAPS#]`)를 펌웨어 단에서 완벽히 배제하고 순수 문자열만 전송함으로써 타이핑 중 한/영 꼬임 현상을 하드웨어적으로 원천 차단.

## [v2.5.1] - 2026-04-07
### Fixed & Improved (DS_DECK: 코드 무결성 및 시스템 안정성 강화)
- **모드 스위칭 엔진 정상화**: BLE 연결 상태에서 멀티미디어 키와 복합 단축키가 무시되던 치명적인 조건문 오류를 해결했습니다.
- **엔드포인트 보안(Endpoint Security)**: 웹 서버 API 호출 시 유효 범위를 벗어난 인덱스 접근을 차단하는 가드 루틴을 적용하여 시스템 다운 현상을 방지했습니다.
- **비휘발성 메모리(LittleFS) 신뢰성**: 설정 데이터 로딩 중 발생할 수 있는 JSON 파싱 에러에 대한 폴백 로직을 구축하고 파일 클로징 프로세스를 최적화했습니다.
- **빌드 및 환경 최적화**: 중복된 매크로 정의를 정리하고 업로드 핸들러의 파일 객체 생명 주기를 효율화했습니다.

## [v2.5.0] - 2026-04-07
### Improved (DS_DECK: macOS 호환성 극대화 및 단축키 엔진 고도화)
- **macOS 전용 한/영 전환 로직**: `KEY_CAPS_LOCK`의 BLE 한계를 극복하기 위해 macOS 표준 단축키(`Ctrl + Space`)를 이용한 지능형 언어 전환 엔진을 구현했습니다.
- **단축키(Combo) 모드 대폭 확장**: `getHIDFromASCII` 엔진을 8비트 풀 스캔 방식으로 개편하여 F1~F12, 방향키, 엔터, 기호 등 모든 표준 키보드 입력을 완벽하게 지원합니다.
- **웹 대시보드 UI/UX 혁신**: 
    - 특수키 드롭다운 메뉴를 도입하여 복잡한 단축키 구성을 마우스 클릭만으로 설정할 수 있도록 개선했습니다.
    - 현재 기기에 설정된 특수키 상태가 웹페이지에 정확히 표시되도록 동기화 로직을 강화했습니다.
- **햅틱 피드백 강화**: 웹 설정 적용 시 기기에서 즉시 성공 알림음(Beep)을 출력하여 원격 설정의 신뢰성을 높였습니다.

## [v2.4.1] - 2026-04-05
### Improved (Stats_Monitor: 밝기 설정 최적화 및 사용자 정의 수치 적용)
- **밝기 관리 배열화**: 하드코딩된 매직 넘버를 `BRIGHTNESS_LEVELS` 배열로 개선하여 코드 가독성과 유지보수성을 확보했습니다.
- **사용자 요청 밝기 반영**: 4단계 밝기 값을 **1, 50, 100, 240**으로 새롭게 조정하여 더 넓은 범위의 밝기 선택지를 제공합니다.
- **도움말 UI 동기화**: 변경된 밝기 단계가 버튼 도움말(BTN4) 창의 비주얼 가이드에 즉각 반영되도록 로직을 업데이트했습니다.
- **트레이 메뉴 및 브랜딩 강화**: 
    - 시스템 트레이 아이콘의 종료 메뉴 이름을 'Quit'에서 '**Desk Stream Stats Monitor Quit**'으로 변경하여 식별성을 높였습니다.
    - 트레이 아이콘의 모니터 화면 중앙에 '**DS**' 로고를 삽입하여 브랜드 정체성을 강화했습니다.
- **macOS 지능형 아이콘(Template Image) 적용**: macOS 상태 표시줄의 투명도 및 배경화면 밝기에 따라 아이콘 색상이 자동으로 전환(흑/백)되는 '**Template Mode**'를 강제 활성화했습니다. (`pyobjc`를 통한 시스템 레벨 제어 도입)
- **상태 바 시인성 극대화**: 배경을 완전 투명화하고 시스템 표준 템플릿 설계를 적용하여, 다크/라이트 모드 및 다양한 배경화면 환경에서도 최상의 가시성을 보장합니다.
- **크로스 플랫폼(Windows) 지원 고도화**: 
    - 윈도우 환경 실행 시 폰트 깨짐 방지를 위해 `ImageFont` 경로를 동적(OS별)으로 매핑하도록 폰트 로딩 로직을 개선했습니다.
    - 윈도우의 레지스트리를 읽어 작업 표시줄 테마(Dark/Light)를 주기적으로 자동 감지하고, 그에 맞춰 트레이 아이콘 색상(흰색 또는 검은색)을 즉시 교체하여 이질감 없는 UI를 보장합니다.

## [v2.3.0] - 2026-04-05
### Added (Smart_Info_Station: 도움말 페이지 고도화 및 부저 정밀도 개선)
- **인터랙티브 설정 상태 표시**: 5번 도움말 페이지에서 현재의 **화면 회전(Flip) 모드** 명칭과 **OLED 밝기** 단계를 실시간으로 확인할 수 있는 시각적 가이드를 추가했습니다.
- **부저 타이밍 정밀 제어 (Buzzer Sync)**: FreeRTOS 타이머를 도입하여, OLED 통신 등 무거운 작업 중에도 부저음이 설정된 시간(50ms) 동안만 정확하게 울리도록 로직을 혁신했습니다. (버튼별로 소리 길이가 달랐던 현상 해결)

## [v2.2.1] - 2026-04-04
### Improved (Smart_Info_Station: 주말 데이터 업데이트 최적화)
- **주말 데이터 업데이트 전면 차단**: 토요일/일요일 등 시장 휴장일에 불필요하게 서버를 호출하지 않도록 개장 판단 로직을 전면 고도화했습니다.
    - **국내 증시(KOSPI, KOSDAQ 등)**: 분 단위 정밀 체크 추가 (08:30~16:10).
    - **미국 증시 및 환율(USD/KRW)**: 한국 시간 기준 토요일 오전 8시부터 일요일 전체를 차단하여 시스템 부하를 줄였습니다.
- **시장 판단 로직 정교화**: `isDomesticMarketOpen`, `isUsMarketOpen` 함수에 분(Minute) 단위 체크를 도입하여 개폐 시간 경계에서 더 정확하게 동작합니다.

## [v2.2.0] - 2026-04-04
### Major Update (Smart_Info_Station: 강제 업데이트 강화 및 WiFi 초기화 기능 도입)
- **BTN4 강제 업데이트 로직 혁신**: 
    - **장외 시간 갱신 보장**: 시장 개계 여부와 관계없이 BTN4 롱 프레스로 모든 금융 데이터를 즉시 강제 갱신할 수 있도록 개선했습니다. (장외 시간에 0으로 표시되던 현상 해결)
    - **전체 위젯 동시 갱신**: 현재 가시적인 페이지뿐만 아니라 활성화된 모든 페이지(1~3페이지 전체)의 데이터를 배경에서 함께 갱신하여 페이지 전환 시 즉각적인 최신 정보를 보장합니다.
- **WiFi 공장 초기화(Factory Reset) 기능**: 
    - 전원 인가 시 **BTN 1** 버튼을 누르고 있으면 저장된 WiFi 설정(SSID, Password)을 즉시 삭제하는 안전 장치를 마련했습니다. (공유기 변경 시 유용)
    - 리셋 트리거 시 OLED에 "!!! WiFi RESET !!!" 경고 메시지와 함께 특수 비프음을 출력하여 직관적인 피드백을 제공합니다.
- **데이터 엔진 안정성 및 무결성 확보**:
    - `processed_mask` 기반의 통합 업데이트 로직을 도입하여 중복 데이터 수집을 원천 차단했습니다.
    - 특정 상황에서 발생할 수 있었던 루프 인덱스 초과 버그를 수정하여 장기 구동 안정성을 강화했습니다.

## [v2.1.0] - 2026-04-03
### Improved (Stats_Monitor: 데이터 정밀도 고도화 및 범용 그래픽카드 지원)
- **CPU 측정 정확도 혁신**: 0.1초 단편적 측정 방식에서 호출 주기간의 **전체 평균 점유율**을 계산하는 방식으로 개편하여, 작업 관리자와의 오차를 최소화했습니다.
- **범용 Windows GPU 모니터링**: `GPUtil`(NVIDIA 전용)의 한계를 넘어 Windows 성능 카운터를 직접 인터페이스함으로써 **인텔 내장 그래픽(iGPU), AMD, NVIDIA** 등 모든 제조사의 GPU 부하량을 성공적으로 수집합니다.
- **네트워크 표시 단위 표준화**: 기존 Byte 단위(MB/s, KB/s)를 전 세계 네트워크 공식 단위인 Bit 단위(**Mbps, kbps**)로 변경하여 직관적인 속도 시인성을 확보했습니다.
- **사용자 가이드 및 배포 편의성**: `README.md` 내 Python 클라이언트 설치 및 실행 가이드를 보강하고, `Pillow` 등 필수 라이브러리 의존성 문제를 해결했습니다.

## [v2.0.0] - 2026-04-02
### Major Update (Stats_Monitor: 하드웨어 컨트롤 레이어 및 비주얼 가이드 도입)
- **하드웨어 제어 기능 통합**: 4개의 버튼과 부저(Pin 7)를 활용한 입출력 시스템을 구축하여 데스크 가젯으로서의 완성도를 높였습니다.
    - **BTN 1**: 180도 화면 회전(Flip) 및 물리 배치에 따른 데이터 출력 순서(**4-3-2-1**) 자동 동기화.
    - **BTN 2**: 4단계 밝기(25%/50%/75%/100%) 조절 기능.
    - **BTN 4**: 대화형 도움말 및 실시간 상태 모니터링 페이지 토글.
- **인터랙티브 비주얼 가이드**: 도움말 모드에서 현재의 플립 각도와 밝기 단계를 사각형 심볼(**◽️◼️**)로 실시간 시각화하여 직관적인 피드백을 제공합니다.
- **렌더링 엔진 정밀 최적화**: 
    - **U8G2 공유 버퍼 결함 해결**: 4개 화면이 단일 메모리를 공유하면서 발생하던 렌더링 오버라이트(Overlap) 버그를 구조적으로 해결하여 각 패널의 데이터 독립성을 보장합니다.
    - **Flicker-Free 상태 관리**: 상태(연결, 회전, 도움말) 변화 시에만 화면을 갱신하도록 설계하여 불필요한 깜빡임을 완벽히 제거했습니다.
- **환경 설정 영속성 (NVS)**: 조작한 회전 및 밝기 설정이 재부팅 후에도 유지되도록 비휘발성 저장 로직을 적용했습니다.
- **시스템 안정성 강화**: BLE 통신 변수(`volatile`) 보호 및 비차단 부저 시스템 적용으로 멀티태스킹 환경에서의 데이터 처리 신뢰성을 확보했습니다.

## [v1.9.0] - 2026-04-02
### Major Update (Smart_Info_Station: 비차단 엔진 고도화 및 부팅 UX 혁신)
- **비차단(Non-blocking) 부저 시스템 구축**: `delay()` 기반의 블로킹 부저를 `millis()` 예약 방식으로 전면 개편했습니다. 이제 부저가 울리는 중에도 웹 서버 응답, 시계 갱신, 버튼 조작이 멈춤 없이 매끄럽게 동작합니다.
- **2단계 우선순위 초기 로딩 (Priority Load)**: 부팅 시 현재 페이지의 데이터를 최우선으로 수집하며 OLED에 "Updating..." 상태를 즉시 표시합니다. 나머지 백그라운드 페이지 데이터는 이후에 조용히 로드하여, 초기 구동 시 화면이 오래 비어있던 UX 문제를 해결했습니다.
- **청각적 부팅 피드백 (Startup Melody)**: 시스템 준비 완료 시 경쾌한 4음 상승 멜로디(도미솔도)를 재생합니다. 마그네틱 부저의 특성을 고려하여 음 재생 직후 잔류 전류를 물리적으로 차단하는 보호 로직을 적용했습니다.
- **아키텍처 확장성 강화 (Macro-driven Design)**: 데이터 페이지 수 및 슬롯 구성을 `MAX_DATA_PAGE` 매크로로 단일화했습니다. 이제 코드 수정 없이 상수 변경만으로 화면 구성을 자유롭게 확장할 수 있습니다.
- **안정성 및 품질 혁신**:
    - **레이스 컨디션 해결**: `force_update` 플래그 조작 시 Critical Section 보호를 적용하여 멀티태스크 환경에서의 충돌을 원천 차단했습니다.
    - **웹 설정 UI 최적화**: 페이지별 화면 배치 설정 코드를 루프 기반으로 리팩토링하여 코드 양을 70% 절감하고 로딩 속도를 개선했습니다.
    - **애니메이션 정밀화**: 모든 위젯이 공유하던 정적 카운터를 제거하고 개별 상태 기반의 수집 메시지 표시 로직으로 정교화했습니다.

## [v1.8.0] - 2026-04-02
### Major Update (Sound_Visualizer_4_OLEDs: 오실로스코프 모드 및 대화형 도움말 도입)
- **실시간 파형 시각화 (Oscilloscope Mode)**: 주파수 분석 외에 시간 영역의 파형을 직접 관찰할 수 있는 기능을 추가했습니다. 자동 스케일링을 통해 어떤 소리 크기에서도 역동적인 파형을 볼 수 있습니다.
- **사용자 가이드(Help) 인터페이스**: 2번 버튼(GPIO 4)을 길게 누르면 현재 버튼들의 기능을 OLED에 즉시 표시하는 도움말 화면을 구축했습니다.
- **시각화 모드 즉시 전환**: 4번 버튼(GPIO 9)의 숏프레스 동작을 모드 전환으로 할당하여 스펙트럼 막대와 오실로스코프 파형을 자유롭게 오갈 수 있습니다. (롱프레스 캘리브레이션은 유지)
- **고도화된 버튼 응답 시스템**: 모든 버튼에 숏/롱 프레스를 구분하는 고성능 비차단 스캔 로직을 적용하여 UI 인터랙션의 질을 높였습니다.

## [v1.7.0] - 2026-04-02
### Improved (Sound_Visualizer_4_OLEDs: 비차단 오디오 및 렌더링 로직 정밀화)
- **비차단(Non-blocking) 부저 시스템 이식**: `GPS_DASH`에서 검증된 `millis()` 기반 비차단 톤 제어 로직을 `Sound_Visualizer`에 이식했습니다. 이제 비프음 출력 중에도 ADC DMA 샘플링이 멈추지 않아 파형 끊김 현상이 완전히 해결되었습니다.
- **지능형 AGC(Auto Gain Control) 고도화**: AGC의 기준 스케일을 기존 'Raw FFT 데이터'에서 '최종 매핑/노이즈 차감 후의 밴드 진폭'으로 변경했습니다. 이로써 로그(Log) 및 거듭제곱(Power) 매핑 모드에서도 실제 시각적 높이에 최적화된 감도가 유지됩니다.
- **코드 무결성 및 빌드 안정화**:
    - **컴파일 오류 해결**: Arduino IDE의 자동 전방선언 특성을 고려하여 `ToneNote` 구조체 정의 위치를 최상단으로 조정했습니다.
    - **상수 정규화**: 하위 레벨의 매직 넘버들을 `config.h` 상수로 통합하고, 잘못 기재되어 있던 설정 주석(FPS, 샘플링 주파수 등)을 실제 값에 맞게 전면 교정했습니다.
    - **워치독 안전성**: 캘리브레이션 대기 구간의 블로킹 `delay()`를 `vTaskDelay`로 대체하여 시스템 안정성을 강화했습니다.
- **프로젝트 사양 교정**: README 내 ESP32-C3의 FPU 유무 정보를 "FPU 없음"으로 바로잡아(정수형 FFT 사용 배경 명시) 기술적 정확도를 확보했습니다.

## [v1.6.0] - 2026-04-02
### Major Update (GPS_DASH: 비차단 엔진 및 전력 최적화 시스템 도입)
- **비차단 오디오 파이프라인**: GPS 데이터 수신 도중 부저 멜로디가 시스템을 멈추게(Blocking) 하던 문제를 해결하기 위해 `millis()` 기반 비차단 톤 시스템을 구축했습니다. 이제 알림음 재생 중에도 GPS 데이터 누락 없이 실시간 갱신이 가능합니다.
- **지능형 WiFi 전력 관리**: 배터리 소모 및 발열을 줄이기 위해 부팅 후 5분간만 OTA용 WiFi AP를 유지하고 이후 자동 종료하는 로직을 도입했습니다. (접속 중인 클라이언트가 있으면 종료 대기 및 연장)
- **코드 리뷰 기반 품질 혁신 (Total 12+ items)**:
    - **Flash 수명 보호**: NVS(Preferences) 저장 방식을 '변경 즉시'에서 '3초 대기 후 통합 저장'으로 개선.
    - **렌더링 최적화**: 10Hz로 반복되던 도움말(INFO) 화면에 Dirty Flag를 적용하여 CPU 점유율 대폭 절감.
    - **글로벌 대응**: 위도/경도 표시 시 `N/S`, `E/W`를 좌표 부호에 따라 자동 판별하도록 개선.
    - **중복 호출 및 데드 코드 정리**: 불필요한 초기화 시퀀스 통합 및 미사용 버퍼/함수 제거를 통해 RAM 및 실행 효율 최적화.
- **하드웨어 진단 모드**: `DEBUG_GPS` 플래그를 통해 시리얼 모니터로 원시 NMEA 데이터를 실시간 모니터링할 수 있는 디버그 인프라를 마련했습니다.

## [v1.5.6] - 2026-04-01
### Improved (OLED_Wide_test: 버튼 입력 반응성 비약적 향상)
- **실시간 버튼 핸들링 강화**: 화면 그리기(Rendering) 도중이나 프레임 대기(Frame Pacing) 구간에서도 버튼 입력을 지속적으로 스캔하여, 어느 시점에서도 즉각적인 화면 플립과 비프음 피드백이 가능하도록 로직을 재설계했습니다.

## [v1.5.5] - 2026-04-01
### Added (OLED_Wide_test: 180도 화면 플립 및 햅틱 피드백 도입)
- **180도 화면 회전 (Flip) 기능**: 1번 버튼(GPIO 1)을 통해 전체 디스플레이를 180도 뒤집는 기능을 구현했습니다.
- **다이나믹 디스플레이 스왑**: 화면이 뒤집힐 때 가상 캔버스의 구역 슬라이싱 로직을 역순(`1-2-3-4 -> 4-3-2-1`)으로 자동 전환하여, 가로 방향 애니메이션(Ticker 등)의 연속성을 완벽하게 유지합니다.
- **부저 피드백 및 NVS 저장**: 버튼 조작 시 3000Hz 비프음을 추가하고, 플립 상태를 비휘발성 메모리(Preferences)에 저장하여 재부팅 시 설정을 복원합니다.
- **성능 최적화**: I2C 클럭을 800kHz로 상향 조정하고, 지연(Pause) 시간 중에도 버튼 반응성을 유지하도록 `checkButtons()` 핸들러를 `smartDelay`에 통합했습니다.

## [v1.5.4] - 2026-04-01
### Added (Sound_Visualizer_4_OLEDs: 햅틱 부저 및 180도 스마트 회전 시스템 도입)
- **오디오 피드백 적용**: 캘리브레이션 트리거 시 짧은/긴 진입음에 대한 직관적인 펄스 제어(`beep()`) 적용.
- **180도 스마트 플립 기능**: 1번 핀 버튼 클릭 시 OLED 데이터 하드웨어 출력을 180도 회전시킴과 동시에, 가상 캔버스의 구역 슬라이싱 로직을 역순(`1-2-3-4 -> 4-3-2-1`)으로 자동 스왑하여 파형의 연속적 흐름 유지.
- **NVS 저장소 구축**: 변경된 플립 상태를 비휘발성 메모리(Preferences)에 실시간 캐싱하여 재부팅 시에도 표시 상태 완벽 보존.

## [v1.5.3] - 2026-04-01
### Added (GPS_DASH: 버튼 피드백 부저 추가)
- **버튼 조작음(Buzzer) 피드백 추가**: 7번 핀에 패시브 부저 펄스 제어(`beep()`) 로직을 추가하여, 짧은 클릭(Short)과 길게 누르기(Long) 조작 시 직관적인 청각적 피드백 제공.
- **프로젝트 간 일관성 유지**: `Smart_Info_Station`의 `beep()` 함수 구조를 `GPS_DASH`에 동일하게 복제하여 피드백 스니펫의 범용성 확보.

## [v1.5.2] - 2026-04-01
### Added & Fixed (Smart_Info_Station: 버튼 피드백 및 UI 매핑 고도화)
- **버튼 조작음(Buzzer) 피드백 추가**: 7번 핀에 패시브 부저 펄스 제어(`tone()`) 로직을 추가하여, 짧은 클릭(Short)과 길게 누르기(Long) 조작 시 청각적 피드백 제공.
- **직관적인 도움말 매핑 고정**: Flip Mode 설정으로 인해 화면이 교차(Swap) 출력되더라도, '버튼 설정 가이드 페이지'는 사용자의 물리적인 버튼 위치와 일치하도록 고정 매핑되게 예외 처리 적용.
- **Flip 전환 잔상 완전 제거**: 화면 회전 버튼 누름 즉시 4개의 OLED 하드웨어 버퍼를 일제히 초기화(`clearBuffer`)하고 전체 화면을 강제 재렌더링하여 발생하던 디스플레이 잔상(Ghosting) 문제 해결.

## [v1.5.1] - 2026-03-28
### Improved (Stats_Monitor: 부팅 시 OLED 대기 화면 안내 시스템 도입)
- **클라이언트 실행 유도 UX 개선**: 보드 전원 투입 직후(또는 연결 대기 중) OLED가 비어 있지 않도록 "PLEASE RUN PC CLIENT APP" 안내 메시지가 4개 OLED에 걸쳐 즉시 표시되도록 개선.
- **초기 렌더링 응답성 강화**: 펌웨어 내 상태 머신(`lastState = -1`)을 적용하여 부팅 및 재접속 시의 시각적 피드백 속도 최적화.

## [v1.5.0] - 2026-03-28
### Improved (Smart_Info_Station: 성능 최적화 및 스마트 루핑 도입)
- **화면 깜빡임 제로(Flicker-Free)**: 이중 버퍼 정제 로직 최적화를 통해 페이지 전환 시의 깜빡임을 제거하고 부드러운 UI 전환 구현.
- **스마트 자동 루핑 시스템**: 데이터 수집 중일 때 페이지 전환을 자동 유예하여, 수시로 변하는 정보의 수집 완료를 보장하는 지능형 루핑 도입.
- **위젯별 독립 수집 주기 관리**: 글로벌 타이머의 한계를 극복하고 각 서비스(금융, 날씨 등)별 독립적인 갱신 주기를 철저히 준수하도록 엔진 개선.
- **사용자 편의성 강화**: 폰트 중앙 관리 매크로(`MAIN_NUM_FONT`) 도입 및 기본 밝기(25%) 최적화를 통한 번인 방지.

## [v1.4.0] - 2026-03-28
### Added (Smart_Info_Station: 4버튼 내비게이션 및 사용자 인터페이스 확장)
- **4버튼 독립 제어 시스템 구축**: `GPS_DASH`의 버튼 아키텍처를 이식하여 4개 버튼에 화면 회전, 밝기 조절, 페이지 전환, 데이터 새로고침 기능을 독립적으로 할당.
  - **BTN 1**: 짧게(Short) - **화면 회전(Flip)** / 길게(Long) - (Reserved)
  - **BTN 2**: 짧게(Short) - **밝기(Contrast)** 4단계 조절 / 길게(Long) - (Reserved)
  - **BTN 3**: 짧게(Short) - (Reserved) / 길게(Long) - **자동 루핑(Auto Loop)** ON/OFF
  - **BTN 4**: 짧게(Short) - **페이지 전환(Next)** / 길게(Long) - **데이터 강제 새로고침**
- **인터랙티브 도움말 시스템**: 버튼별 현재 기능을 OLED에서 즉시 확인할 수 있는 도움말 페이지(**Page 5**) 및 IP 정보(**Page 4**) 배치.
- **사용자 설정 영속성**: 회전, 밝기, 루핑 설정을 `Preferences`에 저장하여 재부팅 후에도 개인화된 설정 유지.
- **웹 대시보드 확장**: 자동 루핑 설정을 웹 설정 UI 카드 내부로 통합하여 실시간 원격 제어 지원.

---

## [v1.3.0] - 2026-03-28
### Refactored (Smart_Info_Station: 프로젝트 대규모 리팩토링)
- **전면 모듈화 아키텍처 도입**: 단일 파일 구조에서 기능별(Display, Layout, Data, Web) 독립 모듈 시스템으로 전환하여 유지보수성 극대화.
- **데이터 파싱 신뢰성 확보**: 유실되었던 금융, 유튜브, 날씨 API 파싱 엔진의 정교한 복구 및 안정성 강화.
- **빌드 시스템 최적화**: C++ 표준 헤더/소스 분리 기법 적용을 통한 링커 에러 근절.

---

## [v1.2.0] - 2026-03-27
### Enhanced (Stats_Monitor: 프로젝트 고도화)
- **실시간 네트워크 통합 모니터링**: 의미가 고정적인 전력 수치 대신, 생동감 넘치는 다운로드/업로드 속도 실시간 측정 로직 도입.
- **OLED 렌더링 물리 엔진 최적화**: 
  - **Shadow Buffer** 기반의 Dirty Checking 기법을 수동으로 구현하여 I2C 전송 대역폭 효율 극대화.
  - ESP32-C3 하드웨어 레지스터 직접 제어(Register-direct)를 통한 소프트웨어 I2C 성능 획기적 개선.
  - I2C 버스 클럭 **800kHz** 상향 조정.
- **가독성 기반 UI/UX 리뉴얼**: 
  - 7-Segment 스타일 및 `profont15` 적용으로 세련된 대시보드 시각화 구현.
  - 모든 상태 지표를 '라벨+수치+게이지 바' 레이아웃으로 통일하여 통합된 디자인 경험 제공.
- **시스템 모니터 트레이 아이콘 최적화**: macOS 투명 상태 바에 최적화된 화이트 실루엣 아이콘 적용.
- **코드 무결성 강화**: 모든 프로젝트 소스 코드 및 최적화 기법에 대한 상세 기술 주석 추가 완료.

---

## [v1.1.0] - 2026-03-26
### Added (Stats_Monitor: 프로젝트 강화)
- **macOS(M2/M3) 정밀 지표 매칭**: `psutil` 및 시스템 파티션 분석을 통해 상용 앱(`mac stats`)과 동일한 수준의 RAM/Disk 수치 동기화 성공.
- **Apple Silicon GPU 실시간 모니터링**: `ioreg` 성능 지표 파싱을 통한 GPU 가동률 추출 로직 구현.
- **실시간 센서 스트림 파서**: 백그라운드에서 `powermetrics` 데이터를 실시간으로 낚아채는(Hooking) 스레드 파서 클래스(`PowerMetricsReader`) 도입 (1Hz 갱신).
- **BLE 통신 인프라 안정화**: UART 서비스 기반의 비동기 전송 프로토콜 구축 및 자동 재접속(Auto-Reconnect) 로직 강화.
- **UI/UX 고도화**: 대형 폰트(`maniac_tr`) 및 슬림 프로그레스 바를 적용한 GPS_DASH 스타일의 세련된 대시보드 레이아웃 적용.
- **디버깅 가시화**: 펌웨어 및 파이썬 클라이언트 전반에 실시간 데이터 수신 상태 로그(Serial/Terminal) 추가.
- **계획 수립**: `PLAN.md`를 통한 차기 개발 옵션 구체화.

---

## [v1.0.0] - 2026-03-26
### Added
- DeskStream 프로젝트 초기 구성 완료.
- 4가지 주요 프로그램 통합 관리:
  - `Smart_Info_Station`: 스마트 정보 스테이션 (시계, 날씨, 증시 등)
  - `GPS_DASH`: GPS 기반 드라이빙 대시보드
  - `Sound Visualizer 4 OLEDs`: 마이크 입력 기반 고성능 오디오 비주얼라이저
  - `OLED_Wide_test`: 4개 OLED 통합 캔버스 제어 테스트
  - `Stats_Monitor`: 시스템 상태 모니터 (CPU, GPU, RAM, SSD 등)
- 하드웨어 명세서(`hardware.md`) 및 회로도 연결 정보 정리.
- 루트 디렉토리 `README.md` 생성 및 프로젝트 가이드라인 구축.
