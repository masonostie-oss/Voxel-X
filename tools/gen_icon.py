#!/usr/bin/env python3
"""Draw the 32x32, 16-colour ROM icon (an original isometric grass block)."""
import struct, sys

W = H = 32
PAL = [(255, 0, 255), (24, 28, 20), (96, 176, 72), (72, 144, 56), (120, 200, 88),
       (136, 96, 64), (112, 80, 52), (96, 68, 44), (80, 56, 36), (160, 116, 76)] + [(0, 0, 0)] * 6

def inside(px, py, pts):
    hit = False
    for i in range(len(pts)):
        (ax, ay), (bx, by) = pts[i], pts[(i + 1) % len(pts)]
        if (ay > py) != (by > py) and px < ax + (py - ay) * (bx - ax) / (by - ay):
            hit = not hit
    return hit

top = [(16, 2), (30, 9), (16, 16), (2, 9)]
left = [(2, 9), (16, 16), (16, 30), (2, 23)]
right = [(16, 16), (30, 9), (30, 23), (16, 30)]
img = [[0] * W for _ in range(H)]
for y in range(H):
    for x in range(W):
        cx, cy = x + 0.5, y + 0.5
        n = (x * 7 + y * 13 + (x // 3) * (y // 2)) % 5
        if inside(cx, cy, top):
            img[y][x] = 4 if n == 0 else 3 if n == 1 else 2
        elif inside(cx, cy, left):
            edge = cy - (9 + (cx - 2) / 2)
            img[y][x] = 3 if edge < 3 + (x % 3 == 0) else 9 if n == 0 else 5 if n < 4 else 6
        elif inside(cx, cy, right):
            edge = cy - (16 - (cx - 16) / 2)
            img[y][x] = 3 if edge < 3 + (x % 4 == 1) else 6 if n == 0 else 7 if n < 4 else 8

rows = b''
for y in range(H - 1, -1, -1):
    rows += bytes((img[y][x] << 4) | img[y][x + 1] for x in range(0, W, 2))
pal = b''.join(struct.pack('<4B', b, g, r, 0) for r, g, b in PAL)
off = 14 + 40 + len(pal)
hdr = b'BM' + struct.pack('<IHHI', off + len(rows), 0, 0, off)
info = struct.pack('<IiiHHIIiiII', 40, W, H, 1, 4, 0, len(rows), 2835, 2835, 16, 16)
open(sys.argv[1], 'wb').write(hdr + info + pal + rows)
