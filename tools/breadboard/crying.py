"""Breadboard drawings of group 033's crying (microphone) circuit proposals (submodules/crying/hardware).

Three proposals, the same idea: amplify the dynamic microphone and bias it at mid-range; the PYNQ
ADC (A0) samples the audio itself and the program computes the loudness. They differ in the amplifier.

    python3 tools/breadboard/crying.py [a|b|c|all]        (default: all)
    BB_LIB=<folder holding breadboard.py> python3 tools/breadboard/crying.py

Writes submodules/crying/hardware/proposals/<X>-<slug>/{breadboard.svg,caption.txt}, and proposal A as
built on 16 December to submodules/crying/hardware/{breadboard.svg,caption.txt} with the changes
outlined in pink (`crying.py built` for that one alone; the drawing before the bench test is
hardware/breadboard-v1.svg). Prints the library's two checks for each drawing: the board's
connections against the netlist, and its drawing rules.

Uses team 32's drawing library, breadboard.py, as it is (not copied here). The netlists and the
hole-by-hole layouts are ours, written by hand. The library draws one 14-pin chip; the subclass below
places 8-pin chips (LM741, NE5532), several per board.
"""
import os
import sys

LIB = os.environ.get("BB_LIB", os.path.expanduser("~/projects/RYB-Martin/workspace/drafts/bin-circuits"))
sys.path.insert(0, LIB)
import breadboard as B   # noqa: E402
import changes           # noqa: E402  (tools/breadboard/changes.py)

B.RAIL_LABEL["VB"] = "VB 6 V"       # mid-supply bias; the library's default label is another team's 2.0 V
B.RAIL_LABEL["P12V"] = "+12 V"

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HW = os.path.join(REPO, "submodules", "crying", "hardware")


def P(ref, kind, value, pins, offboard=False):
    return dict(ref=ref, kind=kind, value=value, pins=pins, model=None, offboard=offboard, note=None, sim=None)


# ---------------------------------------------------------------------------------- shared parts
# Mid-supply VB = 6 V from R1/R2 (C1 keeps the 1 kHz motor ripple of the 12 V off it): the op-amps
# work around it, an LM741 on 12 V needs its inputs about 3 V from the rails.
def vb_parts():
    return [P("R1", "R", "10k", {1: "P12V", 2: "VB"}),
            P("R2", "R", "10k", {1: "VB", 2: "GND"}),
            P("C1", "CE", "10u", {"+": "VB", "-": "GND"})]


# Mic: Mic - is GND, Mic + comes in through C2 (47 nF into R3 10 k, 340 Hz high-pass: hum and the
# low-frequency noise recording stay out) onto the amplifier input, which R3 holds at VB.
def mic_parts(inp):
    return [P("C2", "C", "47n", {1: "MICP", 2: inp}),
            P("R3", "R", "10k", {1: inp, 2: "VB"})]


# Output: C3 couples the amplifier (6 V mid) into Rs, which feeds A0, where R4/R5 (3.3 V and GND,
# 1 k each) hold the bias at 1.4 to 1.65 V (the PYNQ's own input adds about 3.3 k to ground).
# Rs against R4 || R5 attenuates the swing to 22 %: even if the op-amp output touched both supply
# rails (plus or minus 6 V around VB) A0 would move only plus or minus 1.3 V around its bias, inside 0 to 3.3 V.
def out_parts(src):
    return [P("C3", "CE", "4.7u", {"+": src, "-": "CS"}),
            P("RS", "R", "1.5k", {1: "CS", 2: "A0"}),
            P("R4", "R", "1k", {1: "P3V3", 2: "A0"}),
            P("R5", "R", "1k", {1: "A0", 2: "GND"}),
            P("C4", "C", "100n", {1: "P12V", 2: "GND"})]


