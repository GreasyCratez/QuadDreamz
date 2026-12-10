#!/usr/bin/env python3
"""Quad Dreamz skin: writes Plugin Skins (TUI.json, Q-Links.json, every PNG) from code, plus screen previews.

THE RACK (top of every tab) is the 1989 1U four-effect unit's front panel, drawn from the photos and the manual's
front-panel drawing (briefs/QuadDreamz-ref/, reference only): matte charcoal paint with ears and slots, the headroom
LEDs, the white maker's mark and the big teal-blue italic wordmark on a thin blue rule, INPUT / OUTPUT collet knobs,
the recessed 2 x 16 LCD, PAGE / VALUE rubber keys with outlined arrows, twelve function keys with red LEDs, POWER and
the "Plus" badge. No maker name, logo or product name of the real unit anywhere: GREASYCRATEZ, QUAD DREAMZ and our
model code GC-QD4 sit where theirs sit. Live on the rack: INPUT (param 1) and OUTPUT (param 0) are film-strip knobs,
BYPASS 0 is a toggle on param 2 (its LED lights), and line 2 of the LCD is a dot-matrix film strip of the tab's main
choice. The key of the section on screen has its LED lit.

THE MENU DIVE (below, ours, labelled as ours): the unit's LCD blown up. One grey-green LCD module holding up to 16
cells in four Q-Link columns of four (read top to bottom); each cell is one of the unit's LCD pages: the page title in
5 x 7 dot matrix (drawn here from a glyph table), the live value under it (choices: the value names in dot matrix;
numbers: a dot-matrix bar graph plus the plugin's own value text). Cells a configuration does not use are veiled with
the unit's own message, NOT USED IN THIS CONFIGURATION (IndexedEnabling / RangedEnabling on Config, 7 steps).

Tabs (function keys, sub-tabs cycle on the same key):
  QUAD     the controls you play + MIX / CONFIG
  REVERB
  DELAY    DELAY > TAPS 1-4 > TAPS 5-8
  PITCH    PITCH > PLUS (ring mod, resonators, pan / tremolo)
  EQ       PARA > GRAPHIC (with the unit's 11-bar graph)
  BENT     the circuit-bent board (tools/bent_board.py, tools/bent_spec.py) under the rack

One layout table drives TUI.json, Q-Links.json and the previews.

Usage:  make_skin.py <build/params.json> <out skins dir> [--preview <dir>]
"""
import argparse
import json
import math
import os
import shutil
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(os.environ.get("MPC_SDK") or os.path.join(HERE, "..", "..", ".."), "tools"))
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action, knob_filmstrip_data,  # noqa: E402
                    button_data, knob_overlay_data, overlay_component)
import bent_board  # noqa: E402  the BENT page, shared look across the GreasyCratez family
import bent_spec   # noqa: E402

FONTS = os.path.join(HERE, "fonts")
F_MONT = os.path.join(FONTS, "Montserrat-VF.ttf")
F_ARCH = os.path.join(FONTS, "ArchivoBlack-Regular.ttf")
F_BCBI = os.path.join(FONTS, "BarlowCondensed-BoldItalic.ttf")
F_SEMI = os.path.join(FONTS, "BarlowSemiCondensed-SemiBold.ttf")
F_MED = os.path.join(FONTS, "BarlowSemiCondensed-Medium.ttf")

NAME = "Quad Dreamz"
W, HT = 1280, 628
SS = 4

# ------------------------------------------------------------------------------------------------------------------
# Parameters: a mirror of src/qd_params.h (checked against build/params.json)
# ------------------------------------------------------------------------------------------------------------------
PARAMS = (["Output", "Input", "Bypass", "Config", "Rev Type", "Rev Input 1", "Rev Input 2", "Rev In Mix", "Pre-Delay",
           "PreDly Mix", "Rev Decay", "Diffusion", "Density", "Low Decay", "High Decay", "Rev Gate", "Gate Hold", "Gate Rel",
           "Gated Lvl", "Rev Chorus", "Delay Type", "Dly Input", "Dly In Mix", "L Delay", "L Feedback", "R Delay",
           "R Feedback", "Pitch Mode", "Pitch Input", "LFO Wave", "LFO Speed", "LFO Depth", "Pitch Fdbk", "Trig Flange",
           "Detune", "Rotor Sep", "Motor", "Rotor Speed", "Hi Rotor", "Low Freq", "Low Amp", "LoMid Freq", "LoMid Width",
           "LoMid Amp", "Mid Freq", "Mid Width", "Mid Amp", "HiMid Freq", "HiMid Width", "HiMid Amp", "High Freq",
           "High Amp", "16Hz", "32Hz", "62Hz", "126Hz", "250Hz", "500Hz", "1KHz", "2KHz", "4KHz", "8KHz", "16KHz",
           "Direct Sel", "Direct Lvl", "Effects Lvl", "EQ Out", "Pitch Out", "Delay Out", "Reverb Out", "Pan Depth",
           "Pan Speed", "Ring Shift", "Ring Mix", "Ring Dl Mix", "Res Decay", "Res 1 Tune", "Res 2 Tune", "Res 3 Tune",
           "Res 4 Tune", "Res 5 Tune", "Tap Master FB"]
          + ["Tap%d %s" % (t, k) for t in range(1, 9) for k in ("Time", "Vol", "Pan", "FB")]
          + ["Converter", "Clock", "Bits", "Scramble", "Leak", "Drift", "Overload", "Chip", "Bend"])
P = {n: i for i, n in enumerate(PARAMS)}
CONFIG = 3
NCONF = 7
ALL = set(range(NCONF))
PINFO = {}          # index -> params.json entry (filled by check_params)


def H(p):
    return "Parameter %d" % (p if isinstance(p, int) else P[p])


# ------------------------------------------------------------------------------------------------------------------
# Palette (sampled from the photos, then set for a screen: the panel is charcoal, the photos are washed out)
# ------------------------------------------------------------------------------------------------------------------
PAINT_HI, PAINT_LO = (47, 50, 55), (27, 29, 33)
WHITE = (236, 236, 228)
TEAL_HI, TEAL_LO = (112, 192, 222), (36, 122, 166)
TEAL_LINE = (60, 150, 196)
TEAL_EDGE = (10, 30, 44)
KEY_HI, KEY_LO = (178, 178, 172), (122, 122, 118)
LED_OFF = (74, 22, 20)
LED_RED = (255, 52, 38)
LED_GRN_OFF = (24, 52, 30)
GLASS_HI, GLASS_LO = (132, 146, 126), (110, 124, 106)      # the module's LCD glass
RGLASS_HI, RGLASS_LO = (104, 118, 101), (84, 97, 84)      # the rack's own window (deeper in the bezel)
INK = (30, 40, 32)
BEZEL = (22, 23, 25)
BG_TOP, BG_BOT = (30, 31, 35), (11, 11, 13)

# ------------------------------------------------------------------------------------------------------------------
# Rack geometry: the panel is 482.6 mm wide = 1268 px (2.627 px / mm); a little taller than 1U for touch
# ------------------------------------------------------------------------------------------------------------------
RX, RY, RW, RH = 6, 6, 1268, 140


def fy(f):
    return f * RH


EAR_SLOTS = [(25, fy(0.18)), (25, fy(0.82)), (RW - 25, fy(0.18)), (RW - 25, fy(0.82))]
SCREWS = [(88, fy(0.22)), (106, fy(0.76)), (RW - 82, fy(0.20)), (RW - 82, fy(0.76))]
LOGO_X0, LOGO_X1, LOGO_TOP, LOGO_CAP = 104, 180, 20.0, 9.5
WM_X0, WM_X1, WM_TOP, WM_CAP = 186, 347, 14.5, 20.0
RULE_Y = 33.5
SUB_X0, SUB_X1, SUB_TOP, SUB_CAP = 356, 541, 16.5, 6.2
HR_LABEL_R, HR_LED_X = 142, 153
HR_ROWS = [fy(0.46), fy(0.58), fy(0.70), fy(0.82)]
HR_TEXT = ["CLIP", "-6 dB", "-12 dB", "-18 dB"]
KNOB_C = [(209, fy(0.575)), (282, fy(0.575))]
KNOB_R = 21.0
KNOB_LBL_Y = fy(0.885)
LCD_BEZ = (351, 36, 544, 106)
LCD_GLASS = (361, 44, 534, 98)
KEY_W, KEY_H = 42, 17
ROW_TOP, ROW_BOT = fy(0.41), fy(0.73)
PV_X = [626, 680]
FN_X = [774, 838, 892, 946, 1000, 1054]
FN_TOP = ["PROG", "REVERB 1", "DELAY 2", "PITCH 3", "EQ 4", "MIDI 5"]
FN_BOT = ["STORE", "CONFIG 6", "MIX 7", "MOD 8", "NAME 9", "BYPASS 0"]
LBL_TOP_Y, LBL_MID_Y = fy(0.27), fy(0.57)
TRI_UP_Y, TRI_DN_Y = fy(0.27), fy(0.875)
POWER_C = (1138, fy(0.31))
POWER_W, POWER_H = 42, 15
BADGE = (1086, fy(0.66), 1168, fy(0.86))

# LCD text geometry (the rack's window): 16 characters at a 10 px pitch
RL_PITCH = 10.0 / 6.0
RL_X = LCD_GLASS[0] + 7.0
RL_Y1 = LCD_GLASS[1] + 12.0
RL_Y2 = RL_Y1 + 8 * RL_PITCH + 3.0


def rp(x, y):
    """Rack-local -> page coordinates."""
    return x + RX, y + RY


# ------------------------------------------------------------------------------------------------------------------
# Menu module geometry
# ------------------------------------------------------------------------------------------------------------------
MOD = (6, 152, 1274, 622)
GLASS = (16, 172, 1264, 612)
CELL_W, CELL_H = 288, 96
COL_X = [28, 340, 652, 964]
ROW_Y = [182, 288, 394, 500]
T1_Y, T2_Y, V_Y = 7, 33, 64          # title line 1, title line 2, value line (cell-local)
DOT, PITCH = 2, 3
CP = 6 * PITCH - 1                   # character pitch 17 px
TX = 8                               # text inset in a cell
BAR_COLS = 40
BAR_FRAMES = BAR_COLS + 1
LBL_X, LBL_W = 132, 150              # the value label (right-aligned, Titillium)

