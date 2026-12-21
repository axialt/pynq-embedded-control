# Motor stage, no-new-parts fix: LM324 straight to Motor +

> **Does not work with the setup (bench, 17 December).** Motor F + read 8.7 V with its wire
> loose and 91 mV with the setup connected: the setup's motor input draws far more current than
> an LM324 output can give (the course asks for at least 0.8 A). Use [`../high-side/`](../high-side/README.md).

![schematic, before and after](schematic.png)

**Why.** On the bench on 17 December the stage switched correctly (Motor − carried a clean
0/12 V PWM at 1 kHz, Motor + a flat 12 V), yet the setup's gauges stayed at 0 %: the setup reads
the pulses on **Motor +** against ground. The proper fix, an IRF9540 high-side switch, is in
[`../high-side/`](../high-side/README.md); without that part at hand, this one uses only what is
already on the board.

**Idea.** The LM324 output is already a 0 to about 10.5 V copy of the PWM, referenced to ground,
with the same duty. Taken after the existing 100 Ω (the IRF540 gate row), it can feed Motor +
directly, with Motor − on GND.

**What changes, per channel (4 wires, no parts):**

1. Remove the wire 12 V → Motor +.
2. Remove the wire IRF540 drain → Motor −.
3. New wire: IRF540 gate row (left leg, after the 100 Ω) → Motor +.
4. New wire: Motor − → GND.

The IRF540s and 1N4007s can stay; they no longer drive anything. No firmware change: 80 % from
the PYNQ is 80 % at the setup, and a stopped, floating or unpowered PWM pin gives 0 V (motors off).

**Limits.** The pulses reach about 10.5 V, not the course's 12 V, and the LM324 sources only about
20 mA. That is enough if the setup's input only measures the duty (its PC drives the motors); if
the gauges stay low or the high level sags far below 10 V under load, use the high-side fix.

**Check.** With F5 held (80 %), Motor F + to GND reads about 8.4 V on a multimeter, the scope shows
0 / 10.5 V at 1 kHz, and the F gauge shows about 80 %. Not tested with the setup yet.

![breadboard](breadboard.png)

The breadboard drawing is design A with the backbone wires; the changed leads are outlined in pink.
The real board's rows differ: follow the connections. Drawn with
`python3 tools/breadboard/motor_direct.py` (netlist check and drawing rules pass).
