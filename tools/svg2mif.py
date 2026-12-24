#!/usr/bin/env python3
"""Cadangan MifConv: bungkus satu SVG (teks, tanpa encode biner) ke berkas MIF."""
import struct, sys

svg = open(sys.argv[1], 'rb').read()
# header berkas: tanda, versi, offset indeks, jumlah entri (ikon + mask)
head = struct.pack('<4sIII', b'B##4', 2, 16, 2)
# header ikon: tanda, versi, panjang header, panjang data, tipe SVG, depth, animasi, mask
icon = struct.pack('<4sIIIIIII', b'C##4', 1, 32, len(svg), 1, 11, 0, 5) + svg
offset = len(head) + 2 * 8
index = struct.pack('<II', offset, len(icon)) * 2
open(sys.argv[2], 'wb').write(head + index + icon)
