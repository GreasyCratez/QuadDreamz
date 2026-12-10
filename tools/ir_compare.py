#!/usr/bin/env python3
"""Measures Quad Dreamz reverb impulse responses and compares them with captures of the 1989 unit.

    python tools/ir_compare.py                       # render ours and print our measurements
    python tools/ir_compare.py --ref <folder>        # ... and compare with reference IRs (WAV, any rate)

Ours are rendered by tests/ir_render.cpp (PLATE / ROOM / CHAMBER / HALL / REVERSE, DECAY 05..99, DIFFUSION 5, DENSITY 5,
low / high decay 0, reverb only). Reference files are matched by the reverb type word and the first 1-2 digit number in
their file name or folder (for example "Hall/QV Hall 45 Stereo.wav"); mono L / R files are used when there is no stereo one.

Measured per IR: RT60 (T30 from the Schroeder curve, T20 when the floor is too high), EDT, RT60 in the 250 Hz, 1 kHz and
4 kHz octaves, the spectral centroid of the first 80 ms and of the tail, the onset (first sample within 20 dB of the
peak), the L / R correlation of the tail, and for REVERSE the time of the energy peak and where it ends.
Also measured: the 1/3-octave spectrum of the first second (power per bin, left and right averaged, relative to 1 kHz).
With --ref the run ends with the acceptance checks (see check_type) and one PASS / FAIL line per reverb type; --plot
<file.png> draws RT60 vs DECAY, the first 400 ms envelope at DECAY 50 and the DECAY 50 spectrum (needs matplotlib).
Writes build/ir_compare.csv. Needs numpy + scipy.
"""
import argparse
import csv
import os
import re
import subprocess
import sys

import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfiltfilt

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.dirname(HERE)
SDK = os.path.abspath(os.path.join(PROJ, "..", ".."))
TYPES = ["PLATE", "ROOM", "CHAMBER", "HALL", "REVERSE"]


def zig():
    for p in (os.environ.get("ZIG"), os.path.join(SDK, ".sdk-tools", "zigenv", "Lib", "site-packages", "ziglang", "zig.exe"),
              os.path.join(SDK, ".sdk-tools", "zigenv", "lib", "site-packages", "ziglang", "zig")):
        if p and os.path.isfile(p):
            return [p, "c++"]
    return ["zig", "c++"]


def render(out, jobs=(), fs=48000):
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(PROJ, "build", "ir_render" + (".exe" if os.name == "nt" else ""))
    subprocess.check_call(zig() + ["-std=c++17", "-O2", "-I" + os.path.join(PROJ, "src"),
                                   os.path.join(PROJ, "tests", "ir_render.cpp"), "-o", exe])
    subprocess.check_call([exe, out, str(fs)] + ["%d:%d:%d" % (TYPES.index(t), d, df) for t, d, df in jobs])


def load(path):
    fs, x = wavfile.read(path)
    if x.dtype.kind == "i":
        x = x.astype(np.float64) / float(np.iinfo(x.dtype).max)
    x = x.astype(np.float64)
    if x.ndim == 1:
        x = np.stack([x, x], axis=1)
    return fs, x[:, 0], x[:, 1]


def schroeder_db(e):
    c = np.cumsum(e[::-1])[::-1]
    c = c / max(c[0], 1e-30)
    return 10.0 * np.log10(np.maximum(c, 1e-30))


def fit_rt(db, fs, a, b):
    """RT60 from the slope of the Schroeder curve between a and b dB (a > b, both negative)."""
    i0 = np.argmax(db <= a)
    i1 = np.argmax(db <= b)
    if i1 <= i0 + 4 or db[i1] > b + 0.5:
        return float("nan")
    t = np.arange(i0, i1) / fs
    k = np.polyfit(t, db[i0:i1], 1)[0]
    return -60.0 / k if k < 0 else float("nan")


def rt60(x, fs):
    e = x * x
    # drop the noise floor: cut where the energy envelope reaches its last 5 % (captures carry hiss)
    db = schroeder_db(e)
    t30 = fit_rt(db, fs, -5.0, -35.0)
    return t30 if t30 == t30 else fit_rt(db, fs, -5.0, -25.0)


def band(x, fs, fc):
    sos = butter(3, [fc / np.sqrt(2) / (fs / 2), min(0.99, fc * np.sqrt(2) / (fs / 2))], btype="band", output="sos")
    return sosfiltfilt(sos, x)


def centroid(x, fs):
    if len(x) < 64:
        return float("nan")
    s = np.abs(np.fft.rfft(x * np.hanning(len(x))))
    f = np.fft.rfftfreq(len(x), 1.0 / fs)
    m = f > 40
    return float(np.sum(f[m] * s[m]) / max(np.sum(s[m]), 1e-30))


