"""bent_spec.py - Quad Dreamz's BENT page: the rack unit's main board after a circuit bender got to it (drawn by
tools/bent_board.py, the family's shared board; this file only says what is on Quad Dreamz's board).

The board: the custom reverb DSP (U1), two 32K x 8 static RAMs (U2 / U3, the delay and reverb memory), a 16-bit DAC
(U4), the program EPROM (U5, label "V1.07") and the 12 MHz master crystal (X1), plus the LFO's timing cap (C9) and
the DAC's reference trimmer (RV1). The bends:
  CLOCK     brass contacts on the crystal        -> a finger on X1: the wet path drops in rate
  BITS      data lines lifted off the RAM         -> the wet word loses its low bits
  SCRAMBLE  two address lines swapped on a RAM    -> the delay memory is read out of order (the real EPROM has its
                                                     low address lines wired in reverse: a factory in-joke)
  LEAK      a lead from reverb out to delay in    -> the reverb bleeds into the delay
  DRIFT     the LFO cap warmed                    -> chorus and delay times wander
  OVERLOAD  the DAC reference pulled down          -> the converter runs into its rails
  CHIP      where the scramble wire lands: Lo / Hi / Both RAMs
  BEND      the toggle that switches all of it in (down = the stock unit)
Cobalt solder mask, a dreamcatcher in the copper, REV GC-57.

The page sits under the rack (the rack is drawn across the top of every tab), so the two Q-Link columns start below
it: left column Clock, Bits, Scramble, Leak; right column Drift, Overload, Chip, BEND. The column layout, the cobalt
mask and the dreamcatcher are registered here at import, so bent_board.py stays byte-identical to the master.
"""

import math

import bent_board as bb

# ---- Quad Dreamz's own mask and mascot (added to the shared board's tables at import)
bb.MASKS.setdefault("cobalt", dict(sub=(6, 16, 50), pour=(18, 46, 132), hi=(26, 60, 158), hi2=(48, 90, 198),
                                   hatch=(42, 82, 188), panel=(5, 11, 32), line=(204, 216, 248),
                                   dim=(180, 196, 240), edge=(4, 9, 28), bevel=(42, 76, 170)))

_mascot_mask = bb.mascot_mask


