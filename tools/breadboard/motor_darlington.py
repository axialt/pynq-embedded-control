"""Breadboard drawing of the motor stage team 33 built: the Darlington high-side follower
(submodules/motor-driver/hardware/darlington), wired for team 33's motor program.

The circuit and its hole-by-hole layout are Martin's draft M3 (layout_M3.json and designs.py in the
drawing library's folder, read from there, not copied). Changed here, outlined in pink:
- the PWM comes from AR10 (F) and AR11 (A), the pins firmware/main.c drives (the draft used AR3/AR5);
- the backbone: Bus 13 (F region) to A0, Bus 14 (A region) to A2, GND to Serial GND.

    python3 tools/breadboard/motor_darlington.py
    BB_LIB=<folder holding breadboard.py> python3 tools/breadboard/motor_darlington.py

Writes submodules/motor-driver/hardware/darlington/breadboard.svg and makes it the motor board's
main drawing (submodules/motor-driver/hardware/breadboard.svg).
"""
import copy
import os
import shutil

import motor as M        # tools/breadboard/motor.py: puts the library on the path, gives B and P
import changes

import designs as D      # noqa: E402  (the drawing library's folder)
import layouts as LY     # noqa: E402

B, P = M.B, M.P

PIN = {"PWM pin (motor F)": "AR10", "PWM pin (motor A)": "AR11"}
design = B.two_channel(D.M3)
parts = [dict(p, value=PIN.get(p["value"], p["value"])) if p["kind"] == "TERM" else p
         for p in design["parts"]]
DESIGN = dict(design, title="Motor stage, group 033: Darlington high-side follower (Martin's draft M3)",
              parts=parts + [
    P("J_B13", "TERM", "Bus 13", {"T": "BUS13"}),
    P("J_A0", "TERM", "A0", {"T": "BUS13"}),
    P("J_B14", "TERM", "Bus 14", {"T": "BUS14"}),
    P("J_A2", "TERM", "A2", {"T": "BUS14"}),
    P("J_SG", "TERM", "Serial GND", {"T": "GND"}),
])

LAYOUT = copy.deepcopy(LY.M3)
MOVED = []
for zi, z in enumerate(LAYOUT["zones"]):
    items = []
    for it in z["items"]:
        if it[0] == "lead" and it[1] in ("AR3", "AR5"):
            it = ("lead", "AR10" if it[1] == "AR3" else "AR11") + tuple(it[2:])
            MOVED.append(zi)
        items.append(it)
    z["items"] = items
    z["name"] = z["name"].replace("pin AR3", "pin AR10").replace("pin AR5", "pin AR11")
LAYOUT["nets"] = LAYOUT["nets"] + ["BUS13", "BUS14"]
LAYOUT["netnames"] = dict(LAYOUT["netnames"], BUS13="F region in (Bus 13 to A0)",
                          BUS14="A region in (Bus 14 to A2)")
LAYOUT["zones"].append(dict(name="The backbone: Bus 13 (F) to A0, Bus 14 (A) to A2, GND to Serial GND", items=[
    ("lead", "Bus 13", "a50"), ("lead", "A0", "c50"),
    ("lead", "Bus 14", "a48"), ("lead", "A2", "c48"),
    ("lead", "Serial GND", "L-:28")]))

NOTE = ("Pink outline: changed from Martin's draft M3 for team 33's motor program", [
    "PWM in: AR10 (channel F) and AR11 (channel A), the pins the motor program drives (the draft used AR3 and AR5).",
    "Bus 13 to A0 and Bus 14 to A2: the F and A regions from the decision board. GND to Serial GND: one ground for the four boards.",
    "Power 1 at 13.5 V, so Motor + reads about 12 V when high (the TIP132 drops about 1.4 V). Motor − stays on GND.",
])


CAPTION = """title: Darlington high-side follower, with the backbone wires (built, works with the setup)
parts: 18
recommended: yes

Per channel a BC550C and a BC560C turn the 3.3 V PWM into a 13.5 V drive for a TIP132 Darlington, which follows it and puts about 12 V on Motor + while the pin is high; Motor − is on GND. R5 and R6 keep the motor off while the pin is low or not driven. Martin's draft M3, with the PWM on AR10 and AR11 and the backbone wires: Bus 13 and Bus 14 bring the F and A regions from the decision board into A0 and A2, GND to Serial GND.
"""


def main():
    for z in LAYOUT["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN, LAYOUT)
    errs, rules = b.check(), b.lint()
    keys = [k for zi in MOVED for k in changes.zone_keys(b, zi)
            if any(it["key"] == k and it["kind"] == "lead" for it in b.items)]
    keys += changes.zone_keys(b, len(LAYOUT["zones"]) - 1)
    svg = changes.mark(b.svg(), keys, *NOTE)
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[darlington]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    out = os.path.join(M.HW, "darlington", "breadboard.svg")
    open(out, "w").write(svg)
    shutil.copyfile(out, os.path.join(M.HW, "breadboard.svg"))
    open(os.path.join(M.HW, "caption.txt"), "w").write(CAPTION)
    print(os.path.relpath(out, M.REPO), "and", os.path.relpath(os.path.join(M.HW, "breadboard.svg"), M.REPO))


if __name__ == "__main__":
    main()
