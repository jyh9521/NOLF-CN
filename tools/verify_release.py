#!/usr/bin/env python3
"""发布前核验:检查发布包里那些"改了不报错、坏了很难查"的东西。

用法(在 _CN_build_tools 下):
    python src\\verify_release.py

只读,不修改任何文件。任何一项 FAIL 都不应该发布。
"""

from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path


IMAGE_FILE_LARGE_ADDRESS_AWARE = 0x0020
IMAGE_FILE_MACHINE_I386 = 0x014C

ok_count = 0
fail_count = 0
warn_count = 0


def result(status: str, label: str, detail: str = "") -> None:
    global ok_count, fail_count, warn_count
    if status == "OK":
        ok_count += 1
    elif status == "FAIL":
        fail_count += 1
    else:
        warn_count += 1
    line = f"  [{status:<4}] {label}"
    if detail:
        line += f"\n         {detail}"
    print(line)


def pe_flags(path: Path):
    data = path.read_bytes()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        return None
    machine = struct.unpack_from("<H", data, pe + 4)[0]
    chars = struct.unpack_from("<H", data, pe + 4 + 18)[0]
    return machine, chars, len(data)


def check_laa(pkg: Path) -> None:
    """LAA 是这个项目最容易悄悄丢失的东西。

    它是 PE 头里的一个位。任何一次替换 lithtech.exe(换 Modernizer 版本、
    从别处拷一份覆盖)都会让它回到默认关闭,而且不会有任何提示。
    症状是加载 4x 高清材质包时内存不足或莫名崩溃 —— 很难联想到这里。
    """
    exe = pkg / "lithtech.exe"
    if not exe.is_file():
        result("FAIL", "lithtech.exe 不存在")
        return
    info = pe_flags(exe)
    if info is None:
        result("FAIL", "lithtech.exe 不是有效的 PE 文件")
        return
    machine, chars, size = info
    if machine != IMAGE_FILE_MACHINE_I386:
        result("WARN", "lithtech.exe 不是 32 位", f"machine=0x{machine:04x},LAA 对它没有意义")
        return
    if chars & IMAGE_FILE_LARGE_ADDRESS_AWARE:
        result("OK", "lithtech.exe 已开启 LAA(4GB 地址空间)", f"{size} 字节")
    else:
        result("FAIL", "lithtech.exe 未开启 LAA",
               "装 4x 高清材质包时很可能内存不足。\n"
               "         修复:python tools\\set_large_address_aware.py <lithtech.exe>")


def check_cshell(pkg: Path) -> None:
    """CShell 里必须带上这轮加的两个 cvar,否则说明装的是旧版或上游原版。"""
    dll = pkg / "NOLF_CN" / "CSHELL_MODERNIZER_ORIG.DLL"
    if not dll.is_file():
        result("FAIL", "CSHELL_MODERNIZER_ORIG.DLL 不存在")
        return
    blob = dll.read_bytes()
    missing = [name for name in (b"FontScale", b"MenuRowScale") if name not in blob]
    if missing:
        result("FAIL", "CShell 不是修复版",
               "缺少 " + "、".join(m.decode() for m in missing) +
               ";装成了上游原版或旧构建,性能与排版修复都不在里面")
    else:
        result("OK", "CShell 是修复版", f"{len(blob)} 字节")


def check_launchers(pkg: Path) -> None:
    names = [
        "NOLF Chinese - 1080p Windowed Fullscreen Auto HD.exe",
        "NOLF Chinese - Native Resolution Windowed Fullscreen Auto HD.exe",
    ]
    for name in names:
        p = pkg / name
        if p.is_file():
            result("OK", f"启动器存在:{name.split(' - ')[1][:28]}", f"{p.stat().st_size} 字节")
        else:
            result("FAIL", f"启动器缺失:{name}")


def cres_from_rez(rez: Path) -> bytes | None:
    data = rez.read_bytes()
    index = data.rfind(b"CRES\0")
    if index < 24:
        return None
    for back in (24, 20, 16):
        pos, size = struct.unpack_from("<II", data, index - back)
        if 0 < pos < len(data) and 0 < size <= len(data) - pos and data[pos:pos + 2] == b"MZ":
            return data[pos:pos + size]
    return None


