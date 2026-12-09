#!/usr/bin/env python3
"""Convert newer Knight Online .tbl files into the v2000 format this client reads.

Newer clients (v2134/v2689) wrap the table like this:

    [0..16)   magic
    [16..20)  decrypted size (big-endian)
    [20..]    payload: modified-DES (ECB) + LCG stream cipher

Once decrypted, the table body is already the v2000 layout, preceded by a small
preamble:

    <count:u32> <pad:u32 0x0000> <n:u8> <type*n as u32 LE> <count:u32> <records>

The v2000 client wants the same bytes with the first 8 bytes omitted and the
whole buffer run through its XOR/LCG pass (seed 0x418, mult 0x8041, inc 0x1804),
which is exactly the same LCG the newer format applies as its inner layer.

Usage:
    python convert_tbl.py <source.tbl> <dest.tbl>
    python convert_tbl.py --dir <srcdir> <dstdir>
"""

import os
import struct
import sys

import tbl_crypto

MAGIC_A = b"\xA5\x4E\x00\x00"  # first four bytes of the decrypted v2xxx table preamble


def v2000_encrypt(buf):
    """Inverse of CN3TableBase::LoadFromFile's XOR loop."""
    out = bytearray(len(buf))
    key_r = 0x0418
    for i in range(len(buf)):
        plain = buf[i]
        out[i] = plain ^ ((key_r >> 8) & 0xFF)
        key_r = ((out[i] + key_r) * 0x8041 + 0x1804) & 0xFFFF
    return bytes(out)


def strip_preamble(body, name=""):
    """Return the v2000 body, dropping the newer client's 8-byte preamble."""
    if len(body) < 20:
        raise ValueError("table too small")
    if body[:4] == MAGIC_A:
        return body[8:]
    # Some tables carry no preamble; the v2000 layout starts immediately.
    return body


def convert_bytes(raw):
    if raw[:16] != tbl_crypto.MAGIC:
        # Already a v2000 table; leave it untouched.
        return raw
    dec_size = struct.unpack_from(">I", raw, 16)[0]
    payload = raw[20:]
    if not payload or len(payload) % 8:
        raise ValueError("payload not a multiple of 8")

    subkeys = tbl_crypto.derive_subkeys()
    out = bytearray(len(payload))
    for bi in range(0, len(payload), 8):
        bits = tbl_crypto._bytes_to_bits(payload[bi:bi + 8])
        bits = tbl_crypto._des_block(bits, subkeys, decrypt=True)
        out[bi:bi + 8] = tbl_crypto._bits_to_bytes(bits)

    if 0 < dec_size <= len(out):
        out = out[:dec_size]

    body = tbl_crypto.lcg_decrypt(bytes(out))
    return v2000_encrypt(strip_preamble(body))


def convert_file(src, dst):
    with open(src, "rb") as f:
        raw = f.read()
    result = convert_bytes(raw)
    with open(dst, "wb") as f:
        f.write(result)
    return len(result)


def main(argv):
    if len(argv) == 4 and argv[1] == "--dir":
        src_dir, dst_dir = argv[2], argv[3]
        os.makedirs(dst_dir, exist_ok=True)
        ok = fail = 0
        for name in sorted(os.listdir(src_dir)):
            if not name.lower().endswith(".tbl"):
                continue
            try:
                convert_file(os.path.join(src_dir, name), os.path.join(dst_dir, name))
                ok += 1
            except Exception as exc:
                fail += 1
                print("FAIL %-34s %s" % (name, exc))
        print("converted %d tables, %d failed" % (ok, fail))
        return 0 if fail == 0 else 1

    if len(argv) != 3:
        print(__doc__)
        return 2
    n = convert_file(argv[1], argv[2])
    print("wrote %s (%d bytes)" % (argv[2], n))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
