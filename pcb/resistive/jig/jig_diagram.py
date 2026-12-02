# Draws the programming-jig reference schematic for the resistive SWC knob.
# Output (next to this script):
#   jig_schematic.pdf  - page 1 schematic, page 2 BOM + notes
#   jig_schematic.png  - schematic
#   jig_bom_notes.png  - BOM + notes
# Needs: pip install --user schemdraw matplotlib
#
# Hand-assembled jig: 1206 passives, SOIC/SO-8 ICs, through-hole USB-B.

import os
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.backends.backend_pdf import PdfPages
import schemdraw
import schemdraw.elements as elm
import schemdraw.logic as logic

HERE = os.path.dirname(os.path.abspath(__file__))
BLUE = "#1f4e9a"
GREY = "#555555"
TITLE = "Programming jig - resistive SWC knob (CH554E)"

schemdraw.config(fontsize=12, lw=1.5)

# =====================================================================
# Page 1: schematic
# =====================================================================

fig1 = plt.figure(figsize=(16.5, 11.7))  # A3 landscape
ax_s = fig1.add_axes([0.01, 0.01, 0.98, 0.88])
ax_s.set_axis_off()
fig1.text(0.015, 0.962, TITLE, fontsize=20, weight="bold")
fig1.text(0.015, 0.935, "Press the board onto the pogo pins. Power is applied ~50 ms after it is seated, with D+ already "
          "pulled up, so the CH554 starts in its USB bootloader and wchisp can flash it. No button.", fontsize=12)

d = schemdraw.Drawing(canvas=ax_s, show=False)
OFS = [0.0, 0.0]  # offset of the block being drawn


def P(x, y):
    return (x + OFS[0], y + OFS[1])


def line(a, b):
    return d.add(elm.Line().at(P(*a)).to(P(*b)))


def dot(p):
    d.add(elm.Dot().at(P(*p)))


def gnd(p):
    d.add(elm.Ground().at(P(*p)))


def text(p, s, size=11, ha="center", color="black"):
    d.add(elm.Label().at(P(*p)).label(s, fontsize=size, halign=ha, valign="center", color=color))


def tag(name, p, direction):
    """Net flag pointing `direction` ('left'/'right'), attached at p."""
    t = elm.Tag(width=0.32 * len(name) + 0.6).at(P(*p)).label(name, fontsize=11)
    d.add(t.left() if direction == "left" else t.right())


def box(x0, y0, x1, y1):
    line((x0, y0), (x1, y0)); line((x1, y0), (x1, y1))
    line((x1, y1), (x0, y1)); line((x0, y1), (x0, y0))


def part(e, a, b, lbl=None, loc=None):
    e = e.at(P(*a)).to(P(*b))
    if lbl:
        e = e.label(lbl, fontsize=11, **({"loc": loc} if loc else {}))
    return d.add(e)


def title(p, s):
    text(p, s, size=14, color=BLUE)


TOP = 9.4

# ------------------------------------------------------------------ A: USB to PC   (row 1)
OFS[:] = [0.0, 9.0]
title((3.4, TOP), "A. USB to PC")
box(0, 2.4, 3.6, 8.0)
text((1.8, 8.6), "J1  USB-B receptacle, through-hole\nUSB-B12-BRW (C720550)")
pins = {"1  VBUS": 7.2, "3  D+": 6.2, "2  D-": 5.2, "4  GND": 4.0, "shield": 3.0}
for name, y in pins.items():
    text((3.45, y), name, ha="right")
line((3.6, 7.2), (5.8, 7.2)); tag("VBUS", (5.8, 7.2), "right")
line((3.6, 6.2), (5.8, 6.2)); tag("D+", (5.8, 6.2), "right")
line((3.6, 5.2), (5.8, 5.2)); tag("D-", (5.8, 5.2), "right")
line((3.6, 4.0), (5.0, 4.0)); line((3.6, 3.0), (5.0, 3.0))
line((5.0, 4.0), (5.0, 3.0)); dot((5.0, 4.0)); dot((5.0, 3.0))
gnd((5.0, 3.0))
# VBUS bulk cap
d.add(elm.Vdd().at(P(8.4, 7.2)).label("VBUS", fontsize=11))
part(elm.Capacitor(), (8.4, 7.2), (8.4, 4.6), "C4\n10µF", "bottom")
gnd((8.4, 4.6))