def measure(path):
    fs, l, r = load(path)
    m = 0.5 * (l + r)
    pk = np.max(np.abs(m)) + 1e-30
    onset = int(np.argmax(np.abs(m) >= pk * 0.1))
    y = m[onset:]
    out = {"fs": fs, "onset_ms": 1000.0 * onset / fs}
    out["rt60"] = rt60(y, fs)
    out["edt"] = fit_rt(schroeder_db(y * y), fs, 0.0, -10.0)
    for fc in (250, 1000, 4000):
        out["rt%d" % fc] = rt60(band(y, fs, fc), fs)
    n80 = int(0.08 * fs)
    out["cent_early"] = centroid(y[:n80], fs)
    mid = int(0.3 * fs)
    out["cent_tail"] = centroid(y[mid:mid + int(0.4 * fs)], fs) if len(y) > mid + int(0.2 * fs) else float("nan")
    a, b = l[onset + n80: onset + n80 + int(0.5 * fs)], r[onset + n80: onset + n80 + int(0.5 * fs)]
    out["lr_corr"] = float(np.corrcoef(a, b)[0, 1]) if len(a) > 100 and np.std(a) > 0 and np.std(b) > 0 else float("nan")
    # envelope in 10 ms frames: peak time and end (-30 dB after the peak) - for REVERSE
    hop = int(0.01 * fs)
    env = np.array([np.sum(m[i:i + hop] ** 2) for i in range(0, len(m) - hop, hop)]) + 1e-30
    pki = int(np.argmax(env))
    after = np.where(10 * np.log10(env[pki:] / env[pki]) < -30)[0]
    out["peak_ms"] = 10.0 * pki
    out["end_ms"] = 10.0 * (pki + (after[0] if len(after) else len(env) - pki))
    out["peak_dbfs"] = 20 * np.log10(pk)
    out["spec"] = third_octave(l[onset:onset + fs], r[onset:onset + fs], fs)
    out["env"] = envelope(m, fs)
    return out


SPEC_K = np.arange(-20, 14)                      # 1/3-octave centres 1000 * 2^(k/3): 10 Hz .. 20 kHz
SPEC_F = 1000.0 * 2.0 ** (SPEC_K / 3.0)