def terms(mic=True):
    return [P("J_MICP", "TERM", "Mic +", {"T": "MICP"}),
            P("J_MICN", "TERM", "Mic -", {"T": "GND"}),
            P("J_A0", "TERM", "A0", {"T": "A0"}),
            P("J_P1", "TERM", "Power 1 + (12 V)", {"T": "P12V"}),
            P("J_P3", "TERM", "Power 3 + (3.3 V)", {"T": "P3V3"}),
            P("J_GND", "TERM", "GND", {"T": "GND"})]


NETNAMES = {"MICP": "Mic +", "IN": "amp input", "IN1": "amp 1 input", "NEG": "inverting input",
            "NEG1": "inverting input 1", "NEG2": "inverting input 2", "G1": "gain leg",
            "G2": "gain leg 2", "OUT": "amp out", "OUT1": "amp 1 out", "OUT2": "amp 2 out",
            "X": "stage coupling", "CS": "after C3", "A0": "to A0", "VB": "VB 6 V", "P12V": "+12 V",
            "P3V3": "+3.3 V", "GND": "GND", "RV1_NC": "", "RV1_NC2": ""}

# ---------------------------------------------------------------------------------- proposal A
# One LM741, non-inverting. Gain 1 + RV1 / (Rg + 1/jwCg): the series Cg makes the DC gain 1, so the
# 741's offset is not amplified and the output rests at VB; above 330 Hz the gain is 1 + RV1/220 = 1 to 456.
A = dict(id="CRYA", circuit="crying", title="Crying microphone amplifier, proposal A: one LM741",
         parts=vb_parts() + mic_parts("IN") + [
    P("U1", "LM741", "LM741CN", {2: "NEG", 3: "IN", 4: "GND", 6: "OUT", 7: "P12V"}),
    P("RV1", "POT", "100k", {1: "OUT", "W": "NEG", 3: "RV1_NC"}),
    P("RG", "R", "220", {1: "NEG", 2: "G1"}),
    P("CG", "C", "2.2u", {1: "G1", 2: "VB"})] + out_parts("OUT") + terms())

A_LAYOUT = dict(
    ics=[("U1", 32, "up")], ic=("U1", 32, "up"),
    rails={"L-": "GND", "L+": "VB", "R-": "GND", "R+": "P12V"},
    nets=["MICP", "IN", "NEG", "OUT", "CS", "A0", "VB"], netnames=NETNAMES,
    zones=[
        dict(name="Power: 12 V on the right rail, GND on both, 3.3 V to row 18", items=[
            ("lead", "Power 1 +", "j60"), ("w", "h60", "R+:60"),
            ("w", "L-:57", "R-:57"), ("lead", "GND (A)", "R-:28"),
            ("lead", "Power 3 +", "j18"), ("w", "g18", "e18"),
            ("p", "C4", "R+:47", "R-:47")]),
        dict(name="VB, 6 V: R1, R2, C1; one wire carries it to the left rail", items=[
            ("w", "a43", "R+:43"), ("p", "R1", "b43", "b40"),
            ("p", "R2", "c40", "c36"), ("p", "C1", "d40", "d36"), ("w", "a36", "R-:36"),
            ("w", "e40", "L+:40")]),
        dict(name="U1 LM741CN: power and GND", items=[
            ("ic",), ("w", "j29", "L-:29"), ("w", "a31", "R+:31")]),
        dict(name="Microphone in: C2, R3 (holds the input at VB)", items=[
            ("lead", "Mic +", "j34"), ("lead", "Mic −", "L-:37"),
            ("p", "C2", "i34", "i30"), ("p", "R3", "j30", "L+:30")]),
        dict(name="Gain: RV1 in the feedback, RG and CG to VB", items=[
            ("p", "RG", "g31", "g27"), ("p", "CG", "j27", "L+:27"),
            ("p", "RV1", "j38", "j37", "j36"), ("w", "h37", "h31"),
            ("w", "b30", "b38"), ("w", "e38", "f38")]),
        dict(name="Output: C3, RS, bias R4 and R5, then A0", items=[
            ("p", "C3", "c30", "c26"), ("p", "RS", "d26", "d22"),
            ("p", "R4", "c18", "c22"), ("p", "R5", "b22", "b19"), ("w", "a19", "R-:19"),
            ("lead", "A0", "a22")]),
    ])


