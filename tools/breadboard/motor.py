"""Breadboard drawings of group 033's motor stage proposals, both channels (submodules/motor-driver/hardware).

Uses team 32's drawing library, breadboard.py, as it is: it is not copied into this repo.
The netlists and the hole-by-hole layouts below are ours and written by hand (no autoplace).

    python3 tools/breadboard/motor.py          # all three proposals
    python3 tools/breadboard/motor.py b        # one of them
    BB_LIB=<folder holding breadboard.py> python3 tools/breadboard/motor.py

Writes submodules/motor-driver/hardware/proposals/<X-slug>/{breadboard.svg,caption.txt}, and proposal A
with the backbone wires to submodules/motor-driver/hardware/{breadboard-v2-lowside.svg,caption-v2-lowside.txt},
the new wires outlined in pink (`motor.py wired` for that one alone; the drawing before is hardware/breadboard-v1.svg).
The board's main drawing, hardware/breadboard.svg, is the built Darlington stage: tools/breadboard/motor_darlington.py. Prints the
library's two checks for each: the board's connections against the netlist, and its drawing rules.

  a  LM324 comparator on 12 V, IRF540 low side, 1N4007 flyback (the circuit in the README)
  b  TIP132 Darlington low side straight from the PWM pin through a base resistor
  c  BC550 level shifter on 12 V driving the IRF540 gate (inverts the PWM)
"""
import os
import sys

LIB = os.environ.get("BB_LIB", os.path.expanduser("~/projects/RYB-Martin/workspace/drafts/bin-circuits"))
sys.path.insert(0, LIB)
import breadboard as B   # noqa: E402
import changes           # noqa: E402  (tools/breadboard/changes.py)

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HW = os.path.join(REPO, "submodules", "motor-driver", "hardware")
B.RAIL_LABEL.update({"P12V": "+12 V", "P3V3": "+3.3 V", "GND": "GND"})


def P(ref, kind, value, pins, offboard=False):
    return dict(ref=ref, kind=kind, value=value, pins=pins, model=None, offboard=offboard, note=None, sim=None)


