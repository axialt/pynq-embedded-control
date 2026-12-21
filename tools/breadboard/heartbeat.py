"""Breadboard drawings of group 033's heartbeat circuit proposals (submodules/heartbeat/hardware).

Uses team 32's drawing library, breadboard.py, as it is: it is not copied into this repo.
The netlists and the hole-by-hole layouts below are ours and written by hand (no autoplace).

    python3 tools/breadboard/heartbeat.py          # all three proposals
    python3 tools/breadboard/heartbeat.py b        # one of them
    BB_LIB=<folder holding breadboard.py> python3 tools/breadboard/heartbeat.py

Writes submodules/heartbeat/hardware/proposals/<X-slug>/{breadboard.svg,caption.txt}, and proposal A
as built on 16 December to submodules/heartbeat/hardware/{breadboard.svg,caption.txt} with the
changes outlined in pink (`heartbeat.py built` for that one alone; the drawing before the bench test
is hardware/breadboard-v1.svg). Prints the
library's two checks for each: the board's connections against the netlist, and its drawing rules.

  a  BPW34 photodiode, trimmer, capacitor and an LM324 follower (the circuit in the README)
  b  SFH309FA phototransistor with a trimmer and a capacitor, straight into A1
  c  BPW34 photodiode and two SN74HC14 gates (Schmitt trigger) into a digital pin
"""
import os
import sys

LIB = os.environ.get("BB_LIB", os.path.expanduser("~/projects/RYB-Martin/workspace/drafts/bin-circuits"))
sys.path.insert(0, LIB)
import breadboard as B   # noqa: E402
import changes           # noqa: E402  (tools/breadboard/changes.py)

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HW = os.path.join(REPO, "submodules", "heartbeat", "hardware")
B.RAIL_LABEL.update({"P5V": "+5 V", "P3V3": "+3.3 V", "GND": "GND"})


def P(ref, kind, value, pins, offboard=False):
    return dict(ref=ref, kind=kind, value=value, pins=pins, model=None, offboard=offboard, note=None, sim=None)


