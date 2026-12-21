# SafeLink_Node — CRC16 보드 검증 기록

- 대상 보드: NUCLEO-C562RE
- 브랜치: day02
- UART: USART2, COM4, 115200 bps
- 빌드 및 플래싱: 성공, STM32CubeProgrammer 다운로드 검증 성공
- CRC: CRC-16/IBM-3740 (CCITT-FALSE), LEN~PAYLOAD 계산, CRC 하위 바이트부터 전송

| 항목 | 전송 프레임(16진수) | 관찰 결과 |
|---|---|---|
| 정상 패킷 | AA 03 10 05 11 AA 22 29 FA | LEN=3 CMD=0x10 SEQ=5, PAYLOAD=11 AA 22, CRC=0xFA29 |
| PAYLOAD 1바이트 손상 | AA 03 10 05 11 AA 23 29 FA | 패킷 로그 없음 |
| CRC 1비트 손상 | AA 03 10 05 11 AA 22 29 FB | 패킷 로그 없음 |
| SEQ 바이트 손상 | AA 03 10 06 11 AA 22 29 FA | 패킷 로그 없음 |
| 오류 후 정상 프레임 | AA 03 10 06 11 AA 22 F5 61 | SEQ=6, CRC=0x61F5 정상 출력 |
| PAYLOAD 0바이트 | AA 00 20 07 9D BA | LEN=0, CRC=0xBA9D 정상 출력 |
| PAYLOAD 32바이트 | AA 20 30 08 00~1F FF B2 | LEN=32, 전체 PAYLOAD 및 CRC=0xB2FF 정상 출력 |
| 손상된 프레임 직후 정상 프레임 | 손상된 PAYLOAD 프레임 + SEQ=6 정상 프레임 | 정상 프레임 로그만 출력 |

모든 테스트에서 예상 UART 출력과 실제 출력을 비교하여 일치를 확인했다.

CRC 불일치 시 오류 카운터를 증가시키는 코드가 있으나 보드에서 카운터 값을 직접 읽지는 않았다. 명령 실행과 독립적인 SEQ 누락·중복 검증은 후속 구현 범위다.
