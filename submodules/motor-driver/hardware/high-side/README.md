# Motor stage, high-side fix

> Not built: the team built the Darlington version instead, which works ([`../darlington/`](../darlington/README.md)).

![schematic, before and after](schematic.png)

**Why.** On the bench on 17 December the stage switched correctly (Motor − carried a clean 0/12 V
PWM at 1 kHz, Motor + a flat 12 V), yet the setup's frequency and amplitude gauges stayed at 0 %.
The setup reads the pulses on **Motor +** against ground, so the PWM has to be switched onto
Motor +, with Motor − on GND.

**What changes, per channel** (green in the schematic, pink in the breadboard drawing):

1. Remove the wire 12 V → Motor +, the wire IRF540 drain → Motor −, and the 1N4007.
2. Add an **IRF9540** P-MOSFET (legs G D S, text facing you): S to the 12 V rail, D to Motor +.
3. **10 kΩ** from the IRF9540 gate to 12 V (holds it off).
4. **1 kΩ** from the IRF9540 gate to the IRF540 drain (the IRF540 pulls it on: Vgs about −11 V).
5. Motor − to GND.
6. The 1N4007 across the load: stripe on Motor +, other end on GND.

The LM324, the 100 Ω gate resistors and the IRF540s stay. It does not invert, so no firmware
change: 80 % from the PYNQ is 80 % at the setup, and a stopped or floating PWM still leaves the
motors off.

**Check.** With F5 held (80 %), Motor F + to GND reads about 9.6 V on a multimeter and the F
gauge shows about 80 %.

**Not tested yet** with the setup. If the gauges still read 0 % after the change, first check
that the 12 V supply's − is joined to the backbone GND.

![breadboard](breadboard.png)

The breadboard drawing is design A with the backbone wires plus the new parts in free rows 28
to 46; the real board's rows differ, follow the connections. Drawn with
`python3 tools/breadboard/motor_highside.py` (netlist check passes; the two long diagonal wires
from the IRF540 drains are the only drawing-rule notes).
