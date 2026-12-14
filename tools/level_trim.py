#!/usr/bin/env python3
"""Quad Dreamz: per-program output trims for the GreasyCratez level rule.

The factory programs keep the unit's own mix and EQ settings (some boost the lows by +14 dB, some have the direct
signal off), so their loudness spreads over ~23 dB. Rather than change the programs, each one gets an Output trim
(the OUTPUT knob, param 0) that brings it into the house window (-5..+4 dB against bypass; the defaults -2..+2.5).

    python tools/level_trim.py <level_check output.txt>    -> writes src/qd_trim.h

Run level_check on a build made with all trims at 0 (QD_NO_TRIM defined), then rebuild normally.
"""
import math
import re
import sys

# Only outliers are trimmed: a program louder than +3 dB is brought to +2, one quieter than -4 dB to -2.5. Program 00 is
# also the default state, whose window is tighter (-2..+2.5), so it is brought under +2.


def trim_for(p, q, first=False):
    hi, lo = max(p, q), min(p, q)
    t = 0.0
    top = 2.0 if first else 3.0
    if hi > top:
        t = (1.5 if first else 2.0) - hi
    elif lo < -4.0:
        t = min(-2.5 - lo, 2.5 - hi)
    t = math.floor(t * 2.0) / 2.0 if t < 0 else math.ceil(t * 2.0) / 2.0
    return min(t, 12.0)   # the OUTPUT knob's range ends at +12 dB


def main():
    rows = []
    for line in open(sys.argv[1], encoding="utf8", errors="replace"):
        m = re.match(r"^(.*?)\s+pluck\s+([-+\d.]+) dB\s+pad\s+([-+\d.]+) dB", line)
        if m and not m.group(1).startswith("(load"):
            rows.append((m.group(1).strip(), float(m.group(2)), float(m.group(3))))
    out = ["// qd_trim.h - per-program Output trims in dB (written by tools/level_trim.py; do not edit by hand)",
           "#pragma once", "namespace qdp {",
           "static const float kProgTrim[%d] = {" % len(rows)]
    for i, (name, p, q) in enumerate(rows):
        out.append("    %5.1ff,   // %-22s pluck %+5.1f  pad %+5.1f" % (trim_for(p, q, i == 0), name.replace("\\", "/"), p, q))
    out += ["};", "}  // namespace qdp", ""]
    open("src/qd_trim.h", "w", encoding="utf8", newline="\n").write("\n".join(out))
    print("wrote src/qd_trim.h (%d programs)" % len(rows))


if __name__ == "__main__":
    main()