# ---------------------------------------------------------------------------------- proposal B
# Two LM741. Stage 1 is non-inverting, gain 1 + 22k / 1k = 23, with C6 across its feedback (a 3.3 kHz
# first-order low-pass: noise and anything above the voice never reach the ADC). Stage 2 is inverting, gain RV1 / RIN
# = 0 to 100, coupled through CIN (DC gain 1, so the first stage's offset is not amplified). Total 0 to 2300.
Bd = dict(id="CRYB", circuit="crying", title="Crying microphone amplifier, proposal B: two LM741",
          parts=vb_parts() + mic_parts("IN1") + [
    P("U1", "LM741", "LM741CN", {2: "NEG1", 3: "IN1", 4: "GND", 6: "OUT1", 7: "P12V"}),
    P("RF1", "R", "22k", {1: "OUT1", 2: "NEG1"}),
    P("C6", "C", "2.2n", {1: "OUT1", 2: "NEG1"}),
    P("RG1", "R", "1k", {1: "NEG1", 2: "VB"}),
    P("CIN", "C", "1u", {1: "OUT1", 2: "X"}),
    P("RIN", "R", "1k", {1: "X", 2: "NEG2"}),
    P("U2", "LM741", "LM741CN", {2: "NEG2", 3: "VB", 4: "GND", 6: "OUT2", 7: "P12V"}),
    P("RV1", "POT", "100k", {1: "OUT2", "W": "NEG2", 3: "RV1_NC"})] + out_parts("OUT2") + terms())

B_LAYOUT = dict(
    ics=[("U1", 44, "up"), ("U2", 32, "up")], ic=("U2", 32, "up"),
    rails={"L-": "GND", "L+": "VB", "R-": "GND", "R+": "P12V"},
    nets=["MICP", "IN1", "NEG1", "OUT1", "X", "NEG2", "OUT2", "A0", "VB"], netnames=NETNAMES,
    zones=[
        dict(name="Power: 12 V on the right rail, GND on both, 3.3 V to row 18", items=[
            ("lead", "Power 1 +", "j60"), ("w", "h60", "R+:60"),
            ("w", "L-:58", "R-:58"), ("lead", "GND (A)", "R-:28"),
            ("lead", "Power 3 +", "j18"), ("w", "g18", "e18"),
            ("p", "C4", "R+:47", "R-:47")]),
        dict(name="VB, 6 V: R1, R2, C1; one wire carries it to the left rail", items=[
            ("w", "a53", "R+:53"), ("p", "R1", "b53", "b49"),
            ("p", "R2", "c49", "c45"), ("p", "C1", "d49", "d45"), ("w", "a45", "R-:45"),
            ("w", "e49", "L+:49")]),
        dict(name="U1 LM741CN (stage 1): power and GND", items=[
            ("ic",), ("w", "j41", "L-:41"), ("w", "a43", "R+:43")]),
        dict(name="Microphone in: C2, R3 (holds the input at VB)", items=[
            ("lead", "Mic +", "j46"), ("lead", "Mic −", "L-:37"),
            ("p", "C2", "i46", "i42"), ("p", "R3", "j42", "L+:42")]),
        dict(name="Stage 1, gain 23: RF1 with C6 across it (low-pass), RG1 to VB", items=[
            ("p", "RG1", "j43", "L+:43"), ("p", "RF1", "h47", "h43"), ("p", "C6", "g47", "g43"),
            ("w", "b42", "b47"), ("w", "e47", "f47")]),
        dict(name="Stage 2 coupling: CIN, RIN", items=[
            ("p", "CIN", "c42", "c40"), ("p", "RIN", "d40", "d37")]),
        dict(name="U2 LM741CN (stage 2): power, GND, + input to VB", items=[
            ("ic",), ("w", "j29", "L-:29"), ("w", "a31", "R+:31"), ("w", "j30", "L+:30")]),
        dict(name="Stage 2, gain 0 to 100: trimmer RV1 in the feedback", items=[
            ("w", "c30", "c36"), ("p", "RV1", "a36", "a37", "a38"),
            ("w", "h31", "h37"), ("w", "g37", "e37")]),
        dict(name="Output: C3, RS, bias R4 and R5, then A0", items=[
            ("p", "C3", "d30", "d26"), ("p", "RS", "c26", "c22"),
            ("p", "R4", "d18", "d22"), ("p", "R5", "b22", "b19"), ("w", "a19", "R-:19"),
            ("lead", "A0", "a22")]),
    ])


