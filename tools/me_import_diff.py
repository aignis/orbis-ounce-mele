#!/usr/bin/env python3
"""Read-only comparison of imported ME1/ME2 PS4 SELF dynamic metadata."""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from collections import Counter
from dataclasses import dataclass
from pathlib import Path

ELF = b"\x7fELF"
PT_DYNAMIC = 2
PT_LOAD = 1
DT_NEEDED = 1
DT_SCE_IMPORT_LIB = 0x61000015
DT_SCE_STRTAB = 0x61000035
DT_SCE_SYMTAB = 0x61000039
DT_SCE_SYMTABSZ = 0x6100003F
NID_ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-"

# Reuse the repository's validated SELF block and mapped-table resolver.
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "orbis-ounce" / "tools"))
from ps4elf import PS4Executable  # noqa: E402


@dataclass(frozen=True)
class Image:
    path: Path
    sha256: str
    needed: frozenset[str]
    imports: frozenset[tuple[str, str]]


def _cstring(data: bytes, offset: int) -> str:
    if offset < 0 or offset >= len(data):
        return ""
    end = data.find(b"\0", offset)
    if end < 0:
        return ""
    return data[offset:end].decode("ascii", "strict")


def parse_image(path: Path) -> Image:
    data = path.read_bytes()
    elf_off = data.find(ELF)
    if elf_off != 0x160:
        raise ValueError(f"{path}: expected embedded ELF at 0x160, found 0x{elf_off:x}")
    elf = data[elf_off:]
    if len(elf) < 64 or elf[4:6] != b"\x02\x01":
        raise ValueError(f"{path}: expected little-endian ELF64")
    phoff = struct.unpack_from("<Q", elf, 32)[0]
    phnum = struct.unpack_from("<H", elf, 56)[0]
    if phnum <= 8 or struct.unpack_from("<I", elf, phoff + 8 * 56)[0] != 0x61000000:
        raise ValueError(f"{path}: expected PT_SCE_DYNLIBDATA at program header 8")
    for i in range(10):
        flags = struct.unpack_from("<Q", data, 32 + i * 32)[0]
        if ((flags >> 20) & 0xFFF) == 8:
            break
    else:
        raise ValueError(f"{path}: PT_SCE_DYNLIBDATA has no SELF container mapping")

    reader = PS4Executable(path)
    if not reader._symtab or not reader._strtab:
        raise ValueError(f"{path}: dynamic symbol/string tables could not be resolved")
    strtab, symtab, symsz = reader._strtab, reader._symtab, reader._symsz
    if symsz % 24 or symtab + symsz > len(data):
        raise ValueError(f"{path}: invalid dynamic symbol table bounds")
    tags = reader._dyn_tags()
    needed = frozenset(_cstring(data, strtab + off) for off in tags.get("NEEDED", []))
    lib_by_id: dict[int, str] = {}
    for value in tags.get("SCE_IMPORT_LIB", []):
        lib_id = (value >> 48) & 0xFFFF
        name_off = value & 0xFFFFFFFF
        lib_by_id[lib_id] = _cstring(data, strtab + name_off).removesuffix(".prx")

    imports: set[tuple[str, str]] = set()
    for off in range(symtab, symtab + symsz, 24):
        name_off, _info, _other, shndx, _value, _size = struct.unpack_from("<IBBHQQ", data, off)
        if shndx != 0 or not name_off:
            continue
        name = _cstring(data, strtab + name_off)
        pieces = name.split("#")
        if len(pieces) < 2 or len(pieces[0]) != 11:
            continue
        if len(pieces[1]) != 1 or pieces[1] not in NID_ALPHABET:
            continue
        lib_id = NID_ALPHABET.index(pieces[1])
        lib_name = lib_by_id.get(lib_id, f"libid:{lib_id}")
        imports.add((pieces[0], lib_name))
    return Image(path, hashlib.sha256(data).hexdigest(), needed, frozenset(imports))


def compare(me1: Image, me2: Image) -> dict:
    common = me1.imports & me2.imports
    me1_only = me1.imports - me2.imports
    me2_only = me2.imports - me1.imports
    by_lib = Counter(lib for _nid, lib in me2_only)
    return {
        "me1": {"path": str(me1.path), "sha256": me1.sha256, "needed_count": len(me1.needed), "import_count": len(me1.imports)},
        "me2": {"path": str(me2.path), "sha256": me2.sha256, "needed_count": len(me2.needed), "import_count": len(me2.imports)},
        "needed_equal": me1.needed == me2.needed,
        "needed_me1_only": sorted(me1.needed - me2.needed),
        "needed_me2_only": sorted(me2.needed - me1.needed),
        "common_import_count": len(common),
        "me1_only_import_count": len(me1_only),
        "me2_only_import_count": len(me2_only),
        "me2_only_by_library": dict(sorted(by_lib.items())),
        "me2_only_imports": [{"nid": nid, "library": lib} for nid, lib in sorted(me2_only)],
    }


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("me1", type=Path)
    ap.add_argument("me2", type=Path)
    ap.add_argument("--json", type=Path, help="write machine-readable report")
    args = ap.parse_args(argv)
    result = compare(parse_image(args.me1), parse_image(args.me2))
    rendered = json.dumps(result, indent=2, ensure_ascii=False)
    print(rendered)
    if args.json:
        args.json.write_text(rendered + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
