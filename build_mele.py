#!/usr/bin/env python3
"""Launch the generic wizard with the Mass Effect Legendary Edition catalog."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
WIZARD = ROOT / "deps" / "orbis-ounce" / "tools" / "o2o_wizard.py"
CATALOG = ROOT / "games" / "catalog.json"
CONFIG = ROOT / "games" / "me1" / "build-config.json"


def main() -> int:
    if not WIZARD.is_file():
        print(f"Missing submodule wizard: {WIZARD}", file=sys.stderr)
        print("Run: git submodule update --init --recursive", file=sys.stderr)
        return 1
    cmd = [
        sys.executable, str(WIZARD),
        "--catalog", str(CATALOG),
        "--config", str(CONFIG),
        "--lang", "es",
        *sys.argv[1:],
    ]
    return subprocess.call(cmd)


if __name__ == "__main__":
    raise SystemExit(main())
