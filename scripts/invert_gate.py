#!/usr/bin/env python3
"""Invert the WOA lid gate in a hybrid boot image: lid open -> UEFI menu, lid closed -> stock Android.

The gate (patched kernel, offset 0x40..0x9f) reads TLMM GPIO 121 (lid sensor) and at kernel+0x50 executes
`cbz w5, #8` (0x34000045): bit0 == 0 -> UEFI. Changing only that word to `cbnz w5, #8` (0x35000045) swaps the
two paths; every other byte stays identical.
usage: invert_gate.py <hybrid.img> <out.img>
SPDX-License-Identifier: BSD-2-Clause-Patent
"""
import hashlib, struct, sys
b = bytearray(open(sys.argv[1], 'rb').read())
assert b[:8] == b'ANDROID!'
ko = struct.unpack_from('<I', b, 36)[0]                      # kernel starts at one page
ctx = [0xd2920084, 0xf2a07ae4, 0xb9400085, 0x120000a5]       # movz/movk x4=0x03d79004, ldr w5, and w5,#1
assert [struct.unpack_from('<I', b, ko + 0x40 + 4 * i)[0] for i in range(4)] == ctx, "gate code not found"
w = struct.unpack_from('<I', b, ko + 0x50)[0]
assert w in (0x34000045, 0x35000045), hex(w)
struct.pack_into('<I', b, ko + 0x50, 0x35000045)
open(sys.argv[2], 'wb').write(b)
print(f"gate word {w:#010x} -> 0x35000045 (cbnz); sha256 {hashlib.sha256(b).hexdigest()}")
