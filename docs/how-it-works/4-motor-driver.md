# 4. The motor driver: from a byte to a rocking cradle

This guide explains the motor board of our Rock Your Baby system: the circuit, the program and
the checks we have not done yet. It assumes you know basic C and basic circuits. Everything
below comes from `submodules/motor-driver/` (README, hardware, firmware, tests) and the
libpynq headers in `vendor/`. Where I could not confirm something from the repo, the text says so.

Status (17 December): the program runs on a board and the stage is built and works with the baby
setup (the Darlington high-side follower, `hardware/darlington/README.md`). The first stage
(an LM324 comparator and an IRF540 switching Motor −) is not used: it gave clean pulses on Motor −,
but the setup reads the PWM on Motor + against GND and its gauges stayed at 0 %. The test steps in
`docs/testing/3-motor-driver.md` (M1 to M7) are not run yet.

## What it does

The decision board decides how the cradle should rock. It sends the motor board two numbers
from 1 to 5: one for the rocking frequency (F) and one for the rocking amplitude (A). The motor
board turns each number into a fast on/off signal at 12 V (a PWM signal, explained below)
and the cradle reads that signal to decide how to rock. The LCD on the motor board shows
what was commanded and what is being applied.

| | Frequency (F) | Amplitude (A) |
| --- | --- | --- |
| Region byte arrives on | UART0 RX, pin `IO_A0` | UART1 RX, pin `IO_A2` |
| PWM leaves on | PWM0, pin `IO_AR10` | PWM1, pin `IO_AR11` |

(Source: `firmware/main.c:9-12` and `:33-38`. How the bytes travel is in guide 5.)

## The circuit, part by part

The PYNQ pin gives 3.3 V at best, with very little current. The cradle needs 12 V and at least
0.8 A (`docs/specs/system-requirements.md`), and the baby setup reads the PWM on Motor + against
GND. So each channel has a small stage between the two: a **high-side follower** that puts the
supply on Motor + while the PWM pin is high. Motor − goes to GND. The parts and values are in
`hardware/darlington/README.md`; the other proposals (`high-side/`, not built; `lm324-direct/`,
does not work with the setup) are compared in `hardware/README.md` and are not repeated here.

Signal path for one channel:

    AR10 (3.3 V PWM) -> R1 -> Q1 BC550C -> R3 -> Q2 BC560C -> Q3 TIP132 (emitter follower) -> Motor +

### Q1: the 3.3 V pin turns a transistor on (R1, R2)

