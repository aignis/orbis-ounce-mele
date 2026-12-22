#!/usr/bin/env python3
"""Minimal UE3 package reader, enough to reach cooked shader code.

Mass Effect (PS4) cooks into UE3 packages: magic 0x9E2A83C1, version 684, licensee 171.
`BioGame/CookedOrbis/RefShaderCache-Orbis.xxx` holds the PS4 (Orbis) shader cache: a single
export whose serialized data contains the cooked shader blobs.

This tool parses the header, name table, import and export tables and can
  * list exports / imports,
  * dump one export's serialized bytes,
  * hunt for GCN shader blobs inside an export: candidates are length-prefixed byte arrays
    whose last non-zero word is `s_endpgm` (0xBF810000), which every GCN program ends with.

Usage:
    python tools/ue3_pkg.py <package.xxx> --info
    python tools/ue3_pkg.py <package.xxx> --export 0 --dump out.bin
    python tools/ue3_pkg.py <package.xxx> --export 0 --scan-shaders --min 8 --max 40000
"""

from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path

MAGIC = 0x9E2A83C1
GCN_END = 0xBF810000  # s_endpgm


class Reader:
    def __init__(self, data: bytes, pos: int = 0) -> None:
        self.data = data
        self.pos = pos

    def u8(self) -> int:
        v = self.data[self.pos]
        self.pos += 1
        return v

    def u16(self) -> int:
        v = struct.unpack_from("<H", self.data, self.pos)[0]
        self.pos += 2
        return v

    def u32(self) -> int:
        v = struct.unpack_from("<I", self.data, self.pos)[0]
        self.pos += 4
        return v

    def i32(self) -> int:
        v = struct.unpack_from("<i", self.data, self.pos)[0]
        self.pos += 4
        return v

    def fstring(self) -> str:
        n = self.i32()
        if n == 0:
            return ""
        if n < 0:  # UTF-16
            chars = -n
            raw = self.data[self.pos : self.pos + chars * 2]
            self.pos += chars * 2
            return raw.decode("utf-16-le", "replace").rstrip("\0")
        raw = self.data[self.pos : self.pos + n]
        self.pos += n
        return raw.decode("latin-1", "replace").rstrip("\0")


def parse_header(data: bytes) -> dict:
    tag, ver, lic = struct.unpack_from("<IHH", data, 0)
    if tag != MAGIC:
        raise SystemExit(f"not a UE3 package (magic 0x{tag:08x})")
    header_size = struct.unpack_from("<I", data, 8)[0]
    r = Reader(data, 12)
    folder = r.fstring()
    flags = r.u32()
    name_count, name_offset = r.u32(), r.u32()
    export_count, export_offset = r.u32(), r.u32()
    import_count, import_offset = r.u32(), r.u32()
    return {
        "version": ver,
        "licensee": lic,
        "header_size": header_size,
        "folder": folder,
        "flags": flags,
        "name_count": name_count,
        "name_offset": name_offset,
        "export_count": export_count,
        "export_offset": export_offset,
        "import_count": import_count,
        "import_offset": import_offset,
    }


def parse_names(data: bytes, hdr: dict) -> list[str]:
    """Name table: FString followed by a u32 flags word (UE3)."""
    names: list[str] = []
    r = Reader(data, hdr["name_offset"])
    for _ in range(hdr["name_count"]):
        names.append(r.fstring())  # ME1 (v684) stores names without a trailing flags word
    # The table must end where the next structure starts (imports or exports/header end).
    ends = [hdr["import_offset"], hdr["export_offset"], hdr["header_size"]]
    if r.pos not in ends:
        raise SystemExit(f"name table ended at {r.pos}, expected one of {ends}")
    return names


def parse_imports(data: bytes, hdr: dict) -> list[dict]:
    r = Reader(data, hdr["import_offset"])
    out = []
    for _ in range(hdr["import_count"]):
        cls_pkg = r.i32()
        cls_name = r.i32()
        outer = r.i32()
        obj_name = r.i32()
        obj_num = r.i32()
        out.append(
            {
                "class_package": cls_pkg,
                "class_name": cls_name,
                "outer": outer,
                "name": obj_name,
                "number": obj_num,
            }
        )
    return out