def _dreamcatcher_mask(kind, x, y, s=1.0):
    """A dreamcatcher: a hoop with a web (gold strands) and a bead, three feathers hanging on strings."""
    if kind != "dreamcatcher":
        return _mascot_mask(kind, x, y, s)
    from PIL import Image, ImageDraw
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    extras, dots = [], []

    def T(px, py):
        return (x + px * s, y + py * s)

    def ell(cx, cy, rx, ry, fill=255):
        ax, ay = T(cx, cy)
        bb._ell(d, ax, ay, rx * s, ry * s, fill)

    def poly(points, fill=255):
        d.polygon(bb.pts([T(*q) for q in points]), fill=fill)

    cx, cy, R = 100, 80, 74
    ell(cx, cy, R, R)                                                         # the hoop: a thick ring
    ell(cx, cy, R - 11, R - 11, 0)
    for k in range(12):                                                       # the hoop's binding, cut in
        a = math.radians(k * 30 + 8)
        ell(cx + math.cos(a) * (R - 5.5), cy + math.sin(a) * (R - 5.5), 2.0, 2.0, 0)
    # the web: an outer ring of eight anchors, then a spiral of loops in toward the bead (gold strands)
    n = 8
    rings = [R - 12, 44, 27, 13]
    for ri in range(len(rings) - 1):
        r0, r1 = rings[ri], rings[ri + 1]
        off0, off1 = (ri % 2) * math.pi / n, ((ri + 1) % 2) * math.pi / n
        for k in range(n):
            a0 = 2 * math.pi * k / n + off0
            a1 = 2 * math.pi * k / n + off1
            a2 = 2 * math.pi * (k + 1) / n + off0
            p0 = T(cx + math.cos(a0) * r0, cy + math.sin(a0) * r0)
            p1 = T(cx + math.cos(a1) * r1, cy + math.sin(a1) * r1)
            p2 = T(cx + math.cos(a2) * r0, cy + math.sin(a2) * r0)
            extras.append(([p0, p1, p2], 1.6))
    dots.append((T(cx, cy)[0], T(cx, cy)[1], 5.0 * s))                        # the bead in the middle
    # three feathers on strings from the bottom of the hoop
    for fx, flen, tilt in ((60, 70, -0.16), (100, 86, 0.0), (140, 70, 0.16)):
        top = cy + math.sqrt(max(0.0, R * R - (fx - cx) ** 2))
        extras.append(([T(fx, top), T(fx, top + 18)], 1.6))
        dots.append((T(fx, top + 20)[0], T(fx, top + 20)[1], 3.2 * s))      # a bead on each string
        fy0 = top + 26
        # feather vane: a long leaf shape with a quill cut down its middle and a few barb notches
        pts_ = []
        for i in range(21):
            u = i / 20
            w = 11 * math.sin(math.pi * min(1.0, u * 1.15)) ** 0.8
            pts_.append((fx + tilt * u * flen - w, fy0 + u * flen))
        for i in range(20, -1, -1):
            u = i / 20
            w = 11 * math.sin(math.pi * min(1.0, u * 1.15)) ** 0.8
            pts_.append((fx + tilt * u * flen + w, fy0 + u * flen))
        poly(pts_)
        poly([(fx - 0.9, fy0), (fx + 0.9, fy0), (fx + tilt * flen + 0.9, fy0 + flen), (fx + tilt * flen - 0.9, fy0 + flen)], 0)
        for j in range(3):
            u = 0.3 + j * 0.2
            px_, py_ = fx + tilt * u * flen, fy0 + u * flen
            poly([(px_ + 3, py_), (px_ + 12, py_ + 7), (px_ + 12, py_ + 9.5), (px_ + 3, py_ + 2.5)], 0)
            poly([(px_ - 3, py_ + 4), (px_ - 12, py_ + 11), (px_ - 12, py_ + 13.5), (px_ - 3, py_ + 6.5)], 0)
    return m, extras, dots


bb.mascot_mask = _dreamcatcher_mask

# ---- the two-column layout under the rack (registered into the shared board at import) ---------------------------
COL_X = (40, 962)                 # left / right column of panels
ROW_Y = (160, 274, 388, 502)      # the four panels of a column, top to bottom (the rack covers y < 150)
SLOT_HH = 104                     # a little shorter than the master's 112 so four fit under the rack


def _slot_box(row, col):
    return COL_X[row], ROW_Y[col], bb.SLOT_W, SLOT_HH


def _qlink_rects():
    # 6 px above the top panel, 8 below the bottom one: the BEND toggle fills its panel to the bottom edge, and the
    # validator wants the gaps round the enclosed controls within 12 px of each other
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + SLOT_HH - ROW_Y[0] + 14) for x in COL_X]


bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    """The two Q-Link banks as columns, top to bottom (parameter names)."""
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + SLOT_HH - 18)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] + 18)


# ---- the parts -------------------------------------------------------------------------------------------------
X1 = (395, 190)          # 12 MHz master crystal
XC = ((372, 222), (418, 222))   # CLOCK body contacts either side of it
U1 = (600, 200)          # the custom reverb DSP
C9 = (800, 196)          # the LFO's timing cap (DRIFT warms it)
U2 = (450, 320)          # 32K RAM, delay memory (Lo)
U3 = (850, 320)          # 32K RAM, reverb memory (Hi)
U5 = (450, 460)          # program EPROM, label V1.07
U4 = (860, 470)          # 16-bit DAC
RV1 = (905, 400)         # DAC reference trimmer (OVERLOAD)
OPA = (460, 548)         # output op-amp (the reverb's way out; LEAK taps it)


