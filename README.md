# SafeLink_Node

STM32 기반 이중 호스트 페일세이프 게이트웨이입니다. CAN FD와 UART의 릴레이 명령을 중재하고 통신 두절이나 비상 입력 시 출력을 차단합니다.

| 개발 기간 | 프로젝트 형태 |
| --- | --- |
| 2026.12.21 ~ 2026.12.28 | 개인 프로젝트 |

[포트폴리오 PDF](docs/portfolio/SafeLink_Node.pdf) · [실보드 통합 시험 로그](docs/portfolio/owner-dual-20261228-210914.txt)

## 1. 개요·목표

### 프로젝트 목표

- CAN FD와 UART로 릴레이 명령을 수신하고, CAN 채널의 생존 신호(하트비트)가 유효한 동안에는 CAN 명령만 적용합니다.
- CAN 하트비트가 만료되고 Raspberry Pi의 하트비트가 유효하면 릴레이 출력을 끈 뒤 Pi에 제어권을 넘깁니다.
- 운전 중 두 채널의 하트비트가 모두 끊기거나 비상 입력이 발생하면 릴레이 출력을 차단합니다.

### 주제 선정 이유

- UART와 CAN FD의 통신 속도와 데이터 수신 방식에 어떤 차이가 있는지 궁금했습니다.
- 두 제어기의 명령이 충돌하거나 통신이 끊겼을 때 릴레이를 안전하게 제어하는 방법을 실보드에서 확인하고 싶었습니다.

## 2. 시스템 구성

### 주요 파일 및 기능

| 파일 | 기능 |
| --- | --- |
| [bsp/](SafeLink_Node_cmake/bsp/) | UART DMA, CAN FD, GPIO, 비상 입력 및 워치독 제어 |
| [protocol/](SafeLink_Node_cmake/protocol/) | 바이너리 프레임 파싱, CRC16 및 채널별 순번 검증 |
| [app/](SafeLink_Node_cmake/app/) | 하트비트 감시, 제어권 중재 및 상태 전이 |
| [CAN_Host/](CAN_Host/) · [tools/](tools/) | CAN FD 송신기, Pi 시험 도구 및 중재 단위 시험 |

### 시스템 구성도

```mermaid
flowchart LR
    CAN["CAN 송신기 · NUCLEO-C562RE"] -->|"CAN FD"| RX["프레임 수신·검증"]
    PI["Raspberry Pi 4"] -->|"USART1 · DMA"| RX
    subgraph MCU["게이트웨이 · NUCLEO-C562RE"]
        RX --> HB["하트비트 감시"]
        RX --> ARB["제어권 중재"]
        HB --> ARB
        HB --> FSM["상태 머신"]
        ARB --> FSM
        FSM --> OUT["PA10 · 릴레이 제어"]
        E["비상 입력 · EXTI"] -->|"출력 차단"| OUT
        E -->|"정지 플래그"| FSM
    end
    FSM -->|"USART2 · ST-LINK"| PC["PC 로그"]
```

### 개발환경 - 하드웨어

| 부품 | 역할 |
| --- | --- |
| NUCLEO-C562RE 1대 (게이트웨이) | 두 채널의 명령 검증, 제어권 중재 및 릴레이 출력 제어 |
| NUCLEO-C562RE 1대 (CAN 송신기) | CAN FD로 제어 명령과 하트비트 송신 |
| Raspberry Pi 4 | UART로 제어 명령과 하트비트 송신 |
| 포토인터럽터·택트 스위치 | 외부 입력 감지 및 비상정지 요청 |
| 녹색 LED 2개·빨간색 LED 1개·부저 1개 | 운전 상태 표시 및 경보 |
| 릴레이 | 게이트웨이의 출력 신호로 제어하는 스위치 |
| ST-LINK | 펌웨어 기록, 시리얼 로그 수집 및 SWD 디버깅 |

### 개발환경 - 소프트웨어

