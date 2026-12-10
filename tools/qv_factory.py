#!/usr/bin/env python3
"""qv_factory.py - turns the 1989 rack unit's 90 factory programs into src/qd_factory.h (numbers only).

    python tools/qv_factory.py <path to the unit's v1.07 EPROM image> [--dump]

The EPROM image is NOT part of this project and is never shipped: the user supplied a copy for reference
(2026-12-09). The script reads it, writes only parameter numbers into a C++ header, and renames the few programs whose
names point at a brand, a person or a famous phrase.

How the image is read (found 2026-12-09, see docs/DESIGN.md "Firmware"):
  * the board wires the EPROM's low eight address lines in reverse order, so byte a of the logical ROM sits at
    (a & ~0xFF) | bitreverse8(a & 0xFF) of the image. Un-scrambled, the LCD text and program names read as plain ASCII.
  * the 90 programs are 128-byte records; the 14-character name sits at 0xD368 + 0x80*n, the 114 data bytes just
    before it. The offsets below were matched against the program names (SMALL / MEDIUM / LARGE ROOM, 167 / 250 / 500 /
    1500 ms DELAY, the gates, the flangers, the 5-band demo) and the reference manual's page chart. Offsets marked
    "reading" are our best reading, not confirmed by anything printed.
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), "src", "qd_factory.h")

NAME_BASE = 0xD368
REC = 0x80
DATA = 0x72

# names that point at a brand (the rotating-speaker maker, a guitar model, a piano maker), a person, a place or a
# film catchphrase -> our own words. Everything else keeps the unit's own (generic, descriptive) name.
RENAME = {
    "LEZLY aftr tch": "ROTOR CABINET",
    "LOOSE LEZLIE": "LOOSE ROTOR",
    "P.BEND LEZLIE": "SLOW ROTOR",
    "SUSPEDAL LEZLY": "SUSPEDAL ROTOR",
    "WET ECHO STRAT": "WET ECHO GTR",
    "Roadz Chorus+": "TINES CHORUS+",
    "HOLMES'Plate": "SLEUTH PLATE",
    "TAJ MAHAL modw": "MARBLE DOME",
    "BEAM ME UP !!!": "TRANSPORTER !!",
    "QUADREAMVERB": "QUAD DREAMZ",
    "ELECTRIC BLUE!": "ELECTRIC BLUE!",
}


def rev8(x):
    r = 0
    for i in range(8):
        r |= ((x >> i) & 1) << (7 - i)
    return r


def unscramble(img):
    return bytes(img[(a & ~0xFF) | rev8(a & 0xFF)] for a in range(len(img)))


def u16(p, o):
    return (p[o] << 8) | p[o + 1]


def eq_db(v):
    return round((v - 280) * 0.05, 2)


def decode(p):
    """One program's data bytes -> {param enum name: plain value}."""
    cfg = p[76]
    v = {}
    v["kConfig"] = cfg
    # EQ (3/5 band); the graphic EQ's eleven bands overlay the first bytes in the GRAPHIC EQ>DELAY configuration
    if cfg == 2:
        for i, n in enumerate(["16", "32", "62", "126", "250", "500", "1k", "2k", "4k", "8k", "16k"]):
            v["kGeq" + n] = max(-14, min(14, p[8 + i] - 14))
    else:
        v.update(kEqLoF=u16(p, 8), kEqLoA=eq_db(u16(p, 10)), kEqMidF=u16(p, 12), kEqMidW=p[14] / 100.0,
                 kEqMidA=eq_db(u16(p, 15)), kEqHiF=u16(p, 17), kEqHiA=eq_db(u16(p, 19)),
                 kEqLmF=u16(p, 22), kEqLmW=p[24] / 100.0, kEqLmA=eq_db(u16(p, 25)),
                 kEqHmF=u16(p, 27), kEqHmW=p[29] / 100.0, kEqHmA=eq_db(u16(p, 30)))
    v["kRtHiLevel"] = p[21] - 20
    # PITCH
    v.update(kPtMode=p[34], kPtInput=p[35], kPtWave=p[36], kPtSpeed=p[37], kPtDepth=p[38], kPtFeedback=p[40],
             kPtDetune=p[41] - 99, kRtSeparation=p[42], kRtMotor=p[43], kRtSpeed=p[44], kPtTrigger=p[45])
    if cfg == 4:
        v["kRvChorus"] = p[36]          # reading: the same byte switches the reverb chorus in the 3-band config
    # DELAY
    v.update(kDlType=p[47], kDlInput=p[48], kDlInMix=p[49], kDlLTime=u16(p, 50), kDlLFb=p[52],
             kDlRTime=u16(p, 53), kDlRFb=p[55])
    # REVERB
    v.update(kRvType=p[58], kRvIn1=p[60], kRvIn2=p[61], kRvInMix=p[62], kRvPreDelay=p[63], kRvPreMix=p[64],
             kRvDecay=p[65], kRvDiffusion=p[66], kRvLoDecay=p[67], kRvHiDecay=p[68], kRvDensity=p[69],
             kRvGate=p[70], kRvGateHold=p[71], kRvGateRelease=p[72], kRvGatedLevel=p[73])
    # MIX
    v.update(kMxDirectSel=p[77], kMxDirect=p[78], kMxMaster=p[79], kMxPitch=p[80], kMxDelay=p[81],
             kMxReverb=p[82], kMxEq=0)
    # clamp to the documented ranges (a few stored bytes sit outside them; the unit clamps on recall)
    lim = dict(kRvDiffusion=(1, 9), kRvDensity=(1, 9), kRvLoDecay=(0, 60), kRvHiDecay=(0, 60), kRvPreDelay=(0, 140),
               kDlLTime=(0, 1500), kDlRTime=(0, 750), kRvInMix=(0, 198), kRvPreMix=(0, 198), kDlInMix=(0, 198),
               kPtDetune=(-99, 99), kRtHiLevel=(-20, 6), kEqLoF=(20, 999), kEqLmF=(20, 999), kEqMidF=(200, 9999),
               kEqHmF=(2000, 18000), kEqHiF=(2000, 18000), kEqLmW=(0.2, 2.55), kEqMidW=(0.2, 2.55),
               kEqHmW=(0.2, 2.55), kRvIn1=(0, 3), kRvIn2=(0, 1), kPtMode=(0, 5), kRvType=(0, 4), kDlType=(0, 2))
    for k, (lo, hi) in lim.items():
        if k in v:
            v[k] = max(lo, min(hi, v[k]))
    for k in list(v):
        if k.endswith(("A",)) and k.startswith("kEq"):
            v[k] = max(-14.0, min(14.0, v[k]))
    return v


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("image")
    ap.add_argument("--dump", action="store_true")
    a = ap.parse_args()
    img = open(a.image, "rb").read()
    if len(img) != 65536:
        sys.exit("expected a 64 KB EPROM image")
    rom = unscramble(img)
    if b"QUADRAVERB" not in rom[0x1100:0x1200]:
        sys.exit("this does not look like the v1.07 image (no banner after un-scrambling)")
    progs = []
    for n in range(90):
        a0 = NAME_BASE + REC * n
        name = rom[a0:a0 + 14].decode("ascii").strip()
        name = RENAME.get(name, name)
        progs.append((name, decode(rom[a0 - DATA:a0])))
    if a.dump:
        for n, (nm, v) in enumerate(progs):
            print(n, nm, v)
    with open(OUT, "w", newline="\n") as f:
        f.write("// qd_factory.h - GENERATED by tools/qv_factory.py: do not edit by hand.\n//\n")
        f.write("// SPDX-License-Identifier: MIT\n//\n")
        f.write("// The 90 factory programs of the 1989 rack unit, as parameter numbers read from its v1.07 EPROM\n")
        f.write("// (the image itself is not part of this project). Values not listed stay at the parameter defaults.\n")
        f.write("// A few names are ours (no brand, person or catchphrase): see tools/qv_factory.py RENAME.\n\n")
        f.write("#pragma once\n\n#include \"qd_params.h\"\n\nnamespace qdp {\n\n")
        f.write("struct FKV { int p; float v; };\nstruct FactoryProg { const char* name; FKV kv[72]; int n; };\n\n")
        f.write("static const FactoryProg kFactory[90] = {\n")
        for nm, v in progs:
            items = ", ".join("{%s, %sf}" % (k, repr(float(x))) for k, x in v.items())
            f.write('    { "%s", { %s }, %d },\n' % (nm.replace('"', ''), items, len(v)))
        f.write("};\n\n}  // namespace qdp\n")
    print("wrote %s (%d programs)" % (OUT, len(progs)))


if __name__ == "__main__":
    main()
