# Motor driver tests (M1 to M7)

This procedure tests the motor board: the PYNQ that turns the two regions (F and A) into two 1 kHz
PWM signals, and the 12 V stage (the Darlington high-side follower, `submodules/motor-driver/hardware/darlington/README.md`) that
puts the supply on Motor + for the duty. (The first stage, an LM324 comparator and an IRF540 switching Motor −, gave clean pulses
on Motor −, but the baby setup reads the PWM on Motor + against GND and its gauges stayed at 0 %, so it was replaced.) It feeds Section 4 (4.4 Motor drivers) and Section 5 (steps 4 and 5, 5.2 current, 5.3 link
lost and region to cradle delay) of the design document, and the rubric lines "Motor hardware,
software, GUI". Equipment, how to put a program on a board, how to save logs and how to use the
sender board are in [0-before-you-start.md](0-before-you-start.md). Write every number in
[results/3-motor-driver.md](results/3-motor-driver.md).

Do the tests in order. M1 and M2 need no stage. Do not connect the cradle until M4 and M5 pass.

## Pass criteria at a glance

| Test | What | Pass if | Source |
| --- | --- | --- | --- |
| M1 | Board alone, test sweep, scope on AR10 and AR11 | 1 kHz; duty 5 / 20 / 40 / 60 / 80 % for regions 1 to 5; A half a cycle behind F; high level above 2.0 V (about 2.4 V expected); LCD shows commands and duty; `check_log.py motor --sweep` PASS | test-readings 4.4; section-5-draft 5.1 step 3 (2.0 V); module README; rubric Motor software and GUI |
| M2 | Cradle Motor F − and Motor A − against GND, setup off, then on | any ohm reading is fine (short or open); with the setup on, Motor − about 0 V | darlington/README (Motor − goes to GND) |
| M3 | Stage checks before power | no short on the supply; transistor junctions the right way; R5 about 2.2 kΩ, R6 about 1.2 kΩ, PWM input to GND about 52 kΩ; supply current low; Motor + 0 V with the pin low | darlington/README |
| M4 | Stage on a 12 Ω load, test sweep | 1 kHz on Motor +; duty inside the region's band (0 to 10, 10 to 30, 30 to 50, 50 to 70, 70 to 90 %), nominal 5 / 20 / 40 / 60 / 80 %; never above 85 %; high level about 12 V; multimeter average on Motor + about 12 V × duty; Motor − = GND; TIP132 only warm | section-5-draft 5.1 step 4 and 5.2; test-readings 4.4; darlington/README |
| M5 | Current at region 5 | at least 0.8 A per channel (peak, see M5) | section-5-draft 5.2; test-readings 4.4 |
| M6 | Input bytes from the sender board | 1 to 5 shown; 0, 6, `x` ignored and counted; new value taken only after twice; LINK LOST after 1 s with the last region kept; delay byte to duty under 300 ms; Ctrl+C gives duty 0 | section-5-draft 5.3; test-readings 4.4; module README |
| M7 | The cradle | rocking follows the region; red emergency light stays off | test-readings 4.4; section-5-draft 5.4 |

Two documents disagree on the duty ceiling: section 5 says "never above 90 %", test-readings 4.4
says "never above 85 %". This procedure uses 85 %: it is the stricter one and what the software
enforces. The documents also do not say whether "0.8 A" is the average or the current while the
switch is on. M5 records both and passes on the on-state (peak) current.

## Equipment

- Motor board (PYNQ-Z2 with shield) and your laptop, as in 0-before-you-start.md.
- Oscilloscope with two probes, set to x10. The scope's ground clip is connected to earth: clip it
  only on GND (Motor − is GND here). Never clip it on Motor + or on the supply + (that would short the supply).
- Multimeter (volts, ohms, diode test, amps).
- Bench supply, set to 13.5 V (so Motor + reads about 12 V, see M3), with a current limit if it has one. This is "Power 1" on the course bench.
- The stage on the breadboard (build it from `submodules/motor-driver/hardware/darlington/README.md` and
  its `breadboard.png`; parts list there). Two channels, F and A.
- Load per channel: a 12 Ω 15 W resistor, or a 12 V lamp. Two of them for the two channels.
- For M6: a second PYNQ with the sender program (see 0-before-you-start.md) and three jumpers.
- For M7: the baby setup and cradle, and a TA nearby the first time.
- A phone or camera for LCD photos.

## Setup and wiring

Put the motor program on the board (laptop, repo root): `tools/to-board.sh motor-driver`. Later,
if the team uses the one-file version, repeat everything with `SRC=simple tools/to-board.sh motor-driver`.

