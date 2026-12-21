# Heartbeat sensor circuit

![breadboard, as built on 16 December](breadboard.svg)

The drawing above is proposal A **as built on 16 December 2026**, with the changes from the bench
test outlined in pink. The drawing from before the bench test is kept as
[`breadboard-v1.svg`](breadboard-v1.svg) (the same as `proposals/a-photodiode-lm324/`).

| Part | Value | Why |
| --- | --- | --- |
| D1 | BPW34 photodiode, on the wrist | cathode to HB1, anode to HB2; two wires to the screw terminals |
| RV1 | 1 MΩ trimmer, wired as a variable resistor | the photodiode's current through it gives the voltage: sets the gain |
| C1 | 10 nF across RV1 | with RV1 a low-pass, τ = RV1 × C1: takes out the LED's 4.4 kHz PWM |
| U1 | LM324N, section B as a follower, at 5 V | the PYNQ's analog input loads the signal (about 3.3 kΩ); the follower gives it a strong output |
| C2 | 100 nF, 5 V to GND, at U1 | decoupling |

Supplies: 3.3 V (Power 3 +) for the photodiode, 5 V (Power 2 +) for U1. The photodiode's anode
can never rise above its 3.3 V cathode, so A1 never sees more than 3.3 V. The three spare
LM324 sections are wired as followers with their + input on GND, as the datasheet advises.

## As built (bench test, 16 December 2026)

What changed against the table above, and why. Photo and scope video in [`bench/`](bench/).

| Change | Why |
| --- | --- |
| **Power 3 − to the GND rail** (new wire) | Each Power terminal is its own supply output. Without this wire the 3.3 V floated: 0.3 V measured against GND, and the photodiode got no bias. The first drawing had no Power 3 − wire: our mistake. |
| **R1 27 kΩ instead of RV1** | With RV1 near 1 MΩ (and still at 338 kΩ) room light alone pushed A1 to 3.3 V. The team chose a fixed resistor: nothing to set. |
| **AR1 to Bus 11, GND to Serial GND** (new wires, added to the drawing on 18 December) | The backbone: the BPM goes to the decision board on Bus 11, and the four boards share one ground. One wire straight from screw to screw does the same as the drawing's route through row 5. |
| Photodiode the right way round | Cathode (marked side) to HB1, anode to HB2. The other way round it conducts like a normal diode and A1 sits near 3.3 V whatever the light. Check with the meter in diode mode: red on HB2, black on HB1 shows about 0.7 V. |

Measured at A1 (scope, DC, 500 mV/div, 200 ms/div, video `bench/2026-12-16-a1-square-wave.mp4`): a
clean square wave of about 3 Hz (180 BPM), about 0.25 V between low and high, low level about 0.2 V
in room light. Enough for the detector (it needs 0.05 V between average and peak), with little margin.

Next steps, not done yet:

- Bigger pulses: R1 up to about 100 kΩ (about 0.9 V pulses, top near 1.7 V in room light). Keep the
  top under 3 V.
- C1 follows R1 (τ = R1 × C1 about 1.5 ms, see "Setting it up"): with 27 kΩ that is 47 to 56 nF,
  with 100 kΩ 15 nF. The 10 nF in now gives only 0.27 ms with 27 kΩ, so more 4.4 kHz ripple.

## Proposals

Three circuits for the same job (light from the wrist LED to A1, 0 to 3.3 V). Drawings and captions
are in `proposals/`; A is the recommended one (`breadboard.svg` above is A as built). All were drawn
with `tools/breadboard/heartbeat.py [a|b|c|built]`.

| | Circuit | Parts | Pros | Cons |
| --- | --- | --- | --- | --- |
| **A, recommended** | BPW34 + trimmer + C + LM324 follower | 5 | trimmer sets the gain, strong output into A1's 3.3 k, any LED colour, detector tested with it | 14-pin chip for one section; needs 5 V |
| B | SFH309FA phototransistor + 10 k trimmer + 470 nF, straight into A1 | 3 | no chip, only 3.3 V | the FA filter barely sees a visible LED; no buffer, so A1's load and hum hit the node; gain can only be turned down |
| C | BPW34 + trimmer + SN74HC14 (2 gates) into digital pin AR2 | 5 | logic-level pulse, no op-amp, no 5 V | narrow trimmer window; needs a new edge-counting firmware |

