# How everything works: a beginner's guide

This folder explains the whole RYB-033 project in plain words: every circuit, every program and
every wire between the boards. It assumes you know basic C (variables, `if`, loops, arrays,
functions) and basic circuits (resistors, capacitors, op-amps, filters). Anything more compact
than that, like `x << 2` or `p->bpm`, is explained where it appears.

Read it in this order:

| File | What it covers |
| --- | --- |
| this page | the big picture, words used everywhere, building and testing |
| [1-heartbeat.md](1-heartbeat.md) | light sensor circuit, beat detection, BPM |
| [2-crying.md](2-crying.md) | microphone amplifier, loudness (RMS), crying percentage |
| [3-decision-making.md](3-decision-making.md) | stress estimate and the search through the 5 x 5 matrix |
| [4-motor-driver.md](4-motor-driver.md) | PWM, the 12 V switch stage, regions to duty cycle |
| [5-communication.md](5-communication.md) | the four UART wires, byte by byte |

## The big picture

The course gives us a fake baby: a box with an LED in its wrist that blinks with its heartbeat,
a speaker that plays crying, and a cradle with two motors. Our job is to calm it down by rocking
the cradle the right way, in under 10 minutes.

We use four PYNQ boards, one per job:

```
 LED in the wrist ──light──> [Heartbeat board] ──heart rate (Bus 11)──┐
                                                                      v
 speaker (crying) ──sound──> [Crying board] ───crying % (Bus 12)──> [Decision board]
                                                                      │
                                     frequency region (Bus 13) <──────┤
                                     amplitude region (Bus 14) <──────┘
                                                │
                                                v
                                       [Motor driver board] ──12 V PWM──> cradle motors
```

1. The **heartbeat** board turns light flashes into a heart rate in BPM.
2. The **crying** board turns sound into a loudness percentage.
3. The **decision** board guesses how stressed the baby is and picks how to rock: a frequency
   region F1 to F5 and an amplitude region A1 to A5.
4. The **motor driver** board turns those two numbers into two 12 V PWM signals for the cradle.

The baby's stress has 9 levels, K1 (calm) to K9 (panicking). Each of the 25 combinations of F and
A gives a different stress level, and there is one path of small steps from F5 A5 (K9) down to
F1 A1 (K1). The decision board has to find that path without knowing the table in advance.

### One second in the life of the system

- Every 1 ms the heartbeat board reads its light sensor. When the signal jumps above a moving
  threshold, it counts a beat. Every 100 ms it sends text like `72.00000` and a new line.
- The crying board listens for 40 ms, works out how loud that was, and every 50 ms sends text
  like `35.20000`.
- Once a second the decision board takes the middle value of everything it got, turns it into a
  stress estimate, and decides: wait, try a new cell, keep it, or go back. Every 100 ms it sends
  two single bytes with the values 3 and 4 (raw numbers, not the characters '3' and '4'),
  meaning F3 A4.
- The motor board turns F3 into a 40 % duty cycle and A4 into 60 %, and the cradle rocks.

## Words used everywhere

| Word | What it means here |
| --- | --- |
| PYNQ | the FPGA board with a Linux computer on it that runs our C programs |
| libpynq | the course's C library for the board: pins, ADC, UART, PWM, LCD, buttons |
| shield | the board on top of the PYNQ with the screw terminals (A0-A5, AR0-AR13) |
| switchbox | inside the PYNQ: chooses which function (UART, PWM, plain pin) goes to which pin |
| ADC | measures the voltage on a pin (0 to 3.3 V) in 4096 small steps (12 bits); libpynq's `adc_read_channel()` gives it back in volts |
| UART | sends bytes one bit at a time over one wire; see 5-communication.md |
| Bus 11 to 14 | the wires on the backbone that connect our boards to each other |
| PWM | a pin switching on and off very fast; the share of time it is on is the duty cycle |
| BPM | beats per minute |
| RMS | "root mean square": a fair average of how big a wobbling signal is |
| median | the middle value after sorting: one crazy value cannot pull it far |
| thread | part of a program that runs on its own, next to the main loop |
| Ts | the longest time the decision board waits to see if a move helped (30 s) |
| K, F, A | stress level 1-9, frequency region 1-5, amplitude region 1-5 |

## Building a program for a board

The programs are in `submodules/<module>/firmware/`. Each folder has the `Makefile` from
libpynq's application template, so it builds on the board itself:

```
tools/to-board.sh heartbeat          # or crying, decision-making, motor-driver
```

This script copies the folder to the board over the network (`scp`), runs `make` there, and
tells you where to start it (`./main`). The board's address is `10.43.0.1` unless you set
`BOARD=...` in front of the command.

## Checking things on a laptop

No board needed for these. Run them before every commit:

| Command | What it does |
| --- | --- |
| `make check` | compiles every board program against the real libpynq headers (in `vendor/`), only to find mistakes; nothing is run |
| `make test` | runs the test programs: heartbeat detector on recorded and made-up signals, decision on hundreds of made-up matrices, motor duty cycles, crying loudness, and all four together |

"All four together" (`integration/tests`) is a program that puts the real logic of the four
boards in one loop, with a pretend baby, pretend light sensor and pretend wires between them,
and runs whole calming runs in a few milliseconds each. It checks that every run reaches K1
within 10 minutes.

## The web simulator

`sim/web/heartbeat.html` opens in any browser. It runs the same C code as the boards, translated
for the browser by a compiler called Emscripten (`emcc`), so what you see there is what the
board's program would do. It shows the four board screens, the bytes on each Bus wire, the
matrix, the circuit drawings (breadboard layouts) and the heartbeat signal. `make websim`
rebuilds it after a code change; see `sim/README.md`.

## What nobody has measured yet

Nothing has run on the real setup yet. The open questions (LED brightness, microphone level, how
slowly the heart rate follows a change, whether the cradle's Motor − is grounded, whether the
A-pins work as outputs on our shield) are listed in `GAPS.md` and at the end of each guide.
