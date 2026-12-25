#!/usr/bin/env python3
"""Runs every test at the same time, each in a process of its own:  python tests/run.py [name ...]"""
import glob
import os
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
parts = sorted(glob.glob(os.path.join(HERE, "part_*.py")))
if len(sys.argv) > 1:
    parts = [p for p in parts if os.path.basename(p)[5:-3] in sys.argv[1:]]
t = time.time()
jobs = [(p, subprocess.Popen([sys.executable, p], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", cwd=HERE, env=dict(os.environ, PYTHONIOENCODING="utf-8"))) for p in parts]
bad = 0
for p, j in jobs:
    out = j.communicate()[0]
    lines = out.strip().split("\n")
    print("== %-8s %s" % (os.path.basename(p)[5:-3], lines[-1] if lines else "nothing"))
    if j.returncode:
        bad += 1
        print("\n".join(l for l in lines[:-1] if not l.startswith("ok  ")))
print("%d parts, %d failed, %.0f s" % (len(jobs), bad, time.time() - t))
sys.exit(1 if bad else 0)