# ---------------------------------------------------------------------------------- proposal C
# One NE5532 (two op-amps in one 8-pin chip, 10 MHz, low noise). Stage 1 is non-inverting, gain 1 + 33k / 1k = 34. Stage 2
# is non-inverting with RV1 in the feedback and a series CG2 (DC gain 1, so the offset is not amplified): gain 1 to 101
# above 160 Hz. Total 34 to 3400 with a bandwidth over 50 kHz at any setting.
Cd = dict(id="CRYC", circuit="crying", title="Crying microphone amplifier, proposal C: one NE5532",
          parts=vb_parts() + mic_parts("IN1") + [
    P("U1", "NE5532", "NE5532P", {1: "OUT1", 2: "NEG1", 3: "IN1", 4: "GND",
                                  5: "OUT1", 6: "NEG2", 7: "OUT2", 8: "P12V"}),
    P("RF1", "R", "33k", {1: "OUT1", 2: "NEG1"}),
    P("RG1", "R", "1k", {1: "NEG1", 2: "VB"}),
    P("RV1", "POT", "100k", {1: "OUT2", "W": "NEG2", 3: "RV1_NC"}),
    P("RG2", "R", "1k", {1: "NEG2", 2: "G2"}),
    P("CG2", "C", "1u", {1: "G2", 2: "VB"})] + out_parts("OUT2") + terms())

C_LAYOUT = dict(
    ics=[("U1", 33, "up")], ic=("U1", 33, "up"),
    rails={"L-": "GND", "L+": "VB", "R-": "GND", "R+": "P12V"},
    nets=["MICP", "IN1", "NEG1", "OUT1", "NEG2", "OUT2", "G2", "A0", "VB"], netnames=NETNAMES,
    zones=[
        dict(name="Power: 12 V to the right rail, GND on both, 3.3 V to row 20", items=[
            ("lead", "Power 1 +", "j61"), ("w", "h61", "R+:61"),
            ("w", "L-:59", "R-:59"), ("lead", "GND (A)", "R-:28"),
            ("lead", "Power 3 +", "j20"), ("w", "g20", "e20"),
            ("p", "C4", "R+:47", "R-:47")]),
        dict(name="VB, 6 V: R1, R2, C1 on the left; one wire carries VB to the right half", items=[
            ("p", "R1", "i61", "i57"), ("w", "j57", "L+:57"),
            ("p", "R2", "h57", "h53"), ("p", "C1", "g57", "g53"), ("w", "j53", "L-:53"),
            ("w", "e55", "L+:55")]),
        dict(name="U1 NE5532P: power and GND", items=[
            ("ic",), ("w", "j30", "L-:30"), ("w", "a33", "R+:33")]),
        dict(name="Microphone in: C2, R3 (holds the input at VB)", items=[
            ("lead", "Mic +", "j36"), ("lead", "Mic −", "L-:37"),
            ("p", "C2", "i36", "i31"), ("p", "R3", "j31", "L+:31")]),
        dict(name="Stage 1, gain 34: RF1, RG1 to VB; its output goes to stage 2's input", items=[
            ("p", "RF1", "g33", "g32"), ("p", "RG1", "h32", "h28"), ("w", "j28", "L+:28"),
            ("w", "h33", "h40"), ("w", "g40", "e40"), ("w", "b30", "b40")]),
        dict(name="Stage 2, gain 1 to 101: trimmer RV1 in the feedback, RG2 and CG2 to VB", items=[
            ("w", "d32", "d46"), ("w", "c31", "c47"), ("p", "RV1", "a46", "a47", "a48"),
            ("p", "RG2", "e47", "e51"), ("p", "CG2", "d51", "d55")]),
        dict(name="Output: C3, RS, bias R4 and R5, then A0", items=[
            ("p", "C3", "a32", "a28"), ("p", "RS", "d28", "d24"),
            ("p", "R4", "c20", "c24"), ("p", "R5", "b24", "b21"), ("w", "a21", "R-:21"),
            ("lead", "A0", "a24")]),
    ])


