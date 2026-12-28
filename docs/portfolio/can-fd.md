# CAN FD 내부 루프백과 호스트 중재 시험

3일차 개발 기록에서 시험 로그와 판정표를 발췌했다. 내부 루프백은 STM32 내부의 송수신 경로를 시험한다. 외부 배선, 트랜시버, 상대 노드와의 통신은 검증 범위에서 제외했다.

## 1. UART 수신 의존성과 표준 ID 변환

UART 수신 조건 안에 있던 CAN 처리를 독립시켰다. HAL 2.2.0의 송수신 API가 내부에서 표준 ID를 변환하므로 호출부에서 비트를 이동하던 처리를 제거했다.

### 실제 보드 로그 — 수정 전

UART 입력 전:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 DATA=11 22 33 44
```

UART `0x00` 입력 후:

```text
[FDCAN RX] ID=0x000 LEN=4
[FDCAN DATA] 11 22 33 44
```

### 실제 보드 로그 — 수정 후

UART 입력 전:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 DATA=11 22 33 44
[FDCAN RX] ID=0x123 LEN=4
[FDCAN DATA] 11 22 33 44
```

2일차 UART 정상 패킷 `AA 01 10 64 55 A9 7C` 입력 후:

```text
[PACKET] LEN=1 CMD=0x10 SEQ=100
[PAYLOAD] 55
[CRC] 0x7CA9
```

빌드, 플래싱, 다운로드 검증 및 로그 확인 성공.

## CAN FD 보드 검증 결과

- 최초에는 ST-LINK 및 UART 포트가 감지되지 않았으나 보드 USB 연결 후 ST-LINK와 COM4가 정상 감지되었다.
- STM32CubeProgrammer 2.24.0으로 플래싱 및 다운로드 검증 성공.
- CAN FD 내부 루프백에서 ID `0x123`, 원본 데이터 10바이트, 실제 데이터 길이 12바이트, `00 00` 패딩 일치. PASS.
- UART 입력 전에 CAN FD 수신 확인 및 기존 UART 패킷 수신 검증 성공.

실제 부팅 로그:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 LEN=10 DATA=AA 04 10 65 11 22 33 44 34 CD
[FDCAN RX] ID=0x123 LEN=12
[FDCAN DATA] AA 04 10 65 11 22 33 44 34 CD 00 00
```


## 응용 계층 CRC16 오류 주입

### 실제 보드 루프백 검증

보드 재연결 후 STM32CubeProgrammer 2.24.0에서 NUCLEO-C562RE와 COM4를 확인하고, 정상 패킷과 CRC 하위 바이트의 한 비트를 변경한 패킷을 각각 플래싱하여 시험했다. 정상, 오류, 정상 복원 펌웨어의 다운로드 검증 모두 성공했다.

정상 패킷 실제 로그:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 LEN=10 DATA=AA 04 10 65 11 22 33 44 34 CD
[FDCAN PACKET] LEN=4 CMD=0x10 SEQ=101
[FDCAN PAYLOAD] 11 22 33 44
[FDCAN CRC] 0xCD34
```

CRC 오류 패킷 실제 로그:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 LEN=10 DATA=AA 04 10 65 11 22 33 44 35 CD
[FDCAN ERROR] Failed Decoding
```

**보드 검증 2/2 PASS.** 오류 패킷은 FDCAN 하드웨어가 생성하는 CAN FD 프레임 CRC가 정상인 상태에서 응용 계층 CRC16만 손상시켜 주입했다. 애플리케이션 디코더에서 오류로 거부되었고 정상 패킷 출력이 없었다. 

## 중재 함수 시험

PC에서 app/arbitration.c를 MSVC C11로 컴파일하고 사용하지 않는 보드 헤더 mx_gpio_default.h만 빈 헤더로 대체했다. 두 명령이 같은 중재 시점에 대기하는 조건에서 입력 순서를 바꿔 시험했다.

| PC 중재 검증 항목 | 결과 |
|---|---|
| 대기 명령 없음 | PASS |
| Raspberry Pi 단독 명령 선택 | PASS |
| Jetson 단독 명령 선택 | PASS |
| Raspberry Pi 먼저 저장 후 Jetson 저장 시 Jetson 선택 | PASS |
| 중재 후 패배한 대기 명령 제거 | PASS |
| Jetson 먼저 저장 후 Raspberry Pi 저장 시 Jetson 선택 | PASS |
| 범위 밖 호스트 및 NULL 패킷 거부 | PASS |
| NULL 출력 포인터 거부 및 대기 명령 유지 | PASS |


8개 사례가 모두 예상과 일치했다. 실물 Jetson과 Pi가 동시에 송신하는 상황은 별도로 검증해야 한다.