# ------------------------------------------------------------------ B: seat detect + delayed switch   (row 1)
OFS[:] = [1.8, 9.0]
title((20.0, TOP), "B. Seat detect + delayed power switch")
d.add(elm.Vdd().at(P(12, 8.3)).label("VBUS", fontsize=11))
part(elm.Resistor(), (12, 8.3), (12, 5.5), "R3\n100k", "bottom")
dot((12, 5.5))
line((12, 5.5), (10.8, 5.5)); tag("SENSE", (10.8, 5.5), "left")
part(elm.Resistor(), (12, 5.5), (15, 5.5), "R4 47k")
dot((15, 5.5))
text((15, 5.95), "N", size=10, color=GREY)
part(elm.Capacitor(), (15, 5.5), (15, 3.4), "C2\n1µF", "top")
gnd((15, 3.4))
line((15, 5.5), (16.2, 5.5))
U3A = d.add(logic.SchmittNot().at(P(16.2, 5.5)).right())
x_a = U3A.out[0] - OFS[0]
line((x_a, 5.5), (x_a + 0.8, 5.5))
U3B = d.add(logic.SchmittNot().at(P(x_a + 0.8, 5.5)).right())
x_b = U3B.out[0] - OFS[0]
text(((16.2 + x_b) / 2, 6.7), "U3A, U3B  74HC14D (C5605), SO-14\n1 -> 2 -> 3 -> 4", size=10.5)
text(((16.2 + x_b) / 2, 4.3), "pin 14 = VBUS, pin 7 = GND, 100nF C3\nunused inputs 5, 9, 11, 13 to GND",
     size=10, color=GREY)
gate = (x_b + 1.2, 5.5)
line((x_b, 5.5), gate)
Q1 = d.add(elm.PFet(bulk=False).anchor("gate").at(P(*gate)).theta(0).reverse())
sx, sy = Q1.source[0] - OFS[0], Q1.source[1] - OFS[1]
dx, dy = Q1.drain[0] - OFS[0], Q1.drain[1] - OFS[1]
text((sx + 0.7, 5.5), "Q1  AO4435 (C2944310), SO-8\nS = 1,2,3   G = 4   D = 5-8", ha="left", size=10.5)
text((sx + 0.35, sy + 0.25), "S", size=10, color=GREY)
text((dx + 0.35, dy - 0.25), "D", size=10, color=GREY)
line((sx, sy), (sx, sy + 1.0))
d.add(elm.Vdd().at(P(sx, sy + 1.0)).label("VBUS", fontsize=11))
line((dx, dy), (dx, dy - 0.8)); line((dx, dy - 0.8), (dx + 1.4, dy - 0.8))
tag("DUT_5V", (dx + 1.4, dy - 0.8), "right")

# ------------------------------------------------------------------ C: switched D+ pull-up   (row 2)
OFS[:] = [0.0, 0.0]
title((4.6, TOP), "C. Boot pull-up (switched rail)")
line((1.2, 8.0), (3.4, 8.0)); tag("DUT_5V", (1.2, 8.0), "left")
part(elm.Resistor(), (3.4, 8.0), (3.4, 5.6), "R5\n6.8k", "bottom")
dot((3.4, 5.6))
part(elm.Resistor(), (3.4, 5.6), (3.4, 3.2), "R7\n12k", "bottom")
gnd((3.4, 3.2))
line((3.4, 5.6), (5.6, 5.6)); tag("D+", (5.6, 5.6), "right")
text((7.0, 4.1), "= 3.2V through 4.3k\n(no regulator needed)", size=10, color=GREY, ha="left")

# ------------------------------------------------------------------ D: power LED   (row 2)
OFS[:] = [0.0, 0.0]
title((15.0, TOP), "D. DUT power LED")
line((13.6, 8.0), (15.0, 8.0)); tag("DUT_5V", (13.6, 8.0), "left")
part(elm.Resistor(), (15.0, 8.0), (15.0, 5.6), "R6\n1k", "bottom")
part(elm.LED(), (15.0, 5.6), (15.0, 3.6), "D1 green\nKT-1206G\n(C14641)", "bottom")
gnd((15.0, 3.6))

# ------------------------------------------------------------------ E: pogo pins   (row 2)
OFS[:] = [0.0, 0.0]
title((26.0, TOP), "E. Pogo pins -> DUT pads")
px0, px1 = 23.8, 25.6
rows = [("PG1", "DUT_5V", "P1   5V"),
        ("PG2", "D-", "P2   P3.7 / D-"),
        ("PG3", "D+", "P3   P3.6 / D+"),
        ("PG5", "SENSE", "P5   GND (seat sense)"),
        ("PG4", None, "P4   GND")]
ys = [7.8, 6.8, 5.8, 4.8, 3.8]
box(px0, 3.2, px1, 8.4)
for (pg, net, target), y in zip(rows, ys):
    text((px0 + 0.9, y), pg)
    if net:
        line((px0, y), (22.2, y)); tag(net, (22.2, y), "left")
    else:
        line((px0, y), (22.8, y)); dot((22.8, y)); gnd((22.8, y))
    d.add(elm.Line().at(P(px1, y)).to(P(px1 + 1.0, y)).linestyle(":"))
    text((px1 + 1.2, y), target, ha="left")

# divider between the rows
d.add(elm.Line().at((-1.0, 9.95)).to((35.0, 9.95)).color("#cccccc").linestyle("--"))

d.draw()
ax_s.set_xlim(-2.2, 35.6)
ax_s.set_ylim(2.6, 18.9)
ax_s.set_aspect("equal")

# =====================================================================
# Page 2: BOM + notes
# =====================================================================

