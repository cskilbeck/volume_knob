"""Writes the scripted parts of the shared CH554 libraries
(pcb/wch554e/wch554e/wch554e.PcbLib / .SchLib, used by wch554g and pot):

    wch554e-footprints.txt   read by pcb/scripts/LibFootprints.pas
    wch554e-symbols.txt      read by pcb/scripts/LibSymbols.pas

Every scripted wch554e part must be defined here: each run rewrites both data
files, and the Altium scripts rebuild exactly the parts listed in them. Parts
that were drawn by hand (CH554E, USB_C_16PIN, SMT_RES_0603, ...) are not listed
and are left alone. Re-run after any change:

    python pcb/wch554e/wch554e/scripts/make_wch554e_lib.py

then open wch554e.PcbLib and run BuildFootprints, open wch554e.SchLib and run
BuildSymbols (both from pcb/scripts/LibScripts.PrjScr).

The footprint/symbol helpers and the writers come from
pcb/jig/scripts/make_jig_lib.py. STEP models are in ../Models.

R0402 is the land used on pcb/resistive (hand-soldered there): 0.42 x 0.50 mm
pads at +/-0.45 mm. Its STEP model is EasyEDA's (C25744).

RK097 geometry is measured from models/RK097_POT.step ("Vertical Potentiometer
15mm Axis"), whose origin is the shaft centre with the body's top face at z = 0
and its underside (the board surface) at z = -10:
  - terminals 1-2-3: 0.8 x 0.4 mm flat pins in a row at x = 7.2, 2.5 mm pitch
    (the model has 2.54; RK097 drawings say 2.5 - the 1.1 mm holes take either)
  - mounting legs: 1.0 x 0.4 mm snap-in tabs at x = 0, y = +/-4.35..5.75
    (spring bulge included), soldered to GND for strength
  - body 11.0 x 9.5 mm (x -4.75..6.25, y +/-4.75), shaft 6 mm knurled, 15 mm
    above the body; M7 bushing
Pin 1 is on the left looking at the shaft with the terminals towards you;
turning clockwise moves the wiper (2) from 1 towards 3.
"""

import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LIB_DIR = os.path.dirname(HERE)                                  # pcb/wch554e/wch554e
PCB = os.path.dirname(os.path.dirname(LIB_DIR))                  # hid_kbd/pcb
MODEL_SRC = os.path.join(PCB, "pot", "models", "RK097_POT.step")  # kept in sync
MODEL_DIR = os.path.join(LIB_DIR, "Models")

sys.path.insert(0, os.path.join(PCB, "jig", "scripts"))
sys.dont_write_bytecode = True        # no __pycache__ in jig/scripts
import make_jig_lib as J  # noqa: E402  (helpers and writers)

J.FOOTPRINTS.clear()      # drop the jig parts; only ours get written
J.SYMBOLS.clear()
J.STEP_DIR = MODEL_DIR

SILK, CRT = J.SILK, J.CRT

# =====================================================================
# Footprint: R0402 (as pcb/resistive)
# =====================================================================

f = J.fp("R0402", 0.4, "0402 chip resistor, pads 1 / 2 (0.42 x 0.50 at +/-0.45)")
J.pad(f, "1", -0.451, 0, 0.423, 0.5, "C")
J.pad(f, "2", 0.451, 0, 0.423, 0.5, "C")
J.box(f, "SILK", -0.75, -0.325, 0.75, 0.325, 0.1)
J.box(f, "ASSY", -0.5, -0.25, 0.5, 0.25, 0.1)
J.box(f, "CRTYD", -0.77, -0.4, 0.77, 0.4, CRT)
J.step(f, "R0402.step")

# =====================================================================
# Footprint: RK097 vertical pot, origin = shaft centre
# =====================================================================

PIN_X = 7.2
PIN_PITCH = 2.5
PIN_PAD = 1.8
PIN_HOLE = 1.1            # 0.8 x 0.4 pin: 0.89 mm diagonal
LEG_Y = 5.05              # centre of the leg envelope 4.35..5.75
LEG_PAD = (1.8, 2.6)      # obround, long axis along Y
LEG_HOLE = (1.2, 2.0)     # slot: 1.2 wide, 2.0 long (leg 1.0 x 1.4 incl. bulge)
BODY = (-4.75, -4.75, 6.25, 4.75)

f = J.fp("RK097", 25.0, "RK097 9mm vertical potentiometer, 3 pins 2.5mm pitch + 2 mounting legs (pad 4), "
                        "origin = shaft centre")
