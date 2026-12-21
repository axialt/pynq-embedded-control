"""Breadboard drawing of group 033's decision board wiring (submodules/decision-making/hardware).

The decision board has no circuit of its own: only wires between its screw terminals, which put
its two UART inputs and two UART outputs on the backbone. Uses team 32's drawing library,
breadboard.py, as it is (not copied into this repo); the netlist and layout below are ours.

    python3 tools/breadboard/decision.py
    BB_LIB=<folder holding breadboard.py> python3 tools/breadboard/decision.py

Writes submodules/decision-making/hardware/{breadboard.svg,caption.txt} and prints the library's
two checks: the board's connections against the netlist, and its drawing rules.
"""
import os
import sys

LIB = os.environ.get("BB_LIB", os.path.expanduser("~/projects/RYB-Martin/workspace/drafts/bin-circuits"))
sys.path.insert(0, LIB)
import breadboard as B   # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HW = os.path.join(REPO, "submodules", "decision-making", "hardware")
B.RAIL_LABEL.update({"GND": "GND"})


def T(ref, terminal, net):
    return dict(ref=ref, kind="TERM", value=terminal, pins={"T": net}, model=None, offboard=False,
                note=None, sim=None)


# Each link is one wire from a Bus screw to a pin screw; drawn through one breadboard row
# so the drawing library can check it (one wire straight between the two screws is the same).
DESIGN = dict(id="D33", circuit="decision", title="Decision board wiring, group 033", parts=[
    T("J_B11", "Bus 11", "BPM_IN"), T("J_A0", "A0", "BPM_IN"),          # heartbeat -> UART0 RX
    T("J_B12", "Bus 12", "CRY_IN"), T("J_A2", "A2", "CRY_IN"),          # crying -> UART1 RX
    T("J_AR1", "AR1", "F_OUT"), T("J_B13", "Bus 13", "F_OUT"),            # UART0 TX -> motor F
    T("J_AR3", "AR3", "A_OUT"), T("J_B14", "Bus 14", "A_OUT"),            # UART1 TX -> motor A
    T("J_GND", "GND", "GND"), T("J_SG", "Serial GND", "GND"),           # one ground for all boards
])

LAYOUT = dict(
    rails={"L-": "GND", "R-": "GND"},
    nets=["BPM_IN", "CRY_IN", "F_OUT", "A_OUT"],
    netnames={"BPM_IN": "BPM in (Bus 11 to A0)", "CRY_IN": "crying in (Bus 12 to A2)",
              "F_OUT": "F region out (AR1 to Bus 13)", "A_OUT": "A region out (AR3 to Bus 14)", "GND": "GND"},
    zones=[
        dict(name="Inputs: Bus 11 (BPM) to A0, Bus 12 (crying %) to A2", items=[
            ("lead", "Bus 11", "a54"), ("lead", "A0", "c54"),
            ("lead", "Bus 12", "a52"), ("lead", "A2", "c52")]),
        dict(name="Outputs: AR1 (F region) to Bus 13, AR3 (A region) to Bus 14", items=[
            ("lead", "Bus 13", "a50"), ("lead", "AR1", "c50"),
            ("lead", "Bus 14", "a48"), ("lead", "AR3", "c48")]),
        dict(name="GND to Serial GND: one ground for the four boards", items=[
            ("lead", "GND (A)", "R-:28"), ("w", "R-:30", "L-:30"), ("lead", "Serial GND", "L-:28")]),
    ])

CAPTION = """title: Decision board: backbone wires only
parts: 0
recommended: yes

No circuit: five wires put the decision board on the backbone. Bus 11 and Bus 12 bring the BPM and the crying level into A0 and A2 (the two UART inputs); AR1 and AR3 (the two UART outputs; the shield does not pass outputs on the A pins) send the F and A regions on Bus 13 and Bus 14; GND to Serial GND gives every board the same ground. Each wire may go straight from screw to screw; the drawing takes it through one breadboard row.
+ nothing to build or adjust
- A1 and A3 are outputs on A-pins: check them on the scope; if one stays silent, move it to a free AR pin
"""


def draw():
    for z in LAYOUT["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN, LAYOUT)
    errs, rules = b.check(), b.lint()
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[decision]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    os.makedirs(HW, exist_ok=True)
    open(os.path.join(HW, "breadboard.svg"), "w").write(b.svg())
    open(os.path.join(HW, "caption.txt"), "w").write(CAPTION)
    print(os.path.relpath(os.path.join(HW, "breadboard.svg"), REPO))
    return not errs and not rules


if __name__ == "__main__":
    sys.exit(0 if draw() else 1)
