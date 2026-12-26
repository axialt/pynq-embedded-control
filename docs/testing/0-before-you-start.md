# 0. Before you start

What every test needs: equipment, putting a program on a board, saving logs, the sender board,
checking a log, and where the results go. Read this once; the module pages refer back to it.

## Equipment for the whole set of tests

- A laptop with the repository, `git`, `ssh`, `python3` (on Windows: use **Git Bash** for the `.sh`
  scripts; it comes with Git for Windows). An Ethernet cable, and a USB Ethernet adapter if needed.
- The four PYNQ-Z2 boards with shield and LCD, and their power (a phone charger or the lab supply,
  not a laptop USB port).
- A fifth board for the sender is handy but not needed: the sender program can go on any board, in
  its own folder, without removing that board's own program.
- Oscilloscope, two probes (set probe and scope to x10). A logic analyzer if you have one.
- Multimeter (volts, ohms, diode test, continuity, 10 A range).
- Bench supply: 12 V (Power 1), 5 V (Power 2), 3.3 V (Power 3).
- Two 12 Ω 15 W resistors or two 12 V lamps (motor stage load).
- Jumper wires for the backbone screw terminals.
- A phone: photos of every LCD and scope screen, a stopwatch, short videos.
- The baby setup. How to select heartbeat sweep, a fixed BPM and waveform, the crying amplitude
  sweep, quiet, and the panic preset is not in our documents: ask a TA the first time and write it
  down in the result sheet so the next tester knows.

## Safety

- 12 V and the motor stage: the bench supply's switch is the emergency stop. Use its current limit.
- The scope's ground clip is earthed: clip it only on GND, never on Motor + or Motor −.
- Never plug a board into a network socket in the wall at TU/e (the board hands out addresses and
  the university disables the socket). One board per Ethernet adapter: all boards have the same
  address, 10.43.0.1.
- Power off before changing wires on the breadboard.

## Prepare each board once

From `SETUP.md`, step 5, on the board (`ssh student@10.43.0.1`, password `<board-password>`):

```sh
sudo date -s '2026-12-17 14:30'          # the real date and time: the board has no clock battery
sudo fake-hwclock save
ls -l ~/libpynq-5EWC0-2023-v0.2.6/build/lib/libpynq.a     # must exist
cd ~/libpynq-5EWC0-2023-v0.2.6 && bin/upgrade-sdcard-image.sh; cd ~   # once, for start at boot
```

A board checked on 17 December read 2 December: set the date on every board.

## Put a program on a board

On the laptop, from the repository root, with the board on the cable:

```sh
git pull                                  # the newest programs
tools/to-board.sh heartbeat               # or crying, decision-making, motor-driver
```

This copies `submodules/<module>/firmware/` (the tested version) to the board and builds it in
`~/libpynq-5EWC0-2023-v0.2.6/applications/<module>/`. The one-file version
(`submodules/<module>/simple/`) does the same thing in one file: use it only if the team decides
so, after the firmware version passed, with `SRC=simple tools/to-board.sh <module>`, and run the
module's tests again. Write in the result sheet which one you used and the commit:
`git rev-parse --short HEAD`.

The sender board program goes on the same way:

```sh
SRC=tests/sender tools/to-board.sh communication
```

**Copy the programs to every board at the start of the first session.** The boards still have old
versions (the decision board's fix of 7 December and the heartbeat's 100 ms send interval are not
on them).

## Run a program and save its log

The board may already run a program it started at boot. The script below stops it first.

```sh
docs/testing/scripts/run-on-board.sh <module> <test-name>
# for example
docs/testing/scripts/run-on-board.sh heartbeat H4-square-120
```

