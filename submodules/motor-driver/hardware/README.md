# Motor stage, both channels

![breadboard, the Darlington stage with the backbone wires](breadboard.svg)

The drawing above is the stage that is **built and works with the setup**: the Darlington high-side
follower ([`darlington/`](darlington/README.md), Martin's draft M3). Outlined in pink, what differs
from his draft: the PWM on **AR10 (F) and AR11 (A)**, the pins the motor program drives, and the
**backbone wires** Bus 13 (F region) to A0, Bus 14 (A region) to A2, GND to Serial GND. One wire
straight from screw to screw does the same as the drawing's route through a breadboard row. Drawn
with `python3 tools/breadboard/motor_darlington.py` (netlist check and drawing rules pass).

The rest of this page is the first stage, proposal A (LM324 comparator and IRF540 on Motor −). It
does not work with the setup, which reads the PWM on Motor +. Its drawings are kept:
[`breadboard-v2-lowside.svg`](breadboard-v2-lowside.svg) (with the backbone wires) and
[`breadboard-v1.svg`](breadboard-v1.svg).

Per channel, the PYNQ's 3.3 V PWM goes into one LM324 section used as a comparator against
1.57 V. The LM324 runs on the 12 V supply, so its output swings from 0 to about 10.5 V, enough
to turn an IRF540 fully on (0.077 Ω at 10 V). The IRF540 pulls Motor − to ground while Motor +
sits on 12 V, so the cradle input sees 0 / 12 V at the PWM's duty cycle. A 1N4007 across each
load catches the kick of a motor winding when the switch opens.

| Part | Value | Why |
| --- | --- | --- |
| U1 | LM324N on 12 V, sections A (F) and B (A) | 3.3 V logic in, 0 to 10.5 V gate drive out, non-inverting; C and D parked as followers to GND |
| R1, R2 | 10k, 1.5k from 12 V | the 1.57 V threshold, half of the PWM's 3.3 V swing |
| R3, R4 | 10k to GND | the PWM pins float while the PYNQ boots: the motors stay off |
| R5, R6 | 100 Ω | in series with the gate: limits the LM324's charging current, damps ringing |
| Q1, Q2 | IRF540 | low-side switch; at 1 A it drops 0.08 V and warms by under 0.1 W, no heatsink |
| D1, D2 | 1N4007 | flyback, across each load |
| C1, C2 | 100 nF, 100 µF | supply decoupling at the chip, and a reserve for the motor current |

Supply: the 12 V bench supply on Power 1 +/−. The PYNQ's GND is joined to it (GND (A)).
Inputs: AR10 (F) and AR11 (A), the pins `firmware/main.c` sets. A high measures about 2.4 V at
the screw terminal, not 3.3 V (team 32's measurement): still well above the 1.57 V threshold.

## Built stage: Darlington high-side follower (17 December)

[`darlington/`](darlington/README.md), from Martin's draft M3: per channel a BC550C/BC560C level
shifter drives a TIP132 emitter follower that switches the supply onto Motor +, Motor − on GND.
Built and **tested with the setup: it works.** The sections below are the earlier attempts.

## High-side fix (17 December)

The setup reads the PWM on Motor +, not on Motor −: with this low-side stage its gauges stayed at
0 % although Motor − switched cleanly. [`high-side/`](high-side/README.md) adds an IRF9540 per
channel that switches 12 V onto Motor +, with Motor − on GND; the rest of the stage stays and the
firmware does not change. Not tested with the setup yet.

Without an IRF9540 at hand, [`lm324-direct/`](lm324-direct/README.md) does the same with no new
parts: the LM324 output (0 to about 10.5 V, via the existing 100 Ω) feeds Motor +, Motor − goes to
GND. Four wires per channel. **Does not work**: on the bench the setup's input pulled Motor + from
8.7 V (wire loose) to 91 mV, far more current than an LM324 can give.

## Proposals

Three stages for the same job (3.3 V PWM at 1 kHz from AR10 and AR11 to the cradle's motors on 12 V, at
least 0.8 A). Drawings and captions are in `proposals/`; `breadboard-v2-lowside.svg` is the recommended
one (A, with the backbone wires). All were drawn with `tools/breadboard/motor.py [a|b|c|wired]`.

| | Circuit | Parts | Pros | Cons |
| --- | --- | --- | --- | --- |
| **A, recommended** | LM324 comparator on 12 V + IRF540 + 1N4007 | 13 | full 12 V, 0.08 ohm switch, cold, does not invert | 14-pin chip for two sections; gate edges about 20 us |
| B | TIP132 Darlington, 220 ohm base resistor, 1N4007 | 7 | simplest, no chip, does not invert | drops 1 to 1.5 V: motor sees about 11 V, over 1 W at 1 A; 3 to 7 mA from the pin |
| C | BC550C level shifter (1 k, 1 k, 10 k) + IRF540 + 1N4007 | 13 | full 12 V gate, fast, no op-amp | inverts the PWM: firmware change; a crash that zeroes the duty runs the motor at full speed |

**Why A:** it is the only one that keeps the 12 V amplitude the course asks for and is safe by default: a
floating or zero pin leaves the motor off. B is the lowest part count, but at 1 A the TIP132's Vce is 1 to
1.5 V (Vbe about 1.6 V against a pin that measures 2.4 V high, so only 2 to 3 mA of base current at 220 ohm; that
is about 1.3 A with the Darlington's hFE of 500 and no margin), so it is worth building only if the cradle
motors tolerate 11 V; it also gets hot (1.1 W, no heatsink: about 70 K above the air). C needs the firmware to
invert the duty (an INVERT define in `main.c`, not added: A does not need it) and fails the wrong way.

**LM741 per channel (A): no.** Its inputs must stay about 2 to 3 V above the negative rail, so the 1.57 V
reference and a 0 V PWM are out of range, and its output only falls to about 1 to 1.5 V, right next to the IRF540's
2 to 4 V threshold, so the MOSFET would never switch cleanly off. The LM324 does both. Two LM741
(8-pin) would also be two chips instead of one.

## Before connecting the cradle: one check

This low-side switch works only if the cradle's **Motor − is not tied to ground** inside the
cradle. Setup off, multimeter in ohms: Motor F − to the backbone GND. Open or kilo-ohms: fine.
A short: Motor − would always be at 0 V and the motor would never see the 12 V; then the
switch has to move to the + side, ask before building.

If the motor program crashes, it zeroes both duties first. If it hangs, or the board loses
power with the stage still on 12 V, the gate pull-down is the PWM pin's 10k: the motor stops
only when the PYNQ's pin stops driving. The 12 V supply switch is the emergency stop.

## Test without the cradle

1. 12 V on Power 1, `./main` with SW0 up (test sweep). A 12 Ω, 15 W load (or a 12 V lamp)
   between Motor F + and Motor F −.
2. Scope on Motor F −: 1 kHz, low for 5, 20, 40, 60, 80 % of the period as the regions step,
   high (12 V) the rest. On the load itself it is the other way round: 12 V for the duty.
3. Never above 90 %: the software stops at 85 %, the table's highest is 80 %. The LM324 needs
   about 20 µs for each gate edge, so the 50 µs pulse of region 1 (5 %) looks rounded; it still
   reads well inside 0 to 10 %. If it does not, the fix is a faster driver for the gate.
4. Same on channel A, half a sweep behind.

The rubric's "dynamic PWM generation on the oscilloscope" is step 2.
