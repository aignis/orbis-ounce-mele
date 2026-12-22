#!/usr/bin/env python3
"""Extract and resize the MELE game icon from a user-supplied dump folder.

Never bundles proprietary images. Looks for common icon locations inside the
dump directory (e.g. sce_sys/icon0.png, icon0.png, icon0.jpg) and writes a
256x256 JPEG/PNG suitable for elf2nro --icon.
"""

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path

CANDIDATE_REL_PATHS = (
    "sce_sys/icon0.png",
    "sce_sys/icon0.jpg",
    "Image0/sce_sys/icon0.png",
    "Sc0/icon0.png",
    "icon0.png",
    "icon0.jpg",
)


def find_icon(dump_dir: Path) -> Path | None:
    for rel in CANDIDATE_REL_PATHS:
        cand = dump_dir / rel
        if cand.is_file():
            return cand
    return None


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--dump", type=Path, required=True)
    ap.add_argument("--out", type=Path, required=True)
    args = ap.parse_args(argv)

    src = find_icon(args.dump)
    if src is None:
        print(f"No icon found in {args.dump} (checked: {', '.join(CANDIDATE_REL_PATHS)})", file=sys.stderr)
        return 1

    args.out.parent.mkdir(parents=True, exist_ok=True)
    try:
        from PIL import Image
        with Image.open(src) as img:
            img = img.convert("RGB").resize((256, 256), Image.Resampling.LANCZOS)
            fmt = "JPEG" if args.out.suffix.lower() in (".jpg", ".jpeg") else "PNG"
            img.save(args.out, format=fmt, quality=92 if fmt == "JPEG" else None)
    except ImportError:
        shutil.copy2(src, args.out)
    print(f"OK icon extracted: {src} -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