# ---------------------------------------------------------------------------------- drawing
PINS8 = {"LM741": "741", "NE5532": "5532"}


class Board8(B.Board):
    """B.Board for 8-pin chips, as many as the layout lists: each ("ic",) item takes the next entry
    of L["ics"] = (ref, top row, notch). Notch up: pin 1 at the top of column f, pin 8 at the top of e."""

    def add_ic(self, zi, step):
        if not hasattr(self, "_ics"):
            self._ics = list(self.L["ics"])
        ref, top, notch = self._ics.pop(0)
        bot = top - 3
        pins = {}
        for k in range(1, 9):
            if notch == "up":
                pins[k] = ("f", top - (k - 1)) if k <= 4 else ("e", bot + (k - 5))
            else:
                pins[k] = ("e", bot + (k - 1)) if k <= 4 else ("f", top - (k - 5))
        self.ic = dict(kind="ic", ref=ref, top=top, bot=bot, notch=notch, pins=pins, zone=zi,
                       step=step, key=ref, holes=list(pins.values()))
        for h in pins.values():
            self.use(h, ref)
        self.items.append(self.ic)


def chip_clear(board):
    """The library's lint knows only the last chip. This repeats its two chip checks for every chip:
    nothing lies across the channel beside a chip, nothing runs in column e or f through a chip's rows."""
    out = []
    for it in board.items:
        if it["kind"] != "ic":
            continue
        rows = range(it["bot"], it["top"] + 1)
        for key, kind, a, b, other in board.segments():
            (ca, ra), (cb, rb) = a, b
            left = lambda c: c in ("j", "i", "h", "g", "f", "L-", "L+")
            if ra == rb and ra in rows and left(ca) != left(cb):
                out.append(f"{key}: crosses the channel over {it['ref']}")
            if ca == cb and ca in "ef" and any(r in rows for r in range(min(ra, rb), max(ra, rb) + 1)):
                out.append(f"{key}: runs under {it['ref']}")
    return out


PROPOSALS = {}   # letter -> dict(design, layout, slug, recommended, title, text, plus, minus)


def count_parts(design):
    return sum(1 for p in design["parts"] if p["kind"] != "TERM")


