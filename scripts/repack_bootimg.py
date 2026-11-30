#!/usr/bin/env python3
"""Repack an Android boot image v2: kernel+dtb from A, ramdisk (+optional cmdline) from B.

usage: repack_bootimg.py <A: kernel+dtb+addrs> <B: ramdisk> <out> [--cmdline-from B|A]
Header fields (addresses, os_version, page size) are taken from A.
SPDX-License-Identifier: BSD-2-Clause-Patent
"""
import struct, sys, hashlib

def parse(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'ANDROID!', path
    ks, ka, rs, ra, ss, sa, ta, ps, hv, osv = struct.unpack_from('<10I', d, 8)
    assert hv == 2, "v2 only"
    dtb_size = struct.unpack_from('<I', d, 1648)[0]
    al = lambda n: (n + ps - 1) // ps * ps
    ko = ps; ro = ko + al(ks); so = ro + al(rs); do = so + al(ss)
    return dict(raw=d, ps=ps, hdr=d[:ps], ks=ks, rs=rs, dtb=dtb_size,
                kernel=d[ko:ko+ks], ramdisk=d[ro:ro+rs], dtb_data=d[do:do+dtb_size],
                cmdline=d[64:64+512])

def main():
    a, b, out = parse(sys.argv[1]), parse(sys.argv[2]), sys.argv[3]
    cmd_from = sys.argv[sys.argv.index('--cmdline-from')+1] if '--cmdline-from' in sys.argv else 'B'
    ps = a['ps']; al = lambda n: (n + ps - 1) // ps * ps
    hdr = bytearray(a['hdr'])
    struct.pack_into('<I', hdr, 8, len(a['kernel']))
    struct.pack_into('<I', hdr, 16, len(b['ramdisk']))
    struct.pack_into('<I', hdr, 1648, len(a['dtb_data']))
    if cmd_from == 'B':
        hdr[64:64+512] = b['cmdline']
    hdr[576:576+32] = b'\0' * 32           # id[8]: SHA-1 slot, recomputed below
    sha = hashlib.sha1()
    for blob in (a['kernel'], b['ramdisk'], b''):
        sha.update(blob); sha.update(struct.pack('<I', len(blob)))
    sha.update(a['dtb_data']); sha.update(struct.pack('<I', len(a['dtb_data'])))
    hdr[576:576+20] = sha.digest()
    pad = lambda x: x + b'\0' * (al(len(x)) - len(x))
    img = bytes(hdr) + pad(a['kernel']) + pad(b['ramdisk']) + pad(a['dtb_data'])
    open(out, 'wb').write(img)
    print(f"{out}: {len(img)} bytes, kernel {len(a['kernel'])} ramdisk {len(b['ramdisk'])} dtb {len(a['dtb_data'])}, cmdline from {cmd_from}")
    print("sha256", hashlib.sha256(img).hexdigest())

main()