def third_octave(l, r, fs):
    """Power per bin in 1/3-octave bands (left and right averaged), dB re the 1 kHz band. Zero-padded x4 so the
    low bands have more than one bin."""
    n = fs
    nfft = 4 * n
    p = np.zeros(nfft // 2 + 1)
    for x in (l, r):
        if len(x) < n:
            x = np.concatenate([x, np.zeros(n - len(x))])
        p += np.abs(np.fft.rfft(x[:n], nfft)) ** 2
    f = np.fft.rfftfreq(nfft, 1.0 / fs)
    out = np.empty(len(SPEC_F))
    for i, fc in enumerate(SPEC_F):
        lo, hi = fc * 2 ** (-1 / 6), fc * 2 ** (1 / 6)
        sel = (f >= lo) & (f < hi)
        out[i] = np.mean(p[sel]) if np.any(sel) else (p[np.argmin(np.abs(f - fc))])
    out = 10 * np.log10(np.maximum(out, 1e-30))
    return out - out[int(np.argmin(np.abs(SPEC_F - 1000.0)))]


def envelope(m, fs, ms=5.0, span=0.4):
    """Mean-square envelope in 5 ms frames of the first 400 ms, dB re its own maximum."""
    hop = max(1, int(ms * 0.001 * fs))
    n = int(span * fs) // hop
    e = np.array([np.mean(m[i * hop:(i + 1) * hop] ** 2) for i in range(n)]) + 1e-30
    return 10 * np.log10(e / np.max(e))


def key_of(path):
    """(TYPE, decay, diffusion, side) from a reference file name. "QV_Hall_dec50_diff5.wav" (Freesound, mansardian)
    gives diffusion 5; names without a diffusion get 5 (the Tangent Tangerine pack's setting)."""
    s = path.upper().replace("\\", "/")
    b = os.path.basename(s)
    typ = next((t for t in TYPES if t in b), None) or next((t for t in TYPES if t in s), None)
    if not typ:
        return None
    m = re.search(r"DEC(?:AY)?[ _-]?(\d{1,2})", b)
    nums = [m.group(1)] if m else re.findall(r"(?<!\d)(\d{1,2})(?!\d)", b)
    if not nums:
        return None
    md = re.search(r"DIFF(?:USION)?[ _-]?(\d)", b)
    diff = int(md.group(1)) if md else 5
    side = "ST"
    if re.search(r"(\bL\b|LEFT)", b):
        side = "L"
    elif re.search(r"(\bR\b|RIGHT)", b):
        side = "R"
    return typ, int(nums[0]), diff, side


def collect_ref(folder):
    found = {}
    for root, _, files in os.walk(folder):
        for f in files:
            if not f.lower().endswith(".wav"):
                continue
            k = key_of(os.path.join(root, f))
            if not k:
                continue
            typ, dec, diff, side = k
            cur = found.get((typ, dec, diff))
            if cur is None or (side == "ST" and cur[1] != "ST"):
                found[(typ, dec, diff)] = (os.path.join(root, f), side)
    return {k: v[0] for k, v in found.items()}


COLS = ["rt60", "edt", "rt250", "rt1000", "rt4000", "cent_early", "cent_tail", "onset_ms", "lr_corr", "peak_ms", "end_ms"]


def fmt(v):
    return "   -  " if v != v else ("%6.2f" % v if abs(v) < 100 else "%6.0f" % v)


def check_type(typ, ours, ref):
    """Acceptance lines for one reverb type. Returns [(name, ok, detail)]. Points = the references of this type.
    - RT60 within +-10 % of the unit at every point
    - RT4000 / RT1000 of ours between 0.9 and 1.1 (ours is rendered at HIGH DECAY 0)
    - early and tail spectral centroids within +-10 % of the unit's at every point
    - EDT / RT60 >= 0.85 (ours) for ROOM / CHAMBER / HALL at DECAY >= 40
    - onset and peak within +-15 ms of the unit (PLATE, CHAMBER, HALL); ROOM: ours peak between 120 and 240 ms
    - 1/3-octave spectrum within +-2.5 dB of the unit from 100 Hz to 16 kHz: on the average over the type's points
      (single captures carry +-2 dB of random fine structure at 1/3 octave; the worst single point is printed too)"""
    pts = sorted(k for k in ref if k[0] == typ and k in ours)
    res = []

    def line(name, bad, n, extra=""):
        res.append((name, not bad, "%d/%d ok%s%s" % (n - len(bad), n, ("  FAIL: " + ", ".join(bad)) if bad else "", extra)))

    tag = lambda k: "%02d/%d" % (k[1], k[2])
    line("RT60 +-10%", ["%s %.2f vs %.2f" % (tag(k), ours[k]["rt60"], ref[k]["rt60"]) for k in pts
                        if not abs(ours[k]["rt60"] / ref[k]["rt60"] - 1) <= 0.10], len(pts))
    line("RT4k/RT1k 0.9-1.1", ["%s %.2f" % (tag(k), ours[k]["rt4000"] / ours[k]["rt1000"]) for k in pts
                               if not 0.9 <= ours[k]["rt4000"] / ours[k]["rt1000"] <= 1.1], len(pts))
    bad = []
    for c in ("cent_early", "cent_tail"):
        bad += ["%s %s %.0f vs %.0f" % (tag(k), c[5:], ours[k][c], ref[k][c]) for k in pts
                if not abs(ours[k][c] / ref[k][c] - 1) <= 0.10]
    line("centroids +-10%", bad, 2 * len(pts))
    if typ != "PLATE":
        sel = [k for k in pts if k[1] >= 40]
        line("EDT/RT60 >= 0.85 (decay>=40)", ["%s %.2f" % (tag(k), ours[k]["edt"] / ours[k]["rt60"]) for k in sel
                                              if not ours[k]["edt"] / ours[k]["rt60"] >= 0.85], len(sel))
    if typ == "ROOM":
        line("peak 120-240 ms", ["%s %.0f" % (tag(k), ours[k]["peak_ms"]) for k in pts
                                 if not 120 <= ours[k]["peak_ms"] <= 240], len(pts))
    else:
        bad = []
        for c in ("onset_ms", "peak_ms"):
            bad += ["%s %s %.0f vs %.0f" % (tag(k), c[:-3], ours[k][c], ref[k][c]) for k in pts
                    if not abs(ours[k][c] - ref[k][c]) <= 15]
        line("onset / peak +-15 ms", bad, 2 * len(pts))
    band = (SPEC_F >= 99) & (SPEC_F <= 16100)
    d = np.array([ours[k]["spec"] - ref[k]["spec"] for k in pts])[:, band]
    mean = np.mean(d, axis=0)
    worst = np.max(np.abs(d))
    badb = ["%.0f Hz %+.1f" % (f, v) for f, v in zip(SPEC_F[band], mean) if abs(v) > 2.5]
    line("spectrum +-2.5 dB (mean of points)", badb, int(band.sum()), "  (worst single point %.1f dB)" % worst)
    return res


def check(ours, ref):
    print("\n== acceptance ==")
    for typ in TYPES[:4]:
        if not any(k[0] == typ for k in ref):
            continue
        res = check_type(typ, ours, ref)
        print("-- %s" % typ)
        for name, ok, detail in res:
            print("  %-4s %-34s %s" % ("PASS" if ok else "FAIL", name, detail))
        print("%s: %s" % (typ, "PASS" if all(ok for _, ok, _ in res) else "FAIL (%d of %d lines)" % (sum(not ok for _, ok, _ in res), len(res))))


def plot(ours, ref, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    cu, co = "#d9480f", "#2b6cb0"
    fig, ax = plt.subplots(3, 4, figsize=(18, 11.5))
    for j, typ in enumerate(TYPES[:4]):
        pts = sorted(k for k in ref if k[0] == typ and k in ours)
        a = ax[0, j]
        for tab, c, lab in ((ref, cu, "unit"), (ours, co, "ours")):
            a.plot([k[1] for k in pts], [tab[k]["rt60"] for k in pts], "o-", color=c, label=lab)
        a.set_yscale("log"); a.set_title("%s: RT60 (s) vs DECAY" % typ); a.grid(alpha=0.3, which="both"); a.legend()
        k50 = next((k for k in pts if k[1] == 50), None)
        if not k50:
            continue
        a = ax[1, j]
        for tab, c, lab in ((ref, cu, "unit"), (ours, co, "ours")):
            e = tab[k50]["env"]
            a.plot(np.arange(len(e)) * 5.0, e, color=c, label=lab)
        a.set_ylim(-40, 3); a.set_xlabel("ms"); a.set_title("%s 50: envelope, first 400 ms (dB)" % typ)
        a.grid(alpha=0.3); a.legend()
        a = ax[2, j]
        for tab, c, lab in ((ref, cu, "unit"), (ours, co, "ours")):
            a.plot(SPEC_F, tab[k50]["spec"], color=c, label=lab)
        a.set_xscale("log"); a.set_ylim(-40, 10); a.set_title("%s 50: spectrum, first 1 s (dB re 1 kHz)" % typ)
        a.grid(alpha=0.3, which="both"); a.legend()
    fig.tight_layout()
    fig.savefig(path, dpi=80)
    print("wrote", path)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ref", help="folder of reference IRs (captures of the unit)")
    ap.add_argument("--ours", default=os.path.join(PROJ, "build", "ir_ours"), help="where our IRs are rendered")
    ap.add_argument("--no-render", action="store_true")
    ap.add_argument("--plot", help="write the comparison chart (needs --ref) to this PNG")
    a = ap.parse_args()
    ref = {}
    if a.ref:
        refs = collect_ref(a.ref)
        print("reference IRs matched: %d" % len(refs))
        for k, p in refs.items():
            ref[k] = measure(p)
        # render a twin of every reference (same type, decay, diffusion) at the reference's rate
        a.ours = os.path.join(PROJ, "build", "ir_twins")
        if not a.no_render:
            fs = next(iter(ref.values()))["fs"] if ref else 48000
            render(a.ours, sorted(ref), fs)
    elif not a.no_render:
        render(a.ours)
    ours = {}
    for f in os.listdir(a.ours):
        mm = re.match(r"([A-Z]+)_(\d+)(?:_d(\d))?\.wav$", f)
        if mm:
            ours[(mm.group(1), int(mm.group(2)), int(mm.group(3) or 5))] = measure(os.path.join(a.ours, f))

    rows = []
    for typ in TYPES:
        keys = sorted({k for k in list(ours) + list(ref) if k[0] == typ and (not ref or k in ref)})
        if not keys:
            continue
        print("\n== %s ==" % typ)
        print("dec/df src  " + " ".join("%6s" % c[:6] for c in COLS))
        for k in keys:
            for src, table in (("ours", ours), ("unit", ref)):
                m = table.get(k)
                if m:
                    print(" %02d/%d %s " % (k[1], k[2], src) + " ".join(fmt(m[c]) for c in COLS))
                    rows.append(dict(type=typ, decay=k[1], diffusion=k[2], src=src, **{c: m[c] for c in COLS}))
    if ref:
        check(ours, ref)
        if a.plot:
            plot(ours, ref, a.plot)
    path = os.path.join(PROJ, "build", "ir_compare.csv")
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=["type", "decay", "diffusion", "src"] + COLS)
        w.writeheader()
        w.writerows(rows)
    print("\nwrote", path)


if __name__ == "__main__":
    sys.exit(main())
