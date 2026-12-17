#!/usr/bin/env python3
# An orange stripe sweeping across Pixlpal L2 (open LED Matrix on Pixlpal first).
# The smallest LED Matrix sender: Python 3, nothing to install. MIT licence.
import socket, time

# the address LED Matrix shows
PIXLPAL = "192.168.1.50"
W, H = 256, 128
sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)

def send(frame):
    # DDP: a 10-byte header, then 1440 bytes
    for off in range(0, len(frame), 1440):
        part = frame[off:off + 1440]
        last = off + 1440 >= len(frame)
        flag = 0x41 if last else 0x40  # 0x41: show it
        head = bytes([flag, 0, 0x0B, 1])
        head += off.to_bytes(4, "big")
        head += len(part).to_bytes(2, "big")
        sock.sendto(head + part, (PIXLPAL, 4048))

x = 0
while True:
    # all black: 3 bytes (R, G, B) a dot
    frame = bytearray(W * H * 3)
    for y in range(H):
        for dx in range(16):
            i = (y * W + (x + dx) % W) * 3
            frame[i:i + 3] = bytes([255, 120, 0])
    send(frame)
    x = (x + 2) % W
    time.sleep(1 / 30)  # 30 a second
