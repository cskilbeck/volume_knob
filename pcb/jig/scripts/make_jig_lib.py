"""Writes the data files the Altium scripts read, next to jig.SchLib / jig.PcbLib:

    jig-footprints.txt   read by pcb/scripts/LibFootprints.pas  (micrometres, Altium axes: +Y up)
    jig-symbols.txt      read by pcb/scripts/LibSymbols.pas     (micrometres)

Edit the tables below and re-run:   python scripts/make_jig_lib.py
then in Altium run BuildFootprints / BuildSymbols (pcb/scripts/LibScripts.PrjScr)
with jig.PcbLib / jig.SchLib active. Both scripts delete and recreate every
footprint / symbol named in the data file.

The helpers and writers here are also imported by pcb/pot/scripts/make_pot_lib.py.

Footprint geometry comes from the EasyEDA footprints for the LCSC parts
(easyeda2kicad), with Y flipped (KiCad +Y is down) and the SMD pads made
longer for hand soldering. STEP models from the same source are in ../3D.
"""

import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)            # pcb/jig
STEP_DIR = os.path.join(OUT, "3D")

SILK = 0.15
CRT = 0.05

# =====================================================================
# Footprints (mm)
# =====================================================================

FOOTPRINTS = []


def fp(name, height, descr):
    f = {"name": name, "height": height, "descr": descr, "items": []}
    FOOTPRINTS.append(f)
    return f


def pad(f, name, x, y, w, h, shape="R", hole=0.0, plated=True, slot=0.0):
    """shape: R rounded-rect, S square/rect (sharp), C round, O obround.
    slot > 0 makes the hole a slot `hole` wide and `slot` long, along the pad's long axis."""
    f["items"].append(("PAD", name, x, y, w, h, shape, hole, plated, slot))


def line(f, layer, x1, y1, x2, y2, w=SILK):
    f["items"].append(("LINE", layer, x1, y1, x2, y2, w))


def arc(f, layer, xc, yc, r, w=SILK, a0=0, a1=360):
    f["items"].append(("ARC", layer, xc, yc, r, w, a0, a1))


def box(f, layer, x0, y0, x1, y1, w):
    line(f, layer, x0, y0, x1, y0, w); line(f, layer, x1, y0, x1, y1, w)
    line(f, layer, x1, y1, x0, y1, w); line(f, layer, x0, y1, x0, y0, w)


def step(f, filename, rotz=0, dz=0.0):
    f["step"] = (filename, rotz, dz)


def chip_1206(name, height, descr, p1, p2, stepfile, cathode_mark=False):
    f = fp(name, height, descr)
    # IPC-ish 1206 pads, lengthened outwards for an iron: 1.6 x 1.8 at +-1.55
    pad(f, p1, -1.55, 0, 1.6, 1.8)
    pad(f, p2, 1.55, 0, 1.6, 1.8)
    box(f, "SILK", -2.6, -1.2, 2.6, 1.2, SILK)
    if cathode_mark:
        line(f, "SILK", -2.85, -1.2, -2.85, 1.2, 0.25)
    box(f, "ASSY", -1.6, -0.8, 1.6, 0.8, 0.1)
    box(f, "CRTYD", -3.1 if cathode_mark else -2.85, -1.45, 2.85, 1.45, CRT)
    step(f, stepfile)
    return f


chip_1206("R1206", 0.6, "Chip resistor 1206 (3216 metric), hand-solder pads", "1", "2", "R1206.step")
chip_1206("C1206", 1.3, "Chip capacitor 1206 (3216 metric), hand-solder pads", "1", "2", "C1206.step")
chip_1206("LED1206", 1.1, "Chip LED 1206 (3216 metric), pad K = cathode (left, marked)", "K", "A",
          "LED1206.step", cathode_mark=True)


