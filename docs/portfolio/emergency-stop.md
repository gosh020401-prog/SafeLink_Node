# SafeLink_Node — 4일차 릴레이 출력 보드 검증

- 대상 보드: NUCLEO-C562RE
- 릴레이 명령: `CMD=0x10`, `LEN=1`, `PAYLOAD=0x01` ON, `PAYLOAD=0x00` OFF
- 입력: COM4, 115200 bps, Raspberry Pi 채널 Heartbeat와 명령 전송
- 관측: ST-LINK로 STM32의 FSM 상태 및 GPIOA 출력 데이터 레지스터 읽기. 릴레이 제어 비트는 PA10 (마스크 `0x400`).

| 시나리오 | FSM | GPIOA 마스크 결과 | 판정 |
|---|---|---:|---|
| 부팅 및 첫 Heartbeat 전 ON 명령 | IDLE | 0x000 | PASS |
| RUN에서 잘못된 값 `0x02` | RUN | 0x0A0 | PASS |
| 유효 ON 명령 | RUN | 0x4A0 | PASS |
| 유효 OFF 명령 | RUN | 0x0A0 | PASS |
| ON 후 UART Heartbeat 중단 | SAFE | 0x140 | PASS |
| Timeout 이후 Heartbeat 및 ON 명령 재전송 | SAFE | 0x140 | PASS |
| ON 후 Heartbeat 유지 중 EXTI 13 소프트웨어 트리거 | SAFE | 0x140 | PASS |
| 비상정지 후 ON 명령 재전송 | SAFE | 0x140 | PASS |
| 테스트용 코드 제거 및 다운로드 검증 후 | IDLE | 0x000 | PASS |
| 정상 펌웨어에서 ON 후 물리 비상정지 버튼 누름, Heartbeat 유지 | SAFE | 0x140 | PASS |
| 물리 비상정지 후 ON 명령 재전송 | SAFE | 0x140 | PASS |

Timeout과 EXTI 테스트에서 PA10이 ON에서 OFF로 전환되는 것을 확인했다. EXTI 테스트 중 Heartbeat Timeout 로그는 없었으며, 비상정지와 릴레이 OFF 로그가 각각 한 번 출력됐다.

물리 버튼 시험은 소프트웨어 주입 코드가 없는 펌웨어에서 진행했다. 버튼 입력 전에는 `RUN`과 `0x4A0`, 버튼 입력 후에는 `[FAULT] Emergency stop detected`와 `[SAFE] Relay OFF` 로그 및 `SAFE`와 `0x140`을 확인했다. 시험 중 Heartbeat Timeout 로그는 없었다.

릴레이 검증은 보드의 GPIO 출력 레지스터를 관측한 것이다. 릴레이 접점 개방과 차단 지연은 미계측이다.
