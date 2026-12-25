#!/usr/bin/env python3
"""Makes content/dtc.tsv, the titles of the standardised fault codes, from the OBDex dataset.

  python tools/make-dtc.py generic.min.json     (https://foerbsnavi.github.io/OBDex/generic.min.json, CC0)

Only the code and its English title are taken. Causes, symptoms and costs in that dataset are not: nobody has checked
them. Codes that the standards leave to manufacturers are left out, whatever the dataset says about them, and so are
titles that only say that nobody knows. One code to a line, sorted, so that the service can search it."""
import hashlib
import json
import os
import re
import sys

raw = open(sys.argv[1], "rb").read()
data = json.loads(raw)
codes = data if isinstance(data, list) else data.get("codes") or data.get("data") or next(v for v in data.values() if isinstance(v, list))


def standard(c):
    """SAE J2012: which ranges are the same for every make"""
    k, d = c[0], c[1]
    if k == "P":
        return d in "02" or (d == "3" and c[2] in "456789ABCDEF")
    return d == "0" or (k == "U" and d == "3")


out, dropped = {}, 0
for e in codes:
    c, t = e.get("code", ""), e.get("title")
    t = (t.get("en") if isinstance(t, dict) else t) or ""
    t = re.sub(r"\s+", " ", t).strip().encode("ascii", "replace").decode().replace("?", "-")
    if not re.fullmatch(r"[PCBU][0-3][0-9A-F]{3}", c) or not standard(c):
        continue
    if not t or re.search(r"reserved|undocumented|not (publicly )?documented|unknown|manufacturer.?(specific|controlled)", t, re.I) or len(t) > 160:
        dropped += 1
        continue
    out[c] = t
path = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "content", "dtc.tsv")
with open(path, "w", encoding="ascii", newline="\n") as f:
    f.write("# OBDex generic titles, CC0, generated 2026-11-07, sha256 %s; made by tools/make-dtc.py\n" % hashlib.sha256(raw).hexdigest()[:16])
    for c in sorted(out):
        f.write("%s\t%s\n" % (c, out[c]))
print(len(out), "codes,", dropped, "left out,", os.path.getsize(path), "bytes")
