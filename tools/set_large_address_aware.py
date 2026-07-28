"""Create an isolated PE32 Large-Address-Aware executable copy.

The script never modifies the input file.  It is intended for controlled
testing of old x86 games on 64-bit Windows, where IMAGE_FILE_LARGE_ADDRESS_AWARE
raises the process user virtual-address-space limit from 2 GiB to up to 4 GiB.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


IMAGE_FILE_LARGE_ADDRESS_AWARE = 0x0020


def patch(source: Path, destination: Path) -> None:
    if source.resolve() == destination.resolve():
        raise SystemExit("refusing to modify the source executable in place")
    data = bytearray(source.read_bytes())
    if len(data) < 0x40 or data[:2] != b"MZ":
        raise SystemExit("input is not a DOS/PE executable")
    pe_offset = struct.unpack_from("<I", data, 0x3C)[0]
    if pe_offset + 24 > len(data) or data[pe_offset:pe_offset + 4] != b"PE\0\0":
        raise SystemExit("input has no valid PE signature")
    machine, = struct.unpack_from("<H", data, pe_offset + 4)
    if machine != 0x014C:
        raise SystemExit(f"expected x86 PE32 executable, got machine 0x{machine:04X}")
    characteristics_offset = pe_offset + 4 + 18
    before, = struct.unpack_from("<H", data, characteristics_offset)
    after = before | IMAGE_FILE_LARGE_ADDRESS_AWARE
    struct.pack_into("<H", data, characteristics_offset, after)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(data)
    print(f"created {destination}")
    print(f"PE characteristics: 0x{before:04X} -> 0x{after:04X}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    patch(args.source, args.destination)


if __name__ == "__main__":
    main()
