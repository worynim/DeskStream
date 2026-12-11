[English](README.md) | **한국어**

# Tilt_Fluid — 기울기 알갱이 유체

DeskStream의 화면 4개를 긴 수조 하나로 쓰고, MPU-6050으로 보드 기울기를 읽어 알갱이 약 1000개를 흘려보낸다.

- 수조 584x64 = 화면 4개(128x64) + 화면 사이 틈 3개(24px, 약 4mm). 틈은 보이지 않는 칸이라 알갱이가 지나가는 동안 실제 거리만큼 사라진다.
- 화면 평면 위의 중력 성분만 쓴다. 보드를 세우면 아래로 가라앉고, 좌우로 기울이면 그쪽으로 흐른다. 눕히면 기울인 만큼만 움직인다.
- 모드 3가지: **WATER**(FLIP 압력 계산으로 한 덩어리로 출렁임) · **SAND**(경사진 더미로 쌓임) · **HONEY**(느리고 끈적함).
- 정수(Q8 고정소수) 연산만 쓴다 — ESP32-C3에는 FPU가 없다. 40fps 목표, 프레임마다 물리 4단계(물은 2단계).
- 물은 FLIP/PIC 방식(Matthias Müller의 Ten Minute Physics): 알갱이 속도를 4px 격자로 모아 압력을 풀고 다시 돌려준다.
- OLED 밝기는 대비 10으로 낮게 둔다 (번인 감소). 버튼이나 기울기 변화가 5분 동안 없으면 화면을 끈다 — 꺼진 화면은 기울이거나 누르면 켜진다 (깨우는 누름은 깨우기만).

## 조작 (화면을 눌러 버튼을 누른다)

| 화면 | 동작 |
|:--|:--|
| 1 | 모드 순환 WATER → SAND → HONEY |
| 2 | 알갱이 수 순환 500 → 1000 → 2000 → 3000 |
| 3 | 흔들기 (모든 알갱이에 무작위 속도) |
| 4 | 다시 뿌리기 (수조 전체에 흩뿌림) |
| 4 길게 | 기울기 보정 — 지금 자세를 수평(0)으로 저장 (`LEVEL SET`) |

모드·알갱이 수·기울기 보정값은 NVS `tiltfluid`에 저장된다. 평평한 곳에 두었는데 한쪽으로 쏠리면 화면 4를 길게 눌러 보정한다.

## 배선

MPU-6050(주소 0x68)은 화면 1·2와 같은 HW I2C 버스(SDA GPIO 5, SCL GPIO 6)에 붙인다. 화면은 1.1MHz로 보내지만
ESP-IDF I2C 드라이버가 장치마다 속도를 따로 쓰므로 MPU는 400kHz로 읽는다(`config.h`의 `kMpuI2cHz`).
버스는 DeskStreamCore가 만든 것을 빌려 쓰고, 화면 HW 전송이 끝난 뒤에만 읽는다(DeskStreamCore `ds::Mpu6050`).

MPU-6050이 없으면 데모로 동작한다: 부팅 때 화면 1에 `DEMO (NO MPU)`를 띄우고, 가상 중력을
x·y 모든 방향으로 무작위로(1~5초마다 새 방향·세기 0.5~1g) 바꿔 물이 출렁인다(`config.h`의 `kDemoMinG`, `kDemoHoldMinMs/MaxMs`, `kDemoFollow`). 버튼은 그대로 쓴다.

실행 중에는 5초마다 fps·물리/그리기 시간·센서 원시값·읽기 실패 수를 시리얼(115200)로 출력한다.
센서 축과 수조 방향이 맞지 않으면 `config.h`의 `kWorldXAxis/Sign`, `kWorldYAxis/Sign`을 고친다.

## 파일

| 파일 | 내용 |
|:--|:--|
| `Tilt_Fluid.ino` | 센서·입력·그리기·저장 |
| `fluid.h/.cpp` | 시뮬레이션 (순수 C++, Arduino 의존 없음) |
| `flip.h/.cpp` | 물 모드 압력 격자 (FLIP) |
| `config.h` | 수조 크기·알갱이 수·모드별 물리·센서 상수 |
| `test/` | 호스트 테스트 (`bash test/run_all.sh`) |

## 빌드

[웹 플래셔](https://worynim.github.io/DeskStream/)(19번)에서 바로 굽거나, 기기의 런처 목록에서 설치합니다. 직접 빌드하려면:

- 라이브러리: DeskStreamCore(`bash scripts/link-arduino-lib.sh`), U8g2
- 보드: `esp32:esp32:makergo_c3_supermini`, CPU 160MHz, 기본 파티션

```bash
arduino-cli compile --fqbn "esp32:esp32:makergo_c3_supermini:CDCOnBoot=default,CPUFreq=160,PartitionScheme=default" Tilt_Fluid
```
