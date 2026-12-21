# SafeLink_Node
Dual-Host Fail-Safe Gateway using STM32C562RE

## Day 02 — UART protocol

USART2 receives host data at 115200 baud, 8N1 (PA2 TX, PA3 RX). LPDMA1 Channel 0 uses a 64-byte DMA receive buffer and a 256-byte ring buffer (255 usable bytes).

Frame format:

| Field | Size | Meaning |
| --- | --- | --- |
| SOF | 1 B | 0xAA |
| LEN | 1 B | Payload length, 0–32 bytes |
| CMD | 1 B | Command identifier |
| SEQ | 1 B | Sequence number, 0–255 |
| PAYLOAD | 0–32 B | Command data |
| CRC16 | 2 B | CRC-16/IBM-3740, low byte first |

CRC parameters: polynomial 0x1021, initial value 0xFFFF, no reflection, final XOR 0x0000. The CRC covers LEN, CMD, SEQ and PAYLOAD.

Only CRC-valid frames with an expected sequence are delivered to the application. The first valid frame establishes the sequence baseline. Duplicate and out-of-order frames are dropped. Recovery from a permanently missing sequence and per-host sequence tracking are pending. The current application logs verified packets, with relay output kept off until operating-state logic is implemented.

Board verification: [CRC16 tests](docs/day02-crc16-test.md) · [Sequence tests](docs/day02-seq-test.md).
