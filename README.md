# SafeLink_Node | STM32 이중 호스트 페일세이프 게이트웨이

NUCLEO-C562RE가 CAN FD와 UART의 명령을 검증하고, 살아 있는 채널에 따라 릴레이 제어권을 전환한다. 제어권이 바뀌면 PA10을 LOW로 내리고 새 ON 명령을 기다린다. 운전 중 두 호스트가 모두 만료되거나 비상 입력이 들어오면 안전 상태인 `SAFE`를 유지한다.

[지원용 포트폴리오 PDF](docs/portfolio/SafeLink_Node.pdf) · [최종 통합 로그](docs/portfolio/owner-dual-20261228-210914.txt) · [실보드 검증 기준 1cc1cbd](https://github.com/gosh020401-prog/SafeLink_Node/commit/1cc1cbd2803121a068d7473a47684fcce042d516) · [공개 문서 기준 5bc86fd](https://github.com/gosh020401-prog/SafeLink_Node/commit/5bc86fd7fbe2feb4409e690bad2e8f4afb8b72b4)

## 실보드에서 발견한 중재 결함

변경 전에는 한 번의 중재 호출에 두 명령이 함께 대기할 때만 CAN에 우선권이 있었다. UART와 CAN FD 수신이 다른 루프에서 끝나자 **CAN ON(순번 42) 이후 Pi OFF(순번 5)까지 선택**됐다. CAN의 유효한 하트비트(주기적 생존 신호)가 유지되는 동안 CAN만 명령을 적용할 수 있도록 수정했다. Pi 하트비트는 계속 갱신해 CAN 만료 판정 시 Pi의 생존 여부를 바로 판단한다. [변경 전 실보드 로그](docs/portfolio/dual-before-owner.txt#L38-L41)

### 수정 후 통합 시험 1회

CAN 송신용 NUCLEO-C562RE와 Raspberry Pi 4를 게이트웨이에 연결했다. PA10은 ST-LINK로 GPIOA 입력 레지스터(IDR)와 출력 레지스터(ODR)의 10번 비트를 읽었다. 아래 행은 한 시험의 관측 지점이다.

| 입력과 조건 | 제어권 / 상태 | PA10 IDR / ODR | 근거 |
| --- | --- | --- | --- |
| Pi ON 4 | Pi / RUN | 1 / 1 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L210-L211) |
| CAN ON 42, 뒤이은 Pi OFF 41 차단 | CAN / RUN | 1 / 1 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L224-L225) |
| CAN 만료, Pi 하트비트 유지 | Pi / RUN | 0 / 0 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L238-L239) |
| 새 Pi ON 104 | Pi / RUN | 1 / 1 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L252-L253) |
| CAN 하트비트만 복귀 | CAN / RUN | 0 / 0 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L266-L267) |
| CAN OFF 122, 뒤이은 Pi ON 198 차단 | CAN / RUN | 0 / 0 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L280-L281) |
| CAN 재만료, 폐기한 Pi ON 재실행 없음 | Pi / RUN | 0 / 0 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L294-L295) |
| 두 채널 만료 | 없음 / SAFE | 0 / 0 | [로그](docs/portfolio/owner-dual-20261228-210914.txt#L183-L197) |

Pi 송신 244프레임 중 제어 명령은 4개였다. 선택 로그에는 Pi 4·104와 CAN 42·122만 남았다. 시험 종료 시 CRC 오류, 순번 오류, UART 링버퍼 오버플로 카운터는 각각 0이었다. 원본 로그의 `Jetson`은 코드의 `HOST_STM`이다. 기획서의 Jetson 역할은 두 번째 NUCLEO가 수행했다. [Pi 송신 기록](docs/portfolio/owner-dual-20261228-210914.pi.txt) · [선택 요약](docs/portfolio/owner-dual-20261228-210914.txt#L297-L320)

실보드 시험 후 `1cc1cbd`에 포함된 내부 호스트 식별자 변경까지는 플래시 이미지가 동일함을 확인했다. 후속 커밋은 시리얼 메시지의 `Jetson`을 `STM`으로 바꿨다. 이 후속 커밋으로 실보드 시험을 다시 수행한 기록은 없다. [표기 변경 커밋 d92a7b7](https://github.com/gosh020401-prog/SafeLink_Node/commit/d92a7b7)

## 시스템 아키텍처

```mermaid
flowchart LR
    P["Raspberry Pi 4"] -->|"USART1 · 115200 8N1"| U["DMA → 링버퍼"]
    C["CAN_Host · 두 번째 NUCLEO"] -->|"CAN FD · 500 kbit/s"| D["FDCAN1 RX"]
    subgraph G["게이트웨이 · STM32C562RE"]
        U --> V["프레임 파싱 · CRC16 · 채널별 순번"]
        D --> V
        V -->|"하트비트"| H["채널별 생존 감시 · 200 ms"]
        V -->|"릴레이 명령"| A["명령 후보 및 중재"]
        H --> A
        H --> F["상태 머신과 출력 조건"]
        A --> F
        F --> O["PA10 릴레이 제어"]
        E["비상 입력 · EXTI"] -->|"즉시 OFF 요청"| O
        E -->|"정지 플래그"| F
        F --> L["USART2 로그"]
    end
    L --> PC["PC · ST-LINK 가상 시리얼 포트"]
    PC -.->|"SWD로 IDR·ODR 읽기"| O
```

## 제어권과 상태 머신

| 유효한 하트비트 | 제어권 | 운전 중 처리 |
| --- | --- | --- |
| CAN 활성, Pi 상태 무관 | CAN | CAN 명령만 선택 가능. Pi 하트비트는 계속 처리하고 Pi 릴레이 명령은 폐기 |
| CAN 만료, Pi 활성 | Pi | PA10 OFF 후 제어권 인계(Failover). 새 Pi ON만 반영 |
| CAN 복귀, Pi 상태 무관 | CAN | PA10 OFF 후 제어권 회수. 하트비트만으로 켜지지 않음 |
| 두 채널 만료 | 없음 | RUN → SAFE, PA10 OFF 유지 |

우선순위는 **게이트웨이의 응용 계층 정책**이다. CAN 버스의 프레임 식별자(ID) 중재는 별도의 링크 계층 동작이다. `heartbeat_update(now)`는 마지막 유효 하트비트 이후 경과 시간이 200 ms 이상인 채널을 만료시키고 해당 채널의 순번 기준만 지운다. `update_control_owner()`는 제어권 변화마다 PA10을 끈다. `arbitration_select()`는 활성 상태와 대기 명령을 받아 선택 여부를 반환하고 두 후보 슬롯을 비운다. 출력 적용 직전에는 RUN, 비상 입력 및 선택 호스트의 생존 여부를 재확인한다. [하트비트](SafeLink_Node_cmake/app/heartbeat.c) · [앱](SafeLink_Node_cmake/app/app.c) · [중재](SafeLink_Node_cmake/app/arbitration.c)

```mermaid
stateDiagram-v2
    [*] --> IDLE : 초기화 후 PA10 OFF
    IDLE --> RUN : 첫 유효 하트비트
    IDLE --> SAFE : 비상 입력
    RUN --> RUN : 한 채널 이상 활성 · 제어권 전환 가능
    RUN --> SAFE : 두 채널 만료 또는 비상 입력
    SAFE --> SAFE : 통신 복구 또는 ON 재전송
    SAFE --> IDLE : 원인 해소 후 리셋 및 초기화
```

상태 머신(FSM)은 `IDLE`, `RUN`, `SAFE`로 구성된다. 초기화는 상태 머신 실행 전에 진행하며 고장 원인은 플래그와 로그에 기록한다. 외부 인터럽트(EXTI) 콜백은 PA10을 먼저 끄고 플래그를 기록한다. 메인 루프는 SAFE에서 적색 LED와 부저를 켠다. 독립 워치독(IWDG)은 `app_run()` 반환 뒤 갱신한다. 부팅 시 리셋·클록 제어기(RCC)의 `RCC_RSR`을 읽고 플래그를 지운다. 기획서에 적힌 `RCC_CSR`은 STM32C562RE에서는 `RCC_RSR`로 읽어야 한다. [FSM 구현](SafeLink_Node_cmake/app/fsm.c) · [메인 루프](SafeLink_Node_cmake/main.c) · [ST RM0522](https://www.st.com/resource/en/reference_manual/rm0522-stm32c5xxx-series-advanced-armbased-32bit-mcus-stmicroelectronics.pdf)

## 통신 규약과 구현 구조

| 필드 | 크기 | 의미 |
| --- | ---: | --- |
| SOF | 1 B | 프레임 시작 `0xAA` |
| LEN | 1 B | PAYLOAD 길이 0~32 |
| CMD | 1 B | 하트비트 `0x01`, 릴레이 `0x10` |
| SEQ | 1 B | 채널별 순번, 255 다음은 0 |
| PAYLOAD | 0~32 B | 릴레이 명령은 1바이트. ON `0x01`, OFF `0x00` |
| CRC16 | 2 B | LEN부터 PAYLOAD까지 계산. 하위 바이트 먼저 전송 |

16비트 순환 중복 검사(CRC)는 CRC-16/IBM-3740을 사용한다. 다항식은 `0x1021`, 초기값은 `0xFFFF`, 최종 XOR은 `0x0000`이며 반사 없이 계산한다. CRC 판정 후 순번을 검사해 손상 프레임이 순번을 소비하지 않도록 했다. CAN FD 데이터 길이 코드(DLC)의 패딩은 응용 계층 LEN으로 구분한다. [패킷](SafeLink_Node_cmake/protocol/packet.c) · [CRC 코드](SafeLink_Node_cmake/protocol/crc16.c)

| 위치 | 책임 |
| --- | --- |
| [SafeLink_Node_cmake/bsp](SafeLink_Node_cmake/bsp/) | 보드 지원 계층. 직접 메모리 접근(DMA) 수신 콜백에서 64 B 수신 버퍼의 데이터를 256 B 링버퍼로 옮기고 수신을 다시 등록한다. 메인 루프가 파싱한다. FDCAN은 일반 모드로 외부 버스에서 수신한다. |
| [SafeLink_Node_cmake/protocol](SafeLink_Node_cmake/protocol/) | UART 스트림 파서, CAN FD 데이터 해석, CRC16, 채널별 순번 |
| [SafeLink_Node_cmake/app](SafeLink_Node_cmake/app/) | 독립 생존 감시, 제어권 중재, 상태 전이와 출력 제어 |
| [CAN_Host](CAN_Host/) · [tools](tools/) | CAN 송신기 별도 펌웨어, Pi 송신 스크립트와 PC 중재 시험 |
| [docs/portfolio](docs/portfolio/) | 시험 로그, 계측 도표, 지원용 PDF |

## 배선과 실행

| 연결 | 배선 |
| --- | --- |
| CAN 송신기 CN18 ↔ 게이트웨이 CN18 | 1 CANH ↔ 1 CANH, 2 CANL ↔ 2 CANL, 3 GND ↔ 3 GND. 두 보드 JP9에 각각 종단 점퍼 장착 |
| Pi 물리 8 TX → 게이트웨이 | CN10 26, PB15 / USART1 RX |
| Pi 물리 10 RX ← 게이트웨이 | CN10 28, PB14 / USART1 TX |
| Pi 물리 6 GND ↔ 게이트웨이 | CN10 20 GND |
| 두 보드 ST-LINK USB ↔ PC | 게이트웨이 USART2 로그와 송신기 명령을 별도 포트에서 관측 |
| 게이트웨이 PA10 / PC13·PC0 | 릴레이 제어 출력 / 비상 입력 |

CAN 시험 설정은 표준 ID `0x123`, 500 kbit/s, 데이터 구간 속도 전환(BRS) 해제, 송신 목표 주기 50 ms다. USART1은 저전력 DMA(LPDMA1) 채널 1로 수신한다. [ST 보드 매뉴얼 UM3615](https://www.st.com/resource/en/user_manual/um3615-stm32c5-nucleo64-board-mb2213-stmicroelectronics.pdf) · [STM32C562RE 데이터시트](https://www.st.com/resource/en/datasheet/stm32c562re.pdf) · [Raspberry Pi GPIO](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html)

Arm GNU Toolchain 14.3.1, CMake 3.30 이상, Ninja, STM32CubeProgrammer CLI와 pyserial을 사용한다. 두 보드 중 한 대씩 USB를 연결해 ST-LINK 일련번호와 COM 포트를 역할별로 기록한다. 아래 명령은 PowerShell에서 저장소 루트를 기준으로 실행한다.

```powershell
STM32_Programmer_CLI -l st-link
$gatewaySerial = Read-Host 'Gateway ST-LINK serial'
if ([string]::IsNullOrWhiteSpace($gatewaySerial)) { throw 'Gateway serial required' }
Set-Location SafeLink_Node_cmake
cmake --preset debug_GCC_NUCLEO-C562RE -DSAFELINK_PI_GPIO_UART=ON
cmake --build --preset debug_GCC_NUCLEO-C562RE --clean-first
STM32_Programmer_CLI -c port=SWD sn=$gatewaySerial mode=UR -d build/debug_GCC_NUCLEO-C562RE/SafeLink_Node.elf -v -rst
$gatewayPort = Read-Host 'Gateway COM port'
python -m serial.tools.miniterm $gatewayPort 115200
```

송신기 빌드, 플래시 및 `H/R/F/S` 입력 절차는 [CAN_Host README](CAN_Host/README.md)에 있다. 출력을 확인할 때는 외부 부하를 분리하고 게이트웨이를 IDLE에서 시작한다. Pi에서는 시리얼 하드웨어를 활성화하고 로그인 콘솔을 해제한다. [Pi 단독 시험 도구](tools/safelink_pi_uart_test.py)는 포트를 인수로 받고, [통합 시험 송신기](tools/pi_owner.py)는 `/dev/ttyS0`에서 244프레임을 보낸다. 통합 시험을 비교할 때는 CAN 입력과 PA10 관측의 순서를 최종 로그에 맞춘다.

## 시험 결과와 계측 범위

| 시험 | 확인한 결과 | 증빙 |
| --- | --- | --- |
| 외부 CAN 단독, 1회 | 하트비트 39개와 ON 1개. OFF 명령 없이 PA10 0 → 1 → 0 | [CAN 로그](docs/portfolio/owner-can-20261228-210756.txt) |
| Pi 단독, 이전 단계 1회 | 마지막 유효 하트비트 처리 6,094 ms, GPIO OFF 쓰기 6,294 ms. 차이 **200 ms** | [시리얼 로그](docs/portfolio/pi-com4.txt) · [PA10 도표](docs/portfolio/pa10.svg) · [레지스터](docs/portfolio/pi-swd.txt) |
| 최종 중재 함수 | 차단 명령 폐기, 새 Pi 명령 수락 등 7개 PASS | [단위 시험](docs/portfolio/owner-unit.txt) · [시험 코드](tools/check_owner.c) |
| PC 모의 송신, 이전 단계 3회 | USART2 입력으로 매회 200 ms에 OFF 쓰기, PA10 1 → 0 | [3회 기록](docs/portfolio/pc-uart-timeout-3-runs.txt) |
| 비상정지, 이전 단계 | 하트비트 유지 중 물리 버튼으로 차단, ON 재전송에도 OFF 유지. 별도로 인터럽트 주입 확인 | [시험 기록](docs/portfolio/emergency-stop.md) |
| 워치독 고장 주입, 이전 단계 1회 | 갱신 중단 후 IWDG 리셋 1회, GPIO 초기화 직후 LOW | [복구 기록](docs/portfolio/iwdg-recovery.txt) |
| 파서·루프백, 이전 단계 | CRC·순번 시험 16/16, CAN FD 패딩·CRC 오류 거부, 당시 중재 함수 8/8 | [CRC](docs/day02-crc16-test.md) · [순번](docs/day02-seq-test.md) · [루프백](docs/portfolio/can-fd.md) |

Pi 단독에서 `off_after_detect=0 ms`는 판정과 GPIO OFF 쓰기가 같은 1 ms 틱에 기록됐다는 뜻이다. 최종 통합 시험 마지막의 200 ms도 Pi 기준이며 그 시점 PA10은 이미 LOW였다. CAN 단독의 **198.4 ms**는 PC에서 마지막 송신 로그와 타임아웃 로그를 수신한 시각 차이다. SWD는 PA10 상태의 표본을 제공한다. 세 값은 각기 다른 사건을 기록한다.

![Pi 단독 시험의 PA10 표본과 펌웨어 기록 시각](docs/portfolio/pa10.svg)

**미검증**  실제 Jetson 연결, CAN 제어권 인계 지연, 최악 응답 시간, 물리 접점 개방 시간, EXTI 차단 지연, 패킷 처리 지연, 인계 경계를 걸친 UART 부분 프레임. 데모 영상 증빙은 확보되지 않았다.

## 트러블슈팅

| 관측 | 원인 분리와 조치 | 재검증 |
| --- | --- | --- |
| CAN ON 직후 Pi OFF도 선택됨 | 같은 루프의 대기 슬롯으로 우선순위를 결정하던 로직을 하트비트 기반 제어권으로 변경 | 통합 시험에서 Pi 41·198 차단. CAN 재만료 뒤 폐기한 Pi ON 재실행 없음. [변경 전](docs/portfolio/dual-before-owner.txt#L38-L41) · [변경 후](docs/portfolio/owner-dual-20261228-210914.txt#L297-L320) |
| PC는 ONLINE, Pi는 FAIL | Pi 포트를 점유한 로그인 서비스를 해제하고 제어용 USART1과 로그용 USART2를 분리. 양방향 오류가 이어져 바이트 덤프를 비교하고 점퍼선을 재연결 | 하트비트 일치 8/40 → 40/40, CRC 오류 3 → 0, 순번 오류 2 → 0. 개별 접점과 SB12 영향은 분리 미검증. [재연결 전](docs/portfolio/uart-before.txt) · [재연결 후](docs/portfolio/uart-after.txt) |
| CAN 데이터는 맞지만 ID가 `0x000` | STM32 HAL이 메시지 RAM용으로 표준 ID를 시프트하는데 호출부에서도 시프트했음. 11비트 ID를 그대로 전달하고 UART 입력에 묶여 있던 CAN 처리를 분리 | UART 입력 없이 송수신 ID `0x123` 일치. [루프백 기록](docs/portfolio/can-fd.md) |
