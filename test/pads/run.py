#!/usr/bin/env python3
"""Test the reading of the pads on the PC: test/pads/run.py"""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / "components"
OUT = HERE / "build"
OUT.mkdir(exist_ok=True)
subprocess.run([os.environ.get("ZIG", "D:/Github/Tools/zig/ziglang/zig.exe"), "cc", "-std=gnu11", "-O1", "-w", "-fno-sanitize=all",
                *[f"-I{SRC / d}" for d in ("megadrive", "m68k", "z80")], "-o", OUT / "pads_test.exe", HERE / "pads_test.c",
                *[f for f in (SRC / "megadrive").glob("*.c") if f.name != "md.c"]], check=True)
sys.exit(subprocess.run([OUT / "pads_test.exe"]).returncode)
