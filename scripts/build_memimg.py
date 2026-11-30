#!/usr/bin/env python3
"""Build a test image with linux.img embedded in the kernel section.

The boot image's kernel section is loaded whole by ABL to 0xA0080000,
so a blob appended at a fixed offset inside it lands at a known
physical address — the boot manager's `mem:<hex>` source reads it
there. Layout:

  ksec = [ existing kernel-section bytes ][ pad to LNX_OFF ][ linux.img ]

Usage: build_memimg.py <base.img> <linux.img> <out.img> [hex-offset]
"""
import struct, sys, hashlib

def main() -> int:
    base, lnx, out = sys.argv[1], sys.argv[2], sys.argv[3]
    off = int(sys.argv[4], 16) if len(sys.argv) > 4 else 0x400000

    d = bytearray(open(base, "rb").read())
    l = open(lnx, "rb").read()
    if d[:8] != b"ANDROID!" or l[:8] != b"ANDROID!":
        print("both inputs must be ANDROID! images", file=sys.stderr)
        return 1

    page = struct.unpack_from("<I", d, 36)[0]
    def pad(n): return (n + page - 1) // page * page

    k, r, s, dtb = (struct.unpack_from("<I", d, o)[0] for o in (8, 16, 24, 1648))
    ksec = bytes(d[page:page + k])
    rest = bytes(d[page + pad(k):])           # ramdisk+second+dtb verbatim
    if off < len(ksec):
        print(f"offset {off:#x} inside existing kernel section "
              f"({len(ksec):#x})", file=sys.stderr)
        return 1

    new_ksec = ksec + b"\0" * (off - len(ksec)) + l
    new_k = len(new_ksec)
    img = bytearray()
    img += d[:page]                            # header (fields fixed below)
    img += new_ksec
    img += b"\0" * (pad(new_k) - new_k)
    img += rest
    struct.pack_into("<I", img, 8, new_k)      # kernel_size
    open(out, "wb").write(img)

    load_addr = 0xA0080000 + off
    print(f"{out}: kernel_size={new_k} ({new_k:#x}), "
          f"linux @ ksec+{off:#x} -> RAM {load_addr:#x}, "
          f"total={len(img)}")
    print(f"sha256: {hashlib.sha256(img).hexdigest()}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
