#!/usr/bin/env python3
"""Generate sanitized Android boot image fixtures for host tests.

All bytes are synthetic - no stock-image content is used. When the real
2022.902.48 boot.img is acquired, only its *header fields* should be
copied into a fixture descriptor; never the image itself.
"""
import os
import struct
import sys

OUT = os.path.join(os.path.dirname(__file__), "..", "tests",
                   "image-fixtures")


def hdr_v2(page=4096, kernel=0x80000, ramdisk=0x40000, second=0,
           dtb=0x20000, os_version=(11 << 11 | 1),
           magic=b"ANDROID!", name=b"fixture"):
    """Build a structurally-valid v2 header block (1660 bytes)."""
    h = bytearray()
    h += magic                                        # 8
    h += struct.pack("<I", kernel)
    h += struct.pack("<I", 0x80080000)                # kernel_addr
    h += struct.pack("<I", ramdisk)
    h += struct.pack("<I", 0x81000000)                # ramdisk_addr
    h += struct.pack("<I", second)
    h += struct.pack("<I", 0)                          # second_addr
    h += struct.pack("<I", 0x80000100)                # tags_addr
    h += struct.pack("<I", page)
    h += struct.pack("<I", 2)                          # header_version
    h += struct.pack("<I", os_version)
    h += name.ljust(16, b"\0")[:16]
    h += b"console=ttyMSM0,115200n8 fixture=1".ljust(512, b"\0")
    h += struct.pack("<8I", *([0x11223344] * 8))       # id
    h += b"".ljust(1024, b"\0")                        # extra_cmdline
    # v1 extension
    h += struct.pack("<I", 0)                          # recovery_dtbo_size
    h += struct.pack("<Q", 0)                          # recovery_dtbo_offset
    h += struct.pack("<I", 1660)                       # header_size (v2 total)
    # v2 extension
    h += struct.pack("<I", dtb)
    h += struct.pack("<Q", 0x81F00000)                 # dtb_addr
    return bytes(h)


def build(name, **kw):
    page = kw.get("page", 4096)
    kernel = kw.get("kernel", 0x80000)
    ramdisk = kw.get("ramdisk", 0x40000)
    second = kw.get("second", 0)
    dtb = kw.get("dtb", 0x20000)
    img = hdr_v2(**{k: v for k, v in kw.items()
                    if k in ("page", "kernel", "ramdisk", "second",
                             "dtb", "magic")})
    img = img.ljust(page, b"\0")
    for blob, fill in ((kernel, b"K"), (ramdisk, b"R"),
                       (second, b"S"), (dtb, b"\xd0\x0d\xfe\xed")):
        img += (fill * blob)[:blob]
        img = img.ljust(((len(img) + page - 1) // page) * page, b"\0")
    with open(os.path.join(OUT, name), "wb") as f:
        f.write(img)
    print(f"{name}: {len(img)} bytes")


def main():
    os.makedirs(OUT, exist_ok=True)
    build("boot_v2_valid.img")
    build("boot_v2_badmagic.img", magic=b"NOTMAGIC")
    build("boot_v2_truncated.img", kernel=0x100000)  # declares 1 MiB
    with open(os.path.join(OUT, "boot_v2_truncated.img"), "r+b") as f:
        f.truncate(8192)                               # cut mid-kernel
    build("boot_v2_page2048.img", page=2048)
    # config fixtures
    with open(os.path.join(OUT, "entries_valid.cfg"), "w") as f:
        f.write("""# OpenDuo1 entries
[menu]
default = android
timeout = 8

[entry]
id = android
label = Android 12
loader = bootlinux
source = boot_a
fallback = bootloader

[entry]
id = openduo1
label = OpenDuo1 Linux
loader = bootlinux
source = esp:\\EFI\\openduo1\\linux.img
fallback = android

[entry]
id = recovery
label = Android Recovery
loader = reset
args = RECOVERY_MODE
fallback = bootloader

[entry]
id = bootloader
label = Qualcomm Bootloader
loader = reset
args = FASTBOOT_MODE
fallback = android
""")
    with open(os.path.join(OUT, "entries_bad.cfg"), "w") as f:
        f.write("[entry]\nid = x\nloader = warp\n")
    with open(os.path.join(OUT, "entries_nodefault.cfg"), "w") as f:
        f.write("[entry]\nid = only\nloader = reset\n")
    with open(os.path.join(OUT, "oneshot_marker"), "w") as f:
        f.write("openduo1\n")


if __name__ == "__main__":
    main()