def parse_exports(data: bytes, hdr: dict) -> list[dict]:
    """Export table. The trailing {serial size, serial offset} pair is found by validation:
    the real pair satisfies 0 < offset and offset + size <= file size. This build of UE3 places
    it after a few extra zero fields, so a fixed layout would misread it."""
    file_size = len(data)
    r = Reader(data, hdr["export_offset"])
    out = []
    for _ in range(hdr["export_count"]):
        base = r.pos
        words = list(struct.unpack_from("<12I", data, base))
        signed = list(struct.unpack_from("<12i", data, base))
        size = offset = 0
        for k in range(4, 10):
            s, o = words[k], words[k + 1]
            if 0 < o < file_size and 0 < s and o + s <= file_size:
                size, offset = s, o
                break
        out.append(
            {
                "class": signed[0],
                "super": signed[1],
                "outer": signed[2],
                "name": words[3],
                "number": signed[4],
                "flags": words[5],
                "size": size,
                "offset": offset,
            }
        )
        r.pos = base + 40  # this build's export entry is 40 bytes (1 export in the cache file)
        if r.pos > file_size:
            break
    return out
    return out


def scan_gcn_blobs(buf: bytes, min_words: int, max_words: int) -> list[dict]:
    """Find length-prefixed byte arrays whose code ends with s_endpgm."""
    found = []
    size = len(buf)
    pos = 0
    while pos + 8 <= size:
        n = struct.unpack_from("<I", buf, pos)[0]
        if min_words <= n <= max_words and n % 2 == 1:  # GCN programs are odd dword counts
            start = pos + 4
            end = start + n * 4
            if end <= size:
                last = struct.unpack_from("<I", buf, end - 4)[0]
                if last == GCN_END:
                    found.append({"header_pos": pos, "words": n, "start": start})
        pos += 4
    return found


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("package")
    ap.add_argument("--info", action="store_true")
    ap.add_argument("--export", type=int, default=None)
    ap.add_argument("--dump", default=None)
    ap.add_argument("--scan-shaders", action="store_true")
    ap.add_argument("--min", type=int, default=8)
    ap.add_argument("--max", type=int, default=40000)
    args = ap.parse_args(argv[1:])

    data = Path(args.package).read_bytes()
    hdr = parse_header(data)
    names = parse_names(data, hdr)
    imports = parse_imports(data, hdr)
    exports = parse_exports(data, hdr)

    def name_of(idx: int) -> str:
        return names[idx] if 0 <= idx < len(names) else f"<{idx}>"

    if args.info or args.export is None:
        print(f"version={hdr['version']} licensee={hdr['licensee']} folder={hdr['folder']!r}")
        print(f"names={hdr['name_count']} imports={hdr['import_count']} exports={hdr['export_count']}")
        for i, imp in enumerate(imports):
            print(f"  import[{i}] {name_of(imp['class_name'])}.{name_of(imp['name'])} outer={imp['outer']}")
        for i, exp in enumerate(exports):
            print(
                f"  export[{i}] class={name_of(exp['class'])} name={name_of(exp['name'])} "
                f"size={exp['size']} offset={exp['offset']}"
            )

    if args.export is None:
        return 0

    exp = exports[args.export]
    blob = data[exp["offset"] : exp["offset"] + exp["size"]]
    if args.dump:
        Path(args.dump).write_bytes(blob)
        print(f"wrote {args.dump} ({len(blob)} bytes)")

    if args.scan_shaders:
        hits = scan_gcn_blobs(blob, args.min, args.max)
        print(f"GCN candidates in export {args.export}: {len(hits)}")
        for h in hits[:20]:
            print(f"  at export+0x{h['header_pos']:x}: {h['words']} dwords")
        if hits and args.dump:
            first = hits[0]
            start, end = first["start"], first["start"] + first["words"] * 4
            Path(args.dump + ".gcn").write_bytes(blob[start:end])
            print(f"wrote {args.dump}.gcn ({first['words'] * 4} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
