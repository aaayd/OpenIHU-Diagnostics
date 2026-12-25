#!/usr/bin/env python3
"""Build OpenIHU Diagnostics.

  python build.py host      the service as a Windows program, for the tests and the preview
  python build.py ihu       the two programs for the head unit
  python build.py package   build/pkg: the app folder as it sits on the unit
  python build.py repo <folder>   puts the package into a Homebrew repository, with SPAppstore's repo-tool.py
  python build.py all       host + package

Needs Python and `pip install ziglang` (zig is the compiler, linker and archiver)."""
import glob
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
SDK = os.path.join(HERE, "ihu", "openihu")
OUT = os.path.join(HERE, "build")
CONF = os.path.join(HERE, "app.conf")
CORE = sorted(glob.glob(os.path.join(HERE, "core", "**", "*.c"), recursive=True))
HEADERS = [f for ext in ("h", "inc") for f in glob.glob(os.path.join(HERE, "core", "**", "*." + ext), recursive=True)]
INC = ["-I", os.path.join(HERE, "core")]
WARN = ["-Wall", "-Wextra", "-Wno-missing-field-initializers"]
VIEW = [os.path.join(HERE, "view", f) for f in ("main.cpp", "shell.cpp", "network.cpp", "stick_logs.cpp")]

sys.path.insert(0, os.path.join(HERE, "ihu"))
import manifest  # noqa: E402
import toolchain  # noqa: E402


def version():
    c = manifest.read_conf(CONF)
    return c["VersionName"], int(c["Version"])


def flags():
    name, code = version()
    return ['-DST_VERSION="%s"' % name, "-DST_VERSION_CODE=%d" % code, '-DST_BUILD_W=L"%s"' % name]


def compile_all(cc, opts, srcs, objdir, label, also=()):
    """compiles what is newer than its object; returns the objects"""
    os.makedirs(objdir, exist_ok=True)
    newest = max([os.path.getmtime(f) for f in list(also) + [os.path.abspath(__file__)]])
    todo, objs, failed = [], [], []
    for src in srcs:
        obj = os.path.join(objdir, os.path.splitext(os.path.basename(src))[0] + ".o")
        objs.append(obj)
        if not os.path.isfile(obj) or max(newest, os.path.getmtime(src)) > os.path.getmtime(obj):
            todo.append((src, obj))
    if todo:
        print("compiling %d file(s) for %s" % (len(todo), label))

    def one(job):
        r = subprocess.run(cc + opts + ["-c", "-o", job[1], job[0]], capture_output=True, text=True)
        if r.returncode:
            failed.append(os.path.basename(job[0]) + "\n" + r.stderr.strip())
        elif r.stderr.strip():
            print(r.stderr.strip())
    with ThreadPoolExecutor(os.cpu_count() or 4) as pool:
        list(pool.map(one, todo))
    if failed:
        sys.exit("FAILED:\n" + "\n".join(failed))
    return objs


def host():
    out = os.path.join(OUT, "host")
    cc = toolchain.zig("cc")
    cpu = "-mcpu=baseline"                                   # for any PC, not only the one it is built on
    objs = compile_all(cc, [cpu, "-O2", "-g"] + WARN + INC + flags(), CORE, os.path.join(out, "core"), "the PC", HEADERS + [CONF])
    exe = os.path.join(out, "diagsvc.exe")
    toolchain.run_rsp(cc, [cpu, "-o", exe] + objs + ["-lws2_32"], out)
    print("built", exe)
    unit = compile_all(cc, [cpu, "-O1", "-g", "-D_CRT_SECURE_NO_WARNINGS"] + INC + flags(), [os.path.join(HERE, "tests", "unit.c")], os.path.join(out, "tests"), "the unit test", HEADERS + [CONF])
    toolchain.run_rsp(cc, [cpu, "-o", os.path.join(out, "unit.exe")] + unit + [o for o in objs if os.path.basename(o) != "main.o"] + ["-lws2_32"], out)
    return exe


def ihu():
    out = os.path.join(OUT, "ihu")
    tc = toolchain.Ihu(SDK, out)
    tc.imports("coredll", [os.path.join(SDK, "spec", "coredll.spec"), os.path.join(HERE, "ihu", "coredll_diag.spec")])
    tc.imports("ws2", [os.path.join(HERE, "ihu", "ws2.spec")], prelude='#include "ihu_ws2_types.h"')
    tc.cxx_imports("qt", os.path.join(HERE, "view", "qt.imports"))
    tc.cxx_imports("qtcore", os.path.join(HERE, "view", "qtcore.imports"))
    objs = compile_all(tc.cc, tc.cflags + INC + WARN + ["-DST_IHU", "-I", os.path.join(HERE, "ihu"), "-I", os.path.join(HERE, "ihu", "libc")] + flags(),
                       CORE, os.path.join(out, "core"), "the IHU", HEADERS + [CONF])
    vh = glob.glob(os.path.join(HERE, "view", "*.h")) + [os.path.join(HERE, "core", "net", "permit.h"), CONF]
    cxx = tc.cflags + tc.cxxflags + ["-Wall", "-I", os.path.join(HERE, "view")] + flags()
    objs += compile_all(tc.cxx, cxx, [os.path.join(HERE, "view", "svc_qt.cpp")], os.path.join(out, "svc"), "the IHU (service registration)", vh)
    svc = tc.link("OpenIhuDiagService.exe", objs, ["coredll", "ws2", "qtcore"])
    view = tc.link("OpenIhuDiag.exe", compile_all(tc.cxx, cxx, VIEW, os.path.join(out, "view"), "the IHU (view)", vh), ["coredll", "qt"])
    return svc, view


def content(app):
    """what both the package and the stand-in unit of the tests need next to the service"""
    os.makedirs(os.path.join(app, "content"), exist_ok=True)
    for f in ("dtc.tsv", "guide.json"):
        shutil.copy(os.path.join(HERE, "content", f), os.path.join(app, "content"))


def package():
    svc, view = ihu()
    pkg = os.path.join(OUT, "pkg")
    shutil.rmtree(pkg, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, "qml"), os.path.join(pkg, "qml"))
    for f in glob.glob(os.path.join(HERE, "assets", "*.png")):
        shutil.copy(f, pkg)
    content(pkg)
    for f in (svc, view, os.path.join(HERE, "LICENSE.md"), os.path.join(HERE, "THIRD-PARTY.md")):
        shutil.copy(f, pkg)
    shutil.copytree(os.path.join(HERE, "licenses"), os.path.join(pkg, "licenses"))
    manifest.write_manifest(manifest.read_conf(CONF), os.path.join(pkg, "ManifestFile.ini"))
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(pkg) for f in fs)
    print("package folder %s (%d kB)" % (pkg, size // 1024))
    return pkg


def repo(folder):
    tool = os.path.join(os.path.dirname(HERE), "SPAppstore", "tools", "repo-tool.py")
    subprocess.check_call([sys.executable, tool, "add", folder, package(), "--version", version()[0], "--author", "aaayd", "--ihu", "3.2",
                           "--summary", "Beta. Fault codes, live values and reports. Tries to read the car with nothing plugged in; not yet proven on a car."])
    subprocess.check_call([sys.executable, tool, "check", folder])


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "all"
    if cmd == "host": host()
    elif cmd == "ihu": ihu()
    elif cmd == "package": package()
    elif cmd == "repo" and len(sys.argv) == 3: repo(sys.argv[2])
    elif cmd == "all": host(); package()
    else: sys.exit(__doc__)
