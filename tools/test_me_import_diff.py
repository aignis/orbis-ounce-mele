import struct
import tempfile
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import me_import_diff as diff


def make_image(path: Path, imports: list[tuple[str, str]], needed=("libc.prx",)) -> None:
    data = bytearray(4096)
    # 10-entry SELF segment table; entry 7 identifies segment 8.
    struct.pack_into("<QQQQ", data, 32 + 7 * 32, 8 << 20, 0x300, 0x100, 0x100)
    elf = 0x160
    data[elf:elf + 4] = b"\x7fELF"
    data[elf + 4:elf + 6] = b"\x02\x01"
    struct.pack_into("<Q", data, elf + 32, 64)
    struct.pack_into("<HH", data, elf + 54, 56, 9)
    struct.pack_into("<I", data, elf + 64 + 8 * 56, 0x61000000)

    strings = bytearray(b"\0libc.prx\0libkernel.prx\0")
    name_offsets = {"libc.prx": 1, "libkernel.prx": 10}
    lib_ids = {"libc": 2, "libkernel": 3}
    data[0x700:0x700 + len(strings)] = strings

    sym_names = bytearray(b"\0")
    symbols = []
    offsets = {}
    expanded = (imports * 4)[:max(4, len(imports))]
    for nid, lib in expanded:
        encoded = nid + "#" + ("C" if lib == "libc" else "D") + "#x"
        offsets[encoded] = len(strings) + len(sym_names) - 1
        sym_names.extend(encoded.encode("ascii") + b"\0")
        symbols.append(struct.pack("<IBBHQQ", offsets[encoded], 0x12, 0, 0, 0, 0))
    data[0x800:0x800 + len(symbols) * 24] = b"".join(symbols)
    # A printable string table with several names satisfies the SELF reader's sanity check.
    strings.extend(sym_names[1:])
    data[0x700:0x700 + len(strings)] = strings
    dynamic = [(diff.DT_SCE_STRTAB, 0x700), (0x61000037, len(strings)),
               (diff.DT_SCE_SYMTAB, 0x800), (diff.DT_SCE_SYMTABSZ, len(symbols) * 24)]
    for name in needed:
        dynamic.append((diff.DT_NEEDED, name_offsets[name]))
    for lib, off in name_offsets.items():
        lib_name = lib.removesuffix(".prx")
        dynamic.append((diff.DT_SCE_IMPORT_LIB, off | (lib_ids[lib_name] << 48)))
    dynamic.append((0, 0))
    for i, pair in enumerate(dynamic):
        struct.pack_into("<qQ", data, 0x500 + i * 16, *pair)
    path.write_bytes(data)


class ImportDiffTests(unittest.TestCase):
    def test_synthetic_imports_compare_by_nid_and_library(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            p1, p2 = root / "me1.elf", root / "me2.elf"
            make_image(p1, [("AAAAAAAAAAA", "libc"), ("BBBBBBBBBBB", "libkernel")])
            make_image(p2, [("AAAAAAAAAAA", "libc"), ("CCCCCCCCCCC", "libkernel")])
            report = diff.compare(diff.parse_image(p1), diff.parse_image(p2))
            self.assertTrue(report["needed_equal"])
            self.assertEqual(report["common_import_count"], 1)
            self.assertEqual(report["me1_only_import_count"], 1)
            self.assertEqual(report["me2_only_import_count"], 1)
            self.assertEqual(report["me2_only_by_library"], {"libkernel": 1})


if __name__ == "__main__":
    unittest.main()