def parts(d, lyr):
    _ = lyr
    bb.crystal(d, X1[0], X1[1], "12.000", w=60, h=22)
    bb.silk_text(d, (X1[0] - 30, X1[1] - 32), "X1", 13)
    for c in XC:
        bb.body_contact(d, c[0], c[1], 10)
    bb.dip(d, U1[0], U1[1], 40, 260, 56, ["REVERB DSP", "CUSTOM  QD-1"], print_size=15)
    bb.silk_text(d, (U1[0] + 134, U1[1] - 30), "U1", 14)
    bb.electrolytic(d, C9[0], C9[1], 15, "10u")
    bb.silk_text(d, (C9[0] + 20, C9[1] - 8), "C9", 12)
    for k in range(3):
        bb.ceramic(d, 790 + k * 34, 256, 8, "104")
    bb.dip(d, U2[0], U2[1], 28, 190, 46, ["62256", "32K x 8 SRAM"], print_size=13)
    bb.silk_text(d, (U2[0] - 95, U2[1] - 42), "U2  LO", 13)
    bb.dip(d, U3[0], U3[1], 28, 190, 46, ["62256", "32K x 8 SRAM"], print_size=13)
    bb.silk_text(d, (U3[0] - 95, U3[1] - 42), "U3  HI", 13)
    bb.dip(d, U5[0], U5[1], 28, 190, 46, ["27C256", ""], print_size=13)
    bb.silk_text(d, (U5[0] - 95, U5[1] - 42), "U5  PROGRAM", 13)
    bb.dip(d, U4[0], U4[1], 16, 110, 40, ["DAC", "16-BIT"], print_size=13)
    bb.silk_text(d, (U4[0] - 55, U4[1] - 38), "U4", 13)
    bb.trimpot(d, RV1[0], RV1[1], 26, 70)
    bb.silk_text(d, (RV1[0] - 40, RV1[1] - 30), "RV1 VREF", 12)
    bb.dip(d, OPA[0], OPA[1], 8, 90, 34, ["OUT", "TL072"], print_size=12)
    bb.silk_text(d, (OPA[0] + 52, OPA[1] - 8), "U6", 13)


def _eprom_label(d, lyr):
    """The EPROM's paper label over its window, the firmware version written on it."""
    _ = lyr
    x, y = U5
    d.rounded_rectangle([bb.P(x - 30), bb.P(y - 13), bb.P(x + 30), bb.P(y + 13)], radius=bb.P(3), fill=(238, 232, 212, 255),
                        outline=(160, 150, 120, 255), width=bb.PW(1))
    d.text((bb.P(x), bb.P(y + 1)), "V1.07", font=bb.sys_font("consolab.ttf", 14), fill=(40, 40, 46, 255), anchor="mm")