fig2 = plt.figure(figsize=(16.5, 11.7))
fig2.text(0.015, 0.962, TITLE + " - BOM and notes", fontsize=20, weight="bold")
fig2.text(0.015, 0.935, "Sized for hand assembly: 1206 passives, SO-8 / SO-14 ICs, through-hole USB-B.", fontsize=12)
ax_b = fig2.add_axes([0.02, 0.50, 0.96, 0.41]); ax_b.set_axis_off()
ax_n = fig2.add_axes([0.02, 0.02, 0.96, 0.45]); ax_n.set_axis_off()

bom = [
    ("J1", "USB-B receptacle, THT", "USB-B12-BRW", "C720550", "Check right-angle vs vertical suits the jig"),
    ("C4", "10uF 1206", "CL31A106KBHNNNE", "C13585", "VBUS bulk"),
    ("R3", "100k 1206", "1206W4F1003T5E", "C17900", "SENSE pull-up"),
    ("R4", "47k 1206", "1206W4F4702T5E", "C25833", "Seat delay with C2 (tau 47 ms)"),
    ("C2", "1uF 1206", "CL31B105KBHNNNE", "C1848", ""),
    ("C3", "100nF 1206", "CL31B104KBCNNNC", "C24497", "U3 decoupling, next to pin 14"),
    ("U3", "Hex Schmitt inverter", "74HC14D", "C5605", "SO-14; two gates in series = buffer"),
    ("Q1", "P-MOSFET, logic level", "AO4435", "C2944310", "SO-8 high-side switch"),
    ("R5", "6.8k 1206", "1206W4F6801T5E", "C26034", "D+ pull-up divider (top)"),
    ("R7", "12k 1206", "1206W4F1202T5E", "C17912", "D+ pull-up divider (bottom)"),
    ("R6", "1k 1206", "1206W4F1001T5E", "C4410", ""),
    ("D1", "Green LED 1206", "KT-1206G", "C14641", "'DUT powered' indicator"),
    ("PG1-PG5", "Pogo pins", "P75 / P50 series", "", "Cone or crown tip, sized to the DUT pads"),
]
tbl = ax_b.table(cellText=bom, colLabels=["Ref", "Part", "MPN", "LCSC", "Note"], cellLoc="left",
                 colWidths=[0.09, 0.19, 0.18, 0.1, 0.44], bbox=[0.0, 0.0, 1.0, 1.0])
tbl.auto_set_font_size(False)
tbl.set_fontsize(12)
for (r_, c_), cell in tbl.get_celld().items():
    cell.set_linewidth(0.5)
    if r_ == 0:
        cell.set_text_props(weight="bold")
        cell.set_facecolor("#e6edf7")

how = (
    "How it works\n"
    "- Not seated: SENSE floats, R3 holds N high, U3B output high, Q1 off.\n"
    "- Seated: PG5 touches DUT pad P5, which is GND, so SENSE goes low.\n"
    "  C2 discharges through R4; ~50 ms later U3 snaps low and Q1 turns\n"
    "  on hard. Every pin has settled before the CH554 samples P3.6,\n"
    "  whatever order the pogo pins touch in.\n"
    "- Lifted: C2 recharges through R3 + R4; Q1 turns off after ~120 ms.\n"
    "- R5/R7 hang off the switched DUT_5V, so an empty jig shows nothing\n"
    "  on D+ to the PC, and an unpowered DUT is never back-fed through D+.\n"
    "- R5/R7 look like 3.2V through 4.3k, never above 3.3V. P3.6 at\n"
    "  power-up: 3.2V x (15k host || 47k DUT gate pull-down) / (4.3k +\n"
    "  11.4k) = ~2.3V."
)
mech = (
    "Mechanical / layout\n"
    "- DUT pads: P1 5V, P2 P37 (D-), P3 P36 (D+), P4 GND, P5 GND\n"
    "  (opposite corner from P4). Take pogo positions from the pad\n"
    "  centres in resistive.PcbDoc.\n"
    "- P4 and P5 at opposite corners: SENSE only goes low once both\n"
    "  touch, i.e. the board is sitting flat, so P1-P3 touch too.\n"
    "- Run D+/D- straight through, short and side by side. Confirm the\n"
    "  first flash is reliable: each line also carries a 2N7002 gate\n"
    "  (~50 pF, through 22R) on the DUT.\n"
    "\n"
    "Host loop: wait for `wchisp info` to see a device, run\n"
    "`wchisp flash swc_knob_SWC.bin`, report pass/fail, wait for the\n"
    "device to disappear, repeat."
)
ax_n.text(0.0, 1.0, how, va="top", ha="left", fontsize=12.5, linespacing=1.4)
ax_n.text(0.5, 1.0, mech, va="top", ha="left", fontsize=12.5, linespacing=1.4)

fig1.savefig(os.path.join(HERE, "jig_schematic.png"), dpi=150)
fig2.savefig(os.path.join(HERE, "jig_bom_notes.png"), dpi=150)
with PdfPages(os.path.join(HERE, "jig_schematic.pdf")) as pdf:
    pdf.savefig(fig1)
    pdf.savefig(fig2)
print("written")
