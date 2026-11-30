#!/usr/bin/env python3
"""Compose the untethered boot_<slot> layout: hybrid Android+UEFI boot image at 0, Linux boot image at LINUX_OFF.

ABL only loads the sections declared in the hybrid header, so the Linux image after it is inert for Android;
the boot manager reads it with `part:boot@<LINUX_OFF>`. The same file is used for `fastboot boot` RAM tests.
usage: make_install_image.py <hybrid.img> <linux.img> <out.img> [partition-bytes]
SPDX-License-Identifier: BSD-2-Clause-Patent
"""
import hashlib, struct, sys
LINUX_OFF = 0x3C00000          # 60 MiB; must match OBM_LINUX_SOURCE in OpenDuo1BootManager.c
TAIL_RESERVE = 0x100000        # keep the last 1 MiB of the partition untouched (AVB footer area)

def total(b):
    assert b[:8] == b'ANDROID!' and struct.unpack_from('<I', b, 40)[0] == 2, "need a v2 boot image"
    ps = struct.unpack_from('<I', b, 36)[0]; up = lambda n: -(-n // ps) * ps
    k, r, s = (struct.unpack_from('<I', b, o)[0] for o in (8, 16, 24)); dtb = struct.unpack_from('<I', b, 1648)[0]
    return ps + up(k) + up(r) + up(s) + up(dtb)

hyb, lnx, out = (open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read(), sys.argv[3])
part = int(sys.argv[4], 0) if len(sys.argv) > 4 else 96 * 1024 * 1024
th, tl = total(hyb), total(lnx)
assert th <= LINUX_OFF, f"hybrid image ({th:#x}) overlaps the Linux slot at {LINUX_OFF:#x}"
assert LINUX_OFF + tl <= part - TAIL_RESERVE, f"Linux image ends at {LINUX_OFF+tl:#x}, beyond {part-TAIL_RESERVE:#x}"
img = hyb[:th] + b'\0' * (LINUX_OFF - th) + lnx[:tl]
open(out, 'wb').write(img)
print(f"{out}: {len(img)} bytes (hybrid {th:#x}, linux {tl:#x} @ {LINUX_OFF:#x}, partition {part:#x}, free tail {part-len(img):#x})")
print("sha256", hashlib.sha256(img).hexdigest())
