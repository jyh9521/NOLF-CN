#!/usr/bin/env python3
"""Extract and patch LayoutNew.TXT from a locally installed Modernizer REZ.

The public source tree does not redistribute Modernizer's complete layout
resource.  This tool reads it from the user's legal local installation and
changes only the candidate-list bottom edge in the three outfitting folders.
"""

from __future__ import annotations

import argparse
import re
import shutil
import tempfile
from pathlib import Path

from merge_layout_rez import run_lithrez


FOLDERS = ("FolderWeapons", "FolderGadgets", "FolderMods")


def patch_layout(text: str) -> str:
    for folder in FOLDERS:
        section_pattern = re.compile(
            rf"(?ms)(^\[{re.escape(folder)}\][^\r\n]*\r?\n)(.*?)(?=^\[|\Z)"
        )
        match = section_pattern.search(text)
        if not match:
            raise ValueError(f"layout section not found: [{folder}]")

        body = match.group(2)
        patched_body, count = re.subn(
            r"(?m)^(ListRect\s*=\s*\(60,175,280,)\d+(\)\s*)$",
            r"\g<1>420\2",
            body,
            count=1,
        )
        if count != 1:
            raise ValueError(f"expected ListRect not found in [{folder}]")
        text = text[: match.start(2)] + patched_body + text[match.end(2) :]
    return text


def build(modernizer_rez: Path, output_layout: Path, lithrez: Path) -> None:
    if not modernizer_rez.is_file():
        raise FileNotFoundError(f"Modernizer REZ not found: {modernizer_rez}")
    if not lithrez.is_file():
        raise FileNotFoundError(f"LithRez.exe not found: {lithrez}")

    temp_base = Path(tempfile.gettempdir()) / "nolf_layout_rez"
    temp_base.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="source_", dir=temp_base) as work_name:
        work = Path(work_name)
        staged_rez = work / "modernizer.rez"
        extracted = work / "root"
        extracted.mkdir()

        shutil.copy2(modernizer_rez, staged_rez)
        run_lithrez(lithrez, "x", str(staged_rez), str(extracted))
        source_layout = extracted / "Attributes" / "LayoutNew.TXT"
        if not source_layout.is_file():
            raise FileNotFoundError(
                "Attributes/LayoutNew.TXT was not found in Modernizer REZ"
            )

        original = source_layout.read_text(encoding="latin-1")
        patched = patch_layout(original)
        output_layout.parent.mkdir(parents=True, exist_ok=True)
        output_layout.write_text(patched, encoding="latin-1", newline="")

    print(f"created localized equipment layout: {output_layout.name}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("modernizer_rez", type=Path)
    parser.add_argument("output_layout", type=Path)
    parser.add_argument("--lithrez", required=True, type=Path)
    args = parser.parse_args()
    build(
        args.modernizer_rez.resolve(),
        args.output_layout.resolve(),
        args.lithrez.resolve(),
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
