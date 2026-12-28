"""Run the SafeLink_Node Pi-only UART timeout trial on Linux."""
import argparse
import binascii
import os
from pathlib import Path
import re
import select
import subprocess
import time

TIMING = re.compile(rb"\[TIMING\] detect=(\d+) ms off_after_detect=(\d+) ms total=(\d+) ms")

def encode_frame(command, sequence, payload=b""):
    body = bytes([len(payload), command, sequence]) + payload
    crc = binascii.crc_hqx(body, 0xffff)
    return b"\xaa" + body + crc.to_bytes(2, "little")

def collect_until(fd, deadline, output):
    while (remaining := deadline - time.monotonic()) > 0:
        if select.select([fd], [], [], remaining)[0]:
            try:
                data = os.read(fd, 4096)
            except BlockingIOError:
                data = b""
            if not data:
                # A nonblocking tty read can return EAGAIN or zero bytes.
                time.sleep(min(0.001, max(0.0, deadline - time.monotonic())))
                continue
            output.extend(data)

def write_frame(fd, frame, deadline):
    pending = memoryview(frame)
    while pending:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([], [fd], [], remaining)[1]:
            raise TimeoutError("Serial transmit did not complete within 50 ms")
        try:
            written = os.write(fd, pending)
        except BlockingIOError:
            time.sleep(min(0.001, max(0.0, deadline - time.monotonic())))
            continue
        if written == 0:
            raise OSError("Serial write returned zero bytes")
        pending = pending[written:]

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Pi GPIO UART or ST-LINK port, e.g. /dev/ttyS0")
    parser.add_argument("--log", default="safelink-pi-uart.log")
    parser.add_argument("--heartbeat-only", action="store_true",
                        help="Send only 40 heartbeats at 50 ms intervals, without a relay command")
    args = parser.parse_args()
    subprocess.run(["stty", "-F", args.port, "115200", "raw", "-echo",
                    "-crtscts", "-hupcl", "min", "1", "time", "0"], check=True)
    fd = os.open(args.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    output = bytearray()
    try:
        if args.heartbeat_only:
            import termios
            termios.tcflush(fd, termios.TCIFLUSH)
        for sequence in range(40):
            relay_on = not args.heartbeat_only and sequence == 2
            command, payload = (0x10, b"\x01") if relay_on else (0x01, b"")
            frame = encode_frame(command, sequence, payload)
            deadline = time.monotonic() + 0.05
            write_frame(fd, frame, deadline)
            collect_until(fd, deadline, output)
        before_silence = len(output)
        collect_until(fd, time.monotonic() + 0.65, output)
    finally:
        os.close(fd)
        Path(args.log).write_bytes(output)
        print(output.decode(errors="replace"), end="")

    if b"[HEARTBEAT] Raspberry Pi ONLINE" not in output:
        raise SystemExit("FAIL: no Raspberry Pi ONLINE; check the cable, port and board reset")
    if args.heartbeat_only:
        online = b"[HEARTBEAT] Raspberry Pi ONLINE"
        timeout = b"[HEARTBEAT] Raspberry Pi TIMEOUT!"
        if output.count(online) != 1 or online not in output[:before_silence]:
            raise SystemExit("FAIL: expected one ONLINE during transmission")
        if timeout in output[:before_silence] or b"[TIMING]" in output[:before_silence]:
            raise SystemExit("FAIL: timeout during transmission")
        if output.count(timeout) != 1 or timeout not in output[before_silence:]:
            raise SystemExit("FAIL: expected one TIMEOUT after transmission stopped")
        if b"[ARBITRATION]" in output or b"[BOOT]" in output or b"[FAULT]" in output:
            raise SystemExit("FAIL: unexpected command, reset or fault during heartbeat trial")
    elif b"[ARBITRATION] HOST=Raspberry Pi CMD=0x10 SEQ=2" not in output:
        raise SystemExit("FAIL: the relay ON command was not selected")
    if b"[HEARTBEAT] Raspberry Pi TIMEOUT!" not in output:
        raise SystemExit("FAIL: missing timeout log")
    readings = TIMING.findall(output)
    if len(readings) != 1:
        raise SystemExit("FAIL: expected exactly one TIMING line")
    detect, off, total = (int(value) for value in readings[0])
    if detect < 200 or detect + off != total:
        raise SystemExit("FAIL: inconsistent timing values")
    if args.heartbeat_only:
        expected = online + b"\r\n" + TIMING.search(output)[0] + b"\r\n" + timeout + b"\r\n"
        if output != expected:
            raise SystemExit("FAIL: unexpected bytes or event order in Pi UART log")
        print(f"PASS: 40 heartbeats sent, no relay command, timeout after stop, total={total} ms")
    else:
        print(f"PASS: Pi UART timeout, total={total} ms; log: {args.log}")

if __name__ == "__main__":
    main()