| 구분 | 기술 |
| --- | --- |
| 펌웨어 | C, STM32 HAL |
| 빌드 | Arm GNU Toolchain 14.3.1, CMake 3.30 이상, Ninja |
| 펌웨어 다운로드 및 레지스터 확인 | STM32CubeProgrammer |
| 시험 및 시리얼 모니터링 | Python, pyserial |

## 3. 동작 방식

**프레임 수신 → CRC16·순번 검사 → 하트비트 갱신 또는 명령 처리 → 릴레이 출력 제어**

| 조건 | 동작 |
| --- | --- |
| CAN 하트비트 유효 | CAN 제어권 유지 · Pi 하트비트 갱신 · Pi 릴레이 명령 폐기 |
| CAN 만료 · Pi 유효 | 릴레이 출력 OFF 후 Pi로 인계 · 새 Pi ON 명령 허용 |
| CAN 복귀 | 릴레이 출력 OFF 후 CAN 제어권 회수 · 새 ON 명령 대기 |
| 운전 중 양쪽 만료 또는 비상 입력 | SAFE 진입 · 릴레이 출력 OFF 유지 · 원인 해소 후 리셋 |

- 채널별 하트비트 만료 기준 200 ms. 만료된 채널의 순번만 초기화
- 제어권 우선순위는 게이트웨이 애플리케이션에서 판단. CAN 버스의 ID 중재와 별개
- 비상 입력은 외부 인터럽트(EXTI)에서 차단. 독립 워치독(IWDG)으로 메인 루프 정지 시 리셋

<details>
<summary><strong>상태 머신과 패킷 규격</strong></summary>

```mermaid
stateDiagram-v2
    [*] --> IDLE : 초기화 후 PA10 OFF
    IDLE --> RUN : 첫 유효 하트비트
    IDLE --> SAFE : 비상 입력
    RUN --> RUN : 한 채널 이상 활성
    RUN --> SAFE : 양쪽 만료 또는 비상 입력
    SAFE --> SAFE : 통신 복구 또는 ON 재전송
    SAFE --> IDLE : 원인 해소 후 리셋
```

