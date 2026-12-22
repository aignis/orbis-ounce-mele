#!/usr/bin/env python3
"""Extract a user-supplied MELE icon as a 256x256 baseline JPEG."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

CANDIDATE_REL_PATHS = (
    "sce_sys/icon0.png", "sce_sys/icon0.jpg", "Image0/sce_sys/icon0.png",
    "Sc0/icon0.png", "icon0.png", "icon0.jpg",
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
    try:
        from PIL import Image
    except ImportError:
        print("Pillow is required to convert the icon to a baseline JPEG", file=sys.stderr)
        return 1
    args.out.parent.mkdir(parents=True, exist_ok=True)
    try:
        with Image.open(src) as img:
            img = img.convert("RGB").resize((256, 256), Image.Resampling.LANCZOS)
            img.save(args.out, format="JPEG", quality=92, progressive=False, optimize=False)
        with Image.open(args.out) as check:
            if check.format != "JPEG" or check.size != (256, 256) or check.mode != "RGB" or check.info.get("progressive"):
                raise ValueError("output is not a 256x256 RGB baseline JPEG")
    except Exception as exc:
        print(f"Could not create baseline JPEG from {src}: {exc}", file=sys.stderr)
        args.out.unlink(missing_ok=True)
        return 1
    print(f"OK icon extracted: {src} -> {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
