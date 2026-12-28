# CAN_Host | NUCLEO-C562RE 하트비트 송신기

두 번째 STM32가 SafeLink 게이트웨이의 고우선순위 채널에 CAN FD 하트비트를 보낸다. 게이트웨이 로그에는 이 채널이 STM으로 표시된다. R 시험은 게이트웨이의 PA10을 실제로 켠다. 외부 부하를 분리하고 Pi 하트비트를 중지한 상태에서만 실행한다.

## 실행

1. 전원을 끈 상태에서 두 보드의 CN18을 1번 CANH, 2번 CANL, 3번 GND 순서로 각각 같은 번호끼리 연결한다. 각 보드의 JP9 두 핀은 보드별로 연결한다.
2. 두 ST-LINK를 USB에 연결한다. 시험 당시 게이트웨이는 COM4, 송신기는 COM8이었다. 포트는 115200 bps 8N1이다.
3. Pi 하트비트를 멈춘다. 게이트웨이가 이미 SAFE라면 원인을 해소하고 안전한 상태에서 게이트웨이의 RESET 버튼을 누른다. 통신만 복구해도 SAFE는 유지된다.
4. 서로 다른 터미널에서 아래 명령을 각 하나씩 실행한다. 송신기 터미널에 대문자 H를 한 번 입력한다. 줄바꿈은 필요 없다.

```powershell
# 게이트웨이 터미널
$gatewayPort = Read-Host "Gateway COM port"
python -m serial.tools.miniterm $gatewayPort 115200

# 송신기 터미널
$senderPort = Read-Host "Sender COM port"
python -m serial.tools.miniterm $senderPort 115200
```

| 입력 | 동작 |
| --- | --- |
| 부팅 | 송신 대기, PA10 LOW |
| H | 하트비트 40개 송신 후 자동 정지. 송신 중 H는 무시 |
| R | 하트비트 2개 → ON 1개 → 하트비트 37개 → 자동 정지. OFF 명령 없음 |
| F | 하트비트 2개 → OFF 1개 → 하트비트 37개 → 자동 정지 |
| S | 진행 중인 송신 중단. 출력은 게이트웨이의 타임아웃 로직이 차단 |
| READY | 마지막 송신 시도 후 300 ms가 지나면 다음 시험 허용 |

게이트웨이에서는 STM ONLINE과 STM TIMEOUT!이 각 한 번 나타난다. 게이트웨이가 IDLE에서 시작하고 Pi가 비활성이면 IDLE → RUN → SAFE 순으로 전환한다. 시험 종료 후 적색 LED와 부저는 SAFE 상태 표시다.

R 시험은 게이트웨이가 IDLE일 때 송신기 터미널에서 대문자 R을 한 번 입력한다. H 시험 직후라면 먼저 3단계를 반복한다. 송신기의 READY와 게이트웨이의 SAFE 해제는 별개다.

## 구현

- `relay_encode(out, sequence, on)`은 7바이트 버퍼에 `AA 01 10 SEQ DATA CRC_LO CRC_HI`를 기록한다. on이 0이면 DATA는 00, 그 외에는 01이다. CRC 범위는 LEN부터 DATA까지다. 반환값은 없다.

- [송신 제어](app/can_host.c)에서 `can_host_run(void)`은 입력 인자 없이 시리얼 키와 50 ms 주기를 처리한다. 정상 동작 중 반환하지 않으며 CAN 초기화 실패 시 송신하지 않고 반환한다.
- [인코더](protocol/heartbeat_frame.c)의 `heartbeat_encode(out, sequence)`는 6바이트 출력 버퍼와 8비트 순번을 받아 `AA 00 01 SEQ CRC_LO CRC_HI`를 기록한다. 반환값은 없다. CRC는 LEN부터 SEQ까지 계산한다. 첫 프레임은 `AA 00 01 00 AD FF`다.
- [보드 드라이버](bsp/bsp_fdcan.c)의 `bsp_fdcan_init()`이 생성 코드의 초기 설정을 일반 모드, CAN FD, BRS 해제, 자동 재송신 해제로 바꾼다. 속도는 500 kbit/s, 표준 ID는 0x123이다. PE2를 LOW로 설정해 내장 트랜시버를 동작시킨다.
- `bsp_fdcan_send(frame)`은 한 프레임을 요청하고 해당 송신 버퍼의 TXBTO 비트로 완료를 확인하면 true를 반환한다. 실패 또는 10 ms 대기 한도 초과 시 false를 반환하고 송신 루프가 현재 시험을 중단한다. 순번은 성공한 경우에만 증가한다. TX의 t는 송신 요청 직전의 MCU 틱이다.

## 빌드 및 새 보드만 플래시

Arm GNU 14.3.1, CMake 3.30 이상, Ninja, STM32CubeProgrammer CLI를 PATH에 등록한다. CAN_Host 폴더에서 실행한다. USB를 한 대씩 연결해 ST-LINK 일련번호와 COM 포트를 확인하고 게이트웨이와 송신기의 역할을 기록한다.

```powershell
cmake --preset debug_GCC_NUCLEO-C562RE
cmake --build --preset debug_GCC_NUCLEO-C562RE --clean-first
STM32_Programmer_CLI -l st-link
$senderSerial = Read-Host "Sender ST-LINK serial"
if ([string]::IsNullOrWhiteSpace($senderSerial)) { throw "Sender serial required" }
STM32_Programmer_CLI -c port=SWD sn=$senderSerial mode=UR -d build/debug_GCC_NUCLEO-C562RE/CAN_Host.elf -v -rst
```

## 실보드 시험 결과

R 시험 1회 통과. Pi 비활성 상태에서 게이트웨이가 ON을 수락한 뒤 하트비트가 끊기자 SAFE로 전환했다. PA10 출력값과 핀 읽기값 모두 LOW → HIGH → LOW였다. [실측 로그](../docs/portfolio/owner-can-20261228-210756.txt)

클린 빌드와 다운로드 검증 후 하트비트 40개 송신을 1회 시험했다. 송신 요청 간격은 50~51 ms였다. 40개 모두 송신 완료를 확인했고 수신 측에서 ONLINE과 TIMEOUT이 각 한 번 발생했다. 게이트웨이의 CRC 및 순번 오류 카운터는 모두 0이었다. 각 프레임의 수신 승인 개수와 CAN 타임아웃 지연은 별도 계측하지 않았다.
