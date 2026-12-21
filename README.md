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

## Hardware & Simulation Highlights

- **12 V High-Side Darlington Motor Stage:** Built and tested a two-channel BC550C/BC560C + TIP132 Darlington high-side stage converting 3.3 V PYNQ PWM outputs to ~12 V motor drive for a grounded `Motor −` load ([schematic & breadboard](submodules/motor-driver/hardware/darlington/README.md)).
- **Host-Side C Unit & Integration Tests:** Pure-C decision, heartbeat, motor-driver, crying, and end-to-end 4-board system tests (`integration/tests/test_system.c`) verified under clean and noisy UART traffic.
- **Browser Simulator (C + WebAssembly):** Full 4-board system and LCD simulator compiled to WebAssembly (`sim/web/heartbeat.html`) for offline testing before bench integration.

![Darlington high-side motor driver schematic](submodules/motor-driver/hardware/darlington/schematic.png)

## Repository Layout

- `submodules/` — Per-board `firmware/` (C + Makefiles), `hardware/` (schematics, breadboard layouts, bench photos), and `tests/`
- `integration/` — 4-board wiring, integration test suite, and bring-up notes
- `sim/` — C + WebAssembly full-system & heartbeat simulator
- `tools/` — Board deployment script (`to-board.sh`) and breadboard diagram generators

## Building & Running Tests

Host-side unit and integration tests run without a board:

```sh
make test     # Run module and full-system C test suites
make check    # Syntax/compile check all board firmware against libpynq headers (requires libpynq in vendor/)
make websim   # Rebuild the WebAssembly browser simulator (requires emcc)
```

> **Note:** TU/e course handouts, rubrics, and `libpynq` vendor archives are intentionally omitted from this public repository.
