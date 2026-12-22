#!/usr/bin/env python3
"""Launch the orbis-ounce Draft B wizard configured for Mass Effect LE (ME1)."""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
WIZARD = ROOT / "deps" / "orbis-ounce" / "tools" / "o2o_wizard.py"
CONFIG = ROOT / "games" / "me1" / "build-config.json"


def main() -> int:
    if not WIZARD.is_file():
        print(f"Missing submodule wizard: {WIZARD}", file=sys.stderr)
        print("Run: git submodule update --init --recursive", file=sys.stderr)
        return 1
    cmd = [sys.executable, str(WIZARD), "--config", str(CONFIG), *sys.argv[1:]]
    return subprocess.call(cmd)


if __name__ == "__main__":
    raise SystemExit(main())
