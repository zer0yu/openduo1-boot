#!/usr/bin/env python3
"""Validate an OpenDuo1 untethered boot_<slot> install image.

usage: validate_install_image.py <hybrid.img> <linux.img> <install.img> [partition-bytes]
SPDX-License-Identifier: BSD-2-Clause-Patent
"""
import hashlib
import struct
import sys

LINUX_OFF = 0x3C00000
TAIL_RESERVE = 0x100000


def total(b, name):
    if b[:8] != b"ANDROID!":
        raise SystemExit(f"{name}: missing ANDROID! magic")
    if struct.unpack_from("<I", b, 40)[0] != 2:
        raise SystemExit(f"{name}: not a v2 boot header")
    ps = struct.unpack_from("<I", b, 36)[0]
    up = lambda n: -(-n // ps) * ps
    k, r, s = (struct.unpack_from("<I", b, o)[0] for o in (8, 16, 24))
    dtb = struct.unpack_from("<I", b, 1648)[0]
    return ps + up(k) + up(r) + up(s) + up(dtb)


def sha(b):
    return hashlib.sha256(b).hexdigest()


if len(sys.argv) not in (4, 5):
    raise SystemExit(__doc__)
hyb = open(sys.argv[1], "rb").read()
lnx = open(sys.argv[2], "rb").read()
inst = open(sys.argv[3], "rb").read()
part = int(sys.argv[4], 0) if len(sys.argv) == 5 else 96 * 1024 * 1024

th = total(hyb, "hybrid")
tl = total(lnx, "linux")
errors = []
if th > LINUX_OFF:
    errors.append(f"hybrid end {th:#x} overlaps Linux offset {LINUX_OFF:#x}")
if LINUX_OFF + tl > part - TAIL_RESERVE:
    errors.append(f"linux end {LINUX_OFF + tl:#x} exceeds limit {part - TAIL_RESERVE:#x}")
if len(inst) != LINUX_OFF + tl:
    errors.append(f"install length {len(inst):#x}, expected {LINUX_OFF + tl:#x}")
if inst[:th] != hyb[:th]:
    errors.append("hybrid prefix differs")
if inst[th:LINUX_OFF] != b"\0" * (LINUX_OFF - th):
    errors.append("padding between hybrid end and Linux offset is not zero")
if inst[LINUX_OFF:LINUX_OFF + tl] != lnx[:tl]:
    errors.append("Linux payload differs")
print(f"hybrid_total={th} ({th:#x})")
print(f"linux_total={tl} ({tl:#x})")
print(f"linux_offset={LINUX_OFF} ({LINUX_OFF:#x})")
print(f"install_len={len(inst)} ({len(inst):#x})")
print(f"partition_bytes={part} ({part:#x})")
print(f"tail_unused={part - len(inst)} ({part - len(inst):#x})")
print(f"sha256={sha(inst)}")
if errors:
    print("VALIDATION=FAIL")
    for e in errors:
        print("error=" + e)
    raise SystemExit(1)
print("VALIDATION=PASS")
