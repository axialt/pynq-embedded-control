"""Breadboard drawing of the motor stage with the no-new-parts fix (submodules/motor-driver/hardware).

The setup reads the PWM on Motor + against ground (17 December: Motor - switched cleanly, gauges at
0 %). Without a P-MOSFET at hand, the LM324 output, already a 0 to about 10.5 V copy of the PWM,
feeds Motor + through the existing 100 ohm (the IRF540 gate row); Motor - goes to GND. The
IRF540s and 1N4007s stay but no longer drive anything. Not inverting: no firmware change.

    python3 tools/breadboard/motor_direct.py

Writes submodules/motor-driver/hardware/lm324-direct/breadboard.svg, the changes outlined in pink.
"""
import os

import motor as M        # tools/breadboard/motor.py: design A, its layout, the library as B
import changes

B = M.B
P = M.P
NEW = {"J_MFP": {"T": "G_F"}, "J_MFN": {"T": "GND"}, "J_MAP": {"T": "G_A"}, "J_MAN": {"T": "GND"}}
DESIGN = dict(M.DESIGN_A_WIRED, title="Motor stage, group 033, LM324 straight to Motor +", parts=[
    dict(p, pins=NEW[p["ref"]]) if p["ref"] in NEW else p for p in M.DESIGN_A_WIRED["parts"]])

zones = [z for z in M.LAYOUT_A_WIRED["zones"] if not z["name"].startswith("Channel")]
LAYOUT = dict(M.LAYOUT_A_WIRED, nets=M.LAYOUT_A_WIRED["nets"] + ["G_F", "G_A"],
              netnames=dict(M.LAYOUT_A["netnames"], G_F="Motor F + (LM324 out via 100 ohm)",
                            G_A="Motor A + (LM324 out via 100 ohm)"),
              zones=zones + [
    dict(name="Channel F: as before, the IRF540 and 1N4007 now idle", items=[
        ("p", "R5", "a8", "a6"), ("p", "Q1", "c6", "c5", "c4"), ("w", "a4", "R-:4"),
        ("p", "D1", "e5", "h5"), ("w", "j5", "L+:5")]),
    dict(name="Channel A: as before, the IRF540 and 1N4007 now idle", items=[
        ("p", "R6", "a14", "a16"), ("p", "Q2", "c16", "c17", "c18"), ("w", "a18", "R-:18"),
        ("p", "D2", "e17", "h17"), ("w", "j17", "L+:17")]),
    dict(name="Changed: Motor + from the gate row (LM324 out via 100 ohm), Motor - to GND", items=[
        ("lead", "Motor F +", "e6"), ("lead", "Motor F −", "R-:7"),
        ("lead", "Motor A +", "e16"), ("lead", "Motor A −", "R-:19")]),
])

NOTE = ("Pink outline: Motor + now comes from the LM324 (the setup reads the pulses on Motor +)", [
    "Removed: the wires 12 V to Motor F + / Motor A +, and IRF540 drain to Motor F − / Motor A −.",
    "Added: Motor F + to the IRF540 F gate row (left leg), Motor A + to the IRF540 A gate row; Motor F − and Motor A − to GND.",
    "Pulses 0 to about 10.5 V (the LM324 on 12 V), up to about 20 mA. No new parts, no firmware change.",
])


def main():
    for z in LAYOUT["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN, LAYOUT)
    errs, rules = b.check(), b.lint()
    svg = changes.mark(b.svg(), changes.zone_keys(b, len(LAYOUT["zones"]) - 1), *NOTE)
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[direct]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    os.makedirs(os.path.join(M.HW, "lm324-direct"), exist_ok=True)
    out = os.path.join(M.HW, "lm324-direct", "breadboard.svg")
    open(out, "w").write(svg)
    print(os.path.relpath(out, M.REPO))


if __name__ == "__main__":
    main()