Run it with: `docs/testing/scripts/run-on-board.sh motor-driver <test-name>`. Stop it with Ctrl+C.

| What | Connection |
| --- | --- |
| Motor board outputs | AR10 = F, AR11 = A (1 kHz PWM, 0 to 3.3 V, about 2.4 V at the screw terminal) |
| Motor board inputs | A0 = F region (UART0), A2 = A region (UART1) |
| Stage supply (M3 onward) | Power 1 + to the supply rail (13.5 V in the draft, Motor + high is then about 12 V). **Power 1 − to GND, on the blue rail. Check this wire is there: the first drawings left every Power − out.** |
| Stage ground | A PYNQ GND pin to the same GND rail (the "GND (A)" lead). The two grounds must be one. |
| Stage inputs | AR10 to R1 of channel F, AR11 to R1 of channel A (the blue wires in the drawing) |
| Motor − | Motor F − and Motor A − on GND |
| Loads | One load between Motor F + and Motor F −, one between Motor A + and Motor A − |
| Sender (M6 only) | Sender AR1 to Bus 13, sender AR3 to Bus 14. Motor Bus 13 to A0, Bus 14 to A2. Sender GND to Serial GND, motor GND to Serial GND. |

Scope: probe 1 on AR10 (or Motor F +), probe 2 on AR11 (or Motor A +), both grounds on GND.
Starting settings: DC coupling, 1 V/div for 3.3 V signals (5 V/div for 12 V), 200 µs/div,
trigger on probe 1, rising edge, level 1.5 V (6 V at the stage).

---

## M1. Board alone, test sweep

**Why.** Proves the program, the PWM pins and the LCD before any 12 V is connected.

**Setup.** Stage not connected, nothing on A0 and A2. Scope on AR10 and AR11.

**Steps.**
1. Slide switch SW0 up. It is read at start, so set it before step 2.
2. Run `docs/testing/scripts/run-on-board.sh motor-driver M1-sweep`. Let it run for about 60 s.
3. LCD: the top line reads TEST SWEEP. Photo of the LCD once (name it `M1-lcd-F1A5.jpg`) and again
   later when F and A are at 3 (`M1-lcd-F3A3.jpg`). Each block must show the command (F: the region and
   its frequency in Hz; A: the region and its amplitude in %) and the applied duty, as number and bar.
4. The sweep is regions 1 2 3 4 5 4 3 2, 3 s each, 24 s for one round. A is half a round behind F:

   | Seconds | 0 to 3 | 3 to 6 | 6 to 9 | 9 to 12 | 12 to 15 | 15 to 18 | 18 to 21 | 21 to 24 |
   | --- | --- | --- | --- | --- | --- | --- | --- | --- |
   | F | 1 | 2 | 3 | 4 | 5 | 4 | 3 | 2 |
   | A | 5 | 4 | 3 | 2 | 1 | 2 | 3 | 4 |

5. For each region of each channel, read on the scope: frequency, duty (scope measurement "+Duty"),
   and high level. Take a photo or screen capture of regions 1, 3 and 5 (`M1-AR10-r1.png` etc.).
   Region 1 is a 50 µs pulse in a 1 ms period: expect a thin pulse.
6. Ctrl+C. The program prints "stopped, both duties 0".
7. On the laptop: `python3 docs/testing/scripts/check_log.py motor docs/testing/results/logs/<date>-motor-driver-M1-sweep.txt --sweep`.

**Record.** Table M1-F and M1-A (region, duty, frequency, high level), LCD photos, the check_log output.

**Pass if.** Frequency 1 kHz (period 1 ms); duty 5 / 20 / 40 / 60 / 80 % for regions 1 to 5;
never above 85 %; high level above 2.0 V; low level near 0 V; A is half a round behind F; the LCD
shows both commands and both duties and they match the scope; check_log prints PASS.

---

## M2. The cradle's Motor − and GND

**Why.** The stage wants Motor − on GND and drives Motor +. If the cradle (the setup) already ties
Motor − to GND, that is fine. If Motor − of the setup is at some other voltage, the motor would not
see the stage's pulses. Section 5.5 lists this as a risk.

**Setup.** Baby setup and cradle switched off and unplugged from the mains. Stage not connected to the cradle.

**Steps.**
1. Multimeter in ohms (200 kΩ or auto range).
2. One probe on the backbone GND (Serial GND screw). Other probe on Motor F −: read and write down.
3. Same for Motor A −.
4. Swap the probes and read again (a diode inside can look different the other way).
5. Switch the setup on, without the stage connected. Multimeter in DC volts: Motor F − to GND, then Motor A − to GND. Write down.

