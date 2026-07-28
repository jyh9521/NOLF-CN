#!/usr/bin/env python3
"""Merge Attributes/LayoutNew.TXT into a LithTech REZ archive.

LithRez 1.00 cannot reliably open paths containing non-ASCII characters.
This wrapper stages both the input archive and output tree under an ASCII-only
temporary directory, runs LithRez there, and copies the completed archive to
the requested destination only after both commands succeed.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import tempfile
from pathlib import Path


def run_lithrez(lithrez: Path, *args: str) -> None:
    result = subprocess.run(
        [str(lithrez), *args],
        check=False,
        text=True,
        encoding="mbcs",
        errors="replace",
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    if result.stdout:
        print(result.stdout, end="")
    if result.returncode:
        raise RuntimeError(
            f"LithRez failed with exit code {result.returncode}: {' '.join(args)}"
        )


def merge(input_rez: Path, layout: Path, output_rez: Path, lithrez: Path) -> None:
    for path, label in (
        (input_rez, "input REZ"),
        (layout, "LayoutNew.TXT"),
        (lithrez, "LithRez.exe"),
    ):
        if not path.is_file():
            raise FileNotFoundError(f"{label} not found: {path}")

    temp_base = Path(tempfile.gettempdir()) / "nolf_layout_rez"
    temp_base.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="merge_", dir=temp_base) as work_name:
        work = Path(work_name)
        staged_input = work / "input.rez"
        staged_output = work / "output.rez"
        extracted = work / "root"
        extracted.mkdir()

        shutil.copy2(input_rez, staged_input)
        run_lithrez(lithrez, "x", str(staged_input), str(extracted))

        attributes = extracted / "Attributes"
        attributes.mkdir(parents=True, exist_ok=True)
        shutil.copy2(layout, attributes / "LayoutNew.TXT")

        run_lithrez(lithrez, "c", str(staged_output), str(extracted))
        if not staged_output.is_file() or staged_output.stat().st_size == 0:
            raise RuntimeError("LithRez did not create a valid output archive")

        output_rez.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(staged_output, output_rez)

    # Keep the status line ASCII-safe for legacy Japanese/Chinese Windows
    # console code pages; the full Unicode destination was already supplied
    # by the caller and does not need to be echoed here.
    print(f"merged Attributes/LayoutNew.TXT into {output_rez.name}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input_rez", type=Path)
    parser.add_argument("layout_txt", type=Path)
    parser.add_argument("output_rez", type=Path)
    parser.add_argument("--lithrez", required=True, type=Path)
    args = parser.parse_args()
    merge(
        args.input_rez.resolve(),
        args.layout_txt.resolve(),
        args.output_rez.resolve(),
        args.lithrez.resolve(),
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
