#!/usr/bin/env python3
"""Build a standalone Attributes/LayoutNew.TXT LithTech REZ overlay."""

from __future__ import annotations

import argparse
import shutil
import tempfile
from pathlib import Path

from merge_layout_rez import run_lithrez


def build(layout: Path, output_rez: Path, lithrez: Path) -> None:
    for path, label in (
        (layout, "LayoutNew.TXT"),
        (lithrez, "LithRez.exe"),
    ):
        if not path.is_file():
            raise FileNotFoundError(f"{label} not found: {path}")

    temp_base = Path(tempfile.gettempdir()) / "nolf_layout_rez"
    temp_base.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="overlay_", dir=temp_base) as work_name:
        work = Path(work_name)
        root = work / "root"
        attributes = root / "Attributes"
        staged_output = work / "layout.rez"
        attributes.mkdir(parents=True)
        shutil.copy2(layout, attributes / "LayoutNew.TXT")

        run_lithrez(lithrez, "c", str(staged_output), str(root))
        if not staged_output.is_file() or staged_output.stat().st_size == 0:
            raise RuntimeError("LithRez did not create a valid overlay archive")

        output_rez.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(staged_output, output_rez)

    print(f"created 1080p layout overlay: {output_rez.name}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("layout_txt", type=Path)
    parser.add_argument("output_rez", type=Path)
    parser.add_argument("--lithrez", required=True, type=Path)
    args = parser.parse_args()
    build(
        args.layout_txt.resolve(),
        args.output_rez.resolve(),
        args.lithrez.resolve(),
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