- 프레임 형식 `SOF | LEN | CMD | SEQ | PAYLOAD | CRC16`
- SOF `0xAA` · PAYLOAD 최대 32 B · 채널별 8비트 순번
- 하트비트 `0x01` · 릴레이 명령 `0x10` · 페이로드 `0x01` ON / `0x00` OFF
- CRC-16/IBM-3740 적용. LEN부터 PAYLOAD까지 계산한 뒤 하위 바이트 먼저 전송
- CAN FD의 데이터 길이 코드(DLC) 패딩은 응용 계층 LEN으로 구분
- 부팅 시 `RCC_RSR`에서 리셋 원인 확인. [STM32C5 레퍼런스 매뉴얼 RM0522](https://www.st.com/resource/en/reference_manual/rm0522-stm32c5xxx-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

</details>

## 4. 실행 방법

1. 게이트웨이와 [CAN 송신기](CAN_Host/README.md)를 각각 빌드·플래시합니다.
2. CAN 송신기와 Pi를 게이트웨이에 연결합니다. 출력 시험은 외부 부하를 분리하고 IDLE에서 시작합니다.
3. PC에서 USART2 로그를 확인하고, ST-LINK로 시험 전후 릴레이 제어 핀(PA10)의 값을 읽습니다.

<details>
<summary><strong>배선·빌드 명령 및 시험 도구</strong></summary>

| 연결 | 배선 |
| --- | --- |
| CAN 송신기 ↔ 게이트웨이 | 각 CN18의 1 CANH, 2 CANL, 3 GND를 같은 번호끼리 연결. 두 보드 JP9 종단 점퍼 장착 |
| Raspberry Pi 4 → 게이트웨이 | Pi 물리 8 TX → CN10 26 (PB15 RX) |
| Raspberry Pi 4 ← 게이트웨이 | Pi 물리 10 RX ← CN10 28 (PB14 TX) |
| Raspberry Pi 4 ↔ 게이트웨이 | Pi 물리 6 GND ↔ CN10 20 GND |
| PC ↔ 두 NUCLEO | ST-LINK USB로 로그·디버그 연결 |
| 게이트웨이 출력·비상 입력 | PA10 / PC13·PC0 |

- CAN FD 표준 ID `0x123` · 500 kbit/s · 데이터 구간 속도 전환(BRS) 해제 · 송신 목표 주기 50 ms
- Pi UART 115200 bps, 8N1 · USART1 RX에 저전력 DMA 채널 1 사용
- [NUCLEO 보드 매뉴얼 UM3615](https://www.st.com/resource/en/user_manual/um3615-stm32c5-nucleo64-board-mb2213-stmicroelectronics.pdf) · [STM32C562RE 데이터시트](https://www.st.com/resource/en/datasheet/stm32c562re.pdf) · [Raspberry Pi GPIO](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html)

#### 1. 게이트웨이 보드 선택

저장소 루트에서 실행합니다. 목록의 ST-LINK 일련번호 중 게이트웨이 보드의 번호를 입력합니다.

```powershell
STM32_Programmer_CLI -l st-link
$gatewaySerial = Read-Host 'Gateway ST-LINK serial'
if ([string]::IsNullOrWhiteSpace($gatewaySerial)) { throw 'Gateway serial required' }
```

#### 2. 펌웨어 빌드 및 보드에 기록

같은 PowerShell에서 CMake로 펌웨어를 빌드합니다. `SAFELINK_PI_GPIO_UART=ON`은 Pi 통신에 USART1을 쓰는 설정입니다. 마지막 명령이 선택한 보드에 펌웨어를 기록하고 리셋합니다.

```powershell
Set-Location SafeLink_Node_cmake
cmake --preset debug_GCC_NUCLEO-C562RE -DSAFELINK_PI_GPIO_UART=ON
cmake --build --preset debug_GCC_NUCLEO-C562RE --clean-first
STM32_Programmer_CLI -c port=SWD sn=$gatewaySerial mode=UR -d build/debug_GCC_NUCLEO-C562RE/SafeLink_Node.elf -v -rst
```

#### 3. PC에서 게이트웨이 로그 확인

Windows 장치 관리자에서 게이트웨이의 COM 포트를 확인합니다. pyserial이 설치된 PowerShell에서 해당 포트를 열면 부팅과 통신 상태 로그를 볼 수 있습니다.

```powershell
$gatewayPort = Read-Host 'Gateway COM port'
python -m serial.tools.miniterm $gatewayPort 115200
```

Pi는 시리얼 하드웨어를 켜고 로그인 콘솔을 끕니다. [Pi 단독 시험](tools/safelink_pi_uart_test.py) · [Pi 통합 시험 송신기](tools/pi_owner.py) · [CAN 송신기 조작 방법](CAN_Host/README.md)

</details>

## 5. 트러블 슈팅

| 문제 | 원인 | 해결 및 확인 |
| --- | --- | --- |
| **CAN ON 직후 Pi OFF도 선택** | 같은 루프에서 대기 중인 명령끼리만 비교 | 하트비트 기반 제어권 구현 · Pi 명령 41·198 차단 확인. [변경 전](docs/portfolio/dual-before-owner.txt#L38-L41) · [변경 후](docs/portfolio/owner-dual-20261228-210914.txt#L297-L320) |
| **Pi가 STM32의 하트비트 응답을 제대로 받지 못함** | Pi의 시리얼 로그인 콘솔이 Pi 쪽 UART(`/dev/ttyS0`)를 점유. STM32 쪽 USART2는 ST-LINK와 연결돼 있어 Pi 직결 시 신호 충돌 가능성 확인 | Pi 로그인 콘솔 해제 · Pi 배선을 STM32 USART1으로 옮겨 USART2의 PC 로그와 분리 · 남은 수신 오류는 점퍼선 재연결 후 재시험. 정상 수신 8/40 → 40/40. [재연결 전](docs/portfolio/uart-before.txt) · [재연결 후](docs/portfolio/uart-after.txt) |
| **CAN 수신 ID가 `0x000`** | 호출부와 STM32 HAL에서 ID 시프트 중복 | 호출부 시프트 제거 · 송수신 ID `0x123` 확인. [루프백 기록](docs/portfolio/can-fd.md) |

## 6. 결과·배운 점

### 프로젝트 결과

- CAN 우선 제어, Pi 인계, CAN 복귀 및 두 채널 만료 시 출력 차단 구현
- 실보드 통합 시험 **1회** · Pi 제어 명령 4개 중 2개 수락, 2개 차단
- Pi 단독 실보드 시험 **1회** · 마지막 유효 하트비트 처리부터 GPIO OFF 쓰기까지 **200 ms**
- 변경 후 제어권 중재 단위 시험 **7건 통과**

### 검증

| 시험 | 확인 결과 |
| --- | --- |
| 실보드 통합 | CAN 우선권 유지, Pi 인계, CAN 복귀 및 차단 명령 재실행 방지. [선택 요약](docs/portfolio/owner-dual-20261228-210914.txt#L297-L320) |
| 외부 CAN 단독 1회 | 하트비트 39개와 ON 1개 송신. OFF 명령 없이 PA10 LOW → HIGH → LOW. [CAN 로그](docs/portfolio/owner-can-20261228-210756.txt) |
| Pi 단독 1회 · 이전 단계 | 하트비트 처리 6,094 ms → GPIO OFF 쓰기 6,294 ms. [로그](docs/portfolio/pi-com4.txt) · [계측 도표](docs/portfolio/pa10.svg) |
| 중재 단위 시험 | 7건 통과. [시험 결과](docs/portfolio/owner-unit.txt) · [시험 코드](tools/check_owner.c) |
| 고장 주입 · 이전 단계 | 비상정지 후 ON 재전송에도 OFF 유지. 워치독 갱신 중단 후 리셋 1회. [비상정지](docs/portfolio/emergency-stop.md) · [워치독](docs/portfolio/iwdg-recovery.txt) |

<details>
<summary><strong>통합 시험 관측값</strong></summary>

| 입력·조건 | 제어권 / 상태 | 릴레이 제어 신호 (읽은 값 / 설정값) |
| --- | --- | --- |
| Pi ON 4 | Pi / RUN | [1 / 1](docs/portfolio/owner-dual-20261228-210914.txt#L210-L211) |
| CAN ON 42 · Pi OFF 41 차단 | CAN / RUN | [1 / 1](docs/portfolio/owner-dual-20261228-210914.txt#L224-L225) |
| CAN 만료 · Pi 활성 | Pi / RUN | [0 / 0](docs/portfolio/owner-dual-20261228-210914.txt#L238-L239) |
| 새 Pi ON 104 | Pi / RUN | [1 / 1](docs/portfolio/owner-dual-20261228-210914.txt#L252-L253) |
| CAN 하트비트 복귀 | CAN / RUN | [0 / 0](docs/portfolio/owner-dual-20261228-210914.txt#L266-L267) |
| CAN OFF 122 · Pi ON 198 차단 | CAN / RUN | [0 / 0](docs/portfolio/owner-dual-20261228-210914.txt#L280-L281) |
| CAN 재만료 · 차단 명령 재실행 없음 | Pi / RUN | [0 / 0](docs/portfolio/owner-dual-20261228-210914.txt#L294-L295) |
| 두 채널 만료 | 없음 / SAFE | [0 / 0](docs/portfolio/owner-dual-20261228-210914.txt#L183-L197) |

</details>

### 개발 후기

UART와 CAN의 통신 속도와 수신 방식이 어떻게 다른지 알아보기 위해 시작한 프로젝트였습니다. 두 채널을 함께 연결해 보니 명령이 펌웨어에 도착하는 순서에 따라 출력이 달라지는 문제가 있었습니다. 채널별 하트비트로 생존 상태를 판단하고, 그 상태에 따라 제어권을 정해야 도착 순서가 달라도 우선순위를 유지할 수 있다는 점을 배웠습니다.
