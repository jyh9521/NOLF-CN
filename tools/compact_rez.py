#!/usr/bin/env python3
"""Rebuild a LithTech REZ from its active directory entries only."""

from __future__ import annotations

import argparse
import hashlib
import shutil
import tempfile
from pathlib import Path

from merge_layout_rez import run_lithrez


def resource_hashes(root: Path) -> dict[str, tuple[int, str]]:
    result: dict[str, tuple[int, str]] = {}
    for path in sorted(item for item in root.rglob("*") if item.is_file()):
        relative = path.relative_to(root).as_posix().upper()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        result[relative] = (path.stat().st_size, digest)
    return result


def compact(input_rez: Path, output_rez: Path, lithrez: Path) -> None:
    for path, label in (
        (input_rez, "input REZ"),
        (lithrez, "LithRez.exe"),
    ):
        if not path.is_file():
            raise FileNotFoundError(f"{label} not found: {path}")

    temp_base = Path(tempfile.gettempdir()) / "nolf_compact_rez"
    temp_base.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="compact_", dir=temp_base) as work_name:
        work = Path(work_name)
        staged_input = work / "input.rez"
        staged_output = work / "output.rez"
        before = work / "before"
        after = work / "after"
        before.mkdir()
        after.mkdir()

        shutil.copy2(input_rez, staged_input)
        run_lithrez(lithrez, "x", str(staged_input), str(before))
        expected = resource_hashes(before)
        if not expected:
            raise RuntimeError("input REZ contains no active resources")

        run_lithrez(lithrez, "c", str(staged_output), str(before))
        if not staged_output.is_file() or staged_output.stat().st_size == 0:
            raise RuntimeError("LithRez did not create a valid output archive")

        run_lithrez(lithrez, "x", str(staged_output), str(after))
        actual = resource_hashes(after)
        if actual != expected:
            raise RuntimeError("resource hashes changed during REZ compaction")

        output_rez.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(staged_output, output_rez)

    print(
        f"compacted {len(expected)} resources: "
        f"{input_rez.stat().st_size} -> {output_rez.stat().st_size} bytes"
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_rez", type=Path)
    parser.add_argument("output_rez", type=Path)
    parser.add_argument("--lithrez", required=True, type=Path)
    args = parser.parse_args()
    compact(
        args.input_rez.resolve(),
        args.output_rez.resolve(),
        args.lithrez.resolve(),
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