def soic(name, pins, height, descr, stepfile, body_len, names=None):
    """names: pad names in pin order (default 1..pins); repeats join pads to one symbol pin."""
    names = names or [str(i + 1) for i in range(pins)]
    f = fp(name, height, descr)
    n = pins // 2
    x0 = -(n - 1) * 1.27 / 2
    for i in range(n):                                   # 1..n along the bottom, left to right
        pad(f, names[i], x0 + i * 1.27, -2.7, 0.65, 2.2)
    for i in range(n):                                   # n+1..2n along the top, right to left
        pad(f, names[n + i], -x0 - i * 1.27, 2.7, 0.65, 2.2)
    hx = body_len / 2 + 0.1
    box(f, "SILK", -hx, -1.4, hx, 1.4, SILK)
    arc(f, "SILK", x0 - 0.75, -2.7, 0.15, 0.3)          # pin 1 dot, left of pad 1
    box(f, "ASSY", -body_len / 2, -1.95, body_len / 2, 1.95, 0.1)
    box(f, "CRTYD", x0 - 1.15, -4.05, -x0 + 0.6 if -x0 + 0.6 > hx + 0.25 else hx + 0.25, 4.05, CRT)
    step(f, stepfile)
    return f


soic("SOIC-14", 14, 1.75, "SOIC-14 3.9mm body, 1.27mm pitch, pin 1 bottom-left, hand-solder pads",
     "SOIC-14.step", 8.65)
soic("SOP-8_PMOS", 8, 1.75, "SOP-8 MOSFET, pads S S S G D D D D (pin 1 bottom-left), hand-solder pads",
     "SOP-8.step", 4.9, names=["S", "S", "S", "G", "D", "D", "D", "D"])

# USB Mini-B right-angle, ALL through-hole: SHOU HAN MINI 5P 90 4J (C6331168).
# EasyEDA geometry, Y flipped: the pins are at the back (+Y) and the cable
# opening faces -Y, so put the front silk edge (y = -6.68) at the board edge.
# Signal pins are two staggered rows (1.6mm pitch along each row), so they
# solder like any THT part. Signal pads trimmed 1.2 -> 1.1mm for 0.35mm gaps.
# The four shell legs go in plated slots and are all pad 6 (one SHIELD pin).
f = fp("USB-MINI-B-THT", 4.0, "USB Mini-B receptacle, right-angle, all THT, SHOU HAN MINI 5P 90 4J (C6331168). "
       "1 VBUS 2 D- 3 D+ 4 ID 5 GND, 6 shell (4 legs); opening faces -Y")
for des, x, y in (("1", -1.6, 2.83), ("2", -0.8, 1.62), ("3", 0.0, 2.83), ("4", 0.8, 1.62), ("5", 1.6, 2.83)):
    pad(f, des, x, y, 1.1, 1.1, "S" if des == "1" else "C", 0.7)
for x, y in ((-3.70, 1.92), (3.70, 1.92), (-3.70, -2.83), (3.70, -2.83)):
    pad(f, "6", x, y, 1.4, 2.7, "O", 0.7, slot=2.1)
line(f, "SILK", -3.95, -6.68, 3.95, -6.68, 0.2)          # front edge = board edge
line(f, "SILK", -3.95, -6.68, -3.95, -4.55, 0.2)
line(f, "SILK", 3.95, -6.68, 3.95, -4.55, 0.2)
line(f, "SILK", -3.95, -1.10, -3.95, 0.20, 0.2)
line(f, "SILK", 3.95, -1.10, 3.95, 0.20, 0.2)
arc(f, "SILK", -1.6, 3.95, 0.2, 0.4)                    # pin 1 dot
box(f, "ASSY", -3.95, -6.68, 3.95, 2.52, 0.1)
box(f, "CRTYD", -4.65, -6.93, 4.65, 3.65, CRT)
step(f, "USB-MINI-B-THT.step")

# Pogo pin with a 0.66mm shaft, soldered straight into a plated hole.
# POGO_HOLE is the FINISHED hole (JLC drills oversize to allow for plating).
# JLC's PTH tolerance is about +0.13/-0.08mm, so 0.75mm finishes at
# 0.67..0.88mm: never tighter than the 0.66mm shaft, and only a little loose.
POGO_HOLE = 0.75
POGO_PAD = 1.6
f = fp("POGO_066", 10.0, "Pogo pin, 0.66mm shaft, soldered into a %.2fmm finished plated hole" % POGO_HOLE)
pad(f, "1", 0, 0, POGO_PAD, POGO_PAD, "C", POGO_HOLE)
arc(f, "SILK", 0, 0, POGO_PAD / 2 + 0.3, SILK)
box(f, "CRTYD", -(POGO_PAD / 2 + 0.5), -(POGO_PAD / 2 + 0.5), POGO_PAD / 2 + 0.5, POGO_PAD / 2 + 0.5, CRT)