# ------------------------------------------------------------------------------------------------------------------
# 5 x 7 dot-matrix glyphs (HD44780 style), rows top to bottom
# ------------------------------------------------------------------------------------------------------------------
GLYPHS = {
    "A": ".###.#...##...##...#######...##...#", "B": "####.#...##...#####.#...##...#####.",
    "C": ".###.#...##....#....#....#...#.###.", "D": "###..#..#.#...##...##...##..#.###..",
    "E": "######....#....####.#....#....#####", "F": "######....#....####.#....#....#....",
    "G": ".###.#...##....#.####...##...#.####", "H": "#...##...##...#######...##...##...#",
    "I": ".###...#....#....#....#....#...###.", "J": "..###...#....#....#....#.#..#..##..",
    "K": "#...##..#.#.#..##...#.#..#..#.#...#", "L": "#....#....#....#....#....#....#####",
    "M": "#...###.###.#.##.#.##...##...##...#", "N": "#...##...###..##.#.##..###...##...#",
    "O": ".###.#...##...##...##...##...#.###.", "P": "####.#...##...#####.#....#....#....",
    "Q": ".###.#...##...##...##.#.##..#..##.#", "R": "####.#...##...#####.#.#..#..#.#...#",
    "S": ".#####....#.....###.....#....#####.", "T": "#####..#....#....#....#....#....#..",
    "U": "#...##...##...##...##...##...#.###.", "V": "#...##...##...##...##...#.#.#...#..",
    "W": "#...##...##...##.#.##.#.##.#.#.#.#.", "X": "#...##...#.#.#...#...#.#.#...##...#",
    "Y": "#...##...##...#.#.#...#....#....#..", "Z": "#####....#...#...#...#...#....#####",
    "0": ".###.#...##..###.#.###..##...#.###.", "1": "..#...##....#....#....#....#...###.",
    "2": ".###.#...#....#...#...#...#...#####", "3": "#####...#...#.....#.....##...#.###.",
    "4": "...#...##..#.#.#..#.#####...#....#.", "5": "######....####.....#....##...#.###.",
    "6": "..##..#...#....####.#...##...#.###.", "7": "#####....#...#...#...#....#....#...",
    "8": ".###.#...##...#.###.#...##...#.###.", "9": ".###.#...##...#.####....#...#..##..",
    " ": "." * 35, ":": "......##...##........##...##.......", "-": "...............#####...............",
    "<": "...#...#...#...#.....#.....#.....#.", ">": ".#.....#.....#.....#...#...#...#...",
    "+": ".......#....#..#####..#....#.......", "%": "##...##..#...#...#...#...#..##...##",
    ".": "..........................##...##..", "/": ".........#...#...#...#...#.........",
    "'": ".##....#...#.......................", "~": "...........#...#.#.#...#...........",
    "#": ".#.#..#.#.#####.#.#.#####.#.#..#.#.", "=": "..........#####.....#####..........",
    "!": "..#....#....#....#.........#....#..", "?": ".###.#...#....#...#...#.........#..",
    ",": ".....................##....#...#...", "(": "...#...#...#....#....#.....#.....#.",
    ")": ".#.....#.....#....#....#...#...#...", "*": ".......#..#.#.#.###.#.#.#..#.......",
    "a": "...........###.....#.#####...#.####", "b": "#....#....#.##.##..##...##...#####.",
    "c": "...........###.#....#....#...#.###.", "d": "....#....#.##.##..###...##...#.####",
    "e": "...........###.#...#######.....###.", "f": "..##..#..#.#...###...#....#....#...",
    "g": ".....####.#...##...#.####....#.###.", "h": "#....#....#.##.##..##...##...##...#",
    "i": "..#........##....#....#....#...###.", "j": "...#........##....#....#.#..#..##..",
    "k": "#....#....#..#.#.#..##...#.#..#..#.", "l": ".##....#....#....#....#....#...###.",
    "m": "..........##.#.#.#.##.#.##...##...#", "n": "..........#.##.##..##...##...##...#",
    "o": "...........###.#...##...##...#.###.", "p": "..........####.#...#####.#....#....",
    "q": "...........##.##..##.####....#....#", "r": "..........#.##.##..##....#....#....",
    "s": "...........###.#.....###.....#####.", "t": ".#....#...###...#....#....#..#..##.",
    "u": "..........#...##...##...##..##.##.#", "v": "..........#...##...##...#.#.#...#..",
    "w": "..........#...##...##.#.##.#.#.#.#.", "x": "..........#...#.#.#...#...#.#.#...#",
    "y": "..........#...##...#.####....#.###.", "z": "..........#####...#...#...#...#####",
}


def _glyph(ch):
    g = GLYPHS.get(ch)
    if g is None:
        g = GLYPHS.get(ch.upper(), GLYPHS["?"])
    g = (g + "." * 35)[:35]
    return [[g[r * 5 + c] == "#" for c in range(5)] for r in range(7)]


for _k, _v in GLYPHS.items():
    assert len(_v) in (34, 35), (_k, len(_v))


def dm_width(text):
    return len(text) * CP - (CP - (5 * PITCH - (PITCH - DOT)))


def dm_draw(d, x, y, text, fill, pitch=PITCH, dot=DOT, cp=None):
    """Dot-matrix text: top-left at (x, y). pitch = dot pitch, dot = dot size, cp = character pitch."""
    cp = cp if cp is not None else (CP if pitch == PITCH else 6 * pitch)
    for i, ch in enumerate(text):
        if ch == " ":
            continue
        g = _glyph(ch)
        for r in range(7):
            for c in range(5):
                if g[r][c]:
                    x0 = x + i * cp + c * pitch
                    y0 = y + r * pitch
                    d.rectangle([x0, y0, x0 + dot - 1, y0 + dot - 1] if isinstance(x0, int) and dot == int(dot)
                                else [x0, y0, x0 + dot, y0 + dot], fill=fill)


def dm_ink(im, x, y, text, ink=INK, alpha=255, shadow=True):
    """Crisp 1x LCD text on an RGBA image, with the faint shadow LCD ink throws on the reflector behind it."""
    if shadow:
        sh = Image.new("RGBA", im.size, (0, 0, 0, 0))
        dm_draw(ImageDraw.Draw(sh), x + 1, y + 1, text, (20, 30, 22, int(alpha * 0.16)))
        im.alpha_composite(sh)
    lay = Image.new("RGBA", im.size, (0, 0, 0, 0))
    dm_draw(ImageDraw.Draw(lay), x, y, text, tuple(ink) + (alpha,))
    im.alpha_composite(lay)


# ------------------------------------------------------------------------------------------------------------------
# Small helpers
# ------------------------------------------------------------------------------------------------------------------
def rgba(rgb, a=255):
    return tuple(rgb) + (a,)


def argb(rgb, a=255):
    return "%02x%02x%02x%02x" % (a, rgb[0], rgb[1], rgb[2])


def mix(c1, c2, t):
    return tuple(int(round(c1[i] + (c2[i] - c1[i]) * t)) for i in range(3))


def linear(w, h, c1, c2, angle_deg=90):
    a = math.radians(angle_deg)
    dx, dy = math.cos(a), math.sin(a)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    proj = xx * dx + yy * dy
    corners = [0.0, w * dx, h * dy, w * dx + h * dy]
    lo, hi = min(corners), max(corners)
    t = ((proj - lo) / (hi - lo + 1e-6))[..., None]
    c1a, c2a = np.array(c1, np.float32), np.array(c2, np.float32)
    return Image.fromarray(np.clip(c1a + (c2a - c1a) * t, 0, 255).astype(np.uint8), "RGB")


def font(path, size, weight=None):
    f = ImageFont.truetype(path, max(1, int(round(size))))
    if weight is not None:
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
    return f


def text_mask(text, fnt, stretch=1.0, shear=0.0, track=0.0):
    """Text as an L mask (at the font's own scale), stretched horizontally and sheared (italic, + leans right).
    Returns (mask, cap_top, cap_bottom) where the cap rows are measured on the result."""
    asc, desc = fnt.getmetrics()
    widths = [fnt.getlength(ch) for ch in text]
    tw = int(sum(widths) + track * max(0, len(text) - 1) + asc)
    h = asc + desc + 4
    m = Image.new("L", (tw + 8, h), 0)
    d = ImageDraw.Draw(m)
    x = 4
    for ch, w_ in zip(text, widths):
        d.text((x, 2), ch, font=fnt, fill=255)
        x += w_ + track
    bbox = m.getbbox() or (0, 0, 1, 1)
    m = m.crop((bbox[0], bbox[1], bbox[2], bbox[3]))
    w0, h0 = m.size
    nw = int(math.ceil(w0 * stretch + abs(shear) * h0)) + 2
    # output (x, y) -> input ((x - shear * (h0 - y)) / stretch, y)
    a, b, c = 1.0 / stretch, shear / stretch, -shear * h0 / stretch
    out = m.transform((nw, h0), Image.AFFINE, (a, b, c, 0, 1, 0), resample=Image.BICUBIC)
    return out


def fit_text(text, path, cap_px, width=None, stretch=1.0, shear=0.0, weight=None, track=0.0):
    """Renders text so its cap height is cap_px (at the caller's scale) and, if width is given, it is exactly that
    wide (by setting the horizontal stretch). track is extra letter spacing in output pixels. Returns an L mask."""
    big = 200
    hm = text_mask("H", font(path, big, weight))
    k = cap_px / hm.size[1]
    fnt = font(path, big * k, weight)
    if width is not None:
        m = text_mask(text, fnt, 1.0, 0.0, track)
        stretch = (width - abs(shear) * m.size[1]) / m.size[0]
    return text_mask(text, fnt, stretch, shear, track)


def paste_mask(dst, mask, xy, fill):
    lay = Image.new("RGBA", mask.size, rgba(fill))
    lay.putalpha(mask)
    dst.alpha_composite(lay, (int(round(xy[0])), int(round(xy[1]))))


def blur_shadow(mask, radius, alpha):
    a = mask.filter(ImageFilter.GaussianBlur(radius)).point(lambda v: int(v * alpha))
    sh = Image.new("RGBA", mask.size, (0, 0, 0, 255))
    sh.putalpha(a)
    return sh


# ------------------------------------------------------------------------------------------------------------------
# The rack, drawn at SS x and scaled down
# ------------------------------------------------------------------------------------------------------------------
def S(v):
    return v * SS


def rounded_mask(size, box, r):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle([S(box[0]), S(box[1]), S(box[2]), S(box[3])], radius=S(r), fill=255)
    return m


def rubber_key(big, cx, cy, w, h, led=None, lit=False, radius=0.34):
    """A grey rubber key, slightly domed, lit from the top left, with its contact shadow (on the SS canvas)."""
    x0, y0, x1, y1 = cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2
    # shadow: soft, down-right; plus a tight dark gap ring where the key leaves the panel
    sh = rounded_mask(big.size, (x0 + 0.8, y0 + 1.6, x1 + 1.2, y1 + 2.4), h * radius)
    big.alpha_composite(blur_shadow(sh, S(1.6), 0.85))
    ring = rounded_mask(big.size, (x0 - 0.9, y0 - 0.7, x1 + 0.9, y1 + 0.9), h * (radius + 0.04))
    big.alpha_composite(blur_shadow(ring, S(0.5), 0.75))
    bw, bh = int(S(w)), int(S(h))
    yy, xx = np.mgrid[0:bh, 0:bw].astype(np.float32)
    u = (xx + 0.5) / bw * 2 - 1        # -1 .. 1 across
    v = (yy + 0.5) / bh * 2 - 1        # -1 .. 1 down
    base = np.array(KEY_HI, np.float32) * (1 - (v + 1) / 2)[..., None] + np.array(KEY_LO, np.float32) * ((v + 1) / 2)[..., None]
    dome = 1.0 - 0.10 * np.clip(np.abs(u) ** 6, 0, 1) - 0.18 * np.clip(v, 0, 1) ** 3
    spec = 14.0 * np.exp(-(((u + 0.35) / 0.5) ** 2 + ((v + 0.55) / 0.35) ** 2))
    col = base * dome[..., None] + spec[..., None]
    rng = np.random.default_rng(int(cx * 7 + cy))
    col += rng.normal(0, 1.2, col.shape[:2])[..., None]
    body = Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    m = Image.new("L", (bw, bh), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, bw - 1, bh - 1], radius=S(h * radius), fill=255)
    big.paste(body, (int(S(x0)), int(S(y0))), m)
    d = ImageDraw.Draw(big, "RGBA")
    d.rounded_rectangle([S(x0), S(y0), S(x1), S(y1)], radius=S(h * radius), outline=(70, 70, 68, 200), width=SS)
    d.rounded_rectangle([S(x0 + 1.0), S(y0 + 0.8), S(x1 - 1.0), S(y1 - 1.2)], radius=S(h * max(0.05, radius - 0.06)), outline=(255, 255, 250, 46),
                        width=int(SS * 0.8))
    if led is not None:
        lx, ly = cx, cy + h * 0.08
        r = 1.7
        d.ellipse([S(lx - r - 0.5), S(ly - r - 0.5), S(lx + r + 0.5), S(ly + r + 0.5)], fill=(60, 58, 56, 255))
        d.ellipse([S(lx - r), S(ly - r), S(lx + r), S(ly + r)], fill=rgba(LED_OFF))
        d.ellipse([S(lx - r * 0.5), S(ly - r * 0.7), S(lx), S(ly - r * 0.1)], fill=(150, 80, 76, 120))
        if lit:
            led_glow(big, lx, ly)


