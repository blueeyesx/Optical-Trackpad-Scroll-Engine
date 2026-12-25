#!/usr/bin/env python3
"""Buat icon.bmp (24-bit) dan mask.bmp (8-bit) 44x44 untuk bmconv."""
import struct

N = 44

def bmp(name, bits, px):
    pal = b''.join(bytes((i, i, i, 0)) for i in range(256)) if bits == 8 else b''
    rows = b''
    for y in range(N - 1, -1, -1):
        row = b''.join(px(x, y) for x in range(N))
        rows += row + b'\0' * (-len(row) % 4)
    off = 54 + len(pal)
    head = struct.pack('<2sIHHI', b'BM', off + len(rows), 0, 0, off)
    info = struct.pack('<IiiHHIIiiII', 40, N, N, 1, bits, 0, len(rows),
                       2835, 2835, len(pal) // 4, 0)
    open(name, 'wb').write(head + info + pal + rows)

def inside(x, y):  # kotak bersudut bulat
    dx = max(10 - x, x - 33, 0)
    dy = max(10 - y, y - 33, 0)
    return dx * dx + dy * dy <= 81

def color(x, y):  # empat panah putih di latar biru (urutan BGR)
    u, v = abs(x - 21.5), abs(y - 21.5)
    a, b = max(u, v), min(u, v)
    white = (10 <= a <= 17 and b <= 17 - a) or u * u + v * v <= 20
    return b'\xff\xff\xff' if white else b'\xc8\x6a\x1e'

bmp('icon.bmp', 24, color)
bmp('mask.bmp', 8, lambda x, y: b'\xff' if inside(x, y) else b'\0')
