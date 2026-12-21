"""Breadboard drawing of the motor stage with the high-side fix (submodules/motor-driver/hardware).

On the bench (17 December) the setup's gauges stayed at 0 % although Motor - carried a clean
0/12 V PWM: the setup reads the pulses on Motor +. This keeps proposal A with the backbone wires
(LM324, IRF540, 100 ohm, as built) and adds per channel an IRF9540 P-MOSFET that switches 12 V
onto Motor +; the IRF540 now pulls the IRF9540's gate down through 1 k, a 10 k holds it up.
Motor - goes to GND and the 1N4007 moves across the load (stripe on Motor +). Not inverting:
no firmware change.

    python3 tools/breadboard/motor_highside.py

Writes submodules/motor-driver/hardware/high-side/breadboard.svg, the changes outlined in pink.
"""
import os

import motor as M        # tools/breadboard/motor.py: design A, its layout, the library as B
import changes

B = M.B
B.PKG_ORDER.setdefault("IRF9540", ["G", "D", "S"])   # same TO-220 leg order as the IRF540

P = M.P
GONE = {"D1", "D2", "J_MFP", "J_MFN", "J_MAP", "J_MAN"}
DESIGN = dict(M.DESIGN_A_WIRED, title="Motor stage, group 033, high-side fix", parts=[
    dict(p, pins={"G": p["pins"]["G"], "D": "PDRV_" + p["ref"][-1].replace("1", "F").replace("2", "A"), "S": "GND"})
    if p["ref"] in ("Q1", "Q2") else p
    for p in M.DESIGN_A_WIRED["parts"] if p["ref"] not in GONE] + [
    # channel F
    P("R7", "R", "1k", {1: "PDRV_F", 2: "PG_F"}),
    P("R8", "R", "10k", {1: "P12V", 2: "PG_F"}),
    P("Q3", "NMOS", "IRF9540", {"G": "PG_F", "D": "MF_P", "S": "P12V"}),
    P("D1", "D", "1N4007", {"A": "GND", "K": "MF_P"}),
    P("J_MFP", "TERM", "Motor F +", {"T": "MF_P"}),
    P("J_MFN", "TERM", "Motor F -", {"T": "GND"}),
    # channel A
    P("R9", "R", "1k", {1: "PDRV_A", 2: "PG_A"}),
    P("R10", "R", "10k", {1: "P12V", 2: "PG_A"}),
    P("Q4", "NMOS", "IRF9540", {"G": "PG_A", "D": "MA_P", "S": "P12V"}),
    P("D2", "D", "1N4007", {"A": "GND", "K": "MA_P"}),
    P("J_MAP", "TERM", "Motor A +", {"T": "MA_P"}),
    P("J_MAN", "TERM", "Motor A -", {"T": "GND"}),
])

zones = [z for z in M.LAYOUT_A_WIRED["zones"] if not z["name"].startswith("Channel")]
LAYOUT = dict(M.LAYOUT_A_WIRED,
              nets=["PWM_F", "PWM_A", "VREF", "DRV_F", "DRV_A", "PDRV_F", "PDRV_A", "PG_F", "PG_A", "MF_P", "MA_P"],
              netnames=dict(M.LAYOUT_A["netnames"], PDRV_F="IRF540 drain F", PDRV_A="IRF540 drain A",
                            PG_F="IRF9540 gate F", PG_A="IRF9540 gate A", MF_P="Motor F +", MA_P="Motor A +"),
              zones=zones + [
    dict(name="Channel F: IRF540 as before (drain now drives the IRF9540)", items=[
        ("p", "R5", "a8", "a6"), ("p", "Q1", "c6", "c5", "c4"), ("w", "a4", "R-:4")]),
    dict(name="Channel A: IRF540 as before (drain now drives the IRF9540)", items=[
        ("p", "R6", "a14", "a16"), ("p", "Q2", "c16", "c17", "c18"), ("w", "a18", "R-:18")]),
    dict(name="New, channel F (rows 28 to 37): IRF9540 switches 12 V onto Motor F +", items=[
        ("w", "e5", "c28"), ("p", "R7", "b28", "b31"), ("p", "Q3", "e31", "e32", "e33"),
        ("p", "R8", "R+:31", "a31"), ("w", "a33", "R+:33"), ("p", "D1", "c35", "c32"), ("w", "a35", "R-:35"),
        ("lead", "Motor F +", "a32"), ("lead", "Motor F −", "R-:37")]),
    dict(name="New, channel A (rows 37 to 46): IRF9540 switches 12 V onto Motor A +", items=[
        ("w", "e17", "c37"), ("p", "R9", "b37", "b40"), ("p", "Q4", "e40", "e41", "e42"),
        ("p", "R10", "R+:40", "a40"), ("w", "a42", "R+:42"), ("p", "D2", "c45", "c41"), ("w", "a45", "R-:45"),
        ("lead", "Motor A +", "a41"), ("lead", "Motor A −", "R-:46")]),
])

NOTE = ("Pink outline: the high-side fix (the setup reads the pulses on Motor +)", [
    "Removed: the wires 12 V to Motor F + / Motor A +, and IRF540 drain to Motor F − / Motor A −; the 1N4007s from their old place.",
    "IRF9540 (legs G D S, text facing you): S to 12 V, D to Motor +, G to 12 V through 10 k and to the IRF540 drain through 1 k.",
    "Motor F − and Motor A − to GND. 1N4007 across the load: stripe on Motor +, other end on GND.",
    "LM324, 100 ohm and IRF540 stay. No firmware change: 80 % from the PYNQ is 80 % at the setup.",
])


def main():
    for z in LAYOUT["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN, LAYOUT)
    errs, rules = b.check(), b.lint()
    n = len(LAYOUT["zones"])
    svg = changes.mark(b.svg(), changes.zone_keys(b, n - 2) + changes.zone_keys(b, n - 1), *NOTE)
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[high side]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    out = os.path.join(M.HW, "high-side", "breadboard.svg")
    open(out, "w").write(svg)
    print(os.path.relpath(out, M.REPO))


if __name__ == "__main__":
    main()