# ------------------------------------------------------------------ A: photodiode and follower
# Photodiode in photoconductive mode: the light current flows through RV1, C1 smooths the
# LED's 4.4 kHz PWM (tau = RV1 x C1, about 1.5 ms at 150k), section B follows, A1 reads it.
# SENSE can never go above 3.3 V (the cathode's supply), so neither can A1.
DESIGN_A = dict(id="HB33", circuit="heartbeat", title="Heartbeat sensor, group 033", parts=[
    P("D1", "PD", "BPW34", {"K": "P3V3", "A": "SENSE"}, offboard=True),
    P("RV1", "POT", "1M", {1: "SENSE", "W": "GND", 3: "GND"}),
    P("C1", "C", "10n", {1: "SENSE", 2: "GND"}),
    P("C2", "C", "100n", {1: "P5V", 2: "GND"}),
    P("U1", "LM324", "LM324N", {
        4: "P5V", 11: "GND",
        7: "A1", 6: "A1", 5: "SENSE",                       # B: the follower
        1: "U1A_UNUSED", 2: "U1A_UNUSED", 3: "GND",          # the others parked
        8: "U1C_UNUSED", 9: "U1C_UNUSED", 10: "GND",
        14: "U1D_UNUSED", 13: "U1D_UNUSED", 12: "GND"}),
    P("J_HB1", "TERM", "HB1", {"T": "P3V3"}),
    P("J_HB2", "TERM", "HB2", {"T": "SENSE"}),
    P("J_A1", "TERM", "A1", {"T": "A1"}),
    P("J_P2", "TERM", "Power 2 + (5 V)", {"T": "P5V"}),
    P("J_P3", "TERM", "Power 3 + (3.3 V)", {"T": "P3V3"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

# U1 notch up, pins 1-7 on column f rows 43 down to 37, pins 8-14 on column e rows 37 up to 43.
LAYOUT_A = dict(
    ic=("U1", 43, "up"),
    rails={"L-": "GND", "L+": "P5V", "R-": "GND"},
    nets=["SENSE", "A1", "P3V3"],
    netnames={"SENSE": "SENSE, photodiode", "A1": "to A1", "P3V3": "+3.3 V", "P5V": "+5 V", "GND": "GND",
              "U1A_UNUSED": "spare section", "U1C_UNUSED": "spare section", "U1D_UNUSED": "spare section"},
    zones=[
        dict(name="Power: 5 V and GND on the left rails, GND on the right rail", items=[
            ("lead", "Power 2 +", "L+:61"), ("lead", "Power 2 −", "L-:60"),
            ("w", "L-:57", "R-:57"), ("lead", "GND (A)", "R-:31")]),
        dict(name="U1 LM324N, power, spare sections parked", items=[
            ("ic",), ("w", "j40", "L+:40"), ("w", "a40", "R-:40"), ("p", "C2", "L+:42", "L-:42"),
            ("w", "g42", "g43"), ("w", "j41", "L-:41"),
            ("w", "d37", "d38"), ("w", "a39", "R-:39"),
            ("w", "d42", "d43"), ("w", "a41", "R-:41")]),
        dict(name="Photodiode, load and filter", items=[
            ("lead", "Power 3 +", "j47"), ("lead", "HB1", "i47"), ("lead", "HB2", "h39"),
            ("w", "j39", "j35"), ("p", "RV1", "h35", "h34", "h33"),
            ("w", "j34", "L-:34"), ("w", "j33", "L-:33"), ("p", "C1", "f35", "f34")]),
        dict(name="Follower, out to A1", items=[
            ("w", "g37", "g38"), ("w", "h37", "h36"), ("w", "f36", "e36"), ("lead", "A1", "a36")]),
    ])


# ------------------------------------------------------------------ A as built (16 December)
# The bench test changed A in two places. The trimmer became a fixed 27 k (the team's choice:
# one less thing to set), and Power 3's minus now goes to GND: each Power terminal comes from its
# own supply output, so without that wire the 3.3 V floated (0.3 V measured against GND).
DESIGN_A_BUILT = dict(DESIGN_A, title="Heartbeat sensor, group 033, as built on 16 December",
                      parts=[p for p in DESIGN_A["parts"] if p["ref"] != "RV1"]
                      + [P("R1", "R", "27k", {1: "SENSE", 2: "GND"}),
                         # the backbone: BPM out of AR1 (UART0 TX) onto Bus 11, GND shared with every board
                         P("J_AR1", "TERM", "AR1", {"T": "BUS11"}),
                         P("J_B11", "TERM", "Bus 11", {"T": "BUS11"}),
                         P("J_SG", "TERM", "Serial GND", {"T": "GND"})])

LAYOUT_A_BUILT = dict(LAYOUT_A, zones=[
    LAYOUT_A["zones"][0], LAYOUT_A["zones"][1],
    dict(name="Photodiode and filter", items=[
        ("lead", "Power 3 +", "j47"), ("lead", "HB1", "i47"), ("lead", "HB2", "h39"),
        ("w", "j39", "j35"), ("w", "j34", "L-:34"), ("p", "C1", "f35", "f34")]),
    LAYOUT_A["zones"][3],
    dict(name="Changed after the bench test: R1 instead of the trimmer, Power 3 − to GND", items=[
        ("lead", "Power 3 −", "L-:46"), ("p", "R1", "h35", "h33"), ("w", "j33", "L-:33")]),
    dict(name="Added: the backbone. AR1 (BPM out) to Bus 11, GND to Serial GND", items=[
        ("lead", "AR1", "j5"), ("w", "f5", "e5"), ("lead", "Bus 11", "a5"),
        ("lead", "Serial GND", "L-:28")]),
])

BUILT_NOTE = ("Pink outline: changed since the first drawing", [
    "AR1 to Bus 11 (via row 5, or one wire screw to screw): the BPM goes to the decision board.",
    "GND to Serial GND (left rail to the Serial GND screw): the four boards share one ground through the backbone.",
    "Power 3 − to the GND rail: without it the 3.3 V floated (0.3 V against GND) and the photodiode got no bias.",
    "R1 27 kΩ instead of the 1 MΩ trimmer RV1: with RV1 at 1 MΩ room light alone pushed A1 to 3.3 V.",
    "27 kΩ gave pulses of about 0.25 V on the scope; up to about 100 kΩ makes them bigger, keep the top under 3 V.",
    "Photodiode: cathode (marked side) to HB1, anode to HB2. The other way round A1 sits near 3.3 V whatever the light.",
])


# ------------------------------------------------------------------ B: phototransistor into A1
# The SFH309FA's collector current through RV1 (in parallel with A1's own 3.3 k load) is the
# signal; C1 smooths the LED's 4.4 kHz PWM. No chip: three parts.
DESIGN_B = dict(id="HB33B", circuit="heartbeat", title="Heartbeat sensor B, group 033", parts=[
    P("Q1", "PD", "SFH309FA-4", {"K": "P3V3", "A": "SENSE"}, offboard=True),
    P("RV1", "POT", "10k", {1: "SENSE", "W": "GND", 3: "GND"}),
    P("C1", "C", "470n", {1: "SENSE", 2: "GND"}),
    P("J_HB1", "TERM", "HB1", {"T": "P3V3"}),
    P("J_HB2", "TERM", "HB2", {"T": "SENSE"}),
    P("J_A1", "TERM", "A1", {"T": "SENSE"}),
    P("J_P3", "TERM", "Power 3 + (3.3 V)", {"T": "P3V3"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

LAYOUT_B = dict(
    rails={"L-": "GND", "L+": "P3V3", "R-": "GND"},
    nets=["SENSE", "P3V3"],
    netnames={"SENSE": "SENSE, to A1", "P3V3": "+3.3 V", "GND": "GND"},
    zones=[
        dict(name="Power: 3.3 V on the red rail, GND on the blue rails", items=[
            ("lead", "Power 3 +", "L+:41"), ("lead", "Power 3 −", "L-:41"),
            ("w", "L-:39", "R-:39"), ("lead", "GND (A)", "R-:43")]),
        dict(name="Phototransistor, load trimmer and capacitor", items=[
            ("lead", "HB1", "L+:40"), ("lead", "HB2", "i37"),
            ("w", "j36", "j37"), ("p", "RV1", "h36", "h35", "h34"),
            ("w", "j35", "L-:35"), ("w", "j34", "L-:34"), ("p", "C1", "f36", "f35")]),
        dict(name="Out to A1", items=[
            ("w", "g37", "d37"), ("lead", "A1", "a37")]),
    ])

# ------------------------------------------------------------------ C: Schmitt trigger, digital
# Same photodiode and trimmer as A, but the trimmer is set so the LED's full brightness is
# about 3 V; two SN74HC14 gates in series (non-inverting, hysteresis about 0.8 V) turn it into
# a 0 / 3.3 V pulse for a digital pin (IO_AR2). Four gate inputs parked on GND.
DESIGN_C = dict(id="HB33C", circuit="heartbeat", title="Heartbeat sensor C, group 033", parts=[
    P("D1", "PD", "BPW34", {"K": "P3V3", "A": "SENSE"}, offboard=True),
    P("RV1", "POT", "1M", {1: "SENSE", "W": "GND", 3: "GND"}),
    P("C1", "C", "4.7n", {1: "SENSE", 2: "GND"}),
    P("C2", "C", "100n", {1: "P3V3", 2: "GND"}),
    P("U1", "IC", "SN74HC14N", {
        14: "P3V3", 7: "GND",
        1: "SENSE", 2: "MID",                       # gate 1
        3: "MID", 4: "PULSE",                       # gate 2: back to the right way up
        5: "GND", 6: "U1_O6_UNUSED",                # the others parked
        9: "GND", 8: "U1_O8_UNUSED",
        11: "GND", 10: "U1_O10_UNUSED",
        13: "GND", 12: "U1_O12_UNUSED"}),
    P("J_HB1", "TERM", "HB1", {"T": "P3V3"}),
    P("J_HB2", "TERM", "HB2", {"T": "SENSE"}),
    P("J_AR2", "TERM", "AR2", {"T": "PULSE"}),
    P("J_P3", "TERM", "Power 3 + (3.3 V)", {"T": "P3V3"}),
    P("J_GND", "TERM", "GND", {"T": "GND"}),
])

# U1 notch up, pins 1-7 on column f rows 51 down to 45, pins 8-14 on column e rows 45 up to 51.
LAYOUT_C = dict(
    ic=("U1", 51, "up"),
    rails={"L-": "GND", "L+": "P3V3", "R-": "GND", "R+": "P3V3"},
    nets=["SENSE", "MID", "PULSE", "P3V3"],
    netnames={"SENSE": "SENSE, photodiode", "MID": "between the gates", "PULSE": "pulse to AR2",
              "P3V3": "+3.3 V", "GND": "GND",
              "U1_O6_UNUSED": "spare gate", "U1_O8_UNUSED": "spare gate",
              "U1_O10_UNUSED": "spare gate", "U1_O12_UNUSED": "spare gate"},
    zones=[
        dict(name="Power: 3.3 V on both red rails, GND on both blue rails", items=[
            ("lead", "Power 3 +", "L+:55"), ("lead", "Power 3 −", "L-:55"),
            ("w", "L+:57", "R+:57"), ("w", "L-:58", "R-:58"), ("lead", "GND (A)", "R-:59")]),
        dict(name="U1 SN74HC14N on 3.3 V, spare gates parked", items=[
            ("ic",), ("w", "a51", "R+:51"), ("w", "j45", "L-:45"), ("w", "j47", "L-:47"),
            ("w", "a46", "R-:46"), ("w", "a48", "R-:48"), ("w", "c50", "c48"),
            ("p", "C2", "R+:47", "R-:47")]),
        dict(name="Photodiode, load and filter", items=[
            ("lead", "HB1", "L+:52"), ("lead", "HB2", "i51"),
            ("w", "j51", "j52"), ("p", "RV1", "h52", "h53", "h54"),
            ("w", "j53", "L-:53"), ("w", "j54", "L-:54"), ("p", "C1", "f52", "f53")]),
        dict(name="Two gates in series, pulse out to AR2", items=[
            ("w", "g50", "g49"), ("lead", "AR2", "i48")]),
    ])

# ------------------------------------------------------------------ the three proposals
PROPOSALS = {
    "a": dict(slug="a-photodiode-lm324", design=DESIGN_A, layout=LAYOUT_A, title="Photodiode and LM324 follower",
              parts=5, rec=True,
              text="A BPW34 photodiode in reverse bias gives a current that the trimmer turns into a voltage; a capacitor smooths the LED's 4.4 kHz PWM and one LM324 section buffers it into A1. "
                   "An LM741 does not fit here: on a single supply its inputs and output cannot get near 0 V, so the LM324 stays.",
              adv=["gain set by the trimmer, strong output into A1's 3.3 k load, never above 3.3 V",
                   "works with any LED colour, the detector is already tested with it"],
              dis=["a 14-pin chip for one section, the other three parked",
                   "needs 5 V as well as 3.3 V"]),
    "b": dict(slug="b-phototransistor-direct", design=DESIGN_B, layout=LAYOUT_B, title="Phototransistor straight into A1",
              parts=3, rec=False,
              text="An SFH309FA phototransistor lets the LED's light through to a 10 kΩ trimmer; a 470 nF capacitor smooths the PWM and the node goes straight to A1, no chip.",
              adv=["three parts, no chip, only 3.3 V",
                   "the phototransistor gives far more current than a photodiode"],
              dis=["its daylight filter barely sees a red or green LED: check on the real wrist first",
                   "no buffer: A1's 3.3 k load and mains hum on the high impedance node, and the gain can only be turned down"]),
    "c": dict(slug="c-schmitt-digital", design=DESIGN_C, layout=LAYOUT_C, title="Photodiode and Schmitt trigger, digital pin",
              parts=5, rec=False,
              text="The same photodiode and trimmer, but two SN74HC14 gates turn the light into a clean 0 / 3.3 V pulse for the digital pin AR2, one pulse per beat; the firmware counts edges instead of reading the ADC.",
              adv=["no op-amp and no 5 V, the pulse is already a logic level",
                   "very little noise sensitivity once the trimmer is right"],
              dis=["the trimmer window is narrow (full light about 3 to 3.5 V): too low misses beats, too high gives false ones",
                   "needs a new edge-counting detector in the firmware (beat.c reads the ADC)"]),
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


def draw_built():
    """hardware/breadboard.svg: proposal A as built, changes outlined in pink.
    The drawing before the bench test stays in hardware/breadboard-v1.svg."""
    layout = LAYOUT_A_BUILT
    for z in layout["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = B.Board(DESIGN_A_BUILT, layout)
    errs, rules = b.check(), b.lint()
    n = len(layout["zones"])
    svg = changes.mark(b.svg(), changes.zone_keys(b, n - 2) + changes.zone_keys(b, n - 1), *BUILT_NOTE)
    for e in errs + rules + b.errors:
        print("   ", e)
    print("[built]", "connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    p = dict(PROPOSALS["a"], parts=5, title="Photodiode and LM324 follower, as built on 16 December",
             text="Proposal A after the bench test: R1 (27 kΩ) replaces the trimmer and Power 3 − goes to GND. "
                  "A BPW34 photodiode in reverse bias gives a current that R1 turns into a voltage; C1 smooths the LED's "
                  "4.4 kHz PWM and one LM324 section buffers it into A1.")
    open(os.path.join(HW, "breadboard.svg"), "w").write(svg)
    open(os.path.join(HW, "caption.txt"), "w").write(caption(p))
    print(os.path.relpath(os.path.join(HW, "breadboard.svg"), REPO))
    return not errs and not rules


if __name__ == "__main__":
    for k in (sys.argv[1:] or sorted(PROPOSALS) + ["built"]):
        draw_built() if k == "built" else draw(k)
