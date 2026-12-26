# 8 When it does not work

> Copied from team 32's code guide (chapter 8) on 5 December 2026. The board and libpynq symptoms apply to us; the protocol ones are team 32's.

Most problems show on the display first, so start there. Then narrow down with the test
programs, from the simplest setup up.

## 8.1 Read the display first

Every program that uses the communication should show two rows (the Demo 1 program and the
skeleton in [chapter 7](7-your-board.md) do):

```text
boards: hb cry algo           which boards are heard; a dot for one that is not
bad 0 resync 0                frames thrown away, and restarts of the frame search
```

and, for each signal it shows, its age: how long ago it arrived. `-` means missing (older than
2 s), `never` means it never arrived on this board.

## 8.2 Symptoms, causes, fixes

| You see | Likely cause | Check or fix |
| --- | --- | --- |
| `recv 0` and `bad 0`: nothing arrives at all | the wire into your listening pin, or the sender | the wire is on the right terminal and Bus line ([chapter 4](4-the-protocol.md), 4.2); the sending board runs, with the right id; measure the pin (below) |
| a pin never works on one board | that pin does not reach its terminal on this stack | with the program holding it high, a working pin reads about 2.4 V at its screw terminal. On one of our stacks AR3, AR7 and AR8 read 0 V (21 Sep). Reseat the shield or use another pin |
| one Bus line never works, on every board | the line is tied to ground on the backbone | measure the Bus line to GND with the power off. Bus 5 is like this on the team's backbone, so there the AR1 wire goes to Bus 7. A slot-to-slot beep test does not show it, because a grounded line beeps to itself |
| `bad` or `resync` going up | bytes arrive damaged | GND to GND Serial; two boards started with the same id (two senders on one wire); a loose wire; a loop that stalls longer than 85 ms (next row) |
| `bad` goes up when the display changes a lot | the loop redraws too much at once: every changed character costs roughly 5 to 6 ms | one row per pass, few changed characters per pass ([chapter 7](7-your-board.md), 7.3 and 7.6) |
| a few `bad` or `resync` right after start, then none | the receive FIFO overflowed while the display drew its first screen, where every character changes | harmless; it stops once the screen is drawn. Compare counters from after start-up |
| a value shows `-` | its owner was not heard for 2 s | the owner's board runs, and it publishes on a timer |
| a value shows `never` | it never arrived on this board | normal for the trends on every board except decision ([chapter 4](4-the-protocol.md), 4.10) |
| a value freezes, then shows `-` after about 4 s | its owner stopped publishing | publish on a timer, not only on events ([chapter 4](4-the-protocol.md), 4.9) |
| a board missing from `boards:` | none of its signals is fresh | that board: running? wired? same id as another? |
| the motor board is never in `boards:` | normal | it sends nothing ([chapter 4](4-the-protocol.md), 4.3) |
| the motor board shows the command as `-` | its command is older than 2 s | the decision board runs and publishes on a timer; Bus 6 is wired |
| the program stops at start with a permission error | the binary lacks its capability | the Makefile's `setcap` line ran; after copying a binary, run it again ([chapter 3](3-build-and-run.md)) |
| works when started by hand, blank display at power-on | a relative path | the program path in `startup.sh` and the font path must be absolute ([chapter 3](3-build-and-run.md)) |
| the whole board freezes or resets by itself | power | a weak USB port (a laptop port) froze our boards; use a proper charger, or the backbone 12 V with the REG jumper. Never press PROG while a program runs |
| a file is empty (0 bytes) after a freeze | the board lost power before writing it to the SD card | run `sync` after copying files to the board; check a program again after any hard power-off |

## 8.3 Narrow it down

Take the smallest setup that shows the problem, then add one thing at a time. The programs are
described in [chapter 6](6-programs-tests-simulator.md).

| Step | Setup | Proves |
| --- | --- | --- |
| 1 | laptop: `frame_test`, `node_test` | the shared code itself is fine |
| 2 | one board: `pins_test` | the pins can be routed to the UARTs |
| 3 | one board, backbone wires off: `loopback_test`, jumper from AR0 to AR2 | the UART sends and receives real frames |
| 4 | two boards: `link_test 1` and `link_test 3` | a wire through the backbone works in both directions |
| 5 | all boards: `link_test <id>` on each | every wire, with every listener |
| 6 | all boards: the Demo 1 program | the whole table on every display |
| 7 | your own program on your board, the Demo 1 program on the others | your integration ([chapter 7](7-your-board.md), 7.9) |

If step 4 fails and step 3 passed, the problem is the wiring or the backbone, not the code.

## 8.4 Questions people ask

**My value comes back in the decision board's frame. Does it overwrite mine?** No. A board skips
the signals it owns when it reads a frame.

**Can I add a signal?** Yes, but it touches every board: a new id in `signals.h` before
`SIG_COUNT`, its owner in `sig_owner` in `sigtab.c`, its name in `names.c`. A frame holds at most
6 pairs (16 bytes, the size of the receive buffer) and the decision frame already has 5. Every
board is then rebuilt. Check with the team first.

**Can I send faster than every 100 ms?** You can publish as often as you like; the engine sends
the newest value every 100 ms. Faster frames would buy nothing
([chapter 4](4-the-protocol.md), 4.8).

**Can I use a UART for my sensor?** No. UART0 is used by the communication on every board, UART1
on the decision board, and both run at 9600 baud, fixed by the FPGA image.

**In which order must the boards be switched on?** Any order. A late board is heard within
100 ms, and every table is full within about a quarter of a second.

**What happens when the decision board dies?** The command goes missing on the motor board after
about 2 s (1915 ms in the simulator); what the motor board then does is the motor pair's design.
The sensor boards keep sending into a wire nobody reads, which harms nothing.

**What happens when a board is unplugged and plugged back?** Its values go missing on the
others after about 2 s, and come back within about 0.2 s of reconnecting. Nobody restarts.
