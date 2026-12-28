# SafeLink_Node — 4일차 Heartbeat 보드 검증

- 대상 보드: NUCLEO-C562RE (STM32C562RE)
- UART: COM4, 115200 bps, 8N1
- Heartbeat CMD: `0x01`, Timeout: 200 ms, 테스트 송신 주기: 50 ms
- FDCAN: 내부 루프백

## UART 검증 (수동 시험)

| 항목 | 결과 |
|---|---|
| 유효 Heartbeat 수신 및 송신 중단 | ONLINE, TIMEOUT 각각 1회 |
| Timeout 후 SEQ 100 재동기화 | ONLINE, TIMEOUT 각각 1회 |
| CRC 오류 Heartbeat | 로그 없음 |
| 50 ms 주기 연속 송신 후 중단 | ONLINE, TIMEOUT 각각 1회 |

## FDCAN 검증 (자동화 실행)

부팅 시 ID `0x123`, 데이터 `AA 00 01 00 AD FF` (6바이트)를 송신했다. 빌드, 플래싱 및 다운로드 검증이 성공했다.

실측 UART 로그:

```text
[INIT] System initialized
[FDCAN TX] ID=0x123 LEN=6 DATA=AA 00 01 00 AD FF
[HEARTBEAT] Jetson ONLINE
[HEARTBEAT] Jetson TIMEOUT!
```

결과: PASS.

## 호스트별 독립 감시 (자동화 실행)

Pi Heartbeat를 50 ms 주기로 송신하면서 3번 SEQ 이후 FDCAN 내부 루프백 Heartbeat를 한 번 주입했다. Pi 송신은 계속 유지한 후 중단했다. 각 상태 변화 로그의 발생 횟수와 순서를 자동 검사했다.

실측 UART 로그:

```text
[HEARTBEAT] Raspberry Pi ONLINE
[HEARTBEAT] Jetson ONLINE
[HEARTBEAT] Jetson TIMEOUT!
[HEARTBEAT] Raspberry Pi TIMEOUT!
```

결과: PASS. Jetson Timeout 이후 Pi는 자체 송신을 중단하기 전까지 ONLINE 상태를 유지했다.

검증 종료 후 원본 `app.c`를 복원하고 재빌드, 플래싱 및 다운로드 검증을 완료했다.