for i, n in enumerate(("1", "2", "3")):
    J.pad(f, n, PIN_X, (i - 1) * PIN_PITCH, PIN_PAD, PIN_PAD, "S" if n == "1" else "C", PIN_HOLE)
for sy in (-1, 1):
    J.pad(f, "4", 0, sy * LEG_Y, LEG_PAD[0], LEG_PAD[1], "O", LEG_HOLE[0], slot=LEG_HOLE[1])

# silkscreen: body outline 0.15 outside, broken round the leg pads; the terminal
# side is left open (the pads sit on the body edge)
g = 0.15 + SILK / 2
x0, y0, x1, y1 = BODY[0] - g, BODY[1] - g, BODY[2] + g, BODY[3] + g
gap = LEG_PAD[0] / 2 + 0.3
J.line(f, "SILK", x0, y0, x0, y1)
for y in (y0, y1):
    J.line(f, "SILK", x0, y, -gap, y)
    J.line(f, "SILK", gap, y, x1 - 0.3, y)
J.arc(f, "SILK", PIN_X, -PIN_PITCH - 1.9, 0.2, 0.4)       # pin 1 dot, beside pin 1 (pins sit at the board edge)

# assembly: body incl. the terminal housing, bushing and shaft
J.box(f, "ASSY", BODY[0], BODY[1], 7.4, BODY[3], 0.1)
J.arc(f, "ASSY", 0, 0, 3.5, 0.1)
J.arc(f, "ASSY", 0, 0, 3.0, 0.1)

m = 0.25
J.box(f, "CRTYD", BODY[0] - m, -(LEG_Y + LEG_PAD[1] / 2 + m), PIN_X + PIN_PAD / 2 + 1.1,
      LEG_Y + LEG_PAD[1] / 2 + m, CRT)

J.step(f, "RK097_POT.step", 0, 10.0)      # model's board surface is z = -10

# =====================================================================
# Symbols
# =====================================================================


def resistor_0402(value, lcsc, mpn):
    """RES_0402_<VALUE>, drawn like the resistors in jig.SchLib / resistive.SchLib."""
    s = J.sym("RES_0402_" + value.upper(), "R?", "Resistor 0402", "R0402", value, lcsc, mpn)
    J.s_rect(s, -2.0, -0.6, 2.0, 0.6, J.LINE_COL, J.GREY)
    J.s_pin(s, "1", "1", "Passive", -2, 0, 180)
    J.s_pin(s, "2", "2", "Passive", 2, 0, 0)


resistor_0402("680r", "C25130", "0402WGF6800TCE")     # Extended: JLC has no Basic 0402 680R
resistor_0402("5k1", "C25905", "0402WGF5101TCE")      # Basic
resistor_0402("10k", "C25744", "0402WGF1002TCE")      # Basic

s = J.sym("POT_RK097_B10K", "RV?", "Potentiometer 10k linear, RK097 9mm vertical; pin 4 = mounting legs (GND)",
          "RK097", "B10K", "", "RK097N B10K")
J.s_rect(s, -2.0, -0.6, 2.0, 0.6, J.LINE_COL, J.GREY)
J.s_line(s, (0, 2.0), (0, 1.4))
J.s_poly(s, (-0.4, 1.4), (0.4, 1.4), (0, 0.6))                          # wiper arrow
J.s_pin(s, "1", "1", "Passive", -2, 0, 180, show_des=True)
J.s_pin(s, "2", "W", "Passive", 0, 2, 90, show_des=True)
J.s_pin(s, "3", "3", "Passive", 2, 0, 0, show_des=True)
J.s_pin(s, "4", "MNT", "Passive", 0, -2, 270, show_des=True)


def main():
    os.makedirs(MODEL_DIR, exist_ok=True)
    dst = os.path.join(MODEL_DIR, os.path.basename(MODEL_SRC))
    if not os.path.exists(dst) or open(dst, "rb").read() != open(MODEL_SRC, "rb").read():
        shutil.copy2(MODEL_SRC, dst)
        print("copied", MODEL_SRC, "->", dst)
    for writer, name in ((J.write_footprints, "wch554e-footprints.txt"), (J.write_symbols, "wch554e-symbols.txt")):
        path = os.path.join(LIB_DIR, name)
        writer(path)
        txt = open(path, encoding="utf-8").read().replace("make_jig_lib.py", "make_wch554e_lib.py", 1)
        open(path, "w", newline="", encoding="utf-8").write(txt)
    print("wrote %d footprint(s), %d symbol(s) to %s" % (len(J.FOOTPRINTS), len(J.SYMBOLS), LIB_DIR))


if __name__ == "__main__":
    main()
