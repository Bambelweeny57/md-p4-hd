#!/usr/bin/env python3
"""Tests main/loudness.c on the PC: tones and a loud square wave, at every setting: run.py"""
import array
import math
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "build"
OUT.mkdir(exist_ok=True)
EXE = OUT / "loudness_run.exe"
subprocess.run([os.environ.get("ZIG", "D:/Github/Tools/zig/ziglang/zig.exe"), "cc", "-std=gnu11", "-O2", "-Wall", "-Wextra", "-o", EXE,
                HERE / "loudness_run.c", HERE.parents[1] / "main/loudness.c"], check=True)
wrong = 0


def run(wave, louder, bass):
    (OUT / "in.raw").write_bytes(array.array("h", [int(v) for x in wave for v in (x, x)]).tobytes())
    subprocess.run([EXE, OUT / "in.raw", OUT / "out.raw", str(louder), str(bass)], check=True)
    return array.array("h", (OUT / "out.raw").read_bytes())[::2]


def check(what, good):
    global wrong
    wrong += not good
    print("ok   " if good else "WRONG", what)


def tone(hz, top):
    return [top * math.sin(2 * math.pi * hz * i / 48000) for i in range(48000)]


noise = [((i * 7919) % 65536) - 32768 for i in range(48000)]
check("both off: not a bit changes", list(run(noise, 0, 0)) == noise)
for louder, up in enumerate((0, 6, 10)):
    for bass, low in enumerate((0, 5, 9)):
        if not louder and not bass:
            continue
        for hz, want in ((40, up + low), (4000, up)):
            got = 20 * math.log10(max(run(tone(hz, 2000), louder, bass)[24000:]) / 2000)
            check(f"louder {louder}, bass {bass}: {hz} Hz {got:+.1f} dB, wanted {want:+d}", abs(got - want) < 0.5)
        square = run([32000 if i // 400 & 1 else -32000 for i in range(48000)], louder, bass)
        check(f"louder {louder}, bass {bass}: a full square wave stays within {max(map(abs, square))}", max(map(abs, square)) <= 31000)
sys.exit(wrong > 0)