# All five pogo pins for the resistive SWC board in one footprint, read from
# pcb/jig/pogo_offsets.txt (DUT pad, net, X, Y, OffX, OffY; offsets in mm from
# DUT pad P4, as seen from the DUT top). Pad numbers match the DUT pads P1..P5.
# The DUT pads are top-side SMD, so the DUT lands face-down on the jig: X is
# mirrored. Origin = pad 4 (GND).
# The DUT pads are only 1.75mm apart, so these pads are 1.2mm (0.55mm gaps)
# rather than POGO_PAD.
SWC_POGO_PAD = 1.2


def read_pogo_offsets(path):
    """Returns (pads, p4_xy, board_wh): pads = [(pad, net, OffX, OffY)] for P1..P5,
    p4_xy = DUT pad P4 in DUT board coordinates, board_wh = DUT board size."""
    pads, p4, board = [], None, None
    for ln in open(path, encoding="utf-8"):
        p = ln.split()
        if len(p) == 6 and p[0][:1] == "P" and p[0][1:].isdigit():
            pads.append((p[0][1:], p[1], float(p[4]), float(p[5])))
            if p[0] == "P4":
                p4 = (float(p[2]), float(p[3]))
        elif len(p) == 3 and p[0] == "BOARD":
            board = (float(p[1]), float(p[2]))
    if sorted(d for d, *_ in pads) != ["1", "2", "3", "4", "5"]:
        raise SystemExit("pogo_offsets.txt: expected DUT pads P1..P5, got %s" % [d for d, *_ in pads])
    if board is None:
        raise SystemExit("pogo_offsets.txt: missing 'BOARD <width> <height>' line")
    return sorted(pads), p4, board


