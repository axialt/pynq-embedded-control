# 5. Communication: how the four boards talk

This guide explains the wires and the bytes between our four PYNQ boards. It assumes you know
basic C and basic circuits. Sources: `submodules/communication/README.md`,
`integration/README.md`, `docs/pynq/board-facts.md`, the libpynq headers in `vendor/`, and the
UART parts of each board's program. Where something is my reading of the code and not
something the repo states, I say so.

## The big picture

There are four boards: **heartbeat**, **crying**, **decision** and **motor**. Heartbeat and
crying measure the baby. Decision reads both measurements, works out how the cradle should
rock, and tells motor, which drives the cradle.

The course rule is that boards talk only through the shared **backbone** (a set of numbered
lines that run past all four slots), never with a wire straight from board to board. We use
four of its lines, Bus 11 to 14, one per message type. Each line has exactly one sender and one
receiver.

    heartbeat --(Bus 11, text)--> decision --(Bus 13, 1 byte)--> motor
    crying    --(Bus 12, text)--> decision --(Bus 14, 1 byte)--> motor

### Who sends what to whom

| Message | Sender: UART, pin | Bus line | Receiver: UART, pin | Format | How often |
| --- | --- | --- | --- | --- | --- |
| Heart rate (BPM) | heartbeat: UART0 TX, `AR1` | 11 | decision: UART0 RX, `A0` | text, e.g. `"72.50000\n"` | every 100 ms, only when a BPM is known |
| Crying loudness | crying: UART1 TX, `AR1` | 12 | decision: UART1 RX, `A2` | text, e.g. `"87.50000\n"` | 20 per second |
| F region (frequency) | decision: UART0 TX, `AR1` | 13 | motor: UART0 RX, `A0` | one raw byte, 1 to 5 | every 100 ms |
| A region (amplitude) | decision: UART1 TX, `AR3` | 14 | motor: UART1 RX, `A2` | one raw byte, 1 to 5 | every 100 ms |

(From the communication README and the `#define`s or tables at the top of each program:
heartbeat `main.c:44-47`, crying `main.c:38-40`, decision `decision_making.c:10-13`, motor
`main.c:33-35`.)

Notes on reading the table:

- A "UART" is one of the two serial-port blocks inside the PYNQ's FPGA. Each can send and receive at
  the same time. The decision board uses UART0 to receive BPM **and** send the F region, and UART1 to
  receive crying **and** send the A region.
- `A0` to `A5` are the analog-style pins of the board's Arduino connector; `AR0` to `AR13` are
  the digital ones. Which pin a UART uses is set in software (the "switchbox", below).
- Before the receiving UART can see a pin, the program calls `switchbox_set_pin(pin, SWB_UART0_RX)`
  or similar. The switchbox is the FPGA's programmable crossbar: it connects a physical
  pin to an internal block (UART, PWM, ...). Without that call the pin is not connected to the UART.

## What UART is, in plain words

UART is the simplest way to send bytes along one wire. There is no clock wire: sender and receiver
agree beforehand how fast the bits go (the **baud rate**), and the receiver counts time itself.

The wire rests at 3.3 V ("high", the idle state). One byte is sent as ten bits in a row:

| Bit | What |
| --- | --- |
| 1 | **start bit**: the line goes low for one bit time, "a byte is coming" |
| 2 to 9 | the **8 data bits**, least significant bit first |
| 10 | **stop bit**: the line goes high again |

This is called "8N1": 8 data bits, No parity (no extra check bit), 1 stop bit. Our UARTs are
fixed at **9600 baud**, meaning 9600 bits per second, built into the FPGA design the course gives
us and not changeable from software (`docs/pynq/board-facts.md`).

    one bit  = 1 / 9600 s = 104 us
    one byte = 10 bits    = 1.04 ms     (about 960 bytes per second at most)

Examples of the arithmetic: the 9-byte text `"72.50000\n"` takes about 9.4 ms; the
10-byte `"123.45000\n"` about 10.4 ms; a one-byte region about 1 ms. A message every 100 ms
means the wire is busy only about 10 % of the time.