R1 (4.7 kohm) feeds the PWM pin into the base of Q1, a **BC550C** NPN transistor. When the pin is
high, a little current flows into the base and Q1 turns on and pulls its collector down towards
GND. R2 (47 kohm) from the base to GND is the pull-down: when the PYNQ boots, its pins are not
driven ("floating") and could pick up noise. With R2 the base rests at 0 V, Q1 stays off and the
motor stays off. When the pin is high the base current is about (2.4 V - 0.7 V) / 4.7 kohm = 0.36 mA
(the 0.7 V is general knowledge, not from the repo; 2.4 V is team 32's measurement of a pin high).

### Q2: the level shifter to the supply (R3, R4)

Q1's collector goes through R3 (4.7 kohm) to the base of Q2, a **BC560C** PNP transistor whose
emitter is on the supply. R4 (10 kohm) from Q2's base to the supply keeps Q2 off when Q1 is off.
When Q1 conducts, it pulls Q2's base down, Q2 turns on and its collector rises to almost the
supply. Q2 is what lets a 3.3 V signal control something at 13.5 V.

### Q3: the TIP132 as an emitter follower (R5, R6)

A **TIP132** is a power Darlington (two transistors in one case, so a very high current gain).
Its collector is on the supply and its emitter is Motor +. As a follower its emitter copies its
base minus about 1.4 V (two junctions). With 13.5 V on the supply and the base lifted to almost
the supply by Q2, Motor + sits at about 12 V, the amplitude the setup wants. With 12 V on the
supply it would be about 10.6 V. This is why the draft uses 13.5 V.

R5 (2.2 kohm) pulls Q3's base to GND when Q2 is off, and R6 (1.2 kohm) pulls Motor + to GND, so
with the pin low or floating Motor + is 0 V and the motor is off. The stage does not invert: 80 %
from the PYNQ is 80 % at the setup, and the firmware is unchanged.

In simulation (README figure, not measured by us) Q3 dissipates about 1.1 W at 0.8 A, so it gets
warm: touch it briefly in the tests. Nothing needs a heatsink at the test duty (never above 85 %).

### Why no flyback diode and no gate resistor

The old stage had a 1N4007 across the motor and a 100 ohm gate resistor because a MOSFET opening
could make Motor − spike far above the supply. The follower has no switch on the low side: Motor −
is GND, and the README draft does not use a diode. If the real cradle's motor is an inductive
winding, ask a TA whether one is needed; the repo does not say.

### The ground rule

The bench supply goes to Power 1 +/-, and **Power 1 − is joined to the backbone GND** and to the
PYNQ's GND. The 3.3 V signal and the Motor + voltage are both measured against GND, so without a
shared ground nothing works. Motor − goes to the same GND.

## PWM and duty cycle in plain words

PWM stands for pulse-width modulation. The signal is either fully on or fully off, and it
repeats over and over. The **period** is the time of one repeat. Ours is 1 ms (1 kHz).
The **duty cycle** is the part of each period that the signal is on, as a percentage.

    duty 20 %:   ######..................   (on 0.2 ms, off 0.8 ms, repeat)
    duty 60 %:   ############.........

Nothing is "analog" about it: the information is only in the on-time. The cradle measures the
duty cycle of each signal and treats it as a number in a band (a "region"). The table is from
`docs/specs/system-requirements.md`:

| Region | 1 | 2 | 3 | 4 | 5 |
| --- | --- | --- | --- | --- | --- |
| Duty band the cradle accepts | 0-10 % | 10-30 % | 30-50 % | 50-70 % | 70-90 % |
| Duty we send (middle of band) | 5 % | 20 % | 40 % | 60 % | 80 % |
| Rocking frequency (F) | 0.20 Hz | 0.35 Hz | 0.50 Hz | 0.65 Hz | 0.70 Hz |
| Rocking amplitude (A) | 20 % | 40 % | 60 % | 80 % | 100 % |

We send the middle of each band so a small error in the duty (the slow edges, a
measuring tolerance) does not push it into the neighbouring region. The course also says
the duty must never exceed 90 % (a red emergency light turns on at the cradle), so
the software stops at 85 % (`drive.h:19`). The highest value we ever send is 80 %.

## The program, from start-up to a duty cycle

Files: `main.c` (hardware and the main loop), `drive.c`/`drive.h` (pure logic, no libpynq,
so it can be tested on a laptop), `ui.c`/`ui.h` (the LCD).

### Constants that are worth reading slowly

`drive.h:18-20`:

```c
#define DRIVE_PERIOD    100000     /* 1 kHz: period in 10 ns ticks of the 100 MHz PWM clock */
#define DRIVE_LIMIT_PCT 85.0
#define DRIVE_QUIET_MS  1000.0
```

A `#define` is a text replacement done before compiling: wherever `DRIVE_PERIOD` appears, the
compiler sees `100000`. The PYNQ's PWM block counts clock ticks, and the clock is 100 MHz, so
one tick is 10 ns (the comment above; `docs/pynq/board-facts.md` also says the clock is 100 MHz).
100000 ticks x 10 ns = 1 ms = 1 kHz. This is the only "magic number" in the PWM code and
that is its meaning. I did not confirm the unit in the libpynq header, whose comments
only say "period" and "duty": the unit is from the repo's own comments, so scope it.

### 1. The wiring tables

`main.c:33-38`:

```c
static const int RX_PIN[2]   = {IO_A0, IO_A2};
static const int RX_FUNC[2]  = {SWB_UART0_RX, SWB_UART1_RX};
static const int RX_UART[2]  = {UART0, UART1};
static const int PWM_PIN[2]  = {IO_AR10, IO_AR11};
static const int PWM_FUNC[2] = {SWB_PWM0, SWB_PWM1};
static const int PWM_CH[2]   = {0, 1};
```

- `const` means "this value never changes": the compiler refuses code that tries.
- `static` on a global means "visible only in this file".
- The arrays are indexed by channel: `[0]` is F, `[1]` is A. Everything later is a loop
  over `i = 0, 1`, so F and A share one code path.

### 2. Start-up

`main.c:107-117`:

```c
pynq_init();
switches_init();
test = get_switch_state(0);
for (i = 0; i < 2; i++) {
    pwm_init(PWM_CH[i], DRIVE_PERIOD);
    switchbox_set_pin(PWM_PIN[i], PWM_FUNC[i]);
    switchbox_set_pin(RX_PIN[i], RX_FUNC[i]);
    uart_init(RX_UART[i]);
    uart_reset_fifos(RX_UART[i]);
    ch_init(&ch[i]);
}
```

What each libpynq call does on the board:

| Call | What it does |
| --- | --- |
| `pynq_init()` | Maps the FPGA's hardware blocks into the program's memory so it can use them. |
| `switches_init()`, `get_switch_state(0)` | Prepares the slide switches and reads SW0 (1 = up). SW0 up means test sweep. |
| `pwm_init(ch, period)` | Starts PWM channel `ch` with that period. The duty is set to 0 first (libpynq's `pwm.c`), so the output starts off. |
| `switchbox_set_pin(pin, function)` | The chip has a "switchbox": a programmable crossbar that decides which internal block (a UART, a PWM, ...) is connected to which physical pin. This call wires `IO_AR10` to PWM0, and so on. A pin has no function until this is called. |
| `uart_init(u)` | Opens UART block `u` (UART0 or UART1). The speed (9600 baud) cannot be set here: it is built into the FPGA design (`docs/pynq/board-facts.md`). |
| `uart_reset_fifos(u)` | Empties the send and receive queues (FIFOs: first in, first out buffers), so old junk is not read. |

Note the order: the PWM is created with duty 0 **before** the pin is connected to it
(comment on line 111), so the motor never gets a surprise pulse.

`ch_init(&ch[i])` takes the **address** of element `i` (`&` = "address of"). Inside, the
function receives a pointer, `struct channel *c`, and uses `c->region` as shorthand for
`(*c).region`: "the `region` field of the struct that `c` points to". Passing the address
is how a C function changes the caller's variable.

A **struct** (`drive.h:22-27`) bundles related variables under one name. `struct channel`
holds: `region` (0 until the first command, then 1 to 5), `pending` and `pending_n` (a
new value waiting for confirmation, and how many times it was seen), `last_ms` (when the last
valid byte came), and two counters `bytes` and `rejected`. There is one per channel: `struct channel ch[2];`.

### 3. The safety nets

`main.c:45-60`:

```c
static volatile sig_atomic_t stop = 0;
static void on_signal(int sig) { (void)sig; stop = 1; }

static void on_fatal(int sig) {
    pwm_set_duty_cycle(0, 0);
    pwm_set_duty_cycle(1, 0);
    signal(sig, SIG_DFL);
    raise(sig);
}
```

(Shortened to fit; the real code spreads these over several lines.)

- A **signal** is a message from the operating system, for example Ctrl+C (SIGINT). `signal(SIGINT,
  on_signal)` (lines 102-105) registers a function to run when it arrives. The handler only
  sets `stop = 1`, and the main loop `while (!stop)` ends and shuts down cleanly.
- `volatile` tells the compiler "this variable can change behind your back, always re-read it".
  Without it the compiler may assume `stop` never changes inside the loop and optimise the check away.
  `sig_atomic_t` is an integer type that is safe to write from a signal handler.
- `(void)sig;` just tells the compiler we know the argument is unused.
- `on_fatal` handles crashes (SIGSEGV etc., registered at lines 119-122). **Why it matters:**
  a PWM block keeps running after the program dies. A crash would leave the motor driven at
  whatever duty it had. So the handler writes duty 0 first, then restores the default behaviour
  (`SIG_DFL`) and re-raises the signal so the program still dies normally. It is registered
  only after `pwm_init` because the handler uses the PWM registers.
- What cannot be caught: a hang inside libpynq. Then the 12 V switch is the emergency stop (comment, lines 52-54).

### 4. The main loop

`main.c:138-146` (the heart of the program):

```c
while (!stop) {
    double now = now_ms();
    ...
    for (i = 0; i < 2; i++) {
        while (uart_has_data(RX_UART[i])) ch_byte(&ch[i], uart_recv(RX_UART[i]), now);
        if (test) ch[i].region = sweep_region(now - t0, i * 4);
        duty[i] = region_duty(ch[i].region);
        pwm_set_duty_cycle(PWM_CH[i], duty_ticks(duty[i]));
    }
```

Every 5 ms (`sleep_msec(LOOP_MS)`, line 172; `LOOP_MS` is 5), for each channel:

1. `uart_has_data` is true when the receive queue holds at least one byte. `uart_recv` takes one
   (it would wait forever if empty, that is why `has_data` is checked first). Each byte goes
   to `ch_byte`. The `while` drains everything that arrived.
2. In test mode, the region is overwritten by `sweep_region`.
3. `region_duty` turns the region into a percentage.
4. `duty_ticks` turns the percentage into ticks, and `pwm_set_duty_cycle` writes it. It is
   called every pass, not only on change: harmless, and it keeps the output right.

`now_ms()` (lines 62-66) reads the monotonic clock (`CLOCK_MONOTONIC`: a clock that only
counts up, not affected by date changes) into a `struct timespec` of seconds and
nanoseconds and combines them to milliseconds as a `double`: `ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6`.
(`1e6` is 1,000,000 written as a double.)

### 5. Region to duty ticks

`drive.c:3` and `:42-51`:

```c
static const double DUTY[6] = {0, 5, 20, 40, 60, 80};

double region_duty(int region) {
    double d = (region >= 1 && region <= 5) ? DUTY[region] : 0;
    return d > DRIVE_LIMIT_PCT ? DRIVE_LIMIT_PCT : d;
}
uint32_t duty_ticks(double pct) {
    if (pct < 0) pct = 0;
    if (pct > DRIVE_LIMIT_PCT) pct = DRIVE_LIMIT_PCT;
    return (uint32_t)(pct / 100.0 * DRIVE_PERIOD + 0.5);
}
```

- The table has 6 entries so `DUTY[region]` works directly with region 1 to 5; entry 0 is "no
  command" = 0 %.
- `cond ? a : b` is the **ternary operator**, a one-line if/else that gives a value:
  "if region is 1 to 5, take `DUTY[region]`, otherwise 0".
- Region 0 and out-of-range values both give 0, so the motor is off.
- The duty is clamped twice (in `region_duty` and `duty_ticks`) to 85 %.
- `uint32_t` is an unsigned integer that is exactly 32 bits wide, which is what the PWM register
  holds. `(uint32_t)(...)` is a **cast**: it converts the double result to that type by
  cutting off the decimals. Adding `+ 0.5` first turns that cut into rounding.
- Example: region 3 = 40 % gives 40 / 100.0 x 100000 = 40000 ticks, i.e. on for 400 us of every 1000 us.

## The "same byte twice" rule

`drive.c:15-38` is the receiver for one byte:

```c
if (b >= 1 && b <= 5) r = b;
else if (b >= '1' && b <= '5') r = b - '0';
else { c->rejected++; return 0; }
c->last_ms = now_ms;
if (r == c->region) { c->pending_n = 0; return 0; }
if (r == c->pending) c->pending_n++;
else { c->pending = r; c->pending_n = 1; }
if (c->pending_n < 2) return 0;
c->region = r;
```

(Some lines omitted.) What it means:

- The link has no checksum (see guide 5), so any byte can be corrupted on the wire. If
  one bad byte moved the cradle, the baby would be jolted by noise. So a **new** region
  is accepted only after the **same new value arrives twice in a row**.
- Valid bytes are the raw values 1 to 5, or the ASCII characters `'1'` to `'5'` (codes 49 to
  53). `b - '0'` converts the ASCII character to its number, since `'0'` is 48. ASCII is
  accepted so you can test by typing in a terminal. The decision board sends raw bytes.
- Anything else is **rejected**: counted in `rejected` and otherwise ignored.
- A valid byte equal to the current region cancels any waiting change (`pending_n = 0`).

Examples, with the current region 5 and one byte every 100 ms (these match
`tests/test_drive.c`):

| Bytes arriving | Result |
| --- | --- |
| 3 | nothing yet: 3 is pending, count 1 |
| 3, 3 | region becomes 3 |
| 3, 5, 3 | stays 5: the 5 cancelled the first 3 |
| 4, (garbage), 4 | region becomes 4: a rejected byte does not reset the count (by my reading of the code: it returns before the counters are touched) |

Costs: a real change takes two bytes, so about 100-200 ms; and at power-up the very first
region also needs two equal bytes (the duty is 0 until then). The decision board starts with
region 5 for both channels (`decide.c:288`, the start of the whole game is the "panic" state), so a fresh start brings the cradle to 80 % duty after the first two bytes.

## When the link goes quiet

`ch_quiet` (`drive.c:40`): `now_ms - last_ms > DRIVE_QUIET_MS` (1000 ms). `last_ms` is
updated only by valid bytes. The decision board sends every 100 ms, so ten missed bytes in a
row trigger it.

What happens: **nothing changes for the cradle.** The regions and duties are kept, and the
cradle keeps rocking, the way the last command said (`drive.h:9-12`, the README: "the baby
keeps rocking"). Only the LCD status changes. In `main.c:148-151`:

```c
if (test) status = "TEST SWEEP";
else if (ch[0].region == 0 && ch[1].region == 0) status = "NO LINK YET";
else if (ch_quiet(&ch[0], now) || ch_quiet(&ch[1], now)) status = "LINK LOST, HOLDING";
else status = "LINK OK";
```

This is a design choice, not a law: if the decision board dies while commanding 80 %, the
motor stays at 80 % until someone stops it. Stopping instead would be a different choice (see
"things not checked"). Note that "quiet" is true for a channel that has never received a valid
byte (its `last_ms` starts at -1e9). So if only one channel ever got data, the status already
says LINK LOST, HOLDING.

## Test sweep (SW0 up)

`drive.c:57-60`:

```c
int step = ((int)(now_ms / 3000.0) + phase) % 8;    /* 1 2 3 4 5 4 3 2 */
return step < 5 ? step + 1 : 9 - step;
```

Every 3 s (3000 ms) the step number goes up by one. `% 8` (the **remainder** after dividing
by 8) wraps it into 0 to 7. Steps 0-4 map to regions 1-5 (`step + 1`) and steps 5-7 map
to 4, 3, 2 (`9 - step`), giving the pattern 1 2 3 4 5 4 3 2, repeated. Channel A is started with
`phase = i * 4`, half a cycle later than F (4 of 8 steps). This produces a moving duty cycle for the scope without
a decision board (rubric "dynamic PWM generation on the oscilloscope", `hardware/README.md`).

## The LCD

`ui.c` draws the screen; `main.c` refreshes it every 250 ms (`DISPLAY_MS`) and only if the font
file was found (`find_font`, `main.c:69-85`, searches a few folders; libpynq would end the
program on a missing font, so the program looks first and runs without display if it is missing).
`--no-display` skips it on purpose.

For each channel the screen shows (`ui.c:35-61`, `ui.h`):

| What | Example |
| --- | --- |
| Name | `FREQUENCY (F)` or `AMPLITUDE (A)` |
| The command, large | `F3`, or `--` before any command |
| What it means | `0.50 Hz` for F (`region_freq_hz`), `60 %` for A (`region_amp_pct`) |
| Duty applied | `duty 40.0%` |
| A bar | filled in proportion to the duty, with a red tick at 90 % |

At the top is the status line (green for LINK OK, cyan for TEST SWEEP, yellow otherwise).
The bottom line shows the byte counters and bad bytes.

Small things in `ui.c` that look odd:

- `text()` formats with `"%-*.*s"`: `%s` prints a string, `-` pads on the right, and each `*`
  takes a number from the argument list (here `width`, twice: minimum width and maximum
  width). So the text is cut or padded to exactly `width` characters. The padding paints
  spaces over the old text, and the function redraws only when the text changed (it compares with
  `ui->shown[line]`), so the screen does not flicker.
- `uint16_t color` and the `(uint16_t)x` casts: the drawing functions want 16-bit values.
- `col = r ? RGB_GREEN : RGB_YELLOW` is the ternary again: green if there is a region.
- The bar width: `w = (int)((BAR_X1 - BAR_X0) * duty / 100.0 + 0.5)`, with the bar spanning
  pixels 8 to 231 (223 pixels). 80 % gives 178 pixels. The red tick sits at 90 % of the
  width: `x90 = BAR_X0 + (BAR_X1 - BAR_X0) * 90 / 100`.
- `u->bytes[0] % 100000`: the counters are shown modulo 100000 (the remainder after dividing),
  so they wrap to 0 and the text always fits the line.
- `ud.bytes` is `unsigned long`, printed with `%lu` (`l` = long, `u` = unsigned).

The log line printed once a second to the terminal (`main.c:166`) uses `"%-18s F%d %4.1f%%
..."`: `%-18s` is a left-aligned string in 18 characters, `%4.1f` is a decimal number with 1 digit after
the point in a field of at least 4 characters, and `%%` prints one literal percent sign.

## Shutting down

When `stop` becomes 1, `main.c:176-183` sets both duties to 0, closes the UARTs and display and
releases the hardware. It prints `stopped, both duties 0`. (The code does not call `pwm_destroy`;
duty 0 is what turns the output off.)

## Tests

`tests/test_drive.c` tests `drive.c` on the laptop (it needs no board, because
`drive.c` has no libpynq calls). `make test` at the top of the repo runs it. The checks cover:

- the duty table: region 0 gives 0, region 1/3/5 give 5/40/80 %, 80 % is 80000 ticks, anything
  above the limit (150 %) is held at 85000 ticks, a negative duty is 0;
- every region's duty lies inside its band with a margin of at least 4 %;
- one byte is not enough, two equal bytes set the region, a single stray byte does not move it;
- garbage bytes (`0x00 0x07 0xFF` newline space `x`) are rejected and counted, ASCII digits work;
- after 1.5 s without bytes the link counts as quiet and the region is kept;
- the test sweep stays in 1..5, steps by at most one and visits all five.

What these tests **cannot** show: that the pins, the UARTs or the PWM unit behave as assumed
(including the 10 ns tick), and anything about the circuit. Those need the board.

## Things not checked yet

From the motor README, `hardware/README.md` and `GAPS.md` (items 3, 4, B):

1. **The setup's Motor - and GND.** The stage wants Motor - on GND. With the setup off, measure
   ohms between Motor F - and the backbone GND (a short or open are both fine), and with the setup
   on, DC volts: about 0 V. If it is at several volts, ask before connecting the stage (test M2).
2. The stage is built and was checked with the setup on 17 December (README), but the full test
   M3 to M5 is not run yet: on a 12 ohm, 15 W load, scope on Motor F + against GND: 0 to about
   12 V at 1 kHz, never above 90 %, multimeter about 12 V x duty (`tests/pwmtest`).
3. The edges of region 1 (a 50 us pulse): the Darlington follower may round it. Not measured.
4. Whether `AR10` and `AR11` really swing to 2.4 V or more on our board, enough to turn Q1 on
   (the 2.4 V number is team 32's measurement).
5. That the PWM unit really is 10 ns per tick (scope: one period should be 1 ms).
6. The whole program with the decision board: only the test program `tests/pwmtest` has driven the stage so far.
7. The decision to **hold** the last command when the link is lost (rather than stopping the
   cradle) is a choice made in the code and the README; the course documents I read for this
   guide do not say which is wanted.
8. Hang or power loss: the README says the motor stops only when the PYNQ's pin stops driving; the 12 V supply
   switch is the emergency stop.

## Where to look

| Question | File |
| --- | --- |
| Circuit values and test steps | `submodules/motor-driver/hardware/darlington/README.md` |
| Region table, 1 kHz, 12 V, 90 % | `docs/specs/system-requirements.md` |
| Hardware setup, pins | `firmware/main.c:9-38` |
| Logic (rule, duty, sweep) | `firmware/drive.c` |
| Screen | `firmware/ui.c` |
| What is open | `GAPS.md` |