def led_glow(big, lx, ly, col=LED_RED, r=1.7, spread=7.0):
    g = Image.new("RGBA", big.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(g)
    gd.ellipse([S(lx - spread), S(ly - spread * 0.8), S(lx + spread), S(ly + spread * 0.8)], fill=rgba(col, 120))
    g = g.filter(ImageFilter.GaussianBlur(S(2.6)))
    big.alpha_composite(g)
    d = ImageDraw.Draw(big, "RGBA")
    d.ellipse([S(lx - r), S(ly - r), S(lx + r), S(ly + r)], fill=rgba(col))
    d.ellipse([S(lx - r * 0.55), S(ly - r * 0.55), S(lx + r * 0.55), S(ly + r * 0.55)], fill=(255, 190, 170, 255))


def screw(big, x, y, r=4.6):
    sh = Image.new("L", big.size, 0)
    ImageDraw.Draw(sh).ellipse([S(x - r + 0.6), S(y - r + 1.2), S(x + r + 0.8), S(y + r + 1.4)], fill=255)
    big.alpha_composite(blur_shadow(sh, S(0.9), 0.8))
    n = int(S(2 * r))
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    u, v = (xx + 0.5) / n * 2 - 1, (yy + 0.5) / n * 2 - 1
    rr = np.sqrt(u * u + v * v)
    shade = 24 + 34 * np.exp(-(((u + 0.38) / 0.42) ** 2 + ((v + 0.42) / 0.36) ** 2)) - 10 * np.clip(rr, 0, 1) ** 2
    shade -= 8 * np.clip(v, 0, 1)
    head = Image.fromarray(np.clip(np.stack([shade, shade, shade * 1.04], -1), 0, 255).astype(np.uint8), "RGB").convert("RGBA")
    m = Image.new("L", (n, n), 0)
    ImageDraw.Draw(m).ellipse([0, 0, n - 1, n - 1], fill=255)
    big.paste(head, (int(S(x - r)), int(S(y - r))), m)
    d = ImageDraw.Draw(big, "RGBA")
    d.ellipse([S(x - r), S(y - r), S(x + r), S(y + r)], outline=(8, 8, 9, 220), width=SS)
    # Phillips recess, turned a little
    a = math.radians(24)
    for k in range(2):
        aa = a + k * math.pi / 2
        dx, dy = math.cos(aa) * r * 0.62, math.sin(aa) * r * 0.62
        d.line([S(x - dx), S(y - dy), S(x + dx), S(y + dy)], fill=(4, 4, 5, 255), width=int(S(1.25)))
        d.line([S(x - dx + 0.35), S(y - dy + 0.45), S(x + dx + 0.35), S(y + dy + 0.45)], fill=(80, 80, 84, 70), width=int(S(0.4)))


def ear_slot(big, cx, cy, w=31, h=15):
    x0, y0, x1, y1 = cx - w / 2, cy - h / 2, cx + w / 2, cy + h / 2
    d = ImageDraw.Draw(big, "RGBA")
    d.rounded_rectangle([S(x0), S(y0), S(x1), S(y1)], radius=S(h / 2), fill=(5, 5, 6, 255))
    # the rack rail seen through the slot (dark metal, a faint lit edge)
    d.rounded_rectangle([S(x0 + 2), S(y0 + 3), S(x1 - 2), S(y1 - 1.5)], radius=S(h / 2 - 2), fill=(16, 16, 18, 255))
    # the slot's walls: top wall in shadow, bottom lip catches the light
    d.arc([S(x0), S(y0), S(x0 + h), S(y1)], 90, 270, fill=(70, 72, 74, 160), width=SS)
    d.line([S(x0 + h / 2), S(y1 - 0.2), S(x1 - h / 2), S(y1 - 0.2)], fill=(96, 98, 100, 170), width=SS)
    d.arc([S(x1 - h), S(y0), S(x1), S(y1)], -90, 90, fill=(70, 72, 74, 110), width=SS)


def headroom(big, d):
    f = None
    for k, (y, t) in enumerate(zip(HR_ROWS, HR_TEXT)):
        m = fit_text(t, F_MONT, S(6.6), weight=540)
        paste_mask(big, m, (S(HR_LABEL_R) - m.size[0], S(y) - m.size[1] / 2), WHITE)
        col = (120, 22, 20) if k == 0 else (26, 64, 34)
        lx, ly, r = HR_LED_X, y, 3.1
        d.ellipse([S(lx - r - 0.9), S(ly - r - 0.9), S(lx + r + 0.9), S(ly + r + 0.9)], fill=(6, 6, 7, 255))
        d.ellipse([S(lx - r), S(ly - r), S(lx + r), S(ly + r)], fill=rgba(col))
        d.ellipse([S(lx - r * 0.6), S(ly - r * 0.7), S(lx - r * 0.0), S(ly - r * 0.1)], fill=(255, 255, 255, 60))
    _ = f


def small_caps(pieces, path, cap, width, shear=0.0, track=0.0, weight=None):
    """Small-caps lettering on one baseline: pieces = [(text, size factor)]; the whole word stretched to width and
    sheared (italic). Returns an L mask whose top is the tallest cap's top."""
    big = 200
    hm = text_mask("H", font(path, big, weight))
    k0 = cap / hm.size[1]
    fonts_ = [font(path, big * k0 * f, weight) for _t, f in pieces]
    tot = sum(sum(fn.getlength(ch) + track * SS for ch in t) for (t, _f), fn in zip(pieces, fonts_))
    hgt = int(cap * 1.6) + 8
    m = Image.new("L", (int(tot + cap), hgt), 0)
    d = ImageDraw.Draw(m)
    x, base = 2.0, cap + 4
    for (t, _f), fn in zip(pieces, fonts_):
        for ch in t:
            d.text((x, base), ch, font=fn, fill=255, anchor="ls")
            x += fn.getlength(ch) + track * SS
    bbox = m.getbbox()
    top = base - cap - 1
    m = m.crop((bbox[0], int(top), bbox[2], bbox[3]))
    w0, h0 = m.size
    st = (width - abs(shear) * h0) / w0
    return m.transform((int(w0 * st + abs(shear) * h0) + 2, h0), Image.AFFINE, (1 / st, shear / st, -shear * h0 / st, 0, 1, 0),
                       resample=Image.BICUBIC)


def wordmark(big):
    """QUAD DREAMZ in extended extra-bold italic: teal-blue, lighter at the top, with a thin dark outline."""
    m = small_caps([("Q", 1.0), ("UAD", 0.80), (" ", 0.55), ("D", 1.0), ("REAMZ", 0.80)], F_ARCH, S(WM_CAP),
                   S(WM_X1 - WM_X0), shear=0.20, track=-1.0)
    x, y = S(WM_X0), S(WM_TOP)
    pad = SS * 2
    mm = Image.new("L", (m.size[0] + 2 * pad, m.size[1] + 2 * pad), 0)
    mm.paste(m, (pad, pad))
    outline = mm.filter(ImageFilter.MaxFilter(2 * int(SS * 0.7) + 1))
    # knock the blue rule out round the letters
    knock = outline.filter(ImageFilter.MaxFilter(2 * int(SS * 1.2) + 1))
    big.alpha_composite(blur_shadow(outline, SS * 0.8, 0.7), (int(x - pad + SS * 0.6), int(y - pad + SS * 0.8)))
    paste_mask(big, outline, (x - pad, y - pad), TEAL_EDGE)
    grad = linear(mm.size[0], mm.size[1], TEAL_HI, TEAL_LO, 90).convert("RGBA")
    # a faint lit band across the upper third, as printed ink on a matte panel picks up the room light
    g = np.asarray(grad, np.float32)
    yy = np.arange(mm.size[1], dtype=np.float32)[:, None]
    g[..., :3] += (10 * np.exp(-((yy / mm.size[1] - 0.28) / 0.12) ** 2))[..., None]
    grad = Image.fromarray(np.clip(g, 0, 255).astype(np.uint8), "RGBA")
    grad.putalpha(mm)
    big.alpha_composite(grad, (int(x - pad), int(y - pad)))
    return knock, (int(x - pad), int(y - pad))


def logo(big):
    """GREASYCRATEZ, our white extended mark, where the maker's sits; G and C a size up (small caps)."""
    cap = S(LOGO_CAP)
    parts = [("G", 1.22), ("REASY", 1.0), ("C", 1.22), ("RATEZ", 1.0)]
    masks = [fit_text(t, F_MONT, cap * k, weight=900, shear=0.0) for t, k in parts]
    gap = S(0.9)
    total = sum(m.size[0] for m in masks) + gap * (len(masks) - 1)
    want = S(LOGO_X1 - LOGO_X0)
    st = want / total
    x = S(LOGO_X0)
    base = S(LOGO_TOP) + cap
    for (t, k), m in zip(parts, masks):
        m2 = m.resize((max(1, int(m.size[0] * st)), m.size[1]), Image.LANCZOS)
        y = base - m2.size[1]
        big.alpha_composite(blur_shadow(m2, SS * 0.5, 0.6), (int(x + SS * 0.4), int(y + SS * 0.6)))
        paste_mask(big, m2, (x, y), WHITE)
        x += m2.size[0] + gap * st


def italic_label(big, text, cx, cy, cap=5.4, weight=820, shear=0.22, anchor="m"):
    m = fit_text(text, F_MONT, S(cap), weight=weight, shear=shear)
    x = S(cx) - (m.size[0] / 2 if anchor == "m" else (m.size[0] if anchor == "r" else 0))
    y = S(cy) - m.size[1] / 2
    big.alpha_composite(blur_shadow(m, SS * 0.4, 0.55), (int(x + SS * 0.3), int(y + SS * 0.5)))
    paste_mask(big, m, (x, y), WHITE)
    return m.size[0] / SS


def triangle(d, cx, cy, up=True, w=22, h=10.5):
    if up:
        pts = [(cx - w / 2, cy + h / 2), (cx, cy - h / 2), (cx + w / 2, cy + h / 2)]
    else:
        pts = [(cx - w / 2, cy - h / 2), (cx, cy + h / 2), (cx + w / 2, cy - h / 2)]
    d.line([(S(x), S(y)) for x, y in pts + [pts[0]]], fill=rgba(WHITE, 235), width=int(S(1.5)), joint="curve")


def panel_paint(w, h, seed=7):
    """Matte charcoal paint: a soft vertical falloff, a broad sheen where the room light hits, a fine grain."""
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    v = yy / h
    u = xx / w
    base = np.array(PAINT_HI, np.float32) * (1 - v[..., None]) + np.array(PAINT_LO, np.float32) * v[..., None]
    sheen = 9.0 * np.exp(-(((u - 0.60) / 0.20) ** 2)) * (1.0 - 0.6 * v) + 4.0 * np.exp(-(((u - 0.12) / 0.10) ** 2))
    rng = np.random.default_rng(seed)
    n = Image.fromarray(np.clip(rng.normal(128, 40, (h // 2, w // 2)), 0, 255).astype(np.uint8), "L").resize((w, h), Image.BILINEAR)
    grain = (np.asarray(n, np.float32) - 128) / 40.0 * 1.6
    col = base + (sheen + grain)[..., None]
    return Image.fromarray(np.clip(col, 0, 255).astype(np.uint8), "RGB").convert("RGBA")


def lcd_window(big, d, glass_hi=RGLASS_HI, glass_lo=RGLASS_LO):
    """The recessed LCD: a dark bezel sunk into the panel, the glass set deeper still."""
    bx0, by0, bx1, by1 = LCD_BEZ
    gx0, gy0, gx1, gy1 = LCD_GLASS
    d.rectangle([S(bx0), S(by0), S(bx1), S(by1)], fill=(14, 14, 15, 255))
    # bezel walls: top / left in shadow, bottom / right catch light (it is recessed)
    for k in range(int(S(2.2))):
        a = int(150 * (1 - k / S(2.2)))
        d.line([S(bx0) + k, S(by1) - k, S(bx1) - k, S(by1) - k], fill=(110, 112, 116, a // 2))
        d.line([S(bx1) - k, S(by0) + k, S(bx1) - k, S(by1) - k], fill=(90, 92, 96, a // 3))
        d.line([S(bx0) + k, S(by0) + k, S(bx1) - k, S(by0) + k], fill=(0, 0, 0, a))
        d.line([S(bx0) + k, S(by0) + k, S(bx0) + k, S(by1) - k], fill=(0, 0, 0, a))
    d.rectangle([S(bx0 + 3), S(by0 + 3), S(bx1 - 3), S(by1 - 3)], fill=(24, 25, 26, 255))
    gw, gh = int(S(gx1 - gx0)), int(S(gy1 - gy0))
    gl = np.asarray(linear(gw, gh, glass_hi, glass_lo, 90), np.float32)
    yy, xx = np.mgrid[0:gh, 0:gw].astype(np.float32)
    # a soft reflection streak across the glass, and the bezel's shadow on its top edge
    refl = 9 * np.exp(-((((xx / gw) * 0.9 + (yy / gh) * 0.5) - 0.42) / 0.12) ** 2)
    edge = -26 * np.exp(-yy / S(3.0)) - 14 * np.exp(-xx / S(2.5))
    gl = gl + (refl + edge)[..., None]
    big.paste(Image.fromarray(np.clip(gl, 0, 255).astype(np.uint8), "RGB"), (int(S(gx0)), int(S(gy0))))


def rack_lcd_text(lines):
    """The rack window's dot-matrix text, drawn at 6x and returned as an RGBA layer at 1x the rack size."""
    K = 6
    lay = Image.new("RGBA", (RW * K, RH * K), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    for (y, t) in zip((RL_Y1, RL_Y2), lines):
        if t:
            dm_draw(d, RL_X * K, y * K, t, rgba(INK), pitch=RL_PITCH * K, dot=RL_PITCH * K * 0.82, cp=6 * RL_PITCH * K)
    return lay.resize((RW, RH), Image.LANCZOS)


def lcd_line_strip(texts, w=None, h=None):
    """One frame per text: line 2 of the rack window, drawn like rack_lcd_text (for an Image film strip)."""
    K = 6
    x0, y0 = int(LCD_GLASS[0] + 2), int(RL_Y2 - 2)
    w = w or int(LCD_GLASS[2] - 2 - x0)
    h = h or 16
    frames = []
    for t in texts:
        lay = Image.new("RGBA", (w * K, h * K), (0, 0, 0, 0))
        dm_draw(ImageDraw.Draw(lay), (RL_X - x0) * K, (RL_Y2 - y0) * K, t, rgba(INK), pitch=RL_PITCH * K, dot=RL_PITCH * K * 0.82,
                cp=6 * RL_PITCH * K)
        frames.append(lay.resize((w, h), Image.LANCZOS))
    return strip_of(frames), (x0, y0, w, h)


def draw_rack(lit=(), lcd=("", "")):
    """The front panel (RW x RH, RGBA). lit: function-key labels whose LED is on. lcd: the two baked LCD lines."""
    big = Image.new("RGBA", (S(RW), S(RH)), (0, 0, 0, 0))
    paint = panel_paint(S(RW), S(RH))
    pm = Image.new("L", paint.size, 0)
    ImageDraw.Draw(pm).rounded_rectangle([0, 0, S(RW) - 1, S(RH) - 1], radius=S(2.5), fill=255)
    big.paste(paint, (0, 0), pm)
    d = ImageDraw.Draw(big, "RGBA")
    # edge bevel: a lit top edge, a dark bottom edge, the folded ends
    for k in range(int(S(1.6))):
        a = 1 - k / S(1.6)
        d.line([S(2), k, S(RW - 2), k], fill=(150, 152, 156, int(120 * a)))
        d.line([S(2), S(RH) - 1 - k, S(RW - 2), S(RH) - 1 - k], fill=(0, 0, 0, int(200 * a)))
        d.line([k, S(2), k, S(RH - 2)], fill=(120, 122, 126, int(70 * a)))
        d.line([S(RW) - 1 - k, S(2), S(RW) - 1 - k, S(RH - 2)], fill=(0, 0, 0, int(140 * a)))
    for x, y in EAR_SLOTS:
        ear_slot(big, x, y)
    for x, y in SCREWS:
        screw(big, x, y)
    d = ImageDraw.Draw(big, "RGBA")
    headroom(big, d)
    # the blue rule, then the wordmark knocked out of it; the white mark; the tag line
    knock, kxy = None, None
    rule = Image.new("RGBA", big.size, (0, 0, 0, 0))
    ImageDraw.Draw(rule).line([S(LOGO_X0), S(RULE_Y), S(SUB_X1), S(RULE_Y)], fill=rgba(TEAL_LINE, 235), width=int(S(0.9)))
    tmp = Image.new("RGBA", big.size, (0, 0, 0, 0))
    knock, kxy = wordmark(tmp)
    kfull = Image.new("L", big.size, 0)
    kfull.paste(knock, kxy)
    ra = np.asarray(rule.getchannel("A"), np.float32) * (1 - np.asarray(kfull, np.float32) / 255)
    rule.putalpha(Image.fromarray(ra.astype(np.uint8)))
    big.alpha_composite(rule)
    big.alpha_composite(tmp)
    logo(big)
    sub = fit_text("20K BANDWIDTH SIMULTANEOUS CRATE-DUG EFFECTS PROCESSOR", F_BCBI, S(SUB_CAP), width=S(SUB_X1 - SUB_X0),
                   shear=0.0)
    paste_mask(big, sub, (S(SUB_X0), S(SUB_TOP)), WHITE)
    # knob labels (the knobs themselves are live film strips; their contact shadows are in the strips)
    for (x, _y), t in zip(KNOB_C, ("INPUT", "OUTPUT")):
        italic_label(big, t, x, KNOB_LBL_Y, cap=5.6)
    # LCD
    d = ImageDraw.Draw(big, "RGBA")
    lcd_window(big, d)
    # PAGE / VALUE
    for x, t in zip(PV_X, ("PAGE", "VALUE")):
        rubber_key(big, x, ROW_TOP, KEY_W, KEY_H)
        rubber_key(big, x, ROW_BOT, KEY_W, KEY_H)
        d = ImageDraw.Draw(big, "RGBA")
        triangle(d, x, TRI_UP_Y, True)
        triangle(d, x, TRI_DN_Y, False)
        italic_label(big, t, x, LBL_MID_Y, cap=6.6, weight=860)
    # the function keys
    for k, x in enumerate(FN_X):
        rubber_key(big, x, ROW_TOP, KEY_W, KEY_H, led=True, lit=FN_TOP[k] in lit)
        rubber_key(big, x, ROW_BOT, KEY_W, KEY_H, led=True, lit=FN_BOT[k] in lit)
        italic_label(big, FN_TOP[k], x, LBL_TOP_Y, cap=5.4)
        italic_label(big, FN_BOT[k], x, LBL_MID_Y, cap=5.4)
    # POWER
    italic_label(big, "POWER", POWER_C[0], POWER_C[1] - 14.5, cap=4.6)
    pk = POWER_C
    x0, y0, x1, y1 = pk[0] - POWER_W / 2, pk[1] - POWER_H / 2, pk[0] + POWER_W / 2, pk[1] + POWER_H / 2
    d = ImageDraw.Draw(big, "RGBA")
    d.rounded_rectangle([S(x0 - 1.4), S(y0 - 1.4), S(x1 + 1.4), S(y1 + 1.4)], radius=S(1.5), fill=(8, 8, 9, 255))
    rubber_key(big, pk[0], pk[1], POWER_W, POWER_H, radius=0.16)
    d = ImageDraw.Draw(big, "RGBA")
    # the Plus badge: a printed teal box, our model code
    bx0, by0, bx1, by1 = BADGE
    d.rectangle([S(bx0), S(by0), S(bx1), S(by1)], fill=rgba(TEAL_LO, 34), outline=rgba(TEAL_LINE, 230), width=int(S(0.9)))
    pm_ = fit_text("PLUS", F_ARCH, S(8.2), shear=0.22, width=S(36))
    paste_mask(big, pm_, (S(bx0 + 4), S(by0 + 3.0)), TEAL_HI)
    gm = fit_text("GC-QD4", F_MONT, S(4.6), weight=760, shear=0.2)
    paste_mask(big, gm, (S(bx1 - 4) - gm.size[0], S(by1 - 3.2) - gm.size[1]), WHITE)
    tm = fit_text("SIMULTANEOUS", F_BCBI, S(3.4), width=S(34))
    paste_mask(big, tm, (S(bx1 - 4) - tm.size[0], S(by0 + 3.4)), WHITE)
    rack = big.resize((RW, RH), Image.LANCZOS)
    rack.alpha_composite(rack_lcd_text(lcd))
    return rack


def knob_strip(frames=101, size=64, sweep=300.0):
    """The rack's collet knob, seen from the front: a black skirt with 10 deep flutes, a rounded top, a short cream pill
    pointer at the edge of the top. Drawn as a lit height map (light from the top left); the flutes and the pointer turn
    with the knob, the light does not."""
    K = 4
    n = size * K
    c = n / 2
    cyk = n / 2 - K * 1.5
    R = KNOB_R * K
    rt = R * 0.80
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    dx, dy = xx + 0.5 - c, yy + 0.5 - cyk
    r = np.sqrt(dx * dx + dy * dy)
    th = np.arctan2(dy, dx)
    L = np.array([-0.52, -0.62, 0.59], np.float32)
    L /= np.linalg.norm(L)
    Hv = L + np.array([0, 0, 1], np.float32)
    Hv /= np.linalg.norm(Hv)
    sh = Image.new("L", (n, n), 0)
    ImageDraw.Draw(sh).ellipse([c - R + K * 1.0, cyk - R + K * 2.4, c + R + K * 2.4, cyk + R + K * 3.6], fill=255)
    shadow = blur_shadow(sh, K * 2.6, 0.9)
    strip = Image.new("RGBA", (size, size * frames), (0, 0, 0, 0))
    for fi in range(frames):
        t = fi / (frames - 1)
        rot = math.radians(-90 - sweep / 2 + sweep * t)
        ph = th - rot
        groove = np.clip(-np.cos(10 * ph), 0, 1) ** 1.5           # 1 in the middle of a flute
        edge_r = R * (1 - 0.07 * groove)
        # height: a slightly domed top with a rounded edge, then the fluted cone down to the panel
        hr = np.clip(r / rt, 0, 1.5)
        top = 1.0 + 0.05 * (1 - hr ** 2)
        e0 = 0.80
        round_edge = np.where(hr > e0, np.sqrt(np.clip(1 - ((hr - e0) / (1 - e0)) ** 2, 0, 1)), 1.0)
        h_top = 0.82 + (top - 0.82) * round_edge
        side_t = np.clip((r - rt) / (R - rt), 0, 1)
        h_side = 0.82 * (1 - side_t) ** 0.9 - 0.16 * groove * np.clip(np.sin(np.pi * np.clip(side_t * 1.1, 0, 1)), 0, 1) ** 0.6
        h = np.where(r <= rt, h_top, h_side) * R * 0.55
        gy, gx = np.gradient(h)
        nx_, ny_, nz_ = -gx, -gy, np.ones_like(h)
        nl = np.sqrt(nx_ ** 2 + ny_ ** 2 + nz_ ** 2)
        nx_, ny_, nz_ = nx_ / nl, ny_ / nl, nz_ / nl
        lam = np.clip(nx_ * L[0] + ny_ * L[1] + nz_ * L[2], 0, 1)
        spec = np.clip(nx_ * Hv[0] + ny_ * Hv[1] + nz_ * Hv[2], 0, 1) ** 16
        alb = 0.21
        val = 255 * (alb * (0.20 + 1.15 * lam) + 0.50 * spec)
        val = val - 10 * groove * (r > rt)
        rgb = np.stack([val, val, val * 1.04], -1)
        a = np.clip((edge_r - r) / K + 0.5, 0, 1) * 255
        im = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), a]).astype(np.uint8), "RGBA")
        frame = shadow.copy()
        frame.alpha_composite(im)
        d = ImageDraw.Draw(frame, "RGBA")
        ux, uy = math.cos(rot), math.sin(rot)
        p0 = (c + ux * rt * 0.64, cyk + uy * rt * 0.64)
        p1 = (c + ux * rt * 0.90, cyk + uy * rt * 0.90)
        wpx = rt * 0.24
        d.line([p0, p1], fill=(34, 30, 26, 230), width=int(wpx + K * 1.2))
        for p in (p0, p1):
            d.ellipse([p[0] - wpx / 2 - K * 0.6, p[1] - wpx / 2 - K * 0.6, p[0] + wpx / 2 + K * 0.6, p[1] + wpx / 2 + K * 0.6],
                      fill=(34, 30, 26, 230))
        d.line([p0, p1], fill=(230, 220, 192, 255), width=int(wpx))
        for p in (p0, p1):
            d.ellipse([p[0] - wpx / 2, p[1] - wpx / 2, p[0] + wpx / 2, p[1] + wpx / 2], fill=(230, 220, 192, 255))
        q0 = (p0[0] - K * 0.5, p0[1] - K * 0.6)
        q1 = (p1[0] - K * 0.5, p1[1] - K * 0.6)
        d.line([q0, q1], fill=(255, 252, 240, 150), width=int(wpx * 0.35))
        strip.paste(frame.resize((size, size), Image.LANCZOS), (0, fi * size))
    return strip


KNOB_FRAME = 64
KNOB_CY_OFF = KNOB_FRAME / 2 - 1.5      # where the knob's centre sits in its frame


def bypass_led_img(w=56, h=34):
    """The BYPASS key's LED, lit (over the key printed in the background), and a clear 'off' image."""
    K = SS
    on = Image.new("RGBA", (w * K, h * K), (0, 0, 0, 0))
    led_glow(on, w / 2, h / 2 + KEY_H * 0.08)
    return on.resize((w, h), Image.LANCZOS), Image.new("RGBA", (w, h), (0, 0, 0, 0))


# ------------------------------------------------------------------------------------------------------------------
# The menu module (ours)
# ------------------------------------------------------------------------------------------------------------------
def page_bg():
    im = linear(W, HT, BG_TOP, BG_BOT, 90).convert("RGBA")
    d = ImageDraw.Draw(im, "RGBA")
    # a hint of the rack rails at the very edges
    for x0 in (0, W - 5):
        d.rectangle([x0, 0, x0 + 4, HT], fill=(40, 41, 44, 255))
        for y in range(10, HT, 22):
            d.rectangle([x0 + 1, y, x0 + 3, y + 7], fill=(8, 8, 9, 255))
    return im


def draw_module(im):
    x0, y0, x1, y1 = MOD
    sh = Image.new("L", im.size, 0)
    ImageDraw.Draw(sh).rounded_rectangle([x0 + 2, y0 + 5, x1 + 2, y1 + 5], radius=10, fill=255)
    im.alpha_composite(blur_shadow(sh, 7, 0.75))
    d = ImageDraw.Draw(im, "RGBA")
    d.rounded_rectangle([x0, y0, x1, y1], radius=10, fill=rgba(BEZEL), outline=(58, 60, 64, 255), width=1)
    d.rounded_rectangle([x0 + 1, y0 + 1, x1 - 1, y1 - 1], radius=9, outline=(255, 255, 255, 16), width=1)
    gx0, gy0, gx1, gy1 = GLASS
    # the window's recess
    d.rectangle([gx0 - 3, gy0 - 3, gx1 + 3, gy1 + 3], fill=(8, 8, 9, 255))
    gl = np.asarray(linear(gx1 - gx0, gy1 - gy0, GLASS_HI, GLASS_LO, 90), np.float32)
    hh, ww = gl.shape[:2]
    yy, xx = np.mgrid[0:hh, 0:ww].astype(np.float32)
    edge = -30 * np.exp(-yy / 5.0) - 16 * np.exp(-xx / 4.0) - 6 * np.exp(-(ww - xx) / 4.0)
    refl = 5 * np.exp(-((((xx / ww) * 0.5 + (yy / hh) * 0.9) - 0.30) / 0.18) ** 2)
    gl = gl + (edge + refl)[..., None]
    im.paste(Image.fromarray(np.clip(gl, 0, 255).astype(np.uint8), "RGB"), (gx0, gy0))
    # the caption on the bezel: this module is ours
    cap = "MENU  ·  THE UNIT'S LCD, BLOWN UP  ·  OURS"
    f = font(F_SEMI, 14)
    tw = d.textlength(cap, font=f) + 2.2 * (len(cap) - 1)
    x = (x0 + x1) / 2 - tw / 2
    for ch in cap:
        d.text((x, y0 + 3), ch, font=f, fill=(150, 154, 160, 255))
        x += d.textlength(ch, font=f) + 2.2


def ghost_cells(im, cols):
    """Unlit character blocks under the text, very faint, as on a real dot-matrix glass (only where cells are)."""
    lay = Image.new("RGBA", im.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    for c, cells in enumerate(cols):
        for r, _p in enumerate(cells):
            x, y = COL_X[c], ROW_Y[r]
            for ly in (T1_Y, T2_Y, V_Y):
                for i in range(16):
                    bx = x + TX + i * CP
                    d.rectangle([bx - 1, y + ly - 1, bx + 5 * PITCH - 1, y + ly + 7 * PITCH - 1], fill=(40, 60, 40, 9))
    im.alpha_composite(lay)


def wrap16(title):
    if len(title) <= 16:
        return [title]
    words = title.split(" ")
    l1 = ""
    while words and len((l1 + " " + words[0]).strip()) <= 16:
        l1 = (l1 + " " + words.pop(0)).strip()
    return [l1, " ".join(words)[:16]]


def cell_box(c, r):
    return COL_X[c], ROW_Y[r], CELL_W, CELL_H


def draw_cell_titles(im, cols, titles):
    for c, cells in enumerate(cols):
        for r, p in enumerate(cells):
            x, y = COL_X[c], ROW_Y[r]
            d = ImageDraw.Draw(im, "RGBA")
            d.rounded_rectangle([x, y, x + CELL_W - 1, y + CELL_H - 1], radius=6, outline=(40, 56, 40, 40), width=1)
            d.line([x + 8, y + V_Y - 7, x + CELL_W - 9, y + V_Y - 7], fill=(40, 56, 40, 26), width=1)
            for k, line in enumerate(wrap16(titles[p])):
                dm_ink(im, x + TX, y + (T1_Y if k == 0 else T2_Y), line)


# ------------------------------------------------------------------------------------------------------------------
# Film strips for the cells
# ------------------------------------------------------------------------------------------------------------------
def strip_of(frames_):
    s = Image.new("RGBA", (frames_[0].width, frames_[0].height * len(frames_)), (0, 0, 0, 0))
    for i, f in enumerate(frames_):
        s.paste(f, (0, i * f.height))
    return s


def text_frames(texts, w=CELL_W, h=CELL_H, y=V_Y, x=TX):
    out = []
    for t in texts:
        im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        dm_ink(im, x, y, t[:16])
        out.append(im)
    return out


def bar_frames(bipolar=False, w=CELL_W, h=CELL_H):
    """Dot-matrix bar graph: BAR_COLS columns of 5 dots, lit left to right (or out from the centre)."""
    out = []
    mid = BAR_COLS // 2
    for f in range(BAR_FRAMES):
        im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ghost = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        gd = ImageDraw.Draw(ghost)
        lit = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        ld = ImageDraw.Draw(lit)
        for col in range(BAR_COLS):
            if bipolar:
                on = (min(mid, f) <= col < max(mid, f)) or col == mid or (f == BAR_COLS and col == BAR_COLS - 1)
            else:
                on = col < f
            for row in range(1, 6):
                x0, y0 = TX + col * PITCH, V_Y + row * PITCH
                if on:
                    ld.rectangle([x0, y0, x0 + DOT - 1, y0 + DOT - 1], fill=rgba(INK))
                else:
                    gd.rectangle([x0, y0, x0 + DOT - 1, y0 + DOT - 1], fill=rgba(INK, 46))
        sh = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        sh.paste(lit, (1, 1))
        sa = sh.getchannel("A").point(lambda v: int(v * 0.16))
        sh.putalpha(sa)
        im.alpha_composite(ghost)
        im.alpha_composite(sh)
        im.alpha_composite(lit)
        out.append(im)
    return out


def veil_img(w, h):
    """LCD glass at ~85 % over the cells a configuration does not use, with the unit's own message."""
    im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    g = linear(w, h, mix(GLASS_HI, GLASS_LO, 0.25), mix(GLASS_HI, GLASS_LO, 0.75), 90).convert("RGBA")
    m = Image.new("L", (w, h), 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, w - 1, h - 1], radius=6, fill=int(255 * 0.86))
    lines = ["NOT USED IN THIS", "CONFIGURATION"]
    ty = h // 2 - (7 * PITCH * 2 + 6) // 2
    # a solid patch of glass behind the message, feathered, so nothing under it fights the words
    ImageDraw.Draw(m).rounded_rectangle([2, ty - 12, w - 3, ty + 7 * PITCH * 2 + 6 + 12], radius=6, fill=255)
    m = Image.fromarray(np.maximum(np.asarray(m), np.asarray(m.filter(ImageFilter.GaussianBlur(3)))))
    g.putalpha(m)
    im.alpha_composite(g)
    for k, t in enumerate(lines):
        dm_ink(im, (w - dm_width(t)) // 2, ty + k * (7 * PITCH + 6), t)
    return im


def geq_bar_frames(n=29, cw=20, pix=6):
    """One bar of the unit's GRAPH page: big LCD pixels, out from the 0 dB line; n frames (-14 .. +14 dB)."""
    mid = n // 2
    h = n * pix + 2
    out = []
    for f in range(n):
        im = Image.new("RGBA", (cw, h), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        for row in range(n):
            lvl = mid - row                         # +14 at the top
            val = f - mid
            on = (0 < lvl <= val) or (val <= lvl < 0) or lvl == 0
            y0 = row * pix
            for k in range(3):
                x0 = 1 + k * pix
                d.rectangle([x0, y0, x0 + pix - 2, y0 + pix - 2], fill=rgba(INK) if on else rgba(INK, 28))
        out.append(im)
    return out


# ------------------------------------------------------------------------------------------------------------------
# Layout table
# ------------------------------------------------------------------------------------------------------------------
TITLES = {
    10: "REVERB DECAY:", 23: "LEFT DELAY TIME", 24: "DELAY FEEDBACK:", 65: "MASTER EFFECTS LEVEL:",
    64: "DIRECT SIGNAL LEVEL:", 67: "PITCH OUTPUT LEVEL:", 68: "DELAY OUTPUT LEVEL:", 69: "REVERB OUTPUT LEVEL:",
    3: "CONFIGURATION:", 63: "DIRECT SIGNAL SELECT:", 66: "EQ OUTPUT LEVEL:", 4: "REVERB TYPE:",
    1: "INPUT", 0: "OUTPUT", 114: "CONVERTER:", 2: "BYPASS",
    5: "REVERB INPUT 1:", 6: "REVERB INPUT 2:", 7: "REVERB INPUT MIX", 8: "REVERB PREDELAY:", 9: "PREDELAY MIX:",
    11: "REVERB DIFFUSION", 12: "REVERB DENSITY:", 13: "LOW FREQUENCY DECAY:", 14: "HIGH FREQUENCY DECAY:",
    19: "REVERB CHORUS:", 15: "REVERB GATE:", 16: "REVERB GATE HOLD TIME:", 17: "REVERB GATE RELEASE TIME:",
    18: "REVERB GATED LEVEL:",
    20: "DELAY TYPE:", 21: "DELAY INPUT 1:", 22: "DELAY INPUT MIX:", 81: "MASTER FEEDBACK:",
    25: "RIGHT DELAY TIME", 26: "DELAY FEEDBACK RIGHT:",
    27: "PITCH MODE:", 30: "LFO SPEED:", 31: "LFO DEPTH:", 32: "PITCH FEEDBACK:", 34: "DETUNE AMOUNT:",
    28: "PITCH INPUT:", 29: "LFO WAVESHAPE:", 33: "TRIGGER FLANGE:", 35: "ROTOR STEREO SEPARATION:",
    38: "HIGH ROTOR LEVEL", 37: "ROTOR SPEED:", 36: "ROTOR MOTOR CONTROL:",
    72: "SPECTRUM SHIFT:", 73: "RING MOD OUTPUT MIX:", 74: "DEL/REVERB INPUT MIX:", 75: "RESONATOR DECAY:",
    76: "RESONATOR 1 TUNE", 77: "RESONATOR 2 TUNE", 78: "RESONATOR 3 TUNE", 79: "RESONATOR 4 TUNE",
    80: "RESONATOR 5 TUNE", 70: "PAN/TREM DEPTH", 71: "PAN/TREM SPEED",
    39: "LOW EQ FREQUENCY", 40: "LOW EQ AMPLITUDE", 50: "HI EQ FREQUENCY", 51: "HI EQ AMPLITUDE",
    44: "MID EQ FREQUENCY", 45: "MID EQ BANDWIDTH", 46: "MID EQ AMPLITUDE", 41: "LOW MID EQ FREQ",
    42: "LOW MID EQ WIDTH", 43: "LOW MID EQ AMP", 47: "HIGH MID EQ FREQ", 48: "HIGH MID EQ WDTH", 49: "HIGH MID EQ AMP",
}
TITLES[24] = "DELAY FEEDBACK:"
_REVERB_DLY_TITLE = {24: "DELAY FEEDBACK LEFT:"}
for _t in range(8):
    b = 82 + 4 * _t
    TITLES[b] = "TAP %d DELAY TIME" % (_t + 1)
    TITLES[b + 1] = "TAP %d VOLUME:" % (_t + 1)
    TITLES[b + 2] = "TAP %d PANNING:" % (_t + 1)
    TITLES[b + 3] = "TAP %d FEEDBACK:" % (_t + 1)
for _i, _n in enumerate(["16Hz", "32Hz", "62Hz", "126Hz", "250Hz", "500Hz", "1KHz", "2KHz", "4KHz", "8KHz", "16KHz"]):
    TITLES[52 + _i] = "%s BOOST/CUT" % _n

REV = {0, 1, 4, 5, 6}
DLY = ALL - {4}
ACTIVE = {10: REV, 23: DLY, 24: DLY, 67: {0, 1, 3, 5, 6}, 68: DLY, 69: REV, 66: {0, 2, 3, 4}, 4: REV,
          19: {4}, 27: {0, 3}, 30: {0, 3, 4}, 31: {0, 3, 4}, 32: {0, 3}, 34: {0, 3}, 28: {0, 3}, 29: {0, 3}, 33: {0, 3},
          35: {1}, 38: {1}, 37: {1}, 36: {1}, 72: {5}, 73: {5}, 74: {5}, 75: {6}, 76: {6}, 77: {6}, 78: {6}, 79: {6}, 80: {6}}
for _p in list(range(5, 19)):
    ACTIVE.setdefault(_p, REV)
for _p in [20, 21, 22, 81, 25, 26] + list(range(82, 114)):
    ACTIVE.setdefault(_p, DLY)
for _p in (39, 40, 50, 51, 44, 45, 46):
    ACTIVE[_p] = {0, 3, 4}
for _p in (41, 42, 43, 47, 48, 49):
    ACTIVE[_p] = {3}
for _p in range(52, 63):
    ACTIVE[_p] = {2}
BIPOLAR = {7, 9, 22, 73, 74, 34, 40, 43, 46, 49, 51} | {84 + 4 * t for t in range(8)}

REV_NAMES_2 = ["PLATE 2", "ROOM 2", "CHAMBER 2", "HALL 2", "REVERSE 2"]
DELAY_LCD = ["MONO DELAY", "STEREO DELAY", "PING PONG DELAY", "MULTI TAP DELAY"]

# tabs: name, function key, sub-tab, lit keys, LCD line 1, LCD line 2 (param, texts) , Q-Link columns, extras
TABS = [
    dict(name="QUAD", fk=0, sub=0, lit=("MIX 7", "CONFIG 6"), lcd1="CONFIGURATION:", lcd2=3,
         cols=[[10, 23, 24, 65], [64, 67, 68, 69], [3, 63, 66, 4], [1, 0, 114, 2]]),
    dict(name="REVERB", fk=1, sub=0, lit=("REVERB 1",), lcd1="REVERB TYPE:", lcd2=4,
         cols=[[4, 5, 6, 7], [8, 9, 10, 11], [12, 13, 14, 19], [15, 16, 17, 18]]),
    dict(name="DELAY", fk=2, sub=0, lit=("DELAY 2",), lcd1="DELAY TYPE:", lcd2=20,
         cols=[[20, 21, 22, 81], [23, 24, 25, 26]], hint=("PRESS DELAY KEY", "AGAIN: TAPS 1-4")),
    dict(name="TAPS 1-4", fk=2, sub=1, lit=("DELAY 2",), lcd1="DELAY TYPE:", lcd2=20,
         cols=[[82 + 4 * t + k for k in range(4)] for t in range(4)]),
    dict(name="TAPS 5-8", fk=2, sub=2, lit=("DELAY 2",), lcd1="DELAY TYPE:", lcd2=20,
         cols=[[98 + 4 * t + k for k in range(4)] for t in range(4)]),
    dict(name="PITCH", fk=3, sub=0, lit=("PITCH 3",), lcd1=" PITCH MODE:", lcd2=27,
         cols=[[27, 30, 31, 32], [34, 28, 29, 33], [35, 38, 37, 36]], hint=("PRESS PITCH KEY", "AGAIN: PLUS")),
    dict(name="PLUS", fk=3, sub=1, lit=("PITCH 3",), lcd1="CONFIGURATION:", lcd2=3,
         cols=[[72, 73, 74], [75, 76, 77, 78], [79, 80, 70, 71]], hint=("PRESS PITCH KEY", "AGAIN: PITCH")),
    dict(name="PARA", fk=4, sub=0, lit=("EQ 4",), lcd1="CONFIGURATION:", lcd2=3,
         cols=[[39, 40, 50, 51], [44, 45, 46], [41, 42, 43], [47, 48, 49]]),
    dict(name="GRAPHIC", fk=4, sub=1, lit=("EQ 4",), lcd1="CONFIGURATION:", lcd2=3,
         cols=[[52, 53, 54, 55], [56, 57, 58, 59], [60, 61, 62]], graph=True),
]
BENT_TAB = dict(name="BENT", fk=5, sub=0, lit=(), lcd=(" QUAD DREAMZ", "REV GC-57"))


def ptitle(tab, p):
    if tab["name"] == "DELAY" and p in _REVERB_DLY_TITLE:
        return _REVERB_DLY_TITLE[p]
    return TITLES[p]


def kind_of(p):
    k = PINFO[p]["kind"]
    if k == "bool":
        return "bool"
    if k == "choice":
        return "choice"
    return "num"


def choice_texts(p):
    return [str(c) for c in PINFO[p]["choices"]]


def strip_key(texts):
    """A file name for a choice strip, shared by every parameter with the same value names."""
    import hashlib
    return "lcd_%s.png" % hashlib.md5("|".join(texts).encode()).hexdigest()[:8]


def runs(configs):
    """Contiguous runs of a set of configuration indices -> enabling handles."""
    s = sorted(configs)
    out = []
    i = 0
    while i < len(s):
        j = i
        while j + 1 < len(s) and s[j + 1] == s[j] + 1:
            j += 1
        out.append((s[i], s[j]))
        i = j + 1
    return out


def enabling(lo, hi):
    return ("IndexedEnabling/%d/%d/%s" % (lo, NCONF, H(CONFIG)) if lo == hi
            else "RangedEnabling/%d/%d/%d/%s" % (lo, hi, NCONF, H(CONFIG)))


def tab_widgets(tab):
    """Every live thing on a tab, in drawing order (page pixels)."""
    wg = []
    # the rack: INPUT / OUTPUT knobs, BYPASS, LCD line 2
    for (x, y), p in zip(KNOB_C, (1, 0)):
        px, py = rp(x, y)
        wg.append(dict(kind="rknob", param=p, x=int(round(px - KNOB_FRAME / 2)), y=int(round(py - KNOB_CY_OFF)),
                       w=KNOB_FRAME, h=KNOB_FRAME))
    bx, by = rp(FN_X[5], ROW_BOT)
    wg.append(dict(kind="bypass", param=2, x=int(round(bx - 28)), y=int(round(by - 17)), w=56, h=34))
    lp = tab.get("lcd2")
    if lp is not None:
        if lp == 4:
            for lo, hi in runs(ALL - {4}):
                wg.append(dict(kind="rlcd", param=4, texts=choice_texts(4), when=[enabling(lo, hi)]))
            wg.append(dict(kind="rlcd", param=4, texts=REV_NAMES_2, when=[enabling(4, 4)]))
        elif lp == 20:
            wg.append(dict(kind="rlcd", param=20, texts=DELAY_LCD, when=[]))
        else:
            wg.append(dict(kind="rlcd", param=lp, texts=choice_texts(lp), when=[]))
    # the cells
    for c, cells in enumerate(tab["cols"]):
        for r, p in enumerate(cells):
            x, y, w, h = cell_box(c, r)
            k = kind_of(p)
            base = dict(param=p, x=x, y=y, w=w, h=h, col=c)
            if p == 4:
                for lo, hi in runs(ALL - {4}):
                    wg.append(dict(base, kind="choice", texts=choice_texts(4), when=[enabling(lo, hi)]))
                wg.append(dict(base, kind="choice", texts=REV_NAMES_2, when=[enabling(4, 4)]))
            elif k == "choice":
                wg.append(dict(base, kind="choice", texts=choice_texts(p), when=[]))
            elif k == "bool":
                wg.append(dict(base, kind="bool", when=[]))
            else:
                wg.append(dict(base, kind="num", bipolar=p in BIPOLAR, when=[]))
    # veils: a whole column when a configuration uses none of it, else the cells it does not use
    for c, cells in enumerate(tab["cols"]):
        col_cfgs = set()
        cell_cfgs = {}
        for cfg in range(NCONF):
            off = [r for r, p in enumerate(cells) if cfg not in ACTIVE.get(p, ALL)]
            if off and len(off) == len(cells):
                col_cfgs.add(cfg)
            else:
                for r in off:
                    cell_cfgs.setdefault(r, set()).add(cfg)
        x, y, _w, _h = cell_box(c, 0)
        ch = ROW_Y[len(cells) - 1] + CELL_H - ROW_Y[0]
        for lo, hi in runs(col_cfgs):
            wg.append(dict(kind="veil", param=None, x=x, y=y, w=CELL_W, h=ch, img="veil_%d.png" % ch, when=[enabling(lo, hi)],
                           cfgs=set(range(lo, hi + 1)), col=c))
        for r, cfgs in sorted(cell_cfgs.items()):
            xx, yy, _w, _h = cell_box(c, r)
            for lo, hi in runs(cfgs):
                wg.append(dict(kind="veil", param=None, x=xx, y=yy, w=CELL_W, h=CELL_H, img="veil_%d.png" % CELL_H,
                               when=[enabling(lo, hi)], cfgs=set(range(lo, hi + 1)), col=c))
    # the empty column: a live CONFIGURATION readout, and a hint to the sub-tabs
    if 0 < len(tab["cols"]) < 4 and not tab.get("graph"):
        c = len(tab["cols"])
        x, y, _w, _h = cell_box(c, 0)
        wg.append(dict(kind="cfgshow", param=CONFIG, x=x, y=y, w=CELL_W, h=CELL_H, texts=choice_texts(CONFIG)))
    if tab.get("graph"):
        gx0 = COL_X[3] + 14
        for i, p in enumerate(range(52, 63)):
            wg.append(dict(kind="geq", param=p, x=gx0 + i * 24, y=ROW_Y[0] + 42, w=20, h=29 * 6 + 2))
    return wg


def qrects(tab):
    out = []
    for c, cells in enumerate(tab["cols"]):
        x0, y0 = COL_X[c], ROW_Y[0]
        y1 = ROW_Y[len(cells) - 1] + CELL_H
        out.append("%d %d %d %d" % (x0 - 7, y0 - 7, CELL_W + 14, y1 - y0 + 14))
    return out


# ------------------------------------------------------------------------------------------------------------------
# TUI
# ------------------------------------------------------------------------------------------------------------------
FONT_NAME = "Titillium Web"


def label(kind, colour, height, just="right verticallyCentred", style="SemiBold"):
    return Obj([("version", 1),
                ("textStyle", obj(("version", 1),
                                  ("font", obj(("version", 1), ("name", FONT_NAME), ("style", style), ("height", float(height)))),
                                  ("colour", colour), ("justification", just), ("case", "Original"))),
                ("type", kind), ("handleName", "Data")])


def focus_child(w, h, accent=INK):
    return entry("focus", "Focus", obj(("version", 1), ("backgroundColour", "16203020"), ("outlineColour", argb(accent)),
                                       ("backgroundInset", 2.0), ("outlineThickness", 1.0)),
                 "0 0 %d %d" % (w, h), "No", "Show", "WhenFocussed")


def acts(double_click=True):
    a = [action("Mouse Down", "Q-Link", "Data", "")]
    if double_click:
        a.append(action("Double Click", "Show Overlay", "Data", "knob overlay"))
    a.append(action("Enter Pressed", "Show Overlay", "Data", "knob overlay"))
    return a


def cell_def(wd, strip, frames):
    k = wd["kind"]
    w, h = wd["w"], wd["h"]
    kids = [focus_child(w, h)]
    if k == "bool":
        kids.append(entry("toggle", "Button", button_data("lcd_on.png", "lcd_off.png", 1, 1), "0 %d %d %d" % (V_Y - 8, w, 7 * PITCH + 14),
                          "No", "Show", "Always"))
        return component_definition(acts(False), kids, "00000000")
    kids.append(entry("lcd", "Knob", knob_filmstrip_data(strip, frames, drag="Horizontal"), "0 0 %d %d" % (w, h), "No", "Show", "Always"))
    if k == "num":
        kids.append(entry("value", "Label", label("Value", argb(INK), 21.0), "%d %d %d %d" % (LBL_X, V_Y - 4, LBL_W, 7 * PITCH + 8),
                          "No", "Show", "Always"))
    return component_definition(acts(), kids, "00000000")


def rack_knob_def():
    kids = [focus_child(KNOB_FRAME, KNOB_FRAME, WHITE),
            entry("knob", "Knob", knob_filmstrip_data("knob_rack.png", 101), "0 0 %d %d" % (KNOB_FRAME, KNOB_FRAME), "No", "Show", "Always")]
    return component_definition(acts(), kids, "00000000")


def widget_strip(wd):
    k = wd["kind"]
    if k == "num":
        return ("bar_bi.png" if wd["bipolar"] else "bar_uni.png"), BAR_FRAMES
    if k in ("choice", "cfgshow"):
        return strip_key(wd["texts"]), len(wd["texts"])
    if k == "rlcd":
        return "r" + strip_key(wd["texts"]), len(wd["texts"])
    return None, 0


def tab_children(tab, defs, assets):
    ch = []
    for wd in tab_widgets(tab):
        k = wd["kind"]
        p = wd["param"]
        remap = [("Data", H(p))] if p is not None else []
        inv = wd.get("when") or None
        if k == "rknob":
            defs["rack_knob"] = rack_knob_def()
            ch.append(entry(PARAMS[p] + " knob", "rack_knob", obj(("version", 1), ("handleName", "Data")),
                            "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "Yes", "Hide", "Always", remap=remap))
        elif k == "bypass":
            ch.append(entry("Bypass key", "Button", button_data("bypass_on.png", "bypass_off.png", 1, 1),
                            "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "No", "Hide", "Always", remap=remap))
        elif k == "rlcd":
            strip, n = widget_strip(wd)
            x0, y0, w, h = assets["_rlcd_box"]
            data = obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", strip), ("numFrames", n), ("handleName", "Data"))
            ch.append(entry("LCD line 2 %d" % len(ch), "Image", data, "%d %d %d %d" % (x0 + RX, y0 + RY, w, h), "No", "Hide", "Always",
                            remap=remap, invalidating=inv))
        elif k in ("num", "choice", "bool"):
            strip, n = widget_strip(wd)
            name = "cell_%s_%s" % (k, (strip or "bool").split(".")[0])
            if name not in defs:
                defs[name] = cell_def(wd, strip, n)
            ch.append(entry("%s %d" % (PARAMS[p], len(ch)), name, obj(("version", 1), ("handleName", "Data")),
                            "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "Yes", "Hide", "Always", remap=remap, invalidating=inv))
        elif k == "veil":
            img = obj(("version", 2), ("imageType", "Regular"), ("colour", "0"), ("image", wd["img"]))
            ch.append(entry("veil %d" % len(ch), "Image", img, "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "No", "Hide", "Always",
                            invalidating=inv))
        elif k == "cfgshow":
            strip, n = widget_strip(wd)
            data = obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", strip), ("numFrames", n), ("handleName", "Data"))
            ch.append(entry("config readout", "Image", data, "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "No", "Hide", "Always",
                            remap=remap))
        elif k == "geq":
            data = obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", "geq_bar.png"), ("numFrames", 29),
                       ("handleName", "Data"))
            ch.append(entry("graph %d" % p, "Image", data, "%d %d %d %d" % (wd["x"], wd["y"], wd["w"], wd["h"]), "No", "Hide", "Always",
                            remap=remap))
    return ch


def build_tui(assets):
    defs = {}
    bgc = "ff141516"
    tabs = []
    for tab in TABS:
        ch = tab_children(tab, defs, assets)
        tabs.append(obj(("version", 1), ("tabName", tab["name"]), ("fnKeyIndex", tab["fk"]), ("fnKeySubIndex", tab["sub"]),
                        ("componentDefinition", component_definition([], ch, bgc, bg_image=bg_name(tab))),
                        ("qlinkBoundsData", qrects(tab))))
    # BENT: the rack's live controls, then the board's
    rack_only = dict(BENT_TAB, cols=[])
    ch = [c for c in tab_children(rack_only, defs, assets)]
    bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, lambda n: H(P[n]))
    defs.update(bdefs)
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", 5), ("fnKeySubIndex", 0),
                    ("componentDefinition", component_definition([], ch + bchildren, bgc, bg_image="bg_bent.png")),
                    ("qlinkBoundsData", brects)))
    defs["knob overlay"] = overlay_component("KnobOverlay", knob_overlay_data(False), bgc)
    replacements = []
    for i in range(len(PARAMS)):
        if PINFO[i]["kind"] in ("choice", "bool") and PINFO[i]["choices"]:
            replacements.append(obj(("key", H(i)), ("value", [str(c) for c in PINFO[i]["choices"]])))
    page = obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in defs.items()]))),
               ("replacementStrings", replacements),
               ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("tabs", tabs))
    return obj(("pageData", page))


def bg_name(tab):
    return "bg_%s.png" % tab["name"].lower().replace(" ", "").replace("-", "")


def qmap(groups):
    m = {}
    for c, params in enumerate(groups):
        for r, p in enumerate(params):
            if p is not None:
                m[13 + c - 4 * r] = p
    return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))


def build_qlinks():
    entries = []
    for tab in TABS:
        entries.append(obj(("Tab", tab["fk"] + 1), ("SubTab", tab["sub"] + 1), ("Bank Direction", "Column"),
                           ("Q-Links", qmap(tab["cols"]))))
    bent_cols = [[P[n] for n in col] for col in bent_spec.qlink_columns(bent_spec.SPEC)]
    entries.append(obj(("Tab", 6), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(bent_cols))))
    prog = qmap(TABS[0]["cols"])
    return obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("Screen Mode Q-Links", obj(("version", 4), ("map", entries))),
               ("Program Mode Q-Links", prog))


# ------------------------------------------------------------------------------------------------------------------
# Backgrounds
# ------------------------------------------------------------------------------------------------------------------
def tab_background(tab):
    im = page_bg()
    draw_module(im)
    draw_cell_titles(im, tab["cols"], {p: ptitle(tab, p) for col in tab["cols"] for p in col})
    if len(tab["cols"]) < 4:
        c = len(tab["cols"])
        x = COL_X[c]
        if tab.get("graph"):
            dm_ink(im, x + TX, ROW_Y[0] + T1_Y, "  EQ GRAPH  (dB)")
            gx0 = COL_X[3] + 14
            gy0 = ROW_Y[0] + 42
            d = ImageDraw.Draw(im, "RGBA")
            for k, t in ((0, "+14"), (14, "  0"), (28, "-14")):
                pass
            for i, t in enumerate(["16", "32", "62", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"]):
                tx = gx0 + i * 24 + 10 - len(t) * 3
                lay = Image.new("RGBA", im.size, (0, 0, 0, 0))
                dm_draw(ImageDraw.Draw(lay), tx, gy0 + 29 * 6 + 10, t, rgba(INK), pitch=1, dot=1, cp=6)
                im.alpha_composite(lay)
            d.line([gx0 - 4, gy0 + 14 * 6 + 2, gx0 + 11 * 24, gy0 + 14 * 6 + 2], fill=rgba(INK, 40), width=1)
            dm_ink(im, x + TX, ROW_Y[3] + T2_Y, "PRESS EQ KEY")
            dm_ink(im, x + TX, ROW_Y[3] + V_Y, "AGAIN: PARA")
        else:
            y = ROW_Y[0]
            dm_ink(im, x + TX, y + T1_Y, "CONFIGURATION:")
            if tab.get("hint"):
                dm_ink(im, x + TX, ROW_Y[3] + T2_Y, tab["hint"][0])
                dm_ink(im, x + TX, ROW_Y[3] + V_Y, tab["hint"][1])
    elif tab["name"] == "PARA":
        pass
    return im


def put_rack(im, rack):
    sh = Image.new("L", im.size, 0)
    ImageDraw.Draw(sh).rectangle([RX + 2, RY + 6, RX + RW, RY + RH + 4], fill=255)
    im.alpha_composite(blur_shadow(sh, 5, 0.85))
    im.alpha_composite(rack, (RX, RY))


# ------------------------------------------------------------------------------------------------------------------
# Previews
# ------------------------------------------------------------------------------------------------------------------
def norm_of(p):
    return float(PINFO[p]["default"])


def frame(img, k, frames):
    hh = img.height // frames
    return img.crop((0, k * hh, img.width, (k + 1) * hh))


def cfg_now():
    n = len(PINFO[CONFIG]["choices"])
    return int(round(norm_of(CONFIG) * (n - 1)))


def visible(wd):
    for hnd in wd.get("when") or []:
        parts = hnd.split("/")
        if parts[0] == "IndexedEnabling":
            lo = hi = int(parts[1])
        else:
            lo, hi = int(parts[1]), int(parts[2])
        if not (lo <= cfg_now() <= hi):
            return False
    return True


def render_preview(bg, tab, assets, frames_on):
    im = bg.copy().convert("RGBA")
    d = ImageDraw.Draw(im, "RGBA")
    vf = font(F_SEMI, 21)
    for wd in tab_widgets(tab):
        if not visible(wd):
            continue
        k, p = wd["kind"], wd["param"]
        if k == "rknob":
            fi = int(round(norm_of(p) * 100))
            im.alpha_composite(frame(assets["knob_rack.png"], fi, 101), (wd["x"], wd["y"]))
        elif k == "bypass":
            if norm_of(p) >= 0.5:
                im.alpha_composite(assets["bypass_on.png"], (wd["x"], wd["y"]))
        elif k in ("rlcd", "choice", "cfgshow"):
            strip, n = widget_strip(wd)
            fi = int(round(norm_of(p) * (n - 1)))
            img = frame(assets[strip], fi, n)
            if k == "rlcd":
                x0, y0, _w, _h = assets["_rlcd_box"]
                im.alpha_composite(img, (x0 + RX, y0 + RY))
            else:
                im.alpha_composite(img, (wd["x"], wd["y"]))
        elif k == "num":
            strip, n = widget_strip(wd)
            fi = int(round(norm_of(p) * (n - 1)))
            im.alpha_composite(frame(assets[strip], fi, n), (wd["x"], wd["y"]))
            t = PINFO[p]["display"]
            tw = d.textlength(t, font=vf)
            d.text((wd["x"] + LBL_X + LBL_W - tw - 2, wd["y"] + V_Y + 10), t, font=vf, fill=rgba(INK), anchor="lm")
        elif k == "bool":
            on = norm_of(p) >= 0.5
            im.alpha_composite(assets["lcd_on.png" if on else "lcd_off.png"], (wd["x"], wd["y"] + V_Y - 8))
        elif k == "veil":
            im.alpha_composite(assets[wd["img"]], (wd["x"], wd["y"]))
        elif k == "geq":
            fi = int(round(norm_of(p) * 28))
            im.alpha_composite(frame(assets["geq_bar.png"], fi, 29), (wd["x"], wd["y"]))
    if frames_on:
        for q in qrects(tab):
            x, y, w, h = map(int, q.split())
            d.rounded_rectangle([x, y, x + w, y + h], radius=10, outline=(255, 162, 26, 255), width=3)
    return im


# ------------------------------------------------------------------------------------------------------------------
def check_params(params_json):
    with open(params_json, encoding="utf-8") as f:
        params = json.load(f)["params"]
    names = [p["name"] for p in params]
    if names != PARAMS:
        for i, (a, b) in enumerate(zip(names, PARAMS)):
            if a != b:
                sys.exit('make_skin: parameter %d is "%s", the skin expects "%s"' % (i, a, b))
        sys.exit("make_skin: the plugin has %d parameters, the skin expects %d" % (len(names), len(PARAMS)))
    for i, p in enumerate(params):
        PINFO[i] = p
    if len(PINFO[CONFIG]["choices"]) != NCONF:
        sys.exit("make_skin: Config has %d choices, the skin expects %d" % (len(PINFO[CONFIG]["choices"]), NCONF))
    if len(PINFO[4]["choices"]) != len(REV_NAMES_2) or len(PINFO[20]["choices"]) != len(DELAY_LCD):
        sys.exit("make_skin: reverb or delay type choices changed")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("params")
    ap.add_argument("out")
    ap.add_argument("--preview")
    a = ap.parse_args()
    check_params(a.params)
    if os.path.isdir(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    assets = {}

    def save(name, im):
        assets[name] = im
        im.save(os.path.join(a.out, name), optimize=True)

    save("knob_rack.png", knob_strip())
    on, off = bypass_led_img()
    save("bypass_on.png", on)
    save("bypass_off.png", off)
    save("bar_uni.png", strip_of(bar_frames(False)))
    save("bar_bi.png", strip_of(bar_frames(True)))
    bw, bh = CELL_W, 7 * PITCH + 14
    save("lcd_on.png", text_frames(["ON"], bw, bh, 8)[0])
    save("lcd_off.png", text_frames(["OFF"], bw, bh, 8)[0])
    save("geq_bar.png", strip_of(geq_bar_frames()))
    for ch in sorted({ROW_Y[k] + CELL_H - ROW_Y[0] for k in range(4)}):
        save("veil_%d.png" % ch, veil_img(CELL_W, ch))
    rbox = None
    for tab in TABS + [BENT_TAB]:
        for wd in tab_widgets(dict(tab, cols=tab.get("cols", []))):
            strip, n = widget_strip(wd)
            if strip and strip not in assets:
                if wd["kind"] == "rlcd":
                    s, rbox = lcd_line_strip(wd["texts"])
                    save(strip, s)
                elif wd["kind"] == "cfgshow":
                    save(strip, strip_of(text_frames(wd["texts"], y=T2_Y)))
                else:
                    save(strip, strip_of(text_frames(wd["texts"])))
    assets["_rlcd_box"] = rbox

    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
    for tab in TABS:
        rack = draw_rack(tab["lit"], (tab["lcd1"], ""))
        bg = tab_background(tab)
        put_rack(bg, rack)
        bg.convert("RGB").save(os.path.join(a.out, bg_name(tab)), optimize=True)
        if a.preview:
            render_preview(bg, tab, assets, True).convert("RGB").save(os.path.join(a.preview, "%s - %s.png" % (NAME, tab["name"])))
            render_preview(bg, tab, assets, False).convert("RGB").save(
                os.path.join(a.preview, "%s - %s (clean).png" % (NAME, tab["name"])))
            if tab["name"] == "QUAD":
                pv = render_preview(bg, tab, assets, False)
                pv.crop((0, 0, W, RY + RH + 6)).convert("RGB").save(os.path.join(a.preview, "%s - RACK.png" % NAME))
    # BENT: the board under the rack
    bboard = bent_board.render_page(bent_spec.SPEC).convert("RGBA")
    put_rack(bboard, draw_rack(BENT_TAB["lit"], BENT_TAB["lcd"]))
    bboard.convert("RGB").save(os.path.join(a.out, "bg_bent.png"), optimize=True)
    for n, im in bent_board.make_assets(bent_spec.SPEC).items():
        save(n, im)

    tui = build_tui(assets)
    with open(os.path.join(a.out, "TUI.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(tui) + "\n")
    with open(os.path.join(a.out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(build_qlinks()) + "\n")

    if a.preview:
        pg = bent_board.page_with_widgets(bboard, bent_spec.SPEC, assets, bent_spec.DEMO)
        bt = dict(BENT_TAB, cols=[])
        pv = render_preview(pg, bt, assets, False)
        pv.convert("RGB").save(os.path.join(a.preview, "%s - BENT (clean).png" % NAME))
        d = ImageDraw.Draw(pv, "RGBA")
        for q in bent_spec._qlink_rects():
            x, y, w, h = map(int, q.split())
            d.rounded_rectangle([x, y, x + w, y + h], radius=10, outline=(255, 162, 26, 255), width=3)
        pv.convert("RGB").save(os.path.join(a.preview, "%s - BENT.png" % NAME))
    files = [n for n in os.listdir(a.out)]
    total = sum(os.path.getsize(os.path.join(a.out, n)) for n in files)
    big = max(files, key=lambda n: os.path.getsize(os.path.join(a.out, n)))
    print("make_skin: %d files, %.1f KB (largest %s, %.1f KB)" % (len(files), total / 1024, big,
                                                                   os.path.getsize(os.path.join(a.out, big)) / 1024))


if __name__ == "__main__":
    main()