def pe_strings(blob: bytes) -> dict[int, str]:
    pe = struct.unpack_from("<I", blob, 0x3C)[0]
    opt = pe + 24
    rva, _ = struct.unpack_from("<II", blob, opt + 96 + 16)
    nsec = struct.unpack_from("<H", blob, pe + 6)[0]
    sec0 = opt + struct.unpack_from("<H", blob, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", blob, sec0 + i * 40 + 8) for i in range(nsec)]

    def offset(r: int):
        for vsize, vaddr, _rsize, raddr in sections:
            if vaddr <= r < vaddr + max(vsize, 1):
                return raddr + (r - vaddr)
        return None

    base = offset(rva)
    out: dict[int, str] = {}

    def walk(node: int, depth: int, type_id=None, block_id=None) -> None:
        named, ident = struct.unpack_from("<HH", blob, node + 12)
        for i in range(named + ident):
            name, data_off = struct.unpack_from("<II", blob, node + 16 + i * 8)
            t = type_id if depth else (name & 0x7FFFFFFF)
            b = block_id if depth != 1 else (name & 0x7FFFFFFF)
            if data_off & 0x80000000:
                walk(base + (data_off & 0x7FFFFFFF), depth + 1, t, b)
            elif t == 6:
                drva, dsize = struct.unpack_from("<II", blob, base + data_off)
                p = offset(drva)
                end = p + dsize
                idx = 0
                while p < end - 1:
                    length = struct.unpack_from("<H", blob, p)[0]
                    p += 2
                    if length:
                        out[(b - 1) * 16 + idx] = blob[p:p + length * 2].decode("utf-16-le", "replace")
                    p += length * 2
                    idx += 1

    walk(base, 0)
    return out


def check_translation(pkg: Path, tsv: Path) -> None:
    """发布包里的译文必须和译文源一致。

    这一条是有来历的:打包工具读取的是它自己所在目录(游戏根目录)的 TSV,
    和源码树那份天然分叉。曾经出现过发布包与源码树同时停留在旧译文、
    而实际修改只存在于游戏目录的情况 —— 两边一致地错,自查很难发现。
    """
    rez = pkg / "Custom" / "NOLF_CN_GDI.REZ"
    if not rez.is_file():
        result("FAIL", "NOLF_CN_GDI.REZ 不存在")
        return
    blob = cres_from_rez(rez)
    if blob is None:
        result("FAIL", "在 REZ 里找不到 CRES")
        return
    packed = pe_strings(blob)

    if not tsv.is_file():
        result("WARN", "找不到译文源,跳过比对", str(tsv))
        return
    import csv
    with tsv.open(encoding="utf-8-sig", newline="") as handle:
        lines = [line for line in handle if not line.startswith("#")]
    rows = {int(r["id"]): r["chinese"] for r in csv.DictReader(lines, delimiter="\t")}

    def unescape(s: str) -> str:
        return s.replace("\\\\", "\x00").replace("\\n", "\n").replace("\\t", "\t").replace("\x00", "\\")

    diff = [k for k in rows if k in packed and unescape(rows[k]) != packed[k]]
    if diff:
        sample = ", ".join(str(k) for k in sorted(diff)[:6])
        result("FAIL", f"发布包译文与译文源不一致({len(diff)} 条)",
               f"例:id {sample}\n         发布包里的是旧译文,或者译文源没有回填")
    else:
        result("OK", f"发布包译文与译文源一致", f"比对 {len(rows)} 条")


def check_strays(pkg: Path) -> None:
    """打包工具留下的 .base、以及调试残留,不应该发出去。"""
    strays = [p for p in pkg.rglob("*") if p.is_file() and
              (p.suffix.lower() in {".base", ".log", ".pdb", ".obj", ".tmp"} or
               p.name.lower().endswith(".rez.base"))]
    if strays:
        listing = "\n         ".join(str(p.relative_to(pkg)) for p in strays[:8])
        result("WARN", f"发布包里有 {len(strays)} 个多余文件", listing)
    else:
        result("OK", "没有多余的中间文件")


def main() -> int:
    here = Path(__file__).resolve().parent.parent
    candidates = sorted(here.parent.glob("NOLF_CN_*Modernizer_20260722"))
    if not candidates:
        print("找不到发布包目录")
        return 2
    pkg = candidates[0]
    tsv = (here.parent / "无人永生_简体中文_工程备份与归档" / "工程源码与既有归档" /
           "NOLF_CN_Source_Backup" / "translations" / "NOLF_en_zh.tsv")

    print(f"发布包:{pkg}\n")
    check_laa(pkg)
    check_cshell(pkg)
    check_launchers(pkg)
    check_translation(pkg, tsv)
    check_strays(pkg)

    print(f"\n通过 {ok_count}  警告 {warn_count}  失败 {fail_count}")
    if fail_count:
        print("\n有 FAIL 项,不要发布。")
        return 1
    if warn_count:
        print("\n有警告项,确认无误后再发布。")
    else:
        print("\n全部通过。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