def build(letter):
    pr = PROPOSALS[letter]
    layout = pr["layout"]
    for z in layout["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = Board8(pr["design"], layout)
    errs, rules = b.check(), b.lint() + chip_clear(b)
    svg = b.svg()
    print(f"proposal {letter.upper()}: {count_parts(pr['design'])} parts")
    for e in errs + rules + b.errors:
        print("   ", e)
    print("connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    folder = os.path.join(HW, "proposals", f"{letter}-{pr['slug']}")
    os.makedirs(folder, exist_ok=True)
    caption = (f"title: {pr['title']}\nparts: {count_parts(pr['design'])}\n"
               f"recommended: {'yes' if pr['recommended'] else 'no'}\n\n{pr['text']}\n"
               + "".join(f"+ {t}\n" for t in pr["plus"]) + "".join(f"- {t}\n" for t in pr["minus"]))
    open(os.path.join(folder, "breadboard.svg"), "w").write(svg)
    open(os.path.join(folder, "caption.txt"), "w").write(caption)
    print(os.path.relpath(os.path.join(folder, "breadboard.svg"), REPO))
    return not errs and not rules


PROPOSALS["a"] = dict(
    design=A, layout=A_LAYOUT, slug="one-lm741", recommended=True, title="One LM741, trimmer for the gain",
    text="One LM741 amplifies the microphone 1 to 456 times (a trimmer sets it once) around a 6 V mid-supply. "
         "C3 and a 3.3 V divider hand the audio to A0 as a wave around 1.4 to 1.65 V, and the program computes the loudness.",
    plus=["Fewest parts (14) and one chip: quickest to build and to debug",
          "A microphone swing of 3 to 30 mV peak to peak (80 to 100 dB) reaches 1 V or more at the op-amp, as the demo asks"],
    minus=["Top gain is limited by the 741's 1 MHz: 456 gives a 2.2 kHz bandwidth, 1000 would not fit",
           "Quieter than 80 dB at the microphone may not reach the 1 V peak to peak (then take B or C)"])

PROPOSALS["b"] = dict(
    design=Bd, layout=B_LAYOUT, slug="two-lm741", recommended=False, title="Two LM741 stages with a low-pass",
    text="Two LM741 in a row: a fixed gain of 23 with a 3.3 kHz RC low-pass, then a trimmer for 0 to 100 (0 to 2300 in all). "
         "The same C3 and 3.3 V divider hand the audio to A0.",
    plus=["Enough gain for a quiet cradle (70 dB at the microphone) and a bandwidth of 10 kHz or more at any setting",
          "The low-pass removes hiss and everything above 3 kHz before the ADC"],
    minus=["18 parts and two chips: more to build, more places for a wiring mistake",
           "Two stages with a lot of gain pick up hum and the 1 kHz motor ripple more easily"])

PROPOSALS["c"] = dict(
    design=Cd, layout=C_LAYOUT, slug="one-ne5532", recommended=False, title="One NE5532, two stages in one chip",
    text="One NE5532 holds both stages: a fixed gain of 34, then a trimmer for 1 to 101 (34 to 3400 in all), with over 50 kHz of bandwidth. "
         "The same C3 and 3.3 V divider hand the audio to A0.",
    plus=["Widest gain range and lowest noise: works even if the cradle microphone is only 70 dB",
          "Two stages but one 8-pin chip: one socket, two op-amps"],
    minus=["16 parts, and the wires between the two stages make it the busiest to build",
           "More gain than the microphone probably needs: easy to set the trimmer too high and clip"])

# ------------------------------------------------------------------ A as built (16 December)
# The bench test changed A: C3 is a 1.5 uF ceramic (the first one was a disc marked "47k 1kV",
# which is 47 pF, and nothing reached A0), and the minus of Power 1 and Power 3 go to GND (each
# Power terminal is its own supply output; the heartbeat board's 3.3 V floated without it).
# CF and CB are suggested against the noise the baby setup puts on the signal, not built yet.
A_BUILT = dict(A, title="Crying microphone amplifier, proposal A as built on 16 December",
               parts=[p for p in A["parts"] if p["ref"] != "C3"] + [
                   P("C3", "C", "1.5u", {1: "OUT", 2: "CS"}),
                   P("CF", "C", "470p", {1: "OUT", 2: "NEG"}),
                   P("CB", "CE", "22u", {"+": "P12V", "-": "GND"}),
                   # the backbone: loudness out of A1 (UART1 TX) onto Bus 12, GND shared with every board
                   P("J_AR1", "TERM", "AR1", {"T": "BUS12"}),
                   P("J_B12", "TERM", "Bus 12", {"T": "BUS12"}),
                   P("J_SG", "TERM", "Serial GND", {"T": "GND"})])

A_BUILT_LAYOUT = dict(A_LAYOUT, zones=A_LAYOUT["zones"] + [
    dict(name="Changed after the bench test: GND for Power 1 and 3; CF and CB against noise", items=[
        ("lead", "Power 1 −", "L-:59"), ("lead", "Power 3 −", "L-:16"),
        ("p", "CF", "g38", "g37"), ("p", "CB", "R+:49", "R-:49")]),
    dict(name="Added: the backbone. AR1 (loudness out) to Bus 12, GND to Serial GND", items=[
        ("lead", "Bus 12", "a52"), ("lead", "AR1", "c52"), ("lead", "Serial GND", "L-:28")])])

BUILT_NOTE = ("Pink outline: changed since the first drawing", [
    "AR1 to Bus 12 (via row 52, or one wire screw to screw): the loudness goes to the decision board. AR1, not A1: the shield does not pass outputs on the A pins.",
    "GND to Serial GND (left rail to the Serial GND screw): the four boards share one ground through the backbone.",
    "C3 1.5 µF ceramic (anything from 1 to 10 µF works). A disc marked \"47k 1kV\" is 47 pF, far too small: nothing reached A0.",
    "Power 1 − and Power 3 − to the GND rails: each Power terminal is its own supply output and floats without it.",
    "Suggested, not built yet: CF 470 pF (code 471) across RV1, cuts the gain above about 3.4 kHz (hiss, spikes).",
    "Suggested, not built yet: CB 22 µF electrolytic, + on 12 V, next to C4, against the motors' ripple.",
    "On the bench, counterclockwise on RV1 turned the gain up. A0 always gets about a quarter of pin 6.",
])


def build_built():
    """hardware/breadboard.svg: proposal A as built, changes outlined in pink."""
    layout = A_BUILT_LAYOUT
    for z in layout["zones"]:
        z.setdefault("band", None), z.setdefault("show", None), z.setdefault("links", [])
    b = Board8(A_BUILT, layout)
    errs, rules = b.check(), b.lint() + chip_clear(b)
    n = len(layout["zones"])
    keys = changes.zone_keys(b, n - 2) + changes.zone_keys(b, n - 1) + ["C3"]
    svg = changes.mark(b.svg(), keys, *BUILT_NOTE)
    print(f"as built: {count_parts(A_BUILT)} parts")
    for e in errs + rules + b.errors:
        print("   ", e)
    print("connections match the netlist" if not errs else f"{len(errs)} MISMATCHES",
          "| drawing rules ok" if not rules else f"| {len(rules)} RULE BREAKS")
    pr = PROPOSALS["a"]
    caption = (f"title: One LM741, trimmer for the gain, as built on 16 December\nparts: {count_parts(A_BUILT)}\n"
               f"recommended: yes\n\nProposal A after the bench test: C3 is 1.5 µF, Power 1 − and Power 3 − go to GND, "
               f"A1 goes to Bus 12 and GND to Serial GND, "
               f"and CF (470 pF) and CB (22 µF) are suggested against noise. {pr['text']}\n"
               + "".join(f"+ {t}\n" for t in pr["plus"]) + "".join(f"- {t}\n" for t in pr["minus"]))
    open(os.path.join(HW, "breadboard.svg"), "w").write(svg)
    open(os.path.join(HW, "caption.txt"), "w").write(caption)
    print(os.path.relpath(os.path.join(HW, "breadboard.svg"), REPO))
    return not errs and not rules


if __name__ == "__main__":
    want = sys.argv[1:] or ["all"]
    letters = sorted(PROPOSALS) + ["built"] if "all" in want else want
    ok = all([build_built() if l == "built" else build(l) for l in letters])
    sys.exit(0 if ok else 1)
