# Multi-Board PYNQ-Z2 Embedded Control System (TU/e 5EWC0)

A four-board **PYNQ-Z2 (Zynq-7000 SoC)** closed-loop embedded system written in C (`libpynq`) for TU/e's *Programming & Engineering Challenge (5EWC0)*.

Four PYNQ-Z2 boards work together over a wired UART backbone to read real-time physiological signals (optical heartbeat pulses and dynamic microphone loudness), estimate stress state, and drive two 12 V PWM cradle-rocking channels until the system reaches rest within 10 minutes.

## Architecture

```
  [Heartbeat Board] ── UART (BPM) ──────┐
                                        ▼
                                 [Decision Board] ── UART (F, A regions) ──▶ [Motor Driver Board] ── 2× 12 V PWM ──▶ Cradle Motors
                                        ▲
  [Crying Board]    ── UART (Loudness) ─┘
```

| Submodule | Hardware / I/O | Firmware Role | Directory |
|---|---|---|---|
| **Heartbeat** | Photodiode/op-amp analog front-end, ADC, LCD | Detects R-R intervals from wrist LED pulses, computes BPM & trend, transmits over UART | [`submodules/heartbeat/`](submodules/heartbeat/README.md) |
| **Crying** | Dynamic mic preamp, precision rectifier, envelope detector | Samples audio loudness (%), computes trend, transmits over UART (`AR1`) | [`submodules/crying/`](submodules/crying/README.md) |
| **Decision Making** | Dual UART RX, UART TX (`AR1`/`AR3`), LCD | Fuses BPM and loudness readings, estimates stress state, selects target rocking frequency & amplitude regions | [`submodules/decision-making/`](submodules/decision-making/README.md) |
| **Motor Driver** | BC550C/BC560C level shifter + TIP132 Darlington high-side 12 V stage | Converts received regions into dual PWM channels (`AR10`/`AR11`) with safety duty cap & fatal-signal shutdown | [`submodules/motor-driver/`](submodules/motor-driver/README.md) |
| **Communication** | Backbone buses 11–14, shared Serial GND | Inter-board framing, bus sniffer, and bench test-vector sender | [`submodules/communication/`](submodules/communication/README.md) |

## Bench Validation

- **First Closed-Loop Hardware Run:** On the bench (`heartbeat → decision → motor → cradle`), the firmware calmed the baby setup (square-wave heartbeat) from **202 BPM (K7) to 75 BPM (K1) in 4 min 27 s** across 12 moves with zero panics.
- **Protection Shield A-Pin Output Fix:** Bench probing showed the protection shields blocked analog-pin outputs (`3.16 V` at the PYNQ header dropped to `0 V` at the screw terminal). UART TX lines for crying and decision making were moved to `AR1` and `AR3`.
- **12 V High-Side Darlington Motor Stage:** An LM324-direct stage collapsed under the cradle load (`8.7 V` unloaded → `91 mV` connected). Replacing it with a two-channel **BC550C/BC560C + TIP132** Darlington high-side follower resolved the drive issue and was verified directly on the setup ([schematic & breadboard](submodules/motor-driver/hardware/darlington/README.md)).
- **Open Bench Items:** Debugging the crying board's `A0` analog bias and handling the baby setup's automatic post-K1 reset cleanly without triggering a panic restart.

## Simulation & Tooling Highlights

- **Host-Side C Unit & Integration Tests:** Pure-C decision, heartbeat, motor-driver, crying, and end-to-end 4-board system tests (`integration/tests/test_system.c`) verified under clean and noisy UART traffic.
- **Bench Test Procedures & Log Checker:** Step-by-step per-module and system test guides (`docs/testing/`), blank result sheets, board runner (`run-on-board.sh`), and automated Python log verification (`check_log.py`).
- **Browser Simulator (C + WebAssembly):** Full 4-board system and LCD simulator compiled to WebAssembly (`sim/web/heartbeat.html`) for offline testing before bench integration.

![Built Darlington high-side motor driver on TU/e submodule board](submodules/motor-driver/hardware/darlington/bench/motor-stage-overview.jpg)

![Darlington high-side motor driver schematic](submodules/motor-driver/hardware/darlington/schematic.png)

## Repository Layout

- `submodules/` — Per-board `firmware/` (C + Makefiles), `hardware/` (schematics, breadboard layouts, bench photos), and `tests/`
- `integration/` — 4-board wiring, integration test suite, and bring-up notes
- `docs/testing/` — Bench test procedures (`0-before-you-start.md`–`5-system.md`), result templates, `check_log.py`, and `run-on-board.sh`
- `docs/how-it-works/` — Technical walkthroughs of each submodule and communication link
- `docs/pynq/` — PYNQ-Z2 board facts, I/O map, setup, and troubleshooting notes
- `docs/bench/` — Bench setup overview photo
- `sim/` — C + WebAssembly full-system & heartbeat simulator
- `tools/` — Board deployment script (`to-board.sh`) and breadboard diagram generators
- `SETUP.md` — Laptop and PYNQ-Z2 environment setup guide

## Building & Running Tests

Host-side unit and integration tests run without a board:

```sh
make test     # Run module and full-system C test suites
make check    # Syntax/compile check all board firmware against libpynq headers (requires libpynq in vendor/)
make websim   # Rebuild the WebAssembly browser simulator (requires emcc)
```

> **Note:** TU/e course handouts, rubrics, and `libpynq` vendor archives are intentionally omitted from this public repository.
