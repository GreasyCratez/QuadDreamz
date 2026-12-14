#!/usr/bin/env python3
"""Builds and runs tests/dsp_test.cpp with the SDK's zig (native), from any folder. Exit code = the test's.

On Linux / WSL, tools/check_linux.sh also runs it under AddressSanitizer / UBSan with g++.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))
TESTS = ["dsp_test"]   # tests/<name>.cpp, each built against src/ and run with no arguments


def compiler():
    for py in (os.path.join(SDK, ".sdk-tools", "zigenv", "Scripts", "python.exe"),
               os.path.join(SDK, ".sdk-tools", "zigenv", "bin", "python")):
        if os.path.isfile(py):
            return [py, "-m", "ziglang", "c++"]
    sys.exit("No zig in %s/.sdk-tools: run `python tools/build.py examples/SimpleSynth` in the SDK once to install it."
             % SDK)


def main():
    cxx = compiler()
    os.makedirs(os.path.join(PROJ, "build"), exist_ok=True)
    for name in TESTS:
        # Unique exe per run: a stale/locked build\dsp_test.exe (another run, antivirus, a leftover process)
        # made the linker fail with "Permission denied". Never write to a shared path.
        exe = os.path.join(PROJ, "build", "%s-%d%s" % (name, os.getpid(), ".exe" if os.name == "nt" else ""))
        try:
            subprocess.check_call(cxx + ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Wshadow", "-Werror",
                                         "-I" + os.path.join(PROJ, "src"),
                                         os.path.join(PROJ, "tests", name + ".cpp"), "-o", exe])
            try:
                r = subprocess.call([exe], timeout=600)   # a hung test must not linger holding files
            except subprocess.TimeoutExpired:
                print("%s timed out after 600 s" % name)
                r = 1
        finally:
            for ext in ("", ".pdb"):
                p = os.path.splitext(exe)[0] + ext if ext else exe
                try:
                    os.remove(p)
                except OSError:
                    pass
        if r:
            sys.exit(r)


if __name__ == "__main__":
    main()
