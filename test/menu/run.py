#!/usr/bin/env python3
"""Work the menu on the PC, and keep its pictures in test/menu/build/: run.py KEYS [root [folder to begin in]]
Keys: u d l r, o (OK), b (back), m (menu), s: a picture. For example: run.py mosdddsrrs"""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from ppm2png import png  # noqa: E402

MAIN, OUT = HERE.parents[1] / "main", HERE / "build"
OUT.mkdir(exist_ok=True)
for f in OUT.glob("shot_*"):
    f.unlink()
subprocess.run([os.environ.get("ZIG", "D:/Github/Tools/zig/ziglang/zig.exe"), "cc", "-std=gnu11", "-O1", "-Wall", "-Wextra", "-o", OUT / "menu_run.exe",
                HERE / "menu_run.c", *[MAIN / f for f in ("menu.c", "gfx.c", "files.c", "settings.c")]], check=True)
root = sys.argv[2] if len(sys.argv) > 2 else (HERE.parents[2] / "md-touch4").as_posix()
start = sys.argv[3] if len(sys.argv) > 3 else root + "/games"
r = subprocess.run([OUT / "menu_run.exe", root, start, sys.argv[1], MAIN / "font.bin", MAIN / "logo.bin"], cwd=OUT)
for f in OUT.glob("*.ppm"):
    png(f)
sys.exit(r.returncode)
