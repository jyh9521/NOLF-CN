#!/usr/bin/env python3
"""Extract or replace a named top-level entry in a LithTech REZ archive."""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path


def entry_field(data: bytes, name: str) -> tuple[int, int, int]:
    needle = name.upper().encode("ascii") + b"\0"
    index = data.rfind(needle)
    if index < 24:
        raise ValueError(f"entry not found: {name}")
    field = index - 24
    position, size = struct.unpack_from("<II", data, field)
    if position <= 0 or size <= 0 or position + size > len(data):
        raise ValueError(f"invalid directory entry for {name}")
    return field, position, size


def extract(rez: Path, name: str, output: Path) -> None:
    data = rez.read_bytes()
    _field, position, size = entry_field(data, name)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data[position:position + size])
    print(f"extracted {name} ({size} bytes) to {output.name}")


def replace(rez: Path, name: str, replacement: Path, output: Path) -> None:
    data = bytearray(rez.read_bytes())
    field, _position, _size = entry_field(data, name)
    new_data = replacement.read_bytes()
    new_position = len(data)
    data += new_data
    struct.pack_into("<II", data, field, new_position, len(new_data))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(data)
    print(f"replaced {name}: {output.name} ({len(new_data)} byte payload)")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    ext = sub.add_parser("extract")
    ext.add_argument("rez", type=Path)
    ext.add_argument("entry")
    ext.add_argument("output", type=Path)
    rep = sub.add_parser("replace")
    rep.add_argument("rez", type=Path)
    rep.add_argument("entry")
    rep.add_argument("replacement", type=Path)
    rep.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.command == "extract":
        extract(args.rez, args.entry, args.output)
    else:
        replace(args.rez, args.entry, args.replacement, args.output)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)