- It asks for the password (`<board-password>`) a few times. To stop that, once: `ssh-copy-id student@10.43.0.1`.
- The output shows live. Stop with **Ctrl+C** (the decision board also stops with BTN3).
- The log is copied to `docs/testing/results/logs/YYYY-MM-DD-<module>-<test-name>.txt` (the
  heartbeat's R-R file too, as `...-rr.csv`). A second run with the same name gets `-2`, `-3`.
- Every program prints one status line per second, so line N of the log is second N of the run.
- Use the test id at the start of the test name (`H4-...`, `C5-...`, `M6-...`, `D2-...`, `S9-run1`).

## Two boards, one laptop

Some tests need two boards at once (the sender and the board under test) but each board needs the
cable for ssh. Start the board you only watch in the background, then move the cable:

```sh
docs/testing/scripts/run-on-board.sh --background decision-making D2-heart-rate
#   move the cable to the sender board, test, move the cable back, then:
docs/testing/scripts/run-on-board.sh --fetch decision-making
```

`--background` keeps the program running when the cable is unplugged and logs on the board;
`--fetch` stops it as Ctrl+C would and copies the log. A second laptop (a team member's) works too.

## The sender board

A small program that sends test values in place of another board: text numbers like the heartbeat
and crying boards (`./main text`), or region bytes like the decision board (`./main byte`). Source:
`submodules/communication/tests/sender/main.c`.

| Channel | Pin | Jumper to | Pretends to be |
| --- | --- | --- | --- |
| 1 | AR1 (UART0 TX) | Bus 11, or Bus 13 | heartbeat board (text), or decision F (byte) |
| 2 | AR3 (UART1 TX) | Bus 12, or Bus 14 | crying board (text), or decision A (byte) |
| | GND | Serial GND | |

Run it on the board, in its folder (`ssh student@10.43.0.1`, then
`cd ~/libpynq-5EWC0-2023-v0.2.6/applications/communication`, `sudo killall main`):

```sh
./main text        # or: ./main byte
```

Or from the laptop, with a log of what it sent: `docs/testing/scripts/run-on-board.sh communication
D2-sender text`, and type the commands in the same window.

Both channels start off. Type one command per line:

| Command | What it does |
| --- | --- |
| `1 60` | channel 1 sends 60 every 100 ms (text: `60.00000` and a newline; byte: the byte 60) |
| `2 150.5` | text mode takes decimals |
| `1 x` | byte mode: a letter sends that character (`x` is the byte 120) |
| `1 off` / `1 on` | stop / start channel 1 again with its last value |
| `1 once 4` | send 4 one single time, then back to what it did before |
| `wait 5` | read no command for 5 s (sending goes on): for command files |
| `q` | quit (Ctrl+C too) |

It prints what it sends once a second. Command files (lines starting with `#` are comments) are in
the same folder and are copied with it: `./main text < d2-heart-rate.txt`. At the end of a file it
keeps sending the last values until Ctrl+C. To run a file in the background and move the cable:
`docs/testing/scripts/run-on-board.sh --background communication D5-sender text "<" d5-falling-bpm.txt`.

## Nothing arrives? The bus sniffer

`submodules/communication/tests/sniffer/` drives no pin. Put it on the receiving board with
`SRC=tests/sniffer tools/to-board.sh communication` (it goes in `applications/communication` and
replaces the sender there; put the sender back afterwards). Then:
`./main` counts edges and time high on every A and AR pin once a second (a line from a sending
board idles high and has edges), `./main adc` prints the voltage on A0 to A5, and `./main uart A0`
prints the bytes arriving on one pin. Stop the module's own program first: both use the pins.

## Check a log

```sh
python3 docs/testing/scripts/check_log.py heartbeat <log> --set-bpm 120
python3 docs/testing/scripts/check_log.py crying    <log> --set-pct 50     (or --quiet)
python3 docs/testing/scripts/check_log.py motor     <log>                  (--sweep for the test sweep)
python3 docs/testing/scripts/check_log.py decision  <log>                  (--csv, --plot, --hr-delay)
python3 docs/testing/scripts/check_log.py crying    <log> --list           (every second, to cut a long log)
```

`--skip S` leaves out the first S seconds (default 10 for heartbeat, 5 for crying) and `--to T`
everything after second T. It prints the numbers for the result sheet and a last line PASS or FAIL
against the pass criterion of the procedure. It does not write anything into the sheets: you copy
the numbers. `python3 docs/testing/scripts/check_log.py --help` lists every option.

## Where results go

| What | Where |
| --- | --- |
| Numbers, yes/no, PASS/FAIL | `docs/testing/results/<n>-<module>.md`, the table the procedure names |
| Logs | `docs/testing/results/logs/` (the script puts them there) |
| Photos, scope captures, videos | `docs/testing/results/photos/`, named `<test id>-<what>.jpg`, e.g. `M1-AR10-r3.jpg` |

Rules for the sheets:

- Write only what you measured or saw. An empty cell means "not done"; write "skipped" if you chose
  to skip it, and why.
- A failed test is a result: write FAIL and what you saw, then go on with the next test that does
  not depend on it.
- Do not change a program or a circuit to make a test pass. Write it down and tell the team: the
  module pages say where a decision is needed.
- Fill in the header (tester, date, board, program and commit) of each sheet.
- Commit and push the sheets, logs and photos at the end of each session (or upload them through
  the GitHub website into the same folders). Remove location data from phone photos first.
