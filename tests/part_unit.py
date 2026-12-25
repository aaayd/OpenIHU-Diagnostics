"""tests/unit.c, which build.py host builds"""
import os
import subprocess
import sys

sys.exit(subprocess.run([os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "build", "host", "unit.exe")]).returncode)