SWC_PADS, SWC_P4, SWC_BOARD = read_pogo_offsets(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pogo_offsets.txt"))
f = fp("POGO_SWC", 10.0, "5 pogo pins (0.66mm shaft, %.2fmm finished holes) for the resistive SWC board "
       "pads P1..P5, mirrored for the DUT face-down; origin = pad 4 (GND)" % POGO_HOLE)
for des, _, ox, oy in SWC_PADS:
    pad(f, des, -ox, oy, SWC_POGO_PAD, SWC_POGO_PAD, "S" if des == "1" else "C", POGO_HOLE)
# no silk rings (they would overlap at this pitch); pin 1 dot above pad 1
_, _, ox1, oy1 = SWC_PADS[0]
arc(f, "SILK", -ox1, oy1 + SWC_POGO_PAD / 2 + 0.5, 0.2, 0.4)
# Outline of the DUT board as it lies face-down on the jig (mirrored like the
# pads): DUT point (x, y) -> jig (-(x - P4x), y - P4y). ASSY = the board edge;
# SILK = a placement guide DUT_GAP outside it, with a second line along the
# DUT's x = W edge (its J2 / wire end) so it can't go down rotated 180 degrees.
# The courtyard covers the whole board so nothing gets placed underneath it.
DUT_GAP = 0.3
W, H = SWC_BOARD
px, py = SWC_P4
jx0, jx1 = -(W - px), px                 # jig X of the DUT's x = W and x = 0 edges
jy0, jy1 = -py, H - py
box(f, "ASSY", jx0, jy0, jx1, jy1, 0.1)
g = DUT_GAP + SILK / 2
box(f, "SILK", jx0 - g, jy0 - g, jx1 + g, jy1 + g, SILK)
line(f, "SILK", jx0 - g - 0.5, jy0 - g, jx0 - g - 0.5, jy1 + g, SILK)
m = 0.5
box(f, "CRTYD", jx0 - g - 0.5 - m, jy0 - g - m, jx1 + g + m, jy1 + g + m, CRT)

# =====================================================================
# Symbols (mm). Pin ends sit on a 2 mm grid, pins are 2 mm long and IC
# pins are 4 mm apart. Body graphics may sit off-grid.
# =====================================================================

LINE_COL = 8847372        # dark blue, as the passives in resistive.SchLib
GREY = 12632256
IC_LINE = 128             # Altium default component outline / fill
IC_FILL = 11599871
PIN_LEN = 2.0
IC_PITCH = 4.0

SYMBOLS = []


def sym(name, prefix, descr, footprint, value, lcsc, part="", parts=1):
    s = {"name": name, "prefix": prefix, "descr": descr, "fp": footprint, "value": value,
         "lcsc": lcsc, "part": part, "parts": parts, "items": []}
    SYMBOLS.append(s)
    return s


def s_part(s, n):
    """Everything after this belongs to sub-part n (1 = A, 2 = B, ...)."""
    s["items"].append(("PART", n))


def s_rect(s, x0, y0, x1, y1, col=IC_LINE, fill=IC_FILL):
    s["items"].append(("RECT", x0, y0, x1, y1, col, fill))


def s_line(s, *pts, col=LINE_COL):
    s["items"].append(("LINE", col) + tuple(pts))


def s_poly(s, *pts, col=LINE_COL, fill=None):
    s["items"].append(("POLY", col, col if fill is None else fill) + tuple(pts))


def s_arc(s, xc, yc, r, a0=0, a1=360, col=LINE_COL):
    s["items"].append(("ARC", xc, yc, r, a0, a1, col))


def s_pin(s, des, name, etype, x, y, orient, length=PIN_LEN, show_name=False, show_des=False):
    """(x, y) is the body end of the pin; the wire end is `length` further out in `orient`."""
    for v in (x, y):
        if abs(v / 2.0 - round(v / 2.0)) > 1e-9:
            raise SystemExit("%s pin %s: (%g, %g) is off the 2 mm grid" % (s["name"], des, x, y))
    s["items"].append(("PIN", des, name, etype, x, y, orient, length, int(show_name), int(show_des)))


def resistor(name, value, lcsc, mpn):
    s = sym(name, "R?", "Resistor 1206", "R1206", value, lcsc, mpn)
    s_rect(s, -2.0, -0.6, 2.0, 0.6, LINE_COL, GREY)
    s_pin(s, "1", "1", "Passive", -2, 0, 180)
    s_pin(s, "2", "2", "Passive", 2, 0, 0)


def capacitor(name, value, lcsc, mpn):
    s = sym(name, "C?", "Capacitor 1206 MLCC", "C1206", value, lcsc, mpn)
    s_line(s, (-0.5, -1.6), (-0.5, 1.6))
    s_line(s, (0.5, -1.6), (0.5, 1.6))
    s_line(s, (-2.0, 0), (-0.5, 0))
    s_line(s, (0.5, 0), (2.0, 0))
    s_pin(s, "1", "1", "Passive", -2, 0, 180)
    s_pin(s, "2", "2", "Passive", 2, 0, 0)


resistor("RES_1206_100K", "100k", "C17900", "1206W4F1003T5E")
resistor("RES_1206_47K", "47k", "C25833", "1206W4F4702T5E")
resistor("RES_1206_12K", "12k", "C17912", "1206W4F1202T5E")
resistor("RES_1206_6K8", "6k8", "C26034", "1206W4F6801T5E")
resistor("RES_1206_1K", "1k", "C4410", "1206W4F1001T5E")
capacitor("CAP_1206_10U_50V", "10u", "C13585", "CL31A106KBHNNNE")
capacitor("CAP_1206_1U_50V", "1u", "C1848", "CL31B105KBHNNNE")
capacitor("CAP_1206_100N_50V", "100n", "C24497", "CL31B104KBCNNNC")

s = sym("LED_1206_GREEN", "D?", "LED 1206 green", "LED1206", "Green", "C14641", "KT-1206G")
s_poly(s, (-1.0, -1.0), (-1.0, 1.0), (1.0, 0))
s_line(s, (1.0, -1.0), (1.0, 1.0))
s_line(s, (-2.0, 0), (-1.0, 0))
s_line(s, (1.0, 0), (2.0, 0))
for x in (0.0, 0.8):                                    # light arrows
    s_line(s, (x, 1.2), (x + 0.8, 2.0))
    s_poly(s, (x + 0.8, 2.0), (x + 0.35, 1.9), (x + 0.7, 1.55))
s_pin(s, "A", "A", "Passive", -2, 0, 180)
s_pin(s, "K", "K", "Passive", 2, 0, 0)

# 74HC14D: parts A-F are the six inverters (input -4,0, output +4,0); part G is power.
s = sym("74HC14D", "U?", "Hex Schmitt-trigger inverter, SO-14", "SOIC-14", "74HC14D", "C5605", "74HC14D,653",
        parts=7)
for n, (a, y) in enumerate([("1", "2"), ("3", "4"), ("5", "6"), ("9", "8"), ("11", "10"), ("13", "12")]):
    s_part(s, n + 1)
    s_poly(s, (-2.0, -1.6), (-2.0, 1.6), (1.4, 0), col=IC_LINE, fill=IC_FILL)   # triangle
    s_arc(s, 1.7, 0, 0.3, col=IC_LINE)                                          # output bubble
    s_line(s, (-1.5, -0.4), (-0.7, -0.4), (-0.7, 0.4), col=IC_LINE)            # hysteresis glyph
    s_line(s, (-0.3, 0.4), (-1.1, 0.4), (-1.1, -0.4), col=IC_LINE)
    s_pin(s, a, "%dA" % (n + 1), "Input", -2, 0, 180, show_des=True)
    s_pin(s, y, "%dY" % (n + 1), "Output", 2, 0, 0, show_des=True)
s_part(s, 7)                                     # power: pins on the left so names read horizontally
s_rect(s, 0, -6, 10, 2)
s_pin(s, "14", "VCC", "Power", 0, 0, 180, show_name=True, show_des=True)
s_pin(s, "7", "GND", "Power", 0, -4, 180, show_name=True, show_des=True)

# AO4435 P-channel MOSFET: G left, S top, D bottom, body diode on the right
s = sym("AO4435", "Q?", "P-channel MOSFET 30V, SO-8", "SOP-8_PMOS", "AO4435", "C2944310", "AO4435")
s_line(s, (-2.0, 0), (-1.4, 0))                         # gate lead
s_line(s, (-1.4, -1.2), (-1.4, 1.2))                    # gate plate
for y0, y1 in ((0.8, 1.6), (-0.4, 0.4), (-1.6, -0.8)):  # channel segments
    s_line(s, (-1.0, y0), (-1.0, y1))
s_line(s, (-1.0, 1.2), (0, 1.2), (0, 2.0))              # source
s_line(s, (-1.0, -1.2), (0, -1.2), (0, -2.0))           # drain
s_line(s, (-1.0, 0), (0, 0), (0, 1.2))                  # body to source
s_poly(s, (-0.3, 0), (-0.8, 0.3), (-0.8, -0.3))         # P-channel arrow, away from channel
# body diode: anode on drain, cathode on source (conducts drain -> source)
s_line(s, (0, 1.6), (1.0, 1.6), (1.0, 0.4))
s_line(s, (0, -1.6), (1.0, -1.6), (1.0, -0.4))
s_poly(s, (0.6, -0.4), (1.4, -0.4), (1.0, 0.4))
s_line(s, (0.6, 0.4), (1.4, 0.4))
# one pin each; the SOP-8_PMOS footprint names its pads S S S G D D D D
s_pin(s, "G", "G", "Passive", -2, 0, 180)
s_pin(s, "S", "S", "Passive", 0, 2, 90)
s_pin(s, "D", "D", "Passive", 0, -2, 270)

s = sym("USB_MINI_B_THT", "J?", "USB Mini-B receptacle, right-angle through-hole", "USB-MINI-B-THT",
        "USB Mini-B", "C6331168", "MINI 5P 90 4J")
W, H = 16.0, 7 * IC_PITCH
s_rect(s, 0, -H, W, 0)
for i, (des, name) in enumerate((("1", "VBUS"), ("3", "D+"), ("2", "D-"), ("4", "ID"), ("5", "GND"), ("6", "SHIELD"))):
    s_pin(s, des, name, "Passive", W, -IC_PITCH * (i + 1), 0, show_name=True, show_des=True)

s = sym("POGO_066", "PG?", "Pogo pin, 0.66mm shaft", "POGO_066", "Pogo 0.66", "", "")
s_rect(s, 0, -0.5, 2.4, 0.5, LINE_COL, GREY)
s_poly(s, (2.4, 0.5), (2.4, -0.5), (3.4, 0))
s_pin(s, "1", "1", "Passive", 0, 0, 180)

s = sym("POGO_SWC", "PG?", "5 pogo pins for the resistive SWC board (DUT pads P1..P5)", "POGO_SWC",
        "Pogo x5", "", "")
W, H = 14.0, 6 * IC_PITCH
s_rect(s, 0, -H, W, 0)
for i, (des, name) in enumerate((("1", "+5V"), ("3", "D+"), ("2", "D-"), ("4", "GND"), ("5", "SENSE"))):
    s_pin(s, des, name, "Passive", 0, -IC_PITCH * (i + 1), 180, show_name=True, show_des=True)


# =====================================================================
# Writers
# =====================================================================


def um(v):
    return str(int(round(v * 1000)))


def write_footprints(path):
    out = ["# Written by make_jig_lib.py - footprints for LibFootprints.pas (micrometres, +Y up)",
           "# FP name height description",
           "# PAD name x y w h shape hole plated slot   shape: R rounded-rect, S rect, C round, O obround;",
           "#     slot > 0: slotted hole, `hole` wide and `slot` long, along the pad's long axis",
           "# LINE layer x1 y1 x2 y2 width           layer: SILK, ASSY (Mech 13), CRTYD (Mech 15)",
           "# ARC layer xc yc r width a0 a1",
           "# STEP file rotz dz                      file in ..\\3D next to the PcbLib"]
    for f in FOOTPRINTS:
        out.append("\t".join(["FP", f["name"], um(f["height"]), f["descr"]]))
        for it in f["items"]:
            if it[0] == "PAD":
                _, n, x, y, w, h, shape, hole, plated, slot = it
                out.append("\t".join(["PAD", n, um(x), um(y), um(w), um(h), shape, um(hole),
                                      "1" if plated else "0", um(slot)]))
            elif it[0] == "LINE":
                _, layer, x1, y1, x2, y2, w = it
                out.append("\t".join(["LINE", layer, um(x1), um(y1), um(x2), um(y2), um(w)]))
            elif it[0] == "ARC":
                _, layer, xc, yc, r, w, a0, a1 = it
                out.append("\t".join(["ARC", layer, um(xc), um(yc), um(r), um(w), str(a0), str(a1)]))
        if "step" in f:
            fn, rotz, dz = f["step"]
            if not os.path.exists(os.path.join(STEP_DIR, fn)):
                raise SystemExit("missing STEP model: " + os.path.join(STEP_DIR, fn))
            out.append("\t".join(["STEP", fn, str(rotz), um(dz)]))
        out.append("END")
    with open(path, "w", newline="\r\n") as fh:
        fh.write("\n".join(out) + "\n")


def write_symbols(path):
    out = ["# Written by make_jig_lib.py - symbols for LibSymbols.pas (micrometres)",
           "# COMP name designator description footprint value lcsc part part-count",
           "# PART n                                 (later objects belong to sub-part n; default 1)",
           "# RECT x0 y0 x1 y1 colour fill",
           "# LINE colour x1 y1 x2 y2 [x3 y3 ...]",
           "# POLY colour fill x1 y1 x2 y2 x3 y3 [...]",
           "# ARC xc yc r start-angle end-angle colour",
           "# PIN designator name type x y orientation length show-name show-designator"]
    for s in SYMBOLS:
        out.append("\t".join(["COMP", s["name"], s["prefix"], s["descr"], s["fp"], s["value"], s["lcsc"], s["part"],
                              str(s["parts"])]))
        for it in s["items"]:
            if it[0] == "PART":
                out.append("PART\t%d" % it[1])
            elif it[0] == "RECT":
                _, x0, y0, x1, y1, col, fill = it
                out.append("\t".join(["RECT", um(x0), um(y0), um(x1), um(y1), str(col), str(fill)]))
            elif it[0] == "LINE":
                pts = [um(c) for p in it[2:] for c in p]
                out.append("\t".join(["LINE", str(it[1])] + pts))
            elif it[0] == "POLY":
                pts = [um(c) for p in it[3:] for c in p]
                out.append("\t".join(["POLY", str(it[1]), str(it[2])] + pts))
            elif it[0] == "ARC":
                _, xc, yc, r, a0, a1, col = it
                out.append("\t".join(["ARC", um(xc), um(yc), um(r), str(a0), str(a1), str(col)]))
            elif it[0] == "PIN":
                _, des, name, etype, x, y, orient, length, sn, sd = it
                out.append("\t".join(["PIN", des, name, etype, um(x), um(y), str(orient), um(length), str(sn), str(sd)]))
        out.append("END")
    with open(path, "w", newline="\r\n", encoding="utf-8") as fh:
        fh.write("\n".join(out) + "\n")


if __name__ == "__main__":
    write_footprints(os.path.join(OUT, "jig-footprints.txt"))
    write_symbols(os.path.join(OUT, "jig-symbols.txt"))
    print("wrote %d footprints, %d symbols to %s" % (len(FOOTPRINTS), len(SYMBOLS), OUT))
