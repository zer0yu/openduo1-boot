#!/usr/bin/env python3
"""Replace /init in an Android v2 boot image's ramdisk by appending an uncompressed cpio (newc) entry.

The kernel unpacks concatenated archives in order, so the appended /init overrides the original.
usage: patch_init.py <in.img> <new-init-file> <out.img>
SPDX-License-Identifier: BSD-2-Clause-Patent
"""
import hashlib, struct, sys

def entry(name, mode, data=b''):
    nb = name.encode() + b'\0'
    f = [1, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(nb), 0]
    h = b'070701' + ''.join('%08x' % x for x in f).encode()
    return h + nb + b'\0' * ((4 - (len(h) + len(nb)) % 4) % 4) + data + b'\0' * ((4 - len(data) % 4) % 4)

def main(src, init, out):
    b = open(src, 'rb').read()
    assert b[:8] == b'ANDROID!' and struct.unpack_from('<I', b, 40)[0] == 2
    ks, rs, page, ds = (struct.unpack_from('<I', b, o)[0] for o in (8, 16, 36, 1648))
    up = lambda n: -(-n // page) * page
    K = b[page:page+ks]; ro = page + up(ks); R = b[ro:ro+rs]; do = ro + up(rs); D = b[do:do+ds]
    R2 = R + b'\0' * ((4 - rs % 4) % 4) + entry('init', 0o100755, open(init, 'rb').read()) + entry('TRAILER!!!', 0)
    sha = hashlib.sha1()
    for blob in (K, R2, b'', b'', D):
        sha.update(blob); sha.update(struct.pack('<I', len(blob)))
    hdr = bytearray(b[:page]); struct.pack_into('<I', hdr, 16, len(R2)); hdr[576:608] = sha.digest().ljust(32, b'\0')
    pad = lambda x: x + b'\0' * (up(len(x)) - len(x))
    open(out, 'wb').write(bytes(hdr) + pad(K) + pad(R2) + pad(D))
    print(f"wrote {out} (ramdisk {rs} -> {len(R2)})")

main(*sys.argv[1:4])
