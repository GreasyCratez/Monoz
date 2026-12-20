#!/usr/bin/env python3
"""Sets every factory program's Level so the bank sits at one loudness (tools/level_bank.cpp measures it).

    python tools/level_bank.py [target dB]     rewrites the {p_level, N} entry of each program in src/monoz_bank.h

Run it after changing a program or the engine's gain staging, then rebuild.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJ, "..", ".."))


def main():
    import run_tests
    os.makedirs(os.path.join(PROJ, "build"), exist_ok=True)
    exe = os.path.join(PROJ, "build", "level_bank" + (".exe" if os.name == "nt" else ""))
    bank = os.path.join(PROJ, "src", "monoz_bank.h")
    for _ in range(2):          # twice: the filters and colour stage are level-independent, the limiter is not
        subprocess.check_call(run_tests.compiler() + ["-std=c++17", "-O2", "-I" + os.path.join(PROJ, "src"),
                                                      "-isystem", os.path.join(SDK, "framework"),
                                                      os.path.join(HERE, "level_bank.cpp"), "-o", exe])
        out = subprocess.check_output([exe] + sys.argv[1:], text=True)
        src = open(bank, encoding="utf-8").read()
        for line in out.splitlines():
            idx, name, level, loud, pk = line.split("|")
            start = src.index('{ "%s", {' % name)
            end = src.index("} },", start)
            body = re.sub(r"\{p_level,\s*[-0-9.]+\},?", "", src[start:end]).rstrip()
            if body.endswith(","):
                body = body[:-1]
            body += ",{p_level,%s} " % level
            src = src[:start] + body + src[end:]
            print("%-18s level %3s   (was %6s dB at 70, peak %s)" % (name, level, loud, pk))
        open(bank, "w", encoding="utf-8", newline="\n").write(src)


if __name__ == "__main__":
    main()
