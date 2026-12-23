#!/usr/bin/env python3
"""Run an ME2 NRO through the local PC hosrun gate and preserve its first output."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_HOSRUN = ROOT.parent / "me1-sw2" / "NO-BORRAR" / "gate" / "hosrun"
QEMU = Path("/usr/bin/qemu-aarch64-static")
SYSROOT = Path("/usr/aarch64-linux-gnu")


def run_probe(nro: Path, out: Path, hosrun: Path = DEFAULT_HOSRUN, timeout: int = 60,
              guest_args: list[str] | None = None) -> dict:
    nro = nro.resolve()
    out = out.resolve()
    hosrun = hosrun.resolve()
    if not nro.is_file():
        raise FileNotFoundError(f"ME2 NRO not found: {nro}")
    if not hosrun.is_file():
        raise FileNotFoundError(f"hosrun not found: {hosrun}")
    if not QEMU.is_file():
        raise FileNotFoundError(f"QEMU user runner not found: {QEMU}")
    if timeout < 1:
        raise ValueError("timeout must be at least one second")

    out.mkdir(parents=True, exist_ok=True)
    sdmc = out / "sdmc"
    staged = sdmc / "switch" / nro.name
    staged.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(nro, staged)
    env = os.environ.copy()
    env.update({
        "HOS_CPU_CORES": "6",
        "LD_LIBRARY_PATH": str(hosrun.parent),
        "HOS_LOG_LEVEL": "info",
        # Keep argv[0] as the staged NRO path and forward explicit guest args.
        # ME2's entry startup requires argv[1] to name the guest ELF image.
        "HOS_ARGV": " ".join([f"sdmc:/switch/{nro.name}", *(guest_args or [])]),
        "HOS_BANK_MEMORY_SIZE": "0x140000000",
    })
    command = [str(QEMU), "-L", str(SYSROOT), str(hosrun), "--sdmc", str(sdmc), str(staged)]
    started = time.monotonic()
    timed_out = False
    try:
        proc = subprocess.run(command, cwd=out, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors="replace",
                              timeout=timeout, check=False)
        output, rc = proc.stdout, proc.returncode
    except subprocess.TimeoutExpired as exc:
        timed_out = True
        raw = exc.stdout or ""
        output = raw.decode(errors="replace") if isinstance(raw, bytes) else raw
        rc = None
    elapsed = time.monotonic() - started
    log_path = out / "hosrun.log"
    log_path.write_text(output, encoding="utf-8", errors="replace")
    first_event = next((line.strip() for line in output.splitlines() if line.strip()), None)
    result = {
        "status": "TIMEOUT" if timed_out else ("EXIT_0" if rc == 0 else "EXIT_NONZERO"),
        "returncode": rc,
        "timed_out": timed_out,
        "elapsed_seconds": round(elapsed, 3),
        "nro": str(nro),
        "staged_nro": str(staged),
        "hosrun": str(hosrun),
        "qemu": str(QEMU),
        "timeout_seconds": timeout,
        "first_output_line": first_event,
        "log": str(log_path),
    }
    (out / "result.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    return result


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("nro", type=Path, help="built ME2 NRO")
    ap.add_argument("--out", type=Path, default=ROOT / "out" / "me2-probe")
    ap.add_argument("--hosrun", type=Path, default=DEFAULT_HOSRUN)
    ap.add_argument("--timeout", type=int, default=60)
    ap.add_argument("--guest-arg", action="append", default=[],
                    help="argument passed to the guest after argv[0] (repeatable)")
    args = ap.parse_args(argv)
    try:
        result = run_probe(args.nro, args.out, args.hosrun, args.timeout, args.guest_arg)
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        print(f"ME2_PROBE_SETUP_ERROR: {exc}", file=sys.stderr)
        return 2
    print(json.dumps(result, indent=2))
    return 0 if result["status"] == "EXIT_0" else 1


if __name__ == "__main__":
    raise SystemExit(main())
