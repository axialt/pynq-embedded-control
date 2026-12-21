# Crying: microphone circuit (three proposals, one to build)

![proposal A, as built on 16 December](breadboard.svg)

The drawing above is proposal A **as built on 16 December 2026**, with the changes from the bench
test outlined in pink. The drawing from before the bench test is kept as
[`breadboard-v1.svg`](breadboard-v1.svg) (the same as `proposals/a-one-lm741/`).

The dynamic microphone (DM-250, about 600 ohm) comes in on the screw terminals `Mic +` and `Mic −`.
The circuit only **amplifies** it and puts the result around the middle of the ADC range; the PYNQ
samples that audio on `A0` as fast as the ADC allows and the program removes the DC and computes the
loudness (RMS per 40 ms window, `firmware/loudness.c`). There is no rectifier, peak detector or filter
for the envelope: that is all software now.

Microphone level (team 32's calculation from the DM-250 datasheet, 1.6 mV/Pa, `RYB-Martin/project/docs/design-document/section-3/crying.md`):
80 to 100 dB SPL at the microphone is 2.9 to 29 mV peak to peak. Not measured by us yet. The course asks
for at least 1 V peak to peak on the scope for the processed microphone signal (Rubric Demos, demo 1).

## As built (bench test, 16 December 2026)

Proposal A was built and works: about 1 V peak to peak at pin 6 from a voice, A0 at 1.65 V carrying
about a quarter of that. What changed, and what was learned:

| Change | Why |
| --- | --- |
| **C3 1.5 µF ceramic** | The first C3 was a disc marked "47k 1kV": that is **47 pF** (47, tolerance K), not 4.7 µF, and nothing reached A0. Anything from 1 to 10 µF works: with the 2 kΩ after it, 1.5 µF only cuts below about 50 Hz. A ceramic has no + or −. |
| **Power 1 − and Power 3 − to the GND rails** (new wires) | Each Power terminal is its own supply output and floats without its minus on GND. The heartbeat board's 3.3 V did exactly that (0.3 V measured). The first drawings had no minus wires: our mistake. |
| **AR1 to Bus 12, GND to Serial GND** (new wires, added to the drawing on 18 December) | The backbone: the loudness goes to the decision board on Bus 12, and the four boards share one ground. One wire straight from screw to screw does the same as the drawing's route through row 52. |
| CF 470 pF across RV1, **suggested, not built** | Cuts the gain above about 3.4 kHz (with RV1 near 100 kΩ): hiss and short spikes get far less gain, the cry (300 Hz to 3.5 kHz) passes. Code "471"; a disc marked "47" is 47 pF. |
| CB 22 µF electrolytic on 12 V, **suggested, not built** | Next to C4, + on 12 V, rated 16 V or more: takes the motors' ripple off the supply. |

Learned on the bench:

- RV1 at its minimum gives a gain of 1, which looks like "no amplification". On the built board,
  counterclockwise turns the gain up.
- A jumper across CG makes the DC gain about 440: pin 6 then goes to the top almost at once. That is
  expected and proves the gain stage works; take the jumper out again.
- A0 always gets about a quarter of pin 6 (RS against R4 parallel R5), on purpose. With the scope on
  the same setting as for pin 6 it looks flat; use 50 to 200 mV/div.
- With the baby setup crying, pin 6 shows the cry with short spikes about 10 times a second on top
  (video `bench/2026-12-16-pin6-baby-crying.mp4`: AC, 1 s/div), probably picked up from the setup's
  motors and electronics. Not yet measured how big the noise is against the cry: compare the RMS
  with the baby quiet and at 100 % (20 times or more is fine, under 10 times is too noisy), or check
  that the board reads 10 % or less with the baby quiet.


All three use **Power 1 + (12 V)**, **Power 3 + (3.3 V)**, GND, `Mic +`, `Mic −` and `A0`. Drawings and
captions are in `proposals/<letter>-<name>/` (made by `tools/breadboard/crying.py`).

| | A: one LM741 (recommended) | B: two LM741 | C: one NE5532 |
|---|---|---|---|
| Parts (without wires) | 14 | 18 | 16 |
| Chips | one 8-pin | two 8-pin | one 8-pin |
| Gain (trimmer sets it once) | 1 to 456 (53 dB) | 0 to 2300 (stage 1 fixed 23, stage 2 0 to 100) | 34 to 3400 (stage 1 fixed 34, stage 2 1 to 101) |
| Bandwidth at top gain | 2.2 kHz (741: 1 MHz / 456) | 10 kHz, plus a 3.3 kHz RC low-pass (C6) | over 50 kHz |
| Reaches 1 V peak to peak from | about 82 dB SPL at the microphone | below 70 dB | below 70 dB |
| For | fewest parts, one chip, quick to debug | most gain with the cheapest chips, built-in low-pass | lowest noise, widest range, one socket |
| Against | gain tops out; a very quiet cradle would not reach 1 V | 18 parts, two chips, easy to wire wrong | 16 parts, busiest wiring (stage 1 to stage 2 crosses the board), easy to set too high |

**Recommended: A.** It is the simplest circuit that meets the course's level for the expected
microphone signal (80 to 100 dB SPL needs a gain between 34 and 456, which one LM741 gives), it has one chip
and 14 parts, and anything that goes wrong is in one place. If the first measurement shows the microphone is
quieter than expected (the trimmer at its top does not reach 1 V peak to peak on `OUT`), switch to **B or C**
without changing any software: they only add gain.

### What every proposal has in common (and why it is safe for the pin)

- **Mid-supply VB = 6 V** from R1/R2 (10 kΩ each) with C1 (10 µF): the op-amps work around it. An LM741 on a single
  12 V supply needs its inputs about 3 V from the rails and swings only about 1.5 to 10.5 V; around 6 V that is plus or minus 4.5 V.
- **Input:** C2 (47 nF) and R3 (10 kΩ to VB) make a 340 Hz high-pass: hum and the noise recording (97 % of its energy under 200 Hz) stay out.
- **Series capacitor in the gain leg** (CG: corner 330 Hz in A, 160 Hz in C; B uses a coupling capacitor CIN instead): the DC gain is 1, so the op-amp's offset is not
  multiplied and the output rests at 6 V.
- **Output:** C3 (4.7 µF) passes only the audio into RS (1.5 kΩ) and A0. R4 (3.3 V) and R5 (GND), 1 kΩ each, hold A0 at
  1.65 V (1.4 V with the PYNQ's own 3.3 kΩ to ground, `docs/pynq/the-pynq-explained.md`). The program removes the DC, so the exact value does not matter.
- **Why A0 can never leave 0 to 3.3 V:** RS against R4 in parallel with R5 passes only 22 % of the swing. An op-amp output is at most
  6 V from VB even if it touched a supply rail, so A0 moves at most plus or minus 1.3 V around its 1.4 to 1.65 V: between 0.1 and 3.0 V.
  C3 blocks DC, so nothing else can reach the pin (the 3.3 V supply only feeds the bias divider, 1.65 mA).
  The cost is that the ADC sees a small signal (see the setting-up section); the 12-bit ADC has 0.8 mV steps.
- C4 (100 nF) decouples the chips from the 12 V (the motors put a 1 kHz ripple on it). Put it close to the chip.

## Setting the gain (once, with the baby setup and the scope)

1. Set the trimmer RV1 to its minimum (gain 1 in A, 0 in B, 1 in C, so the output is quiet).
2. Run the baby setup in **amplitude sweep** mode at 100 %, the loudest cry. Scope probe on the op-amp output
   (`OUT` in A: pin 6 of U1; B: pin 6 of U2; C: pin 7 of U1), AC coupled.
3. Turn RV1 up until the loudest peaks are about **6 to 7 V peak to peak** and not flat on top or bottom (the limit is about 9 V peak to peak,
   a flat top means the op-amp clips and the loudness at the loudest levels is too low). That is far above the 1 V peak to peak of demo 1.
   If you cannot reach 1 V peak to peak even with RV1 at its top, use B or C.
4. Probe `A0` (DC coupled): a wave of about 1.3 V peak to peak around 1.4 to 1.65 V (a fifth of the op-amp swing), never touching 0 or 3.3 V.
   Then `./main` on the board: the `raw` range in the log is about 1 to 2.3 V, `rms` follows the cry,
   `baseline` settles within a second and there is no "SATURATED" warning.
5. Step down the sweep: 10 % should still show an rms several times the quiet-room level (the log shows the rms in volts;
   10 % of a 0.1 V rms cry is 10 mV, 12 ADC steps).

## What to see on the scope

| Probe | Quiet | Loud cry |
|---|---|---|
| VB (R1/R2 junction, left rail) | 6 V, steady | 6 V, steady |
| op-amp output (`OUT`) | flat at about 6 V | a wave of 6 to 7 V peak to peak around 6 V (the demo 1 signal) |
| after C3 / `A0` | 1.4 to 1.65 V, flat | about 1.3 V peak to peak around that, same shape |

If the wave looks buzzy or there is a steady 50 Hz, check the ground of the microphone cable and C4/C1; if the quiet level is not flat,
look at the 12 V decoupling first.

Proposal A was built on 16 December (see "As built" above); the program has not yet run against it on the setup. The drawings and
the netlist agree (`tools/breadboard/crying.py` checks it), and the firmware is tested on a PC against a simulated ADC (`tests/`).