**Pass if.** Steps 2 to 4: any reading is fine (a short means Motor − is already GND; open or kilo-ohms
means the stage's Motor − wire will set it). Step 5: about 0 V. **If Motor − sits at several volts
with the setup on: stop and check with the team lead.**

---

## M3. Stage checks before power

**Why.** A wrong transistor pin, a missing GND wire or a wrong supply voltage destroys parts. Check with the power off.

**Setup.** Stage built (both channels), supply and PYNQ off, nothing plugged into AR10, AR11, loads and setup not connected.
The expected resistances come from the parts list (R5 2.2 kΩ, R6 1.2 kΩ, R1 + R2 about 52 kΩ), not from a measurement: a bit lower is fine if the breadboard adds a path.

**Steps (multimeter).**
1. GND wiring: Power 1 − and the PYNQ GND are both on the blue rail. Beep test between the blue rail and the PYNQ GND pin: it must beep. Motor F − and Motor A − beep to the blue rail too.
2. Supply to GND: resistance between the supply rail and the blue rail. A beep or under 100 Ω means a short: find it. Write the value.
3. Pull-downs per channel, F then A: Q3 base (TIP132 base, R5) to GND about 2.2 kΩ. Motor + (R6) to GND about 1.2 kΩ. AR10 input (R1 + R2) to GND about 52 kΩ, same for AR11. These keep the motor off while the PYNQ boots.
4. Pin order: check BC550C, BC560C and TIP132 against their datasheets (BC550C and BC560C: flat side towards you, legs down: C, B, E from left to right; TIP132: printed side towards you, legs down: B, C, E). Wrong order is the most likely build error.
5. Junctions (diode-test range), TIP132: red on the base, black on the emitter (Motor +): it reads about 1 V or more (a Darlington has two junctions in series); reversed: "OL" or a high reading (the parallel resistors R5 and R6 leak a little). For all the junctions below, the reverse direction can show a high reading instead of "OL" because R2, R4 and R5 are in parallel: the forward drop is what counts. Q1 (BC550C): red on the base, black on the emitter (GND): about 0.6 V. Q2 (BC560C, PNP): red on the emitter (supply), black on the base: about 0.6 V. Repeat for channel A.
6. Set the bench supply to 13.5 V and the current limit to 0.2 A (if it has no limit, go on with care and watch the supply's own meter). Connect Power 1, loads not connected. The supply must show under 0.02 A.
7. Volts to GND, AR10 and AR11 not driven (PYNQ off or program not running): supply rail 13.5 V; Q2 base (R4 side) about the supply; Q3 base about 0 V; Motor F + and Motor A + about 0 V.
8. Gate test, one channel at a time, 10 seconds at most, no load: touch a wire from the PYNQ 3.3 V pin (with the PYNQ powered and its GND on the rail) to that channel's AR input pad. Q3 base must rise to about the supply (13 V), Motor + to about the supply minus 1.4 V (about 12 V). Remove the wire: both back to 0 V. If nothing happens, Q1, Q2, Q3 or a resistor is wrong.
9. Optional, with a load: connect the 12 Ω load on that channel, raise the supply limit to 1.5 A and repeat step 8 for 5 seconds. Motor + stays near 11 to 12 V, the load becomes warm.

**Pass if.** Steps 1 to 8 give the values above. Any other value: switch off and fix before M4.

---

## M4. Stage on a 12 Ω load, test sweep

**Why.** Shows the PWM reaches Motor + at the right duty, with about 12 V, 1 kHz, and not too hot.
This is Section 5 step 4 and the rubric's "dynamic PWM generation".

**Setup.** M3 passed. Loads connected: 12 Ω 15 W (or a 12 V lamp) from Motor F + to Motor F −, a second from Motor A + to Motor A − (Motor − is GND). Supply 13.5 V, current limit 1.5 A if it has one. SW0 up. Scope: probe 1 on Motor F +, probe 2 on Motor A + (grounds on GND), 5 V/div, 200 µs/div, trigger probe 1 rising at 6 V.

**Steps.**
1. Optional first, with the stage's own test program, on the board: `submodules/motor-driver/tests/pwmtest` (`./main` steps 0, 5, 20, 40, 60, 80 % for 5 s each, `./main 80` holds 80 %) drives AR10 and AR11 without the decision board. Multimeter in DC volts on Motor F + to GND: about 12 V × duty, so 0, 0.6, 2.4, 4.8, 7.2, 9.6 V.
2. Run `run-on-board.sh motor-driver M4-sweep`. Watch the supply current and the load: stop at once with Ctrl+C and the supply switch if anything smells or smokes.
3. On Motor F +: the signal is **high for the duty** (not inverted), from 0 V up to about 12 V (the supply minus 1.4 V). Read for each region 1 to 5: frequency, high time as % of the period (duty), high level, low level. Capture region 1, 3 and 5.
4. Repeat on Motor A + (A is half a round behind F). Read each region.
5. Multimeter DC volts on Motor F + to GND during a held region (use the sender as in M5, or `pwmtest ./main 40`): about 12 V × duty. Write the reading next to the scope duty.
6. Probe the TIP132 base (Q3 base) of channel F at region 5: it goes up to about the supply (13 V) when the pin is high and down to 0 V when low. Check the supply − joins the backbone GND: Power 1 − to Serial GND on the multimeter beeps, and Motor − is 0 V.
7. Rise and fall time of Motor F + at region 3 (10 % to 90 % of the swing, scope measurement). Then look at region 1: the 50 µs pulse may look rounded. Write down whether the pulse is still visible and its duty.
8. Do not exceed 85 %. If any region shows more than 85 % high time: stop and report.
9. After one minute of sweep, touch the case of each TIP132 briefly with a finger. It should be at most warm (about 1 W in simulation). Also write down if the loads are hot (12 Ω at 12 V gives 12 W at full duty: they get hot; do not touch the resistor).
10. Ctrl+C. Duties go to 0. Check on Motor +: 0 V.
11. Check the log with check_log (as in M1).

**Record.** Tables M4-F and M4-A, the rise / fall table, the temperature line, the photos.

**Pass if.** 1 kHz; duty inside the band of the region, nominal 5 / 20 / 40 / 60 / 80 %; never above 85 %; high level about 12 V (11 to 12.5 V) and low level under 0.5 V; the multimeter average on Motor + about 12 V × duty; Q3 base about the supply when the pin is high; the TIP132s only warm; region 1 still shows a pulse with a duty under 10 %.

---

## M5. Current at region 5

**Why.** The requirement is at least 0.8 A per channel (section-5-draft 5.2).

**Setup.** As M4. Hold region 5 on both channels (the sweep only holds it for 3 s): use the sender board as in M6 (jumpers and wiring from the table above), SW0 down, and type `1 5` and `2 5`. The motor LCD must show F5 A5 and duty 80.0 %. (`pwmtest ./main 80` also holds 80 %.)

**Steps.**
1. Switch off. Put the multimeter (10 A range, red lead in the 10 A socket) in series between Motor F + and the load. Switch on: read the current. Write it down as the average.
2. The meter reads the average, which is duty × peak. So the peak (the current while the pulse is high) is the average divided by 0.80. Example: 0.64 A average gives 0.80 A peak.
3. Check the peak another way: put a 0.1 Ω shunt in series with the load on the + side and read the voltage across it on the scope while the pulse is high (probe tips on both ends; use two probes and the math subtract if the scope has it). Peak current = that voltage / 0.1 Ω. If you have no shunt, write down the supply's own current reading and say so.
4. Repeat for channel A.

**Pass if.** Peak current at least 0.8 A on each channel. With a 12 Ω load and Motor + at about 12 V the peak is about 1.0 A, so the stage is not the limit; the cradle's motors decide in M7. Write both numbers.

---

## M6. Input bytes (the link side), and a check that A0 and A2 work

**Why.** The motor takes its regions from Bus 13 and Bus 14. This test sends bytes by hand, and also shows that the motor board's A0 and A2 work as inputs.

**Setup.** Sender board with the jumpers in the table above, running `./main byte` (see 0-before-you-start.md). Motor board: SW0 **down**, stage can stay powered with the loads, scope probe 1 on Bus 13, probe 2 on AR10. Run `run-on-board.sh motor-driver M6-bytes` on the motor board. The sender starts with both channels off: the motor LCD says NO LINK YET, regions "--", duty 0.

**Steps.** Type on the sender (one line each; wait 2 s between):
1. `1 1` then `2 1` : motor LCD F1 A1, duty 5.0 % on both. Then `1 2`, `1 3`, `1 4`, `1 5` and the same for channel 2. At each step write the LCD region and duty. LCD status: LINK OK. (In byte mode the sender sends the number itself as the byte: `1 3` sends the byte 3.)
2. Bad bytes. Send `1 0`, then `1 6`, then `1 x`. Each time the region does not change and the "bad" number at the bottom of the LCD climbs by about 10 a second. Send `1 3` to go back (the counter stops).
3. One new value only. With F at 3, type `1 once 4`. The region stays 3. (A new region needs the same new value twice in a row.)
4. A steady new value: type `1 4`. After about 200 ms the LCD shows F4 and duty 60.0 %.
5. Link lost. Type `1 off`. After 1 s the status reads LINK LOST, HOLDING; F keeps its region and its duty (not 0). A is still taking bytes. Type `1 on`: LINK OK again.
6. Delay byte to duty (Section 5.3). Set `1 1`. Scope: probe 1 on Bus 13, probe 2 on AR10, 100 ms/div, single shot, trigger on probe 2 with pulse width "wider than 400 µs", trigger point in the middle of the screen. Type `1 5`. The scope catches the change. On Bus 13 you see thin bursts 100 ms apart (one byte each). The AR10 pulse gets wide just after a burst: that is the second new byte. The burst before it is the first new byte. Measure with cursors from the start of that first new burst to the start of the wide pulse.
7. Ctrl+C on the motor program. Scope on AR10 and AR11: both lines go to a steady 0 V (duty 0) and the last log line reads "stopped, both duties 0". The motors stop.
8. Check the log on the laptop: `python3 docs/testing/scripts/check_log.py motor <log>` (no `--sweep`).

**Record.** Table M6-a (byte sent, expected, LCD region, LCD duty), M6-b (events), the delay in ms, a photo of the scope for step 6, check_log output.

**Pass if.** Regions 1 to 5 shown with duty 5 / 20 / 40 / 60 / 80 %; 0, 6 and `x` ignored, counter up, region unchanged; `1 once 4` does not change the region; a steady 4 does; LINK LOST, HOLDING after about 1 s with region and duty kept; delay under 300 ms; duty 0 after Ctrl+C. Because the bytes arrive, A0 and A2 work as inputs. If nothing arrives, check the jumpers and the common GND first, then try A0 and A2 on another board.

---

## M7. The cradle

**Why.** Section 4.4 "Cradle": rocking follows the regions.

**Setup.** M1 to M6 passed and M2 showed Motor − at about 0 V. Cradle and baby setup powered as the course describes (ask a TA how to connect the cradle's Motor F and Motor A inputs; they take the stage's Motor F and Motor A terminals instead of the loads, + to +, − to −; Motor − is GND). Supply 13.5 V (Motor + about 12 V), limit as the TA advises. Scope on AR10 or Motor F + if you can.

**Steps.**
1. SW0 up, run `run-on-board.sh motor-driver M7-cradle`: the sweep, 1 2 3 4 5 4 3 2.
2. Watch the cradle for one round (24 s). Write down for F and A: slower or faster rocking at higher F, shorter or longer stroke at higher A. Film it (30 s).
3. Switch to bytes from the sender (SW0 down) and hold F5 A5 for 10 s, then F1 A1: the cradle must clearly rock more at 5 than at 1.
4. The red emergency light must stay off the whole time. If it comes on: Ctrl+C, supply off, note the region.
5. Ctrl+C: the rocking stops.

**Pass if.** Rocking speed and stroke follow the region; the red light stays off.

---

## If it fails

- **No pulses at AR10 or AR11:** SW0 was set after the program started (restart it); the old boot program still runs (use run-on-board.sh, it stops it); the shield's pin differs from the manual (try the pin at the header). Also check the blue wires are on AR10 and AR11, not on AR3 and AR5 as in the drawing.
- **Motor + stays at 0 V with the PWM present:** Power 1 − is not on GND or the PYNQ GND is not joined; supply not on (13.5 V); a transistor in the wrong way round (M3 step 4); R1 to the wrong pin. Probe the chain: Q1 collector, Q2 base, Q3 base.
- **Motor + stays high with the pin low:** Q2 or Q3 shorted, or R5 / R6 missing (M3 step 3).
- **Pulse height only 2.4 V at AR10:** normal at the screw terminal. Under 1.5 V: bad contact or a loaded pin.
- **Motor + high level well under 12 V:** the supply is too low. High level is the supply minus about 1.4 V: raise the supply towards 13.5 V.
- **Region 1 pulse missing or tiny:** report the width you see and the rise and fall time (M4 step 7).
- **TIP132 hot:** more than 85 % duty, a load under 12 Ω, or the pin high all the time. Switch off.
- **No bytes at A0 or A2:** wrong jumper, no common GND, sender channel still off, or the A-pins do not work as inputs on your shield (section-5-draft 5.5): move the input to another pin only after asking.
- **Cradle does not move but the load test passed:** the setup's Motor − not at GND (M2), the setup in a mode that ignores PWM, or the supply cannot give the current the setup draws (the course: 12 V, at least 0.8 A): ask a TA.