For the raw byte `0x03` (binary `00000011`), the line looks like this, one character per bit time:

    idle  start  d0 d1 d2 d3 d4 d5 d6 d7  stop  idle
     1      0     1  1  0  0  0  0  0  0    1     1

(The bits go out starting from the lowest one, so `00000011` appears backwards.)

**There is no checksum and no acknowledgement.** The receiver cannot know whether a byte
arrived damaged, or whether a byte was lost. Everything below about "broken or missing messages"
follows from that. The protocol's only protection is what each receiver does with what it gets.

Each UART also has a small queue (a **FIFO**) of **16 bytes** for receiving and 16 for sending
(`docs/pynq/the-pynq-explained.md`). The hardware puts arriving bytes into it, and the program takes
them out. If the program is slow and the queue fills up, new bytes are lost.

## The libpynq calls used for the links

| Call | What it does |
| --- | --- |
| `switchbox_set_pin(pin, function)` | Connects a physical pin to a UART's TX or RX (`SWB_UART0_TX`, `SWB_UART0_RX`, `SWB_UART1_TX`, `SWB_UART1_RX`). |
| `uart_init(u)` | Starts UART `u` (`UART0` or `UART1`). |
| `uart_reset_fifos(u)` | Empties both 16-byte queues. |
| `uart_has_space(u)` | True if the send queue is not full (the status register's "TX FIFO full" bit is 0). |
| `uart_send(u, byte)` | Puts one byte in the send queue. The hardware sends it. Per the header it waits for space, so check `uart_has_space` first if you cannot afford to wait. |
| `uart_has_data(u)` | True if the receive queue holds at least one byte. |
| `uart_recv(u)` | Takes the oldest byte out. Per the header it waits until there is one, so check `uart_has_data` first. |
| `uart_destroy(u)` | Releases the UART at the end of the program. |

The data is passed as `uint8_t`: an unsigned integer exactly 8 bits wide, i.e. a byte from 0 to 255.
A cast like `(uint8_t)msg[i]` converts a `char` (the type of a character in a string)
to it. These programs use no bit shifts or masks (`<<`, `>>`, `&`) for the links; the bytes are
sent whole.

## The exact bytes of each message

### Text messages: heartbeat and crying

Format: the number, a point, exactly 5 decimals, then a newline (`\n`). The newline marks the end of the message.
In C the format string `"%.5f\n"` means: print a floating-point number (`%f`) with exactly 5 digits after the
point (`.5`), then a newline.

Example: a heart rate of 72.5 BPM goes out as `"72.50000\n"`, nine bytes, each the ASCII
code of one character:

| Char | `7` | `2` | `.` | `5` | `0` | `0` | `0` | `0` | `\n` |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Hex | 37 | 32 | 2E | 35 | 30 | 30 | 30 | 30 | 0A |

ASCII is the table that gives each character a number; the digit `'0'` is 48 (0x30), so `'7'` is 55
(0x37). The numbers 0 to 9 as raw bytes are not digit characters at all.

How each board writes it:

- **Heartbeat** (`main.c:244-246`): `snprintf(msg, sizeof msg, "%.5f\n", bpm);`. `snprintf` writes
  formatted text into the array `msg`, never more than `sizeof msg` (24) bytes. Then `send_text(msg)` sends it
  byte by byte. It is sent only when `bpm > 0`, that is, when the board has a BPM at all.
  Longest message: `"123.45000\n"` is 10 bytes.
- **Crying** (`volume_link.c:5-16`): `vl_format` limits the percentage to 10 to 100 and then does the formatting
  with whole numbers only. It multiplies by 100000, rounds (`+ 0.5`), and then splits with
  `/ 100000` (the whole part) and `% 100000` (the remainder, the 5 decimals), printing with
  `"%u.%05u\n"`. `%u` prints an unsigned number; `%05u` pads with zeros to 5 digits.
  The reason (comment in the code): the output never depends on the locale (a computer setting
  that can turn the decimal point into a comma). 87.5 gives `"87.50000\n"`. The longest is
  `"100.00000\n"`, 10 bytes (`VL_MAX_MSG`).

Both senders send byte by byte with a safety limit (`send_text`, `send_bytes`): if the send queue stays full
for more than 5 ms, they give up and count a "dropped" message. That can leave a **half message** on
the wire.

### Region bytes: decision to motor

One **raw** byte per channel, the number itself: region 3 is the single byte `0x03`, not the character `'3'`
(which would be `0x33`). The decision board does this in `decision_making.c:334-341`:

```c
if (uart_has_space(UART0)) {
    uart_send(UART0, (uint8_t)state.region_F);
}
```

`state.region_F` is a field of the struct `state`, accessed with `.`. (`state` is a struct variable; a
pointer to a struct would use `->` instead.) The cast converts the `int` region (1 to 5) to one byte.
No newline, no framing: each byte on its own is a complete message. If the send queue has no space
the byte is silently skipped; nothing counts it.

The motor board accepts the raw values 1 to 5 and also the ASCII characters `'1'` to `'5'` (so you can type
into a terminal to test). Anything else it rejects (`drive.c:15-23`).

### Side by side

| | Text (BPM, loudness) | Region |
| --- | --- | --- |
| Example | `"72.50000\n"` | `0x03` |
| Bytes | 37 32 2E 35 30 30 30 30 0A | 03 |
| Length | 9 or 10 bytes | 1 byte |
| End marker | `\n` | none needed |
| Time on the wire | about 10 ms | about 1 ms |

## How each receiver deals with broken or missing messages

### Decision board, text inputs (`decide.c`, `input_byte`)

The decision board has one small helper, `struct input`, per text input (BPM and crying). Each byte goes
through `input_byte` (`decide.c:569`):

- Characters `0`-`9`, `.` and `-` are collected into a buffer `text` (15 characters at most).
- Any other character, normally the `\n`, ends the number. The buffer is converted with `atof`
  (text to number) and checked.
- A number outside the accepted range is dropped. The range is 60 to 240 for the BPM and 10 to 100 for
  crying (`decide.c:12-15`), **with a 10 % margin of the range on each side**: a value just outside is
  clamped to the edge, because a real sensor at rest can read 59.8 (code comment). For BPM that means 42 to 258 is
  accepted (then clamped to 60..240); for crying 1 to 109 (clamped to 10..100). Only values beyond that are dropped.
- Valid values go into a list. Once a second the decision logic takes the **median** (the middle value
  after sorting) of the second's readings (`input_average`, `decide.c:609`). A median, unlike an average,
  hardly moves when one reading is wrong. The comment says one garbled number once looked like a panic when
  the mean was used.
- If no valid reading arrived in that second, the result is `NO_READING`, and a counter of consecutive
  missing seconds goes up (`decide.c:44-52`). After 3 (`MAX_INVALID`): for the heart rate the decision
  goes to an ERROR state "HEART RATE FAULT" and leaves it by itself when readings return
  (`decide.c:394-404`); for crying it only shows "WARNING crying fault" (`decision_making.c:140`).
  The crying value is not what steers the decision (comment at `decide.c:54`).

What this means in practice (my reading of the code, not a test result):

| What goes wrong | Effect |
| --- | --- |
| One byte lost in the digits, e.g. `"72.5000\n"` | Still read as 72.5: the digits after the point are not counted. |
| One digit changed into another digit | A wrong but plausible value is accepted. Only the median protects. |
| A byte changed into a non-digit, e.g. `"72.5x000\n"` | `x` ends the number: 72.5 is accepted, then the tail `000` is read as 0 and dropped as out of range. |
| The `\n` lost, then the next message follows | The digits of two messages run together (`"72.5000073.00000"` is 16 characters); the buffer holds 15, restarts, and that value is lost. |
| A message cut short by the sender, then a full one: `"72.5"` + `"72.50000\n"` | `atof` stops at the second point, so the result would be 72.572, a small error. |
| Whole messages missing | The median uses the rest; with none for 3 seconds, the fault above. |

The crying program also contains a stricter parser, `vl_rx_byte` in `volume_link.c` (exactly 5
decimals, 8 or 9 characters, in range, counts bad lines). The communication README
says it is stricter, and the decision board does not use it: it uses its own `input_byte`. (I searched
the decision board's sources, not the integration tests.)

**Reading fast enough.** The receive queue holds only 16 bytes, and the crying board sends about
20 bytes every 100 ms. The decision board's main loop sleeps 100 ms and then draws its screen, so
emptying the queues once per loop would lose the end of some crying messages. That was how the
program first worked; it was found while writing this guide (7 December 2026) and changed. Now a
separate thread (`reader` in `decision_making.c`) empties both receive queues every 1 ms, which is
far faster than bytes can arrive (about one per ms at most). The motor board gets only 2 bytes per
100 ms per line, so it is not at risk.

### Motor board, region bytes (`drive.c:15-38`)

Described in guide 4 and summarised here:

- A byte that is not 1 to 5 (or `'1'` to `'5'`) is rejected and counted.
- A new region needs the **same new value twice in a row**. One flipped byte never moves the cradle.
- No valid byte for 1 second: the last regions stay in force, the LCD says LINK LOST, HOLDING. The cradle
  keeps rocking.
- A damaged byte that happens to turn into another valid number (say `0x03` into `0x02`) is accepted as a
  candidate, but it moves the cradle only if the same wrong value arrives twice in a row. A damaged byte that
  becomes something else (say `0x07`) is rejected.

### Heartbeat and crying

These two only send. They receive nothing.

## Shared ground

A voltage is always measured against something. The receiver decides high or low by comparing the wire's voltage
with **its own** ground. If two boards have no common ground, the receiver's ground floats relative to the sender's, and the
bytes mean nothing.

So **every board gets a jumper from its GND to Serial GND**, and the four boards share one ground through the
backbone. The motor board's 12 V supply is also joined to the PYNQ's GND (guide 4).
Jumper table from the communication README:

| Board | Jumpers |
| --- | --- |
| heartbeat | `AR1` to Bus 11; GND to Serial GND |
| crying | `AR1` to Bus 12; GND to Serial GND |
| decision | Bus 11 to `A0`; Bus 12 to `A2`; `AR1` to Bus 13; `AR3` to Bus 14; GND to Serial GND |
| motor | Bus 13 to `A0`; Bus 14 to `A2`; GND to Serial GND |

Voltage levels: a "high" on a line measures about 2.4 V at a screw terminal, not 3.3 V (team 32's
measurement); the receivers read high from 2.0 V (communication README).

## The A-pin output question

The course says the shield on the board makes `A0` to `A5` input only. Shield revisions can differ, so the
outputs first stayed on `A1` (crying) and `A1`, `A3` (decision) until a board showed a fault.

On 17 December one did: the decision board's `A1` and `A3` read 3.16 V on the PYNQ side and 0 V at the
screw terminal. So every output now goes on an `AR` pin: crying sends on `AR1`, decision on `AR1` (F) and
`AR3` (A). The `A` pins are only used as inputs.

## Things not checked yet

- On 17 December Bus 11, 13 and 14 carried real data in a full run (heartbeat, decision, motor). Bus 12
  (crying) has not carried data yet.
- Bus 11 to 14 must be open to GND and continuous from slot to slot. On team 32's backbone one Bus line was tied to
  ground. Check with a multimeter, power off. If one is grounded, take Bus 15 or 16 and change the table.

| Question | File |
| --- | --- |
| Wiring table and jumpers | `submodules/communication/README.md` |
| Order of the first session on the boards | `integration/README.md` |
| UART hardware facts (9600 8N1, FIFO) | `docs/pynq/board-facts.md`, `docs/pynq/the-pynq-explained.md` |
| Text parser | `submodules/decision-making/firmware/decide.c` (`input_byte`) |
