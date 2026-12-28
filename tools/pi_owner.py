"""Bench only. Sends relay ON. Disconnect external load before starting."""
import binascii, os, select, subprocess, termios, time

port = "/dev/ttyS0"
subprocess.run(["stty","-F",port,"115200","raw","-echo","-crtscts","clocal","min","1","time","0"],check=True)
fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
termios.tcflush(fd, termios.TCIFLUSH)
start = time.monotonic()
commands = {4: 1, 41: 0, 104: 1, 198: 1}
rx = bytearray()
try:
    for seq in range(244):
        target = start + seq * .05
        while time.monotonic() < target:
            if select.select([fd], [], [], max(0, target-time.monotonic()))[0]:
                rx.extend(os.read(fd, 4096))
        if time.monotonic() - target > .04 or b'[FAULT]' in rx:
            raise RuntimeError("Timing or fault")
        if seq in commands:
            body = bytes([1,16,seq,commands[seq]])
        else:
            body = bytes([0,1,seq])
        frame = b'\xaa' + body + binascii.crc_hqx(body,65535).to_bytes(2,'little')
        if os.write(fd,frame) != len(frame):
            raise RuntimeError("Short UART write")
        if seq in commands:
            print("Pi TX",seq,commands[seq],frame.hex(),round(time.monotonic()-start,3),flush=True)
    print("Pi frames",seq+1)
    print(rx.decode("ascii","replace"))
finally:
    os.close(fd)

