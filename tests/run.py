#!/usr/bin/env python3
"""Runs every test at the same time, each in a process of its own:  python tests/run.py [name ...]"""
import glob
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
parts = sorted(glob.glob(os.path.join(HERE, "part_*.py")))
if len(sys.argv) > 1:
    parts = [p for p in parts if os.path.basename(p)[5:-3] in sys.argv[1:]]
t = time.time()


def run(p):
    """one part: its output, its exit code and how long it took"""
    t0 = time.time()
    r = subprocess.run([sys.executable, p], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", cwd=HERE, env=dict(os.environ, PYTHONIOENCODING="utf-8"))
    return p, r.stdout, r.returncode, time.time() - t0


bad = 0
with ThreadPoolExecutor(len(parts) or 1) as pool:
    for p, out, code, took in pool.map(run, parts):
        lines = out.strip().split("\n")
        print("== %-9s %3.0f s  %s" % (os.path.basename(p)[5:-3], took, lines[-1] if lines else "nothing"), flush=True)
        if code:
            bad += 1
            print("\n".join(l for l in lines[:-1] if not l.startswith("ok  ")))
print("%d parts, %d failed, %.0f s" % (len(parts), bad, time.time() - t))
sys.exit(1 if bad else 0)
