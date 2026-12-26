# Bench tests: procedures and results

Everything needed to run the tests of Sections 4 and 5 of the design document on the bench, written
so one person can follow it alone. The pass criteria come from the team's Section 5 draft
([`docs/section-5-draft.md`](../section-5-draft.md)) and the list of readings
([`docs/test-readings.md`](../test-readings.md)); each page names its source per test.

**The results are yours.** The sheets in [`results/`](results) are empty on purpose: fill in only
what you measured or saw, and a FAIL is a result too.

## The pages, in the order to do them

| Page | Tests | Needs | Result sheet |
| --- | --- | --- | --- |
| [0. Before you start](0-before-you-start.md) | equipment, programs on the boards, logs, the sender board, checking logs | a laptop and one board | |
| [1. Heartbeat](1-heartbeat.md) | H1 board alone, H2 to H3 circuit, H4 BPM accuracy, H5 step response, H6 LCD and trend, H7 output on Bus 11, H8 ECG bonus | heartbeat board and circuit, scope, baby setup | [results/1-heartbeat.md](results/1-heartbeat.md) |
| [2. Crying](2-crying.md) | C1 board alone, C2 to C3 circuit and gain, C4 microphone, C5 loudness accuracy, C6 noise, C7 trend and LCD, C8 output on Bus 12 | crying board and circuit, scope, baby setup | [results/2-crying.md](results/2-crying.md) |
| [3. Motor driver](3-motor-driver.md) | M1 test sweep, M2 cradle Motor −, M3 to M5 stage on a load, M6 input bytes, M7 the cradle | motor board, 12 V stage, 12 Ω loads, scope, sender board | [results/3-motor-driver.md](results/3-motor-driver.md) |
| [4. Decision making](4-decision-making.md) | D1 demo mode, D2 to D3 inputs, D4 outputs on Bus 13 and 14, D5 smoke test | decision board, sender board, scope | [results/4-decision-making.md](results/4-decision-making.md) |
| [5. The whole system](5-system.md) | S1 to S11: backbone, links, heart-rate delay, the full calming run (5 runs), link lost, start at boot | all four boards, backbone, baby setup and cradle | [results/5-system.md](results/5-system.md) |

The module pages can be done in any order, by different people on different boards. Within a page,
keep the order: each test uses only what the tests before it proved. Page 5 comes last; its first
steps point back to tests in the module pages.

A good first session: 0 (all boards), then H1, C1, M1, D1 (each board alone, no circuit), then
M2 (the cradle's Motor −, one multimeter check), then D4, C8 and H7 (do the outputs on the A-pins
work: GAPS item 1). Those answer the open questions that could change wiring or circuits.

## Tools

| Tool | What it does |
| --- | --- |
| [`scripts/run-on-board.sh`](scripts/run-on-board.sh) | runs a module's program on the board and saves its log in `results/logs/`; `--background` / `--fetch` for two boards on one laptop |
| [`scripts/check_log.py`](scripts/check_log.py) | reads a log and prints the numbers for the sheet and PASS or FAIL against the criterion (heartbeat, crying, motor, decision; `--list`, `--hr-delay`, `--csv`, `--plot`) |
| [`submodules/communication/tests/sender/`](../../submodules/communication/tests/sender) | sender board program: sends test values in place of another board (text or region bytes), with command files for D2, D3 and D5 |
| `tools/to-board.sh` | puts a module's program on the board (`SRC=simple` for the one-file version) |

## Decisions that are not the tester's

Some tests can show that a pin, a part or a setting has to change. The pages say "stop and tell
the team" there: the tester writes what was seen, the team decides. They are:

- an output on an A-pin that stays silent (H7, C8, D4): which AR pin replaces it;
- the cradle's Motor − shorted to GND (M2): the stage would have to switch the + side;
- heartbeat pulses too small (H3): R1 from 27 kΩ to about 100 kΩ, C1 to match;
- crying gain out of reach (C3), or too noisy (C6): circuit B or C, or the CF and CB parts;
- a Bus line grounded or broken (S2): Bus 15 or 16;
- the heart rate settling slower than the decision board waits (S8): the settling wait;
- firmware/ or simple/ on the boards for the demo.