SPEC = dict(
    mask="cobalt",
    title="QUAD DREAMZ",
    rev="REV GC-57",
    mascot=("dreamcatcher", 548, 250, 1.18),
    seed=57,
    top=[
        dict(kind="knob", param="Clock", name="Clock", pad_dx=LPAD, to=(XC[0][0], XC[0][1] + 10),
             path=bb.route_hv(lpad(0), (XC[0][0], XC[0][1] + 10))),
        dict(kind="knob", param="Bits", name="Bits", pad_dx=LPAD, to=(U2[0] - 80, U2[1] - 26),
             path=bb.route_hv(lpad(1), (U2[0] - 80, U2[1] - 26))),
        dict(kind="knob", param="Scramble", name="Scramble", pad_dx=LPAD, to=(U2[0] - 70, U2[1] + 26),
             path=bb.route_hv(lpad(2), (U2[0] - 70, U2[1] + 26))),
        dict(kind="knob", param="Leak", name="Leak", pad_dx=LPAD, to=(OPA[0] - 50, OPA[1] + 4),
             path=bb.route_hv(lpad(3), (OPA[0] - 50, OPA[1] + 4))),
    ],
    bottom=[
        dict(kind="knob", param="Drift", name="Drift", pad_dx=RPAD, to=(C9[0] + 18, C9[1] + 10),
             path=bb.route_hv(rpad(0), (C9[0] + 18, C9[1] + 10))),
        dict(kind="knob", param="Overload", name="Overload", pad_dx=RPAD, to=(RV1[0] + 16, RV1[1] + 4),
             path=bb.route_hv(rpad(1), (RV1[0] + 16, RV1[1] + 4))),
        dict(kind="seg", param="Chip", name="Chip", options=["Lo", "Hi", "Both"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(X1[0] + 32, X1[1]), (U1[0] - 132, U1[1] - 10)],                           # crystal -> DSP clock
        [(U1[0] - 90, U1[1] + 30), (U1[0] - 90, 250), (U2[0] + 30, 250), (U2[0] + 30, U2[1] - 24)],   # DSP -> delay RAM
        [(U1[0] + 110, U1[1] + 30), (U1[0] + 110, 236), (U3[0] - 40, 236), (U3[0] - 40, U3[1] - 24)],  # DSP -> reverb RAM
        [(U3[0] + 60, U3[1] + 24), (U3[0] + 60, 380), (U4[0] + 30, 380), (U4[0] + 30, U4[1] - 22)],   # -> DAC
        [(U5[0] + 96, U5[1]), (560, U5[1]), (560, 400), (U2[0] + 60, 400), (U2[0] + 60, U2[1] + 24)],  # EPROM bus
        [(U4[0], U4[1] + 22), (U4[0], 520), (OPA[0] + 70, 520), (OPA[0] + 70, OPA[1] - 10)],         # DAC -> output amp
        [(C9[0] - 16, C9[1]), (U1[0] + 132, U1[1] - 6)],                            # LFO cap -> DSP
    ],
    parts=parts,
    on_tape=_eprom_label,
    tape=[],
    wires=[
        ((U2[0] + 40, U2[1] + 22), (560, 300), (760, 300), (U3[0] - 50, U3[1] + 22), (240, 200, 40)),         # SCRAMBLE: address lines crossed
        ((OPA[0] - 30, OPA[1] - 14), (360, 500), (360, 380), (U2[0] - 60, U2[1] + 20), (60, 160, 236)),       # LEAK: reverb out -> delay in
        ((RV1[0] - 10, RV1[1] + 8), (930, 440), (930, 500), (U4[0] + 40, U4[1] + 16), (226, 60, 60)),         # OVERLOAD: VREF pulled down
    ],
    leads=[((U2[0] - 40, U2[1] - 20), (U2[0] + 70, U2[1] - 60), 240, 300, (220, 40, 40), 60)],             # BITS: data lines lifted
    glue=[(C9[0] - 2, C9[1] + 18, 20, 10)],
    kapton=[(U3[0] + 10, U3[1] + 40, 60, 14, 4, 23)],
    sticker=(900, 186),
    notes=[
        (336, 234, "finger on the xtal", 17, -3),
        (340, 352, "lift the data", 17, 3),
        (758, 350, "A-lines crossed", 17, -3),
        (336, 570, "rev into delay", 17, 2),
        (826, 226, "warm the cap", 17, 3),
        (766, 392, "starve the DAC", 17, -3),
        (350, 496, "factory A-lines run backwards!", 15, -2),
        (880, 566, "flip it", 19, -4),
    ],
    arrows=[[(928, 584), (940, 582), (954, 574)]],
    skulls=[(944, 430, 9)],
    stars=[(352, 168), (770, 540)],
    tag=(872, 500),
    legend=(470, 576),
)

PRODUCT = "Quad Dreamz"
DEMO = {"Clock": (0.35, "35 %"), "Bits": (0.2, "20 %"), "Scramble": (0.0, "OFF"), "Leak": (0.3, "30 %"),
        "Drift": (0.4, "40 %"), "Overload": (0.15, "15 %"), "Chip": (0, ""), "Bend": (1, "")}
