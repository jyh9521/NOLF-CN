#!/usr/bin/env python3
"""Build the game fonts and the fonts for the images from their upstream OFL sources.

  python tools/build_fonts.py <upstream fonts> assets/fonts
  python tools/build_fonts.py <upstream fonts> assets/image-fonts --images

Each game font is instanced at a fixed weight and reduced to GB 2312, the characters used by the
translation and the Latin ranges. The image fonts are reduced to the characters in
translations/images.txt. All are renamed (OFL reserved font names).
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

sys.path.insert(0, str(Path(__file__).parent))
from cres_strings import read_pairs_tsv  # noqa: E402
from images import read_recipe  # noqa: E402

# output name: (source file, weight, family name)
FONTS = {
    "SANSBOLD": ("NotoSansSC-VF.ttf", 700, "NOLF CN Sans Bold"),
    "SANSBLACK": ("NotoSansSC-VF.ttf", 900, "NOLF CN Sans Black"),
    "SERIFBLACK": ("NotoSerifSC-VF.ttf", 900, "NOLF CN Serif Black"),
    "TITLE": ("ZCOOLQingKeHuangYou-Regular.ttf", None, "NOLF CN Title"),
}


# file name in assets/image-fonts: upstream file
IMAGE_FONTS = {
    "SANS.ttf": "NotoSansSC-VF.ttf",
    "SERIF.ttf": "NotoSerifSC-VF.ttf",
    "GROOVY.ttf": "ZCOOLQingKeHuangYou-Regular.ttf",
    "FUN.ttf": "ZCOOLKuaiLe-Regular.ttf",
    "DECO.ttf": "ZCOOLXiaoWei-Regular.ttf",
    "BRUSH.ttf": "MaShanZheng-Regular.ttf",
    "HAND.ttf": "ZhiMangXing-Regular.ttf",
    "PEN.ttf": "LongCang-Regular.ttf",
    "MARKER.ttf": "LXGWMarkerGothic-Regular.ttf",
    "SLANT.ttf": "SmileySans-Oblique.ttf",
}


def characters(tsv: Path) -> set[int]:
    chars = set(range(0x20, 0x17F)) | set(range(0x2010, 0x2027)) | set(range(0xFF01, 0xFF5F))
    for high in range(0xA1, 0xF8):
        for low in range(0xA1, 0xFF):
            try:
                chars.add(ord(bytes((high, low)).decode("gb2312")))
            except UnicodeDecodeError:
                pass
    for entry in read_pairs_tsv(tsv):
        chars.update(map(ord, entry["chinese"]))
    return {c for c in chars if c >= 0x20}


def build(source: Path, weight: int | None, family: str, chars: set[int], output: Path) -> None:
    font = TTFont(source)
    if weight:
        font = instancer.instantiateVariableFont(font, {"wght": weight})
    options = subset.Options()
    options.layout_features = [] if weight else ["kern"]
    options.hinting = False
    options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
    options.name_languages = [0x409]
    options.notdef_outline = True
    worker = subset.Subsetter(options)
    worker.populate(unicodes=chars)
    worker.subset(font)
    names = font["name"]
    names.names = [n for n in names.names if n.platformID == 3 and n.langID == 0x409 and n.nameID in (0, 13, 14)]
    for name_id, text in ((1, family), (2, "Regular"), (3, family), (4, family), (5, "Version 1.0"),
                          (6, family.replace(" ", ""))):
        names.setName(text, name_id, 3, 1, 0x409)
    font["OS/2"].usWeightClass = 400
    font["OS/2"].fsSelection = 0x40
    font["head"].macStyle = 0
    font.save(output)
    missing = chars - set(font.getBestCmap())
    print(f"{output.name}: {output.stat().st_size} bytes, {len(missing)} requested characters not in the source")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sources", type=Path, help="folder with the upstream fonts")
    parser.add_argument("output", type=Path)
    parser.add_argument("--only", choices=FONTS)
    parser.add_argument("--images", action="store_true", help="build the fonts for the images")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    args.output.mkdir(parents=True, exist_ok=True)
    if args.images:
        chars = set(map(ord, "国警圈")) | set(range(0x20, 0x7F))  # these three give the height of a line
        for regions in read_recipe(root / "translations/images.txt").values():
            chars.update(ord(c) for region in regions for c in region["text"])
        for name, source in IMAGE_FONTS.items():
            build(args.sources / source, None, f"NOLF CN Image {name[:-4].title()}", chars, args.output / name)
        return 0
    chars = characters(root / "translations" / "NOLF_en_zh.tsv")
    for name, (source, weight, family) in FONTS.items():
        if args.only in (None, name):
            build(args.sources / source, weight, family, chars, args.output / f"{name}.TTF")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
