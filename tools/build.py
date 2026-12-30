#!/usr/bin/env python3
"""Build the complete Chinese package.

  python tools/build.py --modernizer <source tree> --runtime <Modernizer release> --game <game> [--install]

--modernizer  checkout of haekb/nolf1-modernizer with patches/modernizer.patch applied
--runtime     unpacked Modernizer release (Custom/MODERNIZER.REZ, D3DIM700.DLL, SDL2.dll) that
              also holds dinput.dll from dinputto8
--game        game folder with the original images. With the X4 texture pack in its Custom folder the
              images for the pack are made too.
--images      folder to keep the redrawn images in. They are only made again when their recipe,
              fonts or tool are newer.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import rez  # noqa: E402
from images import HD, fit_worlds  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
LAUNCHER = "无人永生.exe"
RUNTIME = ("D3DIM700.DLL", "SDL2.dll", "dinput.dll")


def visual_studio() -> Path:
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    found = subprocess.run([vswhere, "-products", "*", "-latest", "-requires",
                            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                           capture_output=True, text=True, check=True).stdout.strip()
    if not found:
        raise RuntimeError("Visual Studio Build Tools with the C++ tools were not found")
    return Path(found)


def run(command: str, folder: Path) -> None:
    result = subprocess.run(f'"{visual_studio()}\\VC\\Auxiliary\\Build\\vcvars32.bat" >nul 2>nul && {command}',
                            cwd=folder, shell=True, env=dict(os.environ, VSLANG="1033"))
    if result.returncode:
        raise RuntimeError(f"command failed: {command}")


def build_game(tree: Path, toolset: str) -> None:
    for project, config in ((r"LT2\lithshared\butemgr\ButeMgr", "Release"),
                            (r"LT2\lithshared\cryptmgr\cryptmgr", "Release"),
                            (r"LT2\lithshared\mfcstub\MFCStub60", "Release"),
                            (r"NOLF\ClientShellDLL\ClientShellDLL", "Final Release"),
                            (r"NOLF\ObjectDLL\Object", "Final Release")):
        run(f'msbuild "{tree}\\{project}.vcxproj" "/p:Configuration={config}" /p:Platform=Win32 '
            f'/p:PlatformToolset={toolset} "/p:SolutionDir={tree}\\NOLF\\\\" /m /nologo /v:q /clp:ErrorsOnly', tree)


def copy_icon(program: Path, icon: Path) -> None:
    """Write the first icon of a program as an .ico file, so the launcher can look like the game."""
    import ctypes
    import struct
    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.LoadLibraryExW.restype = kernel.FindResourceW.restype = kernel.LoadResource.restype = ctypes.c_void_p
    kernel.LockResource.restype = ctypes.c_void_p
    kernel.FindResourceW.argtypes = [ctypes.c_void_p] * 3
    kernel.LoadResource.argtypes = kernel.SizeofResource.argtypes = [ctypes.c_void_p] * 2
    kernel.LockResource.argtypes = kernel.FreeLibrary.argtypes = [ctypes.c_void_p]
    kernel.EnumResourceNamesW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p]
    module = kernel.LoadLibraryExW(str(program), None, 2)  # as data
    if not module:
        raise RuntimeError(f"cannot open {program}")

    def read(kind: int, name: int) -> bytes:
        found = kernel.FindResourceW(module, name, kind)
        if not found:
            raise RuntimeError(f"{program} has no icon")
        return ctypes.string_at(kernel.LockResource(kernel.LoadResource(module, found)), kernel.SizeofResource(module, found))

    try:
        groups = []
        callback = ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)(
            lambda _module, _kind, name, _param: groups.append(name) or 1)
        kernel.EnumResourceNamesW(module, 14, callback, None)
        group = read(14, min(groups)) if groups else b""
        if len(group) < 6:
            raise RuntimeError(f"{program} has no icon")
        count = struct.unpack_from("<H", group, 4)[0]
        entries = [struct.unpack_from("<12sH", group, 6 + 14 * index) for index in range(count)]
        pictures = [read(3, number) for _, number in entries]
    finally:
        kernel.FreeLibrary(module)
    offset, head = 6 + 16 * count, bytearray(group[:6])
    for (entry, _), picture in zip(entries, pictures):
        head += entry + struct.pack("<I", offset)
        offset += len(picture)
    icon.write_bytes(bytes(head) + b"".join(pictures))


def make_images(game: Path, modernizer: Path, folder: Path, model: Path) -> list[Path]:
    """Redraw the images with text; returns the standard set and, with the texture pack, its own set."""
    source = [ROOT / "tools/images.py", ROOT / "translations/images.txt", *(ROOT / "assets/image-fonts").glob("*.ttf")]
    newest = max(path.stat().st_mtime for path in source)
    sets = []
    for name, options in (("standard", ["--also", modernizer]), ("hd", ["--hd"])):
        if name == "hd" and not all((game / "Custom" / pack).is_file() for pack in HD):
            print("no X4 texture pack: NOLF_CN_HD.REZ is not built")
            continue
        output, done = folder / name, folder / f"{name}.done"
        if not done.exists() or done.stat().st_mtime < newest:
            shutil.rmtree(output, ignore_errors=True)
            subprocess.run([sys.executable, ROOT / "tools/images.py", "--game", game, "--output", output, "--model", model, *options], check=True)
            done.touch()
        sets.append(output)
    return sets


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--modernizer", type=Path, required=True)
    parser.add_argument("--runtime", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--images", type=Path, default=ROOT / "build/images")
    parser.add_argument("--model", type=Path, default=ROOT / "build/models/lama_fp32.onnx", help="LaMa model used to redraw part of the images")
    parser.add_argument("--install", action="store_true", help="copy the package to the game folder")
    parser.add_argument("--toolset", default="v143")
    parser.add_argument("--skip-client", action="store_true", help="use the game DLLs that are already built")
    args = parser.parse_args()
    tree, runtime, output = args.modernizer.resolve(), args.runtime.resolve(), args.output.resolve()
    package = output / "NOLF_CN"
    optional = output.with_name(output.name + "-hd") / "Custom"
    package.mkdir(parents=True, exist_ok=True)

    if not (args.game / "NOLF.REZ").exists():
        raise RuntimeError(f"{args.game} is not a NOLF folder")
    images = make_images(args.game.resolve(), runtime / "Custom/MODERNIZER.REZ", args.images.resolve(), args.model.resolve())

    if not args.skip_client:
        build_game(tree, args.toolset)

    modernizer = runtime / "Custom/MODERNIZER.REZ"
    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        content = work / "rez"
        fonts = content / "INTERFACE/FONTS"
        fonts.mkdir(parents=True)
        for font in (ROOT / "assets/fonts").glob("*.TTF"):
            shutil.copyfile(font, fonts / font.name)
        shutil.copyfile(tree / "NOLF/ClientShellDLL/Final_Release/CShell.dll", content / "CSHELL.DLL")
        shutil.copyfile(tree / "NOLF/ObjectDLL/Final_Release/Object.lto", content / "OBJECT.LTO")
        (content / "ATTRIBUTES").mkdir()
        shutil.copyfile(ROOT / "translations/JUKEBOX.TXT", content / "ATTRIBUTES/JUKEBOX.TXT")
        if rez.extract(modernizer, "CRES.DLL", work) != 1:
            raise RuntimeError(f"CRES.DLL not found in {modernizer}")
        subprocess.run([sys.executable, ROOT / "tools/cres_strings.py", "import", work / "CRES.DLL",
                        ROOT / "translations/NOLF_en_zh.tsv", content / "CRES.DLL"], check=True)
        shutil.copytree(images[0], content, dirs_exist_ok=True)
        # The images on level surfaces must have the size the levels were made for: the original size
        # for the game itself, twice that for the X2 pack. The launcher picks one of the two.
        double, single = work / "tex2", work / "tex"
        double.mkdir()
        shutil.move(content / "TEX", double / "TEX")
        print(f"{fit_worlds(args.game.resolve(), [modernizer], double, single)} level images")
        rez.create(single, package / "NOLF_CN_TEX.REZ")
        rez.create(double, package / "NOLF_CN_TEX2.REZ")
        rez.create(content, package / "NOLF_CN.REZ")
        (package / "NOLF_CN_HD.REZ").unlink(missing_ok=True)  # where it was before it became optional
        if len(images) > 1:
            optional.mkdir(parents=True, exist_ok=True)
            rez.create(images[1], optional / "NOLF_CN_HD.REZ")

        copy_icon(args.game / "lithtech.exe", work / "game.ico")
        run(f'rc /nologo /i "{work}" /fo "{work}\\launcher.res" launcher.rc && '
            f'cl /nologo /utf-8 /std:c++17 /W4 /EHsc /O2 /MT /DUNICODE /Fo"{work}\\\\" /Fe"{output}\\{LAUNCHER}" '
            f'launcher.cpp "{work}\\launcher.res" /link /SUBSYSTEM:WINDOWS', ROOT / "src")

    shutil.copyfile(modernizer, package / "MODERNIZER.REZ")
    for name in RUNTIME:
        shutil.copyfile(runtime / name, package / name)
    (output / "无人永生中文版.exe").unlink(missing_ok=True)
    shutil.copyfile(ROOT / "docs/安装说明.txt", output / "无人永生中文版说明.txt")
    shutil.copytree(ROOT / "licenses", package / "licenses", dirs_exist_ok=True)

    if args.install:
        shutil.copytree(output, args.game, dirs_exist_ok=True)
        (args.game / "NOLF_CN/NOLF_CN_HD.REZ").unlink(missing_ok=True)
        if len(images) > 1:
            shutil.copyfile(optional / "NOLF_CN_HD.REZ", args.game / "Custom/NOLF_CN_HD.REZ")
        (args.game / "无人永生中文版.exe").unlink(missing_ok=True)  # the name before 2.0 was released
        # The launcher makes a new copy of the engine on the next start
        (args.game / "NOLF_CN/lithtech.exe").unlink(missing_ok=True)
        print(f"installed to {args.game}")
    print(f"package: {output}")
    if len(images) > 1:
        print(f"optional images for the texture pack: {optional}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)