# ------------------------------------------------------------------ A: LM324 + IRF540
# Per channel: the PYNQ's 3.3 V PWM -> an LM324 section used as a comparator against 1.57 V,
# powered from 12 V, so its output swings 0 to about 10.5 V -> IRF540 gate -> the IRF540
# pulls Motor - to ground; Motor + sits on 12 V; 1N4007 across the load for its inductance.
# Non-inverting, and a 10k pull-down on the PWM input keeps the motor off while the PYNQ is
# off or booting.
DESIGN_A = dict(id="M33", circuit="motor", title="Motor stage, group 033", parts=[
    P("R1", "R", "10k", {1: "P12V", 2: "VREF"}),
    P("R2", "R", "1.5k", {1: "VREF", 2: "GND"}),
    P("R3", "R", "10k", {1: "PWM_F", 2: "GND"}),
    P("R4", "R", "10k", {1: "PWM_A", 2: "GND"}),
    P("R5", "R", "100", {1: "DRV_F", 2: "G_F"}),
    P("R6", "R", "100", {1: "DRV_A", 2: "G_A"}),
    P("U1", "LM324", "LM324N", {
        4: "P12V", 11: "GND",
        3: "PWM_F", 2: "VREF", 1: "DRV_F",                   # A: channel F
        5: "PWM_A", 6: "VREF", 7: "DRV_A",                   # B: channel A
        8: "U1C_UNUSED", 9: "U1C_UNUSED", 10: "GND",
        14: "U1D_UNUSED", 13: "U1D_UNUSED", 12: "GND"}),
    P("Q1", "NMOS", "IRF540", {"G": "G_F", "D": "MF_N", "S": "GND"}),
    P("Q2", "NMOS", "IRF540", {"G": "G_A", "D": "MA_N", "S": "GND"}),
    P("D1", "D", "1N4007", {"A": "MF_N", "K": "P12V"}),
    P("D2", "D", "1N4007", {"A": "MA_N", "K": "P12V"}),
    P("C1", "C", "100n", {1: "P12V", 2: "GND"}),
    P("C2", "CE", "100u", {"+": "P12V", "-": "GND"}),
    P("J_PF", "TERM", "AR10", {"T": "PWM_F"}),
    P("J_PA", "TERM", "AR11", {"T": "PWM_A"}),
    P("J_MFP", "TERM", "Motor F +", {"T": "P12V"}),
    P("J_MFN", "TERM", "Motor F -", {"T": "MF_N"}),
    P("J_MAP", "TERM", "Motor A +", {"T": "P12V"}),
    P("J_MAN", "TERM", "Motor A -", {"T": "MA_N"}),
    P("J_P1", "TERM", "Power 1 + (12 V)", {"T": "P12V"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

# U1 notch down: pins 1-7 on column e rows 8 to 14, pins 8-14 on column f rows 14 down to 8,
# so the reference (pins 2, 6) and supply (pin 4) rows have rail holes beside them.
# Channel F below the chip, channel A above it, mirrored.
LAYOUT_A = dict(
    ic=("U1", 14, "down"),
    rails={"L-": "GND", "L+": "P12V", "R-": "GND", "R+": "P12V"},
    nets=["PWM_F", "PWM_A", "VREF", "DRV_F", "DRV_A", "MF_N", "MA_N"],
    netnames={"PWM_F": "PWM F from AR10", "PWM_A": "PWM A from AR11", "VREF": "VREF 1.57 V",
              "DRV_F": "gate drive F", "DRV_A": "gate drive A", "G_F": "gate F", "G_A": "gate A",
              "MF_N": "Motor F -", "MA_N": "Motor A -", "P12V": "+12 V", "GND": "GND",
              "U1C_UNUSED": "spare section", "U1D_UNUSED": "spare section"},
    zones=[
        dict(name="Power: 12 V on both red rails, GND on both blue rails, PYNQ GND joined", items=[
            ("lead", "Power 1 +", "L+:24"), ("lead", "Power 1 −", "L-:25"),
            ("w", "L+:22", "R+:22"), ("w", "L-:23", "R-:23"), ("lead", "GND (A)", "R-:21"),
            ("p", "C2", "R+:3", "R-:3"), ("p", "C1", "R+:15", "R-:15")]),
        dict(name="U1 LM324N on 12 V, 1.57 V reference, spare sections parked", items=[
            ("ic",), ("w", "a11", "R+:11"), ("w", "j10", "L-:10"), ("w", "j11", "L-:11"),
            ("w", "j12", "L-:12"), ("w", "g13", "g14"), ("w", "g8", "g9"),
            ("p", "R1", "R+:9", "b9"), ("p", "R2", "b13", "R-:13"), ("w", "d9", "d13")]),
        dict(name="PWM inputs from the PYNQ, pulled down", items=[
            ("lead", "AR10", "c10"), ("p", "R3", "b10", "R-:10"),
            ("lead", "AR11", "c12"), ("p", "R4", "b12", "R-:12")]),
        dict(name="Channel F: IRF540 low-side switch for Motor F", items=[
            ("p", "R5", "a8", "a6"), ("p", "Q1", "c6", "c5", "c4"), ("w", "a4", "R-:4"),
            ("p", "D1", "e5", "h5"), ("w", "j5", "L+:5"),
            ("lead", "Motor F −", "a5"), ("lead", "Motor F +", "R+:7")]),
        dict(name="Channel A: IRF540 low-side switch for Motor A", items=[
            ("p", "R6", "a14", "a16"), ("p", "Q2", "c16", "c17", "c18"), ("w", "a18", "R-:18"),
            ("p", "D2", "e17", "h17"), ("w", "j17", "L+:17"),
            ("lead", "Motor A −", "a17"), ("lead", "Motor A +", "R+:19")]),
    ])


# ------------------------------------------------------------------ A with the backbone wires
# The motor board takes its two regions from the decision board: Bus 13 (F) into A0 (UART0 RX),
# Bus 14 (A) into A2 (UART1 RX), and shares GND with the other boards through Serial GND.
DESIGN_A_WIRED = dict(DESIGN_A, title="Motor stage, group 033, with the backbone wires", parts=DESIGN_A["parts"] + [
    P("J_B13", "TERM", "Bus 13", {"T": "BUS13"}),
    P("J_A0", "TERM", "A0", {"T": "BUS13"}),
    P("J_B14", "TERM", "Bus 14", {"T": "BUS14"}),
    P("J_A2", "TERM", "A2", {"T": "BUS14"}),
    P("J_SG", "TERM", "Serial GND", {"T": "GND"}),
])

LAYOUT_A_WIRED = dict(LAYOUT_A, zones=LAYOUT_A["zones"] + [
    dict(name="Added: the backbone. Bus 13 (F) to A0, Bus 14 (A) to A2, GND to Serial GND", items=[
        ("lead", "Bus 13", "a50"), ("lead", "A0", "c50"),
        ("lead", "Bus 14", "a48"), ("lead", "A2", "c48"),
        ("lead", "Serial GND", "L-:28")])])

WIRED_NOTE = ("Pink outline: added since the first drawing", [
    "Bus 13 to A0 (via row 50, or one wire screw to screw): the F region from the decision board.",
    "Bus 14 to A2 (via row 48, or one wire screw to screw): the A region from the decision board.",
    "GND to Serial GND (left rail to the Serial GND screw): the four boards share one ground through the backbone.",
])


# ------------------------------------------------------------------ B: TIP132 Darlington, low side
# The PWM pin feeds the Darlington's base through 220 ohm: 2.7 mA at the pin's measured 2.4 V
# (about 7 mA if it is a full 3.3 V), enough for about 1.3 A. The TIP132 drops 1 to 1.5 V, so the
# motor sees about 11 V, not 12. The 1N4007 catches the winding's kick (the TIP132 has its own
# diode too). Non-inverting, no chip, no gate pull-down needed (the Darlington has its own
# base-emitter resistors).
DESIGN_B = dict(id="M33B", circuit="motor", title="Motor stage B, group 033", parts=[
    P("R1", "R", "220", {1: "PWM_F", 2: "BASE_F"}),
    P("R2", "R", "220", {1: "PWM_A", 2: "BASE_A"}),
    P("Q1", "DARL", "TIP132", {"B": "BASE_F", "C": "MF_N", "E": "GND"}),
    P("Q2", "DARL", "TIP132", {"B": "BASE_A", "C": "MA_N", "E": "GND"}),
    P("D1", "D", "1N4007", {"A": "MF_N", "K": "P12V"}),
    P("D2", "D", "1N4007", {"A": "MA_N", "K": "P12V"}),
    P("C1", "CE", "100u", {"+": "P12V", "-": "GND"}),
    P("J_PF", "TERM", "AR10", {"T": "PWM_F"}),
    P("J_PA", "TERM", "AR11", {"T": "PWM_A"}),
    P("J_MFP", "TERM", "Motor F +", {"T": "P12V"}),
    P("J_MFN", "TERM", "Motor F -", {"T": "MF_N"}),
    P("J_MAP", "TERM", "Motor A +", {"T": "P12V"}),
    P("J_MAN", "TERM", "Motor A -", {"T": "MA_N"}),
    P("J_P1", "TERM", "Power 1 + (12 V)", {"T": "P12V"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

LAYOUT_B = dict(
    rails={"R-": "GND", "R+": "P12V"},
    nets=["PWM_F", "PWM_A", "BASE_F", "BASE_A", "MF_N", "MA_N"],
    netnames={"PWM_F": "PWM F from AR10", "PWM_A": "PWM A from AR11", "BASE_F": "base F", "BASE_A": "base A",
              "MF_N": "Motor F -", "MA_N": "Motor A -", "P12V": "+12 V", "GND": "GND"},
    zones=[
        dict(name="Power: 12 V on the red rail, GND on the blue rail, PYNQ GND joined", items=[
            ("lead", "Power 1 +", "R+:15"), ("lead", "Power 1 −", "R-:15"), ("lead", "GND (A)", "R-:5"),
            ("p", "C1", "R+:17", "R-:17")]),
        dict(name="Channel F: TIP132 low-side switch for Motor F", items=[
            ("p", "Q1", "c11", "c10", "c9"), ("w", "a9", "R-:9"),
            ("p", "R1", "a14", "a11"), ("lead", "AR10", "c14"),
            ("p", "D1", "e10", "e13"), ("w", "d13", "R+:13"),
            ("lead", "Motor F −", "a10"), ("lead", "Motor F +", "R+:11")]),
        dict(name="Channel A: TIP132 low-side switch for Motor A", items=[
            ("p", "Q2", "c21", "c20", "c19"), ("w", "a19", "R-:19"),
            ("p", "R2", "a24", "a21"), ("lead", "AR11", "c24"),
            ("p", "D2", "e20", "e23"), ("w", "d23", "R+:23"),
            ("lead", "Motor A −", "a20"), ("lead", "Motor A +", "R+:21")]),
    ])

# ------------------------------------------------------------------ C: BC550 level shifter + IRF540
# Per channel: the PWM pin drives a BC550C (1 k base resistor) whose collector, pulled up to 12 V
# by 1 k, drives the IRF540 gate: a full 12 V gate. The stage INVERTS: pin high = motor off. A
# 10 k to 3.3 V keeps the base up while the pin floats, so the motor is off during boot. The
# firmware would need to invert the PWM (and a crash that zeroes the duty would drive the motor
# at full speed).
DESIGN_C = dict(id="M33C", circuit="motor", title="Motor stage C, group 033", parts=[
    P("R1", "R", "1k", {1: "PWM_F", 2: "BASE_F"}),
    P("R2", "R", "1k", {1: "P12V", 2: "GATE_F"}),
    P("R3", "R", "10k", {1: "P3V3", 2: "BASE_F"}),
    P("R4", "R", "1k", {1: "PWM_A", 2: "BASE_A"}),
    P("R5", "R", "1k", {1: "P12V", 2: "GATE_A"}),
    P("R6", "R", "10k", {1: "P3V3", 2: "BASE_A"}),
    P("Q1", "Q", "BC550C", {"C": "GATE_F", "B": "BASE_F", "E": "GND"}),
    P("Q2", "NMOS", "IRF540", {"G": "GATE_F", "D": "MF_N", "S": "GND"}),
    P("Q3", "Q", "BC550C", {"C": "GATE_A", "B": "BASE_A", "E": "GND"}),
    P("Q4", "NMOS", "IRF540", {"G": "GATE_A", "D": "MA_N", "S": "GND"}),
    P("D1", "D", "1N4007", {"A": "MF_N", "K": "P12V"}),
    P("D2", "D", "1N4007", {"A": "MA_N", "K": "P12V"}),
    P("C1", "CE", "100u", {"+": "P12V", "-": "GND"}),
    P("J_PF", "TERM", "AR10", {"T": "PWM_F"}),
    P("J_PA", "TERM", "AR11", {"T": "PWM_A"}),
    P("J_MFP", "TERM", "Motor F +", {"T": "P12V"}),
    P("J_MFN", "TERM", "Motor F -", {"T": "MF_N"}),
    P("J_MAP", "TERM", "Motor A +", {"T": "P12V"}),
    P("J_MAN", "TERM", "Motor A -", {"T": "MA_N"}),
    P("J_P1", "TERM", "Power 1 + (12 V)", {"T": "P12V"}),
    P("J_P3", "TERM", "Power 3 + (3.3 V)", {"T": "P3V3"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

LAYOUT_C = dict(
    rails={"L-": "GND", "L+": "P3V3", "R-": "GND", "R+": "P12V"},
    nets=["PWM_F", "PWM_A", "BASE_F", "BASE_A", "GATE_F", "GATE_A", "MF_N", "MA_N"],
    netnames={"PWM_F": "PWM F from AR10", "PWM_A": "PWM A from AR11", "BASE_F": "base F", "BASE_A": "base A",
              "GATE_F": "gate F", "GATE_A": "gate A", "MF_N": "Motor F -", "MA_N": "Motor A -",
              "P12V": "+12 V", "P3V3": "+3.3 V", "GND": "GND"},
    zones=[
        dict(name="Power: 12 V on the right red rail, 3.3 V on the left red rail, GND on both blue rails", items=[
            ("lead", "Power 1 +", "R+:15"), ("lead", "Power 1 −", "R-:15"), ("lead", "GND (A)", "R-:5"),
            ("lead", "Power 3 +", "L+:15"), ("w", "L-:16", "R-:16"),
            ("p", "C1", "R+:17", "R-:17")]),
        dict(name="Channel F: BC550 level shifter and IRF540 for Motor F", items=[
            ("p", "Q1", "h11", "h10", "h9"), ("w", "j9", "L-:9"), ("p", "R3", "L+:10", "j10"),
            ("p", "R1", "g13", "g10"), ("lead", "AR10", "i13"), ("w", "f11", "e11"),
            ("p", "Q2", "c11", "c10", "c9"), ("w", "a9", "R-:9"), ("p", "R2", "R+:11", "a11"),
            ("p", "D1", "e10", "e7"), ("w", "d7", "R+:7"),
            ("lead", "Motor F −", "a10"), ("lead", "Motor F +", "R+:9")]),
        dict(name="Channel A: BC550 level shifter and IRF540 for Motor A", items=[
            ("p", "Q3", "h23", "h22", "h21"), ("w", "j21", "L-:21"), ("p", "R6", "L+:22", "j22"),
            ("p", "R4", "g25", "g22"), ("lead", "AR11", "i25"), ("w", "f23", "e23"),
            ("p", "Q4", "c23", "c22", "c21"), ("w", "a21", "R-:21"), ("p", "R5", "R+:23", "a23"),
            ("p", "D2", "e22", "e19"), ("w", "d19", "R+:19"),
            ("lead", "Motor A −", "a22"), ("lead", "Motor A +", "R+:21")]),
    ])

# ------------------------------------------------------------------ the three proposals
PROPOSALS = {
    "a": dict(slug="a-lm324-irf540", design=DESIGN_A, layout=LAYOUT_A, title="LM324 comparator and IRF540",
              parts=13, rec=True,
              text="One LM324 on 12 V turns each 3.3 V PWM into a 0 to 10.5 V gate drive for an IRF540 that pulls the motor's minus to ground, with a 1N4007 across each motor. "
                   "An LM741 per channel does not work here: its inputs cannot go down to the 1.6 V reference and its output stays above the IRF540's threshold.",
              adv=["full 12 V on the motor, 0.08 ohm switch, nothing gets warm",
                   "does not invert: a crash or a floating pin leaves the motor off"],
              dis=["a 14-pin chip for two sections, the other two parked",
                   "13 parts, the gate edges take about 20 us"]),
    "b": dict(slug="b-tip132-darlington", design=DESIGN_B, layout=LAYOUT_B, title="TIP132 Darlington straight from the pin",
              parts=7, rec=False,
              text="The PWM pin drives a TIP132 Darlington through a 220 ohm base resistor, one per channel, with a 1N4007 across each motor; no chip and no gate drive supply.",
              adv=["7 parts, the simplest board, does not invert",
                   "no 12 V logic, so nothing to damage the PYNQ pin"],
              dis=["the Darlington drops 1 to 1.5 V: the motor sees about 11 V, short of the course's 12 V, and it dissipates over 1 W at 1 A",
                   "base current of 3 to 7 mA from the pin: close to the pin's limit, measure it"]),
    "c": dict(slug="c-bc550-shifter-irf540", design=DESIGN_C, layout=LAYOUT_C, title="BC550 level shifter and IRF540",
              parts=13, rec=False,
              text="A BC550C per channel pulls the IRF540's gate between 0 and 12 V through a 1 k pull-up; it needs no chip but it inverts the PWM, so the firmware would need an INVERT define.",
              adv=["full 12 V gate drive and a 0.08 ohm switch, fast edges",
                   "no op-amp, only bin transistors"],
              dis=["inverting: a crash that zeroes the duty, or a floating pin, runs the motor at full speed unless the 10 k pull-ups hold",
                   "as many parts as proposal A and a firmware change"]),
}


def caption(p):
    out = [f"title: {p['title']}", f"parts: {p['parts']}", f"recommended: {'yes' if p['rec'] else 'no'}", "", p["text"]]
    out += [f"+ {a}" for a in p["adv"]] + [f"- {d}" for d in p["dis"]]
    return "\n".join(out) + "\n"


def draw(key):
    p = PROPOSALS[key]
    layout = p["layout"]
    for z in layout["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(p["design"], layout)
    errs, rules = b.check(), b.lint()
    svg = b.svg()
    for e in errs + rules + b.errors:
        print("   ", e)
    print(f"[{key}]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    folder = os.path.join(HW, "proposals", p["slug"])
    os.makedirs(folder, exist_ok=True)
    open(os.path.join(folder, "breadboard.svg"), "w").write(svg)
    open(os.path.join(folder, "caption.txt"), "w").write(caption(p))
    print(os.path.relpath(os.path.join(folder, "breadboard.svg"), REPO))


def draw_wired():
    """hardware/breadboard-v2-lowside.svg: proposal A with the backbone wires, outlined in pink (not used: the setup reads Motor +)."""
    layout = LAYOUT_A_WIRED
    for z in layout["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN_A_WIRED, layout)
    errs, rules = b.check(), b.lint()
    svg = changes.mark(b.svg(), changes.zone_keys(b, len(layout["zones"]) - 1), *WIRED_NOTE)
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[wired]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    p = dict(PROPOSALS["a"], title="LM324 comparator and IRF540, with the backbone wires",
             text=PROPOSALS["a"]["text"] + " Bus 13 and Bus 14 bring the F and A regions from the decision board into A0 and A2.")
    open(os.path.join(HW, "breadboard-v2-lowside.svg"), "w").write(svg)
    open(os.path.join(HW, "caption-v2-lowside.txt"), "w").write(caption(p))
    print(os.path.relpath(os.path.join(HW, "breadboard-v2-lowside.svg"), REPO))


if __name__ == "__main__":
    for k in (sys.argv[1:] or sorted(PROPOSALS) + ["wired"]):
        draw_wired() if k == "wired" else draw(k)
