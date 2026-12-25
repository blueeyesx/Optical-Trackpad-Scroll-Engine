#!/usr/bin/env python3
"""Bungkus satu SVG (teks) ke berkas MIF, tanpa Wine."""
import struct, sys

svg = open(sys.argv[1], 'rb').read()
head = struct.pack('<4sIII', b'B##4', 2, 16, 2)
icon = struct.pack('<4sIIIIIII', b'C##4', 1, 32, len(svg), 1, 11, 0, 5) + svg
index = struct.pack('<II', len(head) + 16, len(icon)) * 2
open(sys.argv[2], 'wb').write(head + index + icon)
