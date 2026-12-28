# SafeLink_Node | Dual-Host Fail-Safe Gateway

> STM32C562RE가 **UART와 CAN FD의 제어 명령을 검증하고, 모든 호스트의 통신이 끊기거나 비상정지 입력이 발생하면 릴레이 제어 출력을 끄는** 임베디드 게이트웨이

![C](https://img.shields.io/badge/Language-C11-00599C?logo=c)
![STM32](https://img.shields.io/badge/MCU-STM32C562RE-03234B?logo=stmicroelectronics)
![HAL](https://img.shields.io/badge/Framework-STM32_HAL-03234B)
![Build](https://img.shields.io/badge/Build-CMake%20%2B%20Ninja-064F8C?logo=cmake)

📄 **[프로젝트 포트폴리오 PDF 보기](./docs/portfolio/SafeLink_Node.pdf)** · [실보드 시험 로그](./docs/portfolio/pi-com4.txt) · [PA10 레지스터 기록](./docs/portfolio/pi-swd.txt)

## 1. 프로젝트 개요

상위 제어기가 릴레이를 켠 직후 멈추면 OFF 명령을 보낼 수 없다. SafeLink_Node는 마지막 명령을 언제까지 유효한 것으로 볼지 STM32에서 판단한다. 각 호스트가 주기적으로 보내는 생존 신호인 **하트비트(Heartbeat)** 를 감시하고, 운전 중 모든 호스트가 응답을 멈추면 STM32가 직접 PA10을 LOW로 내린다.

- **Raspberry Pi 4**는 UART로 일반 제어 명령과 하트비트를 보내고 STM32의 응답을 기록한다.
- **Jetson용 CAN FD 채널**은 두 호스트의 명령이 함께 대기할 때 우선권을 갖는다. 현재까지 보드 내부 루프백과 PC에서 중재 함수를 검증했다.
- **NUCLEO-C562RE**는 패킷 검사, 명령 선택, 통신 두절 감시, 비상정지와 재부팅 후 출력 초기화를 담당한다.

### 핵심 결과

| 구분 | 구현 및 검증 결과 |
| --- | --- |
| 통신 두절 | Pi 실보드 1회에서 마지막 유효 하트비트 처리 후 **200 ms**에 GPIO OFF 쓰기 |
| 출력 확인 | ST-LINK로 PA10 입력과 출력 모두 **LOW → HIGH → LOW** 확인 |
| 통신 무결성 | 하트비트 39개와 ON 명령 1개를 합한 241바이트가 STM32 수신 버퍼와 일치 |
| 명령 중재 | 두 명령의 도착 순서를 바꾼 경우를 포함해 PC 시험 8/8 통과 |
| 비상정지 | 하트비트가 계속 들어오는 동안 물리 버튼으로 차단, ON 재전송 후에도 OFF 유지 |
| 워치독 복구 | 고장 주입 1회에서 독립 워치독 리셋 1회 발생, GPIO 초기화 직후 PA10 LOW 확인 |

### 실보드 측정 결과

<p align="center">
  <a href="./docs/portfolio/SafeLink_Node.pdf">
    <img src="./docs/portfolio/pa10.svg" width="850" alt="ST-LINK로 읽은 PA10 상태는 IDLE에서 LOW, RUN에서 HIGH, SAFE에서 LOW였다. 마지막 하트비트 처리 6094 ms, GPIO OFF 쓰기 6294 ms.">
  </a>
</p>

<p align="center">Pi가 OFF 명령을 보내지 않은 상태에서 확인한 PA10 전환과 펌웨어 시각. 도표를 누르면 PDF가 열린다.</p>

> **소스와 시험 범위**  
> 이 저장소의 [기준 펌웨어](./SafeLink_Node_cmake/app/app.c)는 USART2 수신, CAN FD 내부 루프백, 패킷 검증과 명령 중재까지 포함한다. USART1을 연결한 Pi 시험, 상태 머신, 워치독 및 시간 계측은 이후 개발한 별도 펌웨어에서 검증했다. 해당 결과는 [시험 자료](./docs/portfolio/)에 수록했다. 외부 Jetson과의 CAN FD 통신은 아직 검증하지 않았다.

## 2. 시스템 아키텍처

```mermaid
flowchart LR
    P["Raspberry Pi 4"] -->|"USART1"| U["DMA · 링버퍼"]
    J["Jetson 연결 예정"] -.->|"외부 버스 미검증"| C["FDCAN1"]
    L["내부 루프백 시험"] --> C
    subgraph MCU["STM32C562RE"]
        U --> V["CRC16 · 채널별 순번 검사"]
        C --> V
        V -->|"하트비트"| H["채널별 생존 감시"]
        V -->|"제어 명령"| A["우선순위 중재"]
        H --> F["상태 및 출력 조건 확인"]
        A --> F
        F --> R["PA10"]
        E["비상 입력 인터럽트"] -->|"OFF"| R
        E -->|"정지 기록"| F
    end
    R --> OUT["릴레이 제어 신호"]
    F -->|"USART2 · ST-LINK"| PC["PC 로그"]
```

### 통신 경로를 나눈 이유

| 경로 | 담당 작업 | 확인 방법 |
| --- | --- | --- |
| Pi ↔ USART1 | 일반 명령, 하트비트, 응답 수신 | Pi가 받은 원본 바이트와 PC 로그 대조 |
| CAN FD → FDCAN1 | 고우선순위 명령, 하트비트 | STM32 내부 루프백에서 프레임과 응용 계층 CRC 검사 |
| USART2 → PC | 부팅 원인, 명령 선택, 타임아웃 로그 | ST-LINK 가상 COM 포트에서 수집 |
| ST-LINK → MCU | 실행 중 상태와 핀 값 확인 | SWD 디버그 인터페이스로 GPIOA 입력·출력 레지스터 읽기 |

같은 사건을 Pi 응답, PC 로그, MCU 내부 상태에서 각각 관찰했다. 이 구조 덕분에 Pi에서 ONLINE 문자열을 찾지 못했을 때 STM32가 실제로 패킷을 수신했는지 따로 확인할 수 있었다.

## 3. 동작 시나리오

### 정상 운전과 통신 두절

1. 초기화 직후 PA10을 LOW로 유지하고 첫 유효 하트비트를 기다린다.
2. 호스트가 하나라도 활성화되면 `RUN`으로 전환한다. 하트비트만으로 릴레이가 켜지지는 않는다.
3. 활성 호스트가 유효한 ON 명령을 보내면 출력 직전에 운전 상태와 비상 입력을 다시 확인한다.
4. 한 호스트만 타임아웃되면 해당 채널의 순번 기준을 초기화하고, 다른 채널이 활성 상태라면 운전을 유지한다.
5. 운전 중 모든 호스트가 비활성화되면 `SAFE`로 전환해 PA10을 끄고 적색 LED와 부저를 켠다.

```mermaid
stateDiagram-v2
    [*] --> IDLE : 부팅 및 출력 OFF
    IDLE --> RUN : 첫 유효 하트비트
    IDLE --> SAFE : 비상 입력
    RUN --> RUN : 하나 이상의 호스트 활성
    RUN --> SAFE : 전체 통신 두절 또는 비상 입력
    SAFE --> SAFE : 통신 복구 또는 ON 재전송
```

### 비상정지와 재시작

외부 인터럽트(EXTI) 콜백에서 PA10을 먼저 끄고 비상정지 플래그를 기록한다. 메인 루프가 경보와 로그를 처리한다. 통신이 돌아와도 이전 ON 명령으로 장치가 다시 켜지지 않도록 `SAFE`를 유지한다. 비상 원인을 해소하고 리셋한 다음 새 하트비트와 제어 명령을 받아야 한다.

## 4. 핵심 구현 상세

### 4.1 UART 수신과 링버퍼

[UART 드라이버](./SafeLink_Node_cmake/bsp/bsp_uart.c)는 `HAL_UART_ReceiveToIdle_DMA()`로 수신을 시작한다. 직접 메모리 접근(DMA)으로 데이터를 모으고, 콜백에서 받은 바이트를 [링버퍼](./SafeLink_Node_cmake/bsp/ring_buffer.c)에 옮긴 후 다음 수신을 등록한다. 메인 루프가 바이트를 꺼내 프레임을 조립한다.

| 항목 | 설정 |
| --- | --- |
| UART | 115,200 bps, 8 data bits, no parity, 1 stop bit |
| DMA 수신 버퍼 | 64바이트 |
| 링버퍼 | 256바이트 중 255바이트 사용. 한 칸은 가득 찬 상태와 빈 상태를 구별하는 데 사용 |
| 기준 펌웨어 | USART2, LPDMA1 Channel 0 |
| Pi 실보드 시험 펌웨어 | USART1, LPDMA1 Channel 1. USART2는 PC 로그 출력 |

### 4.2 바이너리 프레임과 CRC16

[패킷 파서](./SafeLink_Node_cmake/protocol/packet.c)는 UART 바이트 스트림과 CAN FD 프레임에서 같은 응용 계층 형식을 해석한다.

| 필드 | 크기 | 역할 |
| --- | ---: | --- |
| SOF | 1 B | 시작 바이트 `0xAA` |
| LEN | 1 B | PAYLOAD 길이, 0~32 |
| CMD | 1 B | `0x01` 하트비트, `0x10` 릴레이 명령 |
| SEQ | 1 B | 호스트별 순번, 255 다음은 0 |
| PAYLOAD | 0~32 B | 릴레이 명령은 1바이트. `0x01` ON, `0x00` OFF |
| CRC16 | 2 B | LEN부터 PAYLOAD까지 계산하고 하위 바이트부터 전송 |

[CRC-16/IBM-3740 계산](./SafeLink_Node_cmake/protocol/crc16.c)은 다항식 `0x1021`, 초기값 `0xFFFF`, 최종 XOR `0x0000`을 사용한다. 입력과 출력 비트는 반전하지 않는다.

```text
           SOF  LEN  CMD  SEQ  DATA  CRC (LSB first)
Heartbeat   AA   00   01   00    -   AD FF
Heartbeat   AA   00   01   01    -   8C EF
Relay ON    AA   01   10   02   01   54 C7
```

### 4.3 호스트별 순번과 재동기화

CRC 검사에 통과한 첫 프레임이 해당 호스트의 순번 기준을 만든다. 마지막 수락 번호가 101이면 다음 기대 번호는 102다. 101이 다시 오거나 103이 먼저 와도 기존 기준은 바뀌지 않는다. 손상된 패킷이 정상 패킷의 순번을 소비하지 않도록 CRC를 먼저 검사한다.

이 방식은 102가 영구히 누락되면 후속 프레임도 거부한다. 후속 시험 펌웨어에서는 활성 채널이 타임아웃될 때 그 호스트의 `packet_seq_reset()`만 호출한다. 통신 재동기화와 릴레이 재가동은 별도로 판단한다.

### 4.4 CAN FD 프레임 처리

[CAN FD 드라이버](./SafeLink_Node_cmake/bsp/bsp_fdcan.c)는 표준 11비트 식별자와 FD 데이터 프레임을 사용한다. 통신 속도는 500 kbit/s이며 데이터 구간 속도 전환(BRS)은 껐다. [기준 초기화 코드](./SafeLink_Node_cmake/generated/hal/mx_fdcan1.c)는 내부 루프백 모드다.

CAN FD의 데이터 길이 코드(DLC)는 8바이트를 넘으면 일부 길이만 표현한다. 시험에서는 10바이트 패킷을 12바이트 프레임에 담고 끝에 0 두 개를 채웠다. 디코더는 응용 계층 LEN으로 CRC 위치를 찾아 패딩을 검사 범위에서 제외한다.

```text
[FDCAN TX] ID=0x123 LEN=10 DATA=AA 04 10 65 11 22 33 44 34 CD
[FDCAN RX] ID=0x123 LEN=12
[FDCAN DATA] AA 04 10 65 11 22 33 44 34 CD 00 00
```

### 4.5 두 호스트의 명령 중재

[중재 모듈](./SafeLink_Node_cmake/app/arbitration.c)은 채널마다 대기 명령 한 개를 보관한다. `arbitration_select()`를 호출한 시점의 대기 상태로 결정한다.

| CAN FD 대기 | UART 대기 | 처리 |
| --- | --- | --- |
| 없음 | 없음 | 선택하지 않음 |
| 없음 | 있음 | Pi 명령 선택 |
| 있음 | 없음 | CAN FD 명령 선택 |
| 있음 | 있음 | CAN FD 명령 선택 후 두 대기 상태 모두 해제 |

선택되지 않은 명령은 다음 루프에 다시 실행하지 않는다. 별도의 대기 시간을 두지 않으므로 서로 다른 루프에서 도착한 명령에는 이 동시 대기 규칙이 적용되지 않는다.

### 4.6 하트비트 감시와 독립 워치독

하트비트 감시는 상위 호스트의 송신 중단을 다룬다. STM32 자체가 멈추면 소프트웨어 감시도 진행되지 않으므로 후속 시험 펌웨어는 독립 워치독(IWDG)을 공칭 1,000 ms로 설정했다. `app_run()`이 반환된 뒤에만 갱신하고, 부팅 직후 `RCC_RSR`에서 리셋 원인을 읽은 뒤 플래그를 지운다.

```text
[PROBE] stop refresh once; PA10 ODR=1 IDR=1
[BOOT] Reset flags=0x24000000 IWDG=1
[PROBE] boot PA10 ODR=0 IDR=0 IWDG=1
```

[고장 주입 기록](./docs/portfolio/iwdg-recovery.txt)에서 갱신 중단 후 리셋 1회와 초기화 직후 LOW를 확인했다. 정상 펌웨어를 복원하고 `IWDG=0` 부팅도 확인했다.

## 5. 메인 루프와 인터럽트 설계

[메인 루프](./SafeLink_Node_cmake/main.c)는 별도 RTOS 없이 [애플리케이션 처리 함수](./SafeLink_Node_cmake/app/app.c)를 반복 호출한다. 후속 실보드 시험에서 사용한 실행 흐름은 다음과 같다.

| 실행 시점 | 처리 |
| --- | --- |
| UART 수신 콜백 | 받은 데이터를 링버퍼에 저장하고 수신 재등록 |
| 매 루프 | 활성 채널의 경과 시간, 상태 전이, UART 바이트와 CAN 수신 큐 확인 |
| 유효 하트비트 처리 | 해당 호스트의 마지막 수신 틱 갱신 |
| 제어 명령 선택 직후 | 만료 여부와 비상 입력 재확인 후 PA10 적용 |
| 비상 인터럽트 | 메인 루프를 기다리지 않고 출력 OFF 및 플래그 기록 |
| 루프 완료 | 독립 워치독 갱신 |

UART 송신은 대기 방식이다. 로그가 많아질 때 루프 지연이 늘어날 수 있어, 정상 조건에서 얻은 200 ms 측정값을 최악 응답 시간으로 일반화하지 않았다.

## 6. 하드웨어 및 주변장치 구성

| 장치 | MCU 주변장치 / 핀 | 연결 및 용도 |
| --- | --- | --- |
| NUCLEO-C562RE | STM32C562RE, Cortex-M33 | 명령 검증 및 릴레이 제어 |
| Raspberry Pi 4 TX | USART1 RX, PB15 | Pi 물리 8번 → CN10 26번 |
| Raspberry Pi 4 RX | USART1 TX, PB14 | Pi 물리 10번 ← CN10 28번 |
| 공통 접지 | GND | Pi 물리 6번 ↔ CN10 20번 |
| PC 로그 | USART2, PA2 TX / PA3 RX | ST-LINK USB, 시험 환경 COM4 |
| CAN FD | FDCAN1, PB9 TX / PB8 RX | 보드 내장 트랜시버와 CN18. 외부 통신 미검증 |
| 릴레이 제어 | PA10 | HIGH 요청으로 ON, LOW 요청으로 OFF |
| 비상정지 | PC13 / PC0 | 외부 인터럽트 입력 |
| 상태 표시 | PA5 / PA6 / PA7 / PA8 | 보드 LED / 적색 LED / 녹색 LED / 부저 |

[ST 보드 매뉴얼 UM3615](https://www.st.com/resource/en/user_manual/um3615-stm32c5-nucleo64-board-mb2213-stmicroelectronics.pdf) · [Raspberry Pi GPIO 핀맵](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html)

## 7. 저장소 구조

```text
SafeLink_Node/
├─ SafeLink_Node.ioc2             # 보드 및 주변장치 설정
├─ SafeLink_Node_cmake/
│  ├─ main.c                      # 초기화와 메인 루프
│  ├─ app/                        # 채널 통합과 우선순위 중재
│  ├─ bsp/                        # GPIO, EXTI, UART DMA, 링버퍼, FDCAN
│  ├─ protocol/                   # 프레임 파서, CRC16, 호스트별 순번
│  ├─ generated/hal/              # 주변장치 초기화
│  ├─ stm32c5xx_drivers/          # STM32C5 드라이버
│  ├─ CMakeLists.txt
│  └─ CMakePresets.json
└─ docs/
   ├─ day02-crc16-test.md
   ├─ day02-seq-test.md
   └─ portfolio/                  # PDF, 계측 도표, 보드 로그와 시험 기록
```

## 8. 개발 환경과 빌드

Arm GNU Toolchain 14.3.1, CMake 3.30 이상, Ninja, ST-LINK 드라이버와 STM32CubeProgrammer CLI를 사용했다. 실행 파일이 PATH에 등록된 환경에서 저장소 루트를 기준으로 실행한다.

### 기준 펌웨어 빌드

```powershell
cd SafeLink_Node_cmake
cmake --preset debug_GCC_NUCLEO-C562RE
cmake --build --preset debug_GCC_NUCLEO-C562RE --clean-first
```

### 플래시 및 시리얼 모니터

아래 플래시 명령은 현재 보드의 펌웨어를 기준 빌드로 교체한다. 후속 Pi 시험 펌웨어가 필요한 경우 해당 이미지를 먼저 보관한다. 시리얼 모니터는 pyserial을 사용하며 COM4는 환경에 맞게 바꾼다.

```powershell
STM32_Programmer_CLI -c port=SWD mode=UR -d build/debug_GCC_NUCLEO-C562RE/SafeLink_Node.elf -v -rst
python -m serial.tools.miniterm COM4 115200
```

기준 빌드의 확인 지점은 부팅 후 ID `0x123` 시험 프레임 송신과 내부 루프백 명령 선택이다. 다음 절의 Pi 시험을 그대로 재현하려면 USART1과 안전 상태 처리가 포함된 후속 빌드가 필요하다.

## 9. 검증 현황

### Pi에서 ON 명령을 한 번 보낸 뒤 하트비트 중단

다른 호스트가 비활성인 상태에서 Pi가 약 50 ms 간격으로 40개 프레임을 보냈다. 순번 2에서만 ON을 요청하고 나머지 39개는 하트비트로 구성했다. 순번 39 이후에는 **OFF 명령 없이 송신을 중단**했다.

```text
[HEARTBEAT] Raspberry Pi ONLINE
[ARBITRATION] HOST=Raspberry Pi CMD=0x10 SEQ=2
01
[TIMING] detect=200 ms off_after_detect=0 ms total=200 ms
[HEARTBEAT] Raspberry Pi TIMEOUT!
```

| 측정 시점 | 상태 | GPIOA 입력 IDR | GPIOA 출력 ODR | PA10 입력 / 출력 |
| --- | --- | --- | --- | --- |
| 초기화 직후 | IDLE | `0xC00C` | `0x0000` | 0 / 0 |
| ON 명령 처리 후 | RUN | `0xC4AC` | `0x04A0` | **1 / 1** |
| 타임아웃 후 | SAFE | `0xC14C` | `0x0140` | **0 / 0** |

[Pi 응답](./docs/portfolio/pi-uart.txt)의 `RX_HEX`와 [COM4 원문](./docs/portfolio/pi-com4.txt)은 180바이트 모두 일치했다. [ST-LINK 덤프](./docs/portfolio/pi-swd.txt)에서는 주소 `0x42020010`의 두 단어를 차례로 읽고 각각 10번 비트(`0x0400`)를 확인했다.

| 펌웨어 시각 | 기록 지점 | 부팅 후 경과 시간 |
| --- | --- | ---: |
| t_rx | 마지막 유효 Pi 하트비트 처리 | 6,094 ms |
| t_timeout | 해당 채널이 처음 비활성으로 바뀐 검사 시점 | 6,294 ms |
| t_off | SAFE 진입 후 PA10 OFF 쓰기 직후 | 6,294 ms |

**t_off − t_rx = 200 ms**다. `off_after_detect=0 ms`는 판정과 쓰기가 같은 1 ms 틱에 기록됐다는 뜻이다. ST-LINK는 전환 전후의 상태를 확인했다. 실제 릴레이 접점이 열린 시각은 계측하지 않았다.

### 시험별 근거

| 항목 | 시험 조건과 결과 | 증빙 |
| --- | --- | --- |
| UART 파서 | 손상 프레임 폐기, 순번 중복·누락·순환 등 16/16 일치 | [CRC16](./docs/day02-crc16-test.md) · [SEQ](./docs/day02-seq-test.md) |
| CAN FD | 내부 루프백에서 정상 패킷 수락과 응용 계층 CRC 오류 거부 | [루프백 로그](./docs/portfolio/can-fd.md) |
| 명령 중재 | PC에서 실제 중재 함수 8/8 통과 | [시험표](./docs/portfolio/can-fd.md) |
| 채널 독립 감시 | CAN 루프백 중단 후 UART 하트비트 유지 | [상태 로그](./docs/portfolio/channel-timeout.md) |
| PC 모의 송신 | USART2로 3회, 매회 200 ms에 OFF 쓰기와 PA10 1 → 0 확인 | [3회 기록](./docs/portfolio/pc-uart-timeout-3-runs.txt) |
| Pi 실보드 | USART1로 ON 후 중단 1회, 200 ms에 OFF 쓰기와 PA10 1 → 0 확인 | [레지스터](./docs/portfolio/pi-swd.txt) |
| 비상정지 | 소프트웨어 인터럽트 주입과 물리 버튼 각각 확인 | [보드 기록](./docs/portfolio/emergency-stop.md) |
| 워치독 | 갱신 중단 후 1회 재부팅, 정상 펌웨어 복원 | [복구 로그](./docs/portfolio/iwdg-recovery.txt) |

## 10. 기술적 의사결정

### 왜 하트비트와 ON 명령을 구분했는가?

부팅 직후 호스트가 통신을 시작해도 이전 장치 상태를 그대로 재현하면 예기치 않은 재가동이 발생할 수 있다. 하트비트는 제어 명령을 받을 수 있는 조건만 만들고, 출력은 별도의 유효 명령으로 변경한다.

### 왜 채널별로 순번을 관리하는가?

두 송신기의 순번은 독립적으로 증가한다. 한쪽이 재부팅되거나 패킷을 잃어도 다른 쪽의 정상 프레임을 수락할 수 있도록 호스트마다 마지막 순번과 생존 상태를 따로 저장한다.

### 왜 PC 로그와 GPIO를 함께 확인했는가?

명령을 선택했다는 로그만으로 핀 상태를 알 수 없다. 디버그 포트에서 명령 처리 순서를 확인하고 SWD로 입력·출력 비트를 대조했다. 통신 응답과 핀 전환을 분리해서 관측할 수 있다.

## 11. 현재 한계와 개선 로드맵

| 우선순위 | 남은 작업 | 완료 기준 |
| --- | --- | --- |
| P0 | 후속 시험 펌웨어와 Pi 송신 도구를 저장소에 통합 | 동일 빌드에서 USART1 수신, ON 후 두절, 재기동 억제 재현 |
| P0 | 외부 CAN FD 노드와 Pi를 동시에 연결 | 단독·동시 명령과 한쪽·양쪽 두절 시 선택 결과 및 PA10 기록 |
| P1 | Pi 실보드 반복 시험 및 부하 조건 확대 | 반복 횟수, 최소·최대 지연, 오류 횟수 기록 |
| P1 | 비상정지와 물리 접점 지연 계측 | 입력 에지, PA10 전환, 접점 개방 시각을 각각 측정 |

## 12. 트러블슈팅

### Pi에서는 FAIL인데 PC에는 ONLINE이 출력된 문제

**관측** — Pi가 응답에서 ONLINE 문자열을 찾지 못했다. 같은 시점에 PC에서는 ONLINE과 TIMEOUT이 반복됐다.

**원인 분리** — USART2의 PA3에는 ST-LINK 송신선이 SB12를 거쳐 연결된다. 외부 송신선과의 충돌 가능성을 줄이기 위해 Pi는 USART1으로 옮기고 PC 로그는 USART2에 유지했다. Pi의 `ttyS0`를 점유한 로그인 서비스도 해제했다. 이후에도 양방향 데이터 손상이 재현돼 수신 버퍼 원문과 송신 프레임을 대조했다.

**재시험** — 점퍼선을 다시 꽂고 펌웨어와 송신 조건을 유지했다. 아래는 릴레이 명령 없이 하트비트만 보낸 비교 시험이다.

| 지표 | [재연결 전](./docs/portfolio/uart-before.txt) | [재연결 후](./docs/portfolio/uart-after.txt) |
| --- | ---: | ---: |
| STM32 수신 버퍼에서 원본과 일치한 프레임 | 8/40 | **40/40** |
| CRC 오류 | 3 | 0 |
| 순번 오류 | 2 | 0 |
| 링버퍼 오버플로 | 0 | 0 |

재연결 후 240바이트의 내용과 순서가 모두 일치했다. 각 선을 따로 교체하거나 SB12만 분리해 비교하지 않았으므로 특정 접점이나 브리지를 단독 원인으로 확정하지 않았다.

### CAN FD 데이터는 일치하지만 식별자가 0으로 표시된 문제

송신한 표준 ID는 `0x123`인데 수신 로그에는 `0x000`이 찍혔다. STM32C5 HAL 2.2.0 구현을 확인하니 드라이버가 메시지 RAM에 맞춰 ID 비트를 이미 이동하고 있었다. 호출부에서 추가 변환을 제거해 ID를 그대로 전달했다. UART 수신 조건 안에 있던 CAN 처리도 분리했다. [수정 전후 로그](./docs/portfolio/can-fd.md)에서 UART 입력이 없어도 송수신 ID가 `0x123`으로 일치하는 것을 확인했다.
