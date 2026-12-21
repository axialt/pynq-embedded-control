# Communication

How the four boards talk. Our design document's Section 2 is the reference; this page records
what the code does, so the two can be compared. Course rule: boards talk only through the
backbone, never with a wire from board to board. Every link is one UART line with one sender
and one receiver, 9600 baud 8N1 (fixed in the FPGA bitstream, `docs/pynq/board-facts.md`).

## The links

| Signal | Sender: UART, pin | Bus line | Receiver: UART, pin | Format | Rate |
| --- | --- | --- | --- | --- | --- |
| BPM | heartbeat: UART0 TX, `AR1` | **Bus 11** | decision: UART0 RX, `A0` | text `"%.5f\n"`, decision accepts 60 to 240; nothing sent without a BPM | every 100 ms |
| loudness | crying: UART1 TX, `AR1` | **Bus 12** | decision: UART1 RX, `A2` | text `"%.5f\n"`, 10 to 100 (%) | 20 per second |
| F region | decision: UART0 TX, `AR1` | **Bus 13** | motor: UART0 RX, `A0` | one raw byte, 1 to 5 | every 100 ms |
| A region | decision: UART1 TX, `AR3` | **Bus 14** | motor: UART1 RX, `A2` | one raw byte, 1 to 5 | every 100 ms |

Outputs are on AR pins only. The course says the shield makes A0 to A5 input only, and on the
bench on 17 December it did: the decision board's A1 and A3 read 3.16 V on the PYNQ side and 0 V at
the terminal. The crying and decision outputs moved to AR1 (and AR3); the A-pins stay inputs.

## The jumpers on each submodule board

Drawn in each module's `hardware/breadboard.svg` (outlined in pink where they were added).

Bus 11 to 14 sit on the right-hand side of the submodule board, next to A0 to A5 (photos:
`assets/bench/`). Every board also gets a jumper from its **GND to Serial GND**, so the four
boards share a ground through the backbone.

| Board | Jumpers |
| --- | --- |
| heartbeat | AR1 → Bus 11; GND → Serial GND |
| crying | AR1 → Bus 12; GND → Serial GND |
| decision | Bus 11 → A0; Bus 12 → A2; AR1 → Bus 13; AR3 → Bus 14; GND → Serial GND |
| motor | Bus 13 → A0; Bus 14 → A2; GND → Serial GND (and its own 12 V stage, `submodules/motor-driver/hardware`) |

Before the first run on a backbone, power off, multimeter: each of Bus 11 to 14 to GND must be
open (on team 32's backbone one Bus line was tied to ground), and each must beep from one slot
to the next. If one is grounded, take Bus 15 or 16 and change this table.

A high reads about 2.4 V at a screw terminal, not 3.3 V (team 32's measurement,
`docs/pynq/the-pynq-explained.md`); the receivers read high from 2.0 V.

## The text format

Used by the heartbeat and crying boards, read by the decision board for both inputs:

```
87.50000\n
```

The decision board keeps digits, `.` and `-`, takes any other byte as the end of a number, and
holds a number up to 10 % of the range past an edge at that edge (BPM 42 to 258 becomes 60 to 240,
crying 1 to 109 becomes 10 to 100) and drops anything further out. A thread empties both receive
queues every 1 ms: the UART keeps only 16 bytes and the crying board sends about 20 per 100 ms. The crying module's `volume_link.c` is a stricter
receiver (exactly 5 decimals, range, notices a value older than 100 ms).

## The region bytes

One byte per channel, value 1 to 5, every 100 ms. The motor board changes a region only after
the same new value twice in a row, ignores anything else, and keeps the last regions if the
line goes quiet (it shows LINK LOST): the cradle keeps rocking rather than stopping.

## Sender board (test tool)

`tests/sender/main.c` sends test values in place of another board, so each receiver can be tested
alone: `./main text` sends `"%.5f\n"` every 100 ms like the heartbeat and crying boards,
`./main byte` one raw byte every 100 ms like the decision board. Channel 1 is UART0 TX on `AR1`
(jumper to Bus 11 or 13), channel 2 UART1 TX on `AR3` (Bus 12 or 14). Commands typed or piped in:
`1 60`, `2 x`, `1 off`, `1 on`, `1 once 4`, `wait 5`, `q`; command files for the decision tests are
next to it. Put it on any board with `SRC=tests/sender tools/to-board.sh communication`; how it is
used: `docs/testing/0-before-you-start.md`.
