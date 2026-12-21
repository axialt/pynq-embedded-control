# Motor-driver module

Turns the frequency and amplitude regions from the decision board into two 12 V PWM signals
for the cradle, and shows the commands and the applied duty cycles on the LCD. Requirements:
Main Document section 2.4 and `docs/specs/system-requirements.md` (1 kHz, region to rocking
frequency and amplitude); rubric: `docs/specs/demo-rubric.md` (2.5 points).

## Status, 5 December

Program and circuit written, logic tested on a laptop. **Not yet run on a board or built.**
Check first that the cradle's Motor − is not grounded (`hardware/README.md`).

## Files

| File | What it is |
| --- | --- |
| `firmware/main.c` | the board program: two UART inputs, two PWM outputs, LCD, log |
| `firmware/drive.c`, `drive.h` | the logic, without libpynq: byte to region, region to duty, test sweep |
| `firmware/ui.c`, `ui.h` | the LCD: per channel the command, its meaning, the duty as number and bar |
| `tests/test_drive.c` | the logic's checks; `make test` at the top runs them |
| `hardware/` | the 12 V stage, its breadboard drawing, how to test it |

## One-file version (`simple/main.c`)

The same program in one file, written more simply: no own headers, `#define`s, structs or
`static`, fewer checks for cases that cannot happen. `firmware/` stays the tested version on the
boards until this one has run on a board. Put it on the board with
`SRC=simple tools/to-board.sh motor-driver` (it builds `./main` in the same folder). Same behaviour, tests: `test_simple` runs the same checks as `test_drive`. It takes the ASCII digits '1' to '5' typed in a terminal as well as the bytes 1 to 5 the decision board sends.

## What it does

| | |
| --- | --- |
| In | one byte, 1 to 5, every 100 ms: F on UART0 RX (`IO_A0`), A on UART1 RX (`IO_A2`) |
| Out | 1 kHz PWM: F on PWM0 (`IO_AR10`), A on PWM1 (`IO_AR11`) |
| Duty per region | 5, 20, 40, 60, 80 %: the middle of each band, 10 % from both edges |
| Safety | duty never above 85 %; 0 until the first command (the decision board sends 5 and 5, so 80 % on both, from its first loop); 0 on Ctrl+C (a PWM keeps running after a program ends otherwise) |
| Bad bytes | anything but 1 to 5 (or ASCII '1' to '5') is ignored and counted; a region changes only after the same new value twice in a row |
| Link lost | no valid byte for 1 s: the last regions are kept, the LCD says LINK LOST, HOLDING |
| Test sweep | SW0 up at start: regions 1 2 3 4 5 4 3 2, 3 s each, A half a cycle behind F |

    tools/to-board.sh motor-driver
    ./main                  # or ./main --no-display
