#!/usr/bin/env python3
"""Build the complete Chinese package.

  python tools/build.py --modernizer <source tree> --runtime <Modernizer release> [--install <game>]

--modernizer  checkout of haekb/nolf1-modernizer with patches/modernizer.patch applied
--runtime     unpacked Modernizer release (Custom/MODERNIZER.REZ, D3DIM700.DLL, SDL2.dll) that
              also holds dinput.dll from dinputto8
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

ROOT = Path(__file__).resolve().parent.parent
LAUNCHER = "无人永生中文版.exe"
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


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--modernizer", type=Path, required=True)
    parser.add_argument("--runtime", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    parser.add_argument("--install", type=Path, help="game folder to copy the package to")
    parser.add_argument("--toolset", default="v143")
    parser.add_argument("--skip-client", action="store_true", help="use the game DLLs that are already built")
    args = parser.parse_args()
    tree, runtime, output = args.modernizer.resolve(), args.runtime.resolve(), args.output.resolve()
    package = output / "NOLF_CN"
    package.mkdir(parents=True, exist_ok=True)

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
        rez.create(content, package / "NOLF_CN.REZ")

        run(f'rc /nologo /fo "{work}\\launcher.res" launcher.rc && '
            f'cl /nologo /utf-8 /std:c++17 /W4 /EHsc /O2 /MT /DUNICODE /Fo"{work}\\\\" /Fe"{output}\\{LAUNCHER}" '
            f'launcher.cpp "{work}\\launcher.res" /link /SUBSYSTEM:WINDOWS', ROOT / "src")

    shutil.copyfile(modernizer, package / "MODERNIZER.REZ")
    for name in RUNTIME:
        shutil.copyfile(runtime / name, package / name)
    shutil.copyfile(ROOT / "docs/安装说明.txt", output / "无人永生中文版说明.txt")
    shutil.copytree(ROOT / "licenses", package / "licenses", dirs_exist_ok=True)

    if args.install:
        if not (args.install / "NOLF.REZ").exists():
            raise RuntimeError(f"{args.install} is not a NOLF folder")
        shutil.copytree(output, args.install, dirs_exist_ok=True)
        # The launcher makes a new copy of the engine on the next start
        (args.install / "NOLF_CN/lithtech.exe").unlink(missing_ok=True)
        print(f"installed to {args.install}")
    print(f"package: {output}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(1)