**LM741 instead of LM324 (A): no.** On one supply an LM741's inputs must stay about 2 to 3 V above its
negative rail and its output cannot get below about 1 to 1.5 V, so it cannot follow a 0 to 3 V signal
whatever the supply (and on 5 V or 3.3 V it is out of spec). The LM324's inputs and output reach 0 V.
For the same reason an LM741 does not make a 3.3 V comparator for C: its output would sit at 4 to 10 V.

### Detector results (sim, not the real wrist)

`sim/engine.c` as it is (gain, tau, ambient, noise set per proposal, defaults untouched), 24 scenarios
of 60 s: square and ECG at 60, 120, 180, 240 BPM, each plain, with glitches and amplitude variation, and
with everything on (rate variation for square); 3388 beats. Gain, tau and noise are our estimates.

| Circuit | gain / tau / ambient / noise | missed | false |
| --- | --- | --- | --- |
| A | 2.5 V / 1.5 ms / 0.03 / 3 mV | 6 (0.2 %) | 12 (0.4 %) |
| B, phototransistor at 3.0 and 1.5 V | 1.2 ms (470 nF on about 2.5 k) / 0.05 / 8 mV | 4 and 5 (0.1 %) | 12 (0.4 %) |
| B at 0.8 V | same | 15 (0.4 %) | 12 (0.4 %) |
| B at 0.4 V | same | 118 (3.5 %) | 25 (0.7 %) |
| B without the capacitor | tau 0.05 ms | 1823 (54 %) | 154 (4.5 %) |
| B with an LDR NSL-19M51 (tau about 25 ms) | 2.5 V / 25 ms / 0.08 / 5 mV | 292 (8.6 %); every beat missed in ECG at 240 BPM | 255 (7.5 %) |
| C, full light at 3.0 to 3.5 V | 1.5 ms, Schmitt 1.9 / 1.1 V | 2 to 4 (0.1 %) | 0 |
| C at 2.5 V / 4 V / 6 V | same | 329 (9.7 %) / 98 (2.9 %) / 592 (17 %) | 0 / 111 (3.3 %) / 1304 (39 %) |
| C at 3.0 V, HC14 threshold corners 1.5/0.7 and 2.2/1.4 V | same | 19 and 66 (2.0 %) | 17 and 0 |

How to read it: A passes as the tests already show. B passes as long as the phototransistor gives at least
about 1 V at the LED's full brightness, which depends on the LED's colour (unknown: the FA filter blocks
visible light) and cannot be raised with the trimmer; the capacitor is a must. An LDR is too slow (the R top
of an ECG beat lasts 2 to 5 ms; the LDR's tens of ms flatten it), so it is not drawn. C works only with the
trimmer between about 3 and 3.5 V at full light and a threshold near the middle; C is scored with a separate
edge detector (ignore edges closer than max(100 ms, 0.6 x the median interval)), because `beat.c` reads the ADC.
That detector is also what the firmware would need: count rising edges on AR2 at 1 kHz or with an
interrupt, no amplitude or trend information.

## Setting it up (proposal A)

1. With the sensor on the LED and `./main` running, turn RV1 until the log's signal top
   (`signal ...V`) is about 2.5 V at the brightest part of a beat. Not above 3 V: it clips.
2. Then τ should be about 1.5 ms: C1 ≈ 1.5 ms / RV1. With 10 nF that is right for RV1 near
   150 kΩ. If RV1 ends far from that, change C1 (330 kΩ → 4.7 nF, 68 kΩ → 22 nF). Measure RV1
   out of the circuit.
3. On the scope, at A1: no 4.4 kHz ripple bigger than about 2 % of the beat.

The websim (`sim/web/heartbeat.html`) has the gain, τ, room light and noise as sliders, to see
what each does to the detector.

## The drawing

`breadboard.svg` comes from `tools/breadboard/heartbeat.py`: our netlist and a layout written
by hand, drawn with team 32's breadboard library (not copied here; the script says where it
is). The library also checks that the drawn connections match the netlist. The pink outline and the
note under the as-built drawing come from `tools/breadboard/changes.py`.
