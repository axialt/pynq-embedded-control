# How the CRYING module works: a beginner's guide

This guide explains the sound ("crying") module of RYB-033 from the microphone to the bytes on the
wire. It assumes you know basic C and basic circuits. Everything harder is explained where it first
appears. Every claim comes from the code or the repo docs; where I calculated something myself, or
could not check it, the text says so.

Files used (all under `submodules/crying/`): `README.md`, `hardware/README.md`,
`hardware/proposals/a-one-lm741/caption.txt`, `firmware/*`, `tests/*`, plus
`tools/breadboard/crying.py` (the part values) and `docs/pynq/the-pynq-explained.md` (the ADC).
Line references look like `loudness.c:213` and point to the files in `firmware/`.

---

## 1. What the module does

A microphone listens to the (simulated) baby. A small op-amp circuit makes the weak microphone
signal bigger and lifts it to the middle of the PYNQ's ADC range. Every 50 ms the program reads the
audio for 40 ms, works out how loud it was, and compares it with the loudest cry it has heard so
far. The result is a percentage from 10 to 100, sent as text over a UART wire to the decision
module 20 times per second, and also shown on the LCD.

(An ADC, analog-to-digital converter, turns a voltage into a number. A UART is a simple
two-wire serial link that sends one byte at a time.)

---

## 2. The circuit (recommended: proposal A, one LM741)

The microphone is a dynamic microphone, DM-250, about 600 ohm (`hardware/README.md`). The circuit
has no rectifier and no envelope filter: it only amplifies and shifts the signal. All the "how loud
is it" work is done in software.

Signal path, in order:

```
Mic+ --C2--+--> op-amp + input        LM741 output (OUT) --C3--RS--+--> A0 (PYNQ ADC)
           |                                                       |
          R3 to VB (6 V)                                R4 to 3.3 V, R5 to GND
                      (R1, R2, C1 make VB = 6 V)
```

### Parts, one by one

Values are from `tools/breadboard/crying.py` (lines 39-60 and 78-87). The numbers in the "worked
out" column are mine unless the repo text is named.

| Part | Value | What it does | Worked out |
|---|---|---|---|
| R1, R2 | 10 k, 10 k | Voltage divider from +12 V: makes the middle voltage **VB** | 12 V x 10k / (10k+10k) = **6 V** |
| C1 | 10 uF | Smooths VB. The motors put a 1 kHz ripple on the 12 V; C1 keeps it off VB | |
| C2 + R3 | 47 nF + 10 k | Input high-pass filter. C2 blocks DC; R3 holds the op-amp input at VB | corner = 1 / (2 pi x 10k x 47n) = **339 Hz** (the doc says 340) |
| U1 | LM741 | The amplifier, wired non-inverting (the signal goes to the + input) | |
| RV1 | 100 k trimmer | In the feedback path: sets the gain once, at set-up | see gain below |
| RG + CG | 220 ohm + 2.2 uF | The "gain leg" from the - input to VB. CG blocks DC | corner = 1 / (2 pi x 220 x 2.2u) = **329 Hz** (doc: 330) |
| C3 | 4.7 uF | Passes only the audio (AC) from the op-amp output towards A0 | |
| RS | 1.5 k | Series resistor into A0: with R4/R5 it shrinks the swing and protects the pin | |
| R4, R5 | 1 k, 1 k | R4 to 3.3 V, R5 to GND: hold A0 at the middle of the ADC range | see bias below |
| C4 | 100 nF | Decoupling: a small local reservoir across 12 V and GND, close to the chip | |

That is 14 parts (`hardware/README.md`, proposals table).

### Mid-supply VB = 6 V, and why

An LM741 on a single 12 V supply cannot swing to the rails. The doc says it needs its inputs about
3 V from the rails and swings only about 1.5 to 10.5 V. Centred on 6 V that is plus or minus 4.5 V.
So the whole amplifier works around 6 V instead of around 0 V.

### Gain range: 1 to 456

For a non-inverting amplifier with a series capacitor in the gain leg, the gain at audio
frequencies is 1 + RV1 / RG.

* RV1 at 0 ohm: gain = 1 + 0/220 = **1**.
* RV1 at 100 k: gain = 1 + 100000/220 = 455.5, which the docs round to **456** (53 dB).

At DC the capacitor CG is an open circuit, so the gain is exactly 1. That matters: the LM741 has a
small DC offset error, and a DC gain of 1 means the offset is not multiplied by hundreds. The
output therefore rests at 6 V when it is quiet (`crying.py:80-81`, `hardware/README.md`).

Two limits, both stated in the docs:

* **Bandwidth.** An LM741 has a gain-bandwidth product of about 1 MHz, so at gain 456 it only
  works up to 1 MHz / 456 = **2.2 kHz**. A cry at about 400 Hz fits well.
* **Gain at 400 Hz (my own arithmetic, not in the docs).** Near the 329 Hz corner of RG+CG the
  gain leg is not just 220 ohm: at 400 Hz CG has a reactance of about 181 ohm, so the leg is about
  285 ohm and the top gain at 400 Hz is nearer 350 than 456. Likewise the input high-pass
  (339 Hz) lets only about 76 % of a 400 Hz wave through. The trimmer is set by looking at the
  scope, so this does not matter in practice; it only means the 456 is the gain well above 330 Hz.

### Filter corners summary

| Filter | Made of | Corner |
|---|---|---|
| Input high-pass | C2 47 nF, R3 10 k | 339 Hz. Keeps out hum and the low-frequency noise recording (the doc says 97 % of its energy is under 200 Hz) |
| Gain-leg high-pass | CG 2.2 uF, RG 220 ohm | 329 Hz. Below it the gain falls to 1 |
| Output coupling | C3 4.7 uF into about 2 k | about 17 Hz (my calculation: RS 1.5 k + R4 and R5 in parallel 0.5 k = 2 k). Passes the whole audio band |
| Op-amp limit | LM741, 1 MHz / gain | 2.2 kHz at gain 456 (a low-pass effect) |

### The bias on A0 and why the pin is safe

R4 (to 3.3 V) and R5 (to GND) are a divider: with nothing else attached A0 sits at half of 3.3 V,
**1.65 V**. But the PYNQ itself has a divider behind the A0 terminal. The repo measured about
3.3 kohm to ground (`docs/pynq/the-pynq-explained.md`, section 2.10). With that in parallel with
R5, the bias is 3.3 V x (1k||3.3k) / (1k + 1k||3.3k) = **1.43 V** (the doc says 1.4 V). So the bias is
somewhere between 1.4 and 1.65 V. The program removes the DC anyway, so the exact value does not
matter.

Why A0 can never leave 0 to 3.3 V:

1. C3 blocks DC. Only the audio swing of the op-amp output gets through; the 6 V rest voltage
   never reaches the pin. The 3.3 V supply only feeds the bias divider (R4 and R5, about 1.65 mA).
2. RS (1.5 k) against R4 || R5 (0.5 k) is another divider. With the PYNQ's own 3.3 k load added, only
   about 22 % of the swing arrives (0.434 k / (1.5 k + 0.434 k) = 22.4 %).
3. The op-amp output can be at most 6 V from VB, even if it touched a supply rail. 22 % of 6 V is
   about 1.3 V. So A0 stays at 1.4 V plus or minus 1.3 V, which is **0.1 to 2.7 V**; the docs say
   "0.1 to 3.0 V" (they also cover the no-load 1.65 V case). Either way, inside 0 to 3.3 V.
   A real LM741 only swings plus or minus 4.5 V, so the real range is narrower still.

The price of this protection is that the ADC sees a small signal (the docs: about 1.3 V peak to
peak at most). The ADC has 12 bits, so its steps are 3.3 V / 4096 = 0.8 mV, which is still fine.

### Setting the gain (done once, with the scope)

From `hardware/README.md`: start with RV1 at minimum, play the loudest cry, turn RV1 up until the
op-amp output is about 6 to 7 V peak to peak without flat tops (flat tops mean the op-amp clips).
Then A0 should show about 1.3 V peak to peak around 1.4 to 1.65 V. The course asks for at least
1 V peak to peak on the scope for the processed microphone (demo 1).

Not built yet: the circuit has not been run on a board (`hardware/README.md`, last paragraph).

---

## 3. The program

### 3.1 The files

| File | What it is for |
|---|---|
| `main.c` | The program that runs on the PYNQ: start-up, the 50 ms loop, reading the ADC, the UART, the log line, shutdown. The only file that touches the ADC and UART. |
| `loudness.h` / `loudness.c` | The "brain": turns samples into a percentage, decides the state (OK, HOLD, FAULT), the baseline, the trend. Has no libpynq calls, so it is tested on a PC. |
| `volume_link.h` / `volume_link.c` | The message format: `vl_format()` builds the text, `vl_parse()` and `vl_rx_byte()` check received text. Written so the decision team can copy the pair. |
| `ui.h` / `ui.c` | Draws the LCD screen. All coordinates are clamped, because libpynq ends the whole program if you draw outside 240 x 240. |
| `Makefile` | Seven lines: includes the libpynq template files, compiles every `.c` in the folder, and adds `-Werror` (a warning is an error). |

Also: `examples/receiver_test/main.c` (a receiver for a second board) and `tests/` (section 5).

There are **no threads** in this module: one loop does everything in order. The only "other
thing" is a signal handler (3.2, Ctrl+C). There are **no bit shifts** (`<<`, `>>`) in the crying
code either. The one place where bits matter is inside libpynq: the XADC keeps its 12-bit result in
the top 12 bits of a 16-bit register, so a raw reading is 0 to 65535 and libpynq divides by 65536
(`docs/pynq/the-pynq-explained.md`, 2.10).

### 3.2 Start-up (`main.c`)

**Wiring macros (lines 37-40).**

```c
#define CRY_ADC     ADC0          /* analog input = pin IO_A0 */
#define CRY_UART    UART1
#define CRY_TX_PIN  IO_AR1
#define CRY_TX_FUNC SWB_UART1_TX
```

`#define NAME value` is a macro: before compiling, the preprocessor replaces every `CRY_ADC` with
`ADC0`. It gives one place to change a pin. `ADC0`, `UART1`, `IO_AR1` and `SWB_UART1_TX` are names
from libpynq. Note the ADC name `ADC0` is not the same thing as the pin name `IO_A0`: `ADC0` goes
to ADC functions, `IO_A*` to the switchbox (`docs/pynq/the-pynq-explained.md`).

**Timing macros (lines 43-52).** `PERIOD_MS 50` is the time between updates (so 20 per second).
`WINDOW_MS 40` is how long the ADC is read in each update. `DISPLAY_PERIOD_MS 200` (5 times per
second), `LOG_PERIOD_MS 1000`, `MAX_DT_MS 1000` (a time step longer than this is clipped) and
`UART_WAIT_MS 5` (never wait longer than 5 ms for the UART).

Why 40 ms: the XADC converts by itself at least 135 000 times per second (measured, in
`docs/pynq/the-pynq-explained.md`). 135 000 x 0.040 s = 5400 samples, which is 16 periods of a
400 Hz tone. More periods means a steadier loudness number.

**The stop flag (lines 54-59).**

```c
static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig) {
  (void)sig;
  g_stop = 1;
}
```

* `static` on a global variable or function means "only visible inside this file".
* `volatile` tells the compiler "this can change at any moment from outside the normal flow of the
  code, so always really read it". Here it can change when Ctrl+C interrupts the program. Without
  `volatile` the compiler could decide `g_stop` never changes and skip the check in the loop.
* `sig_atomic_t` is an integer type that is safe to write from a signal handler.
* `(void)sig;` does nothing; it just tells the compiler "yes, I know this parameter is unused",
  which avoids a warning (the Makefile turns warnings into errors).

**Reading the clock (lines 62-66).**

```c
struct timespec ts;
clock_gettime(CLOCK_MONOTONIC, &ts);
return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
```

`clock_gettime` fills a struct with seconds (`tv_sec`) and nanoseconds (`tv_nsec`).
`CLOCK_MONOTONIC` is a clock that only counts forward (it ignores anyone changing the date).
`&ts` is "the address of ts": the function writes into our variable through that address (a
pointer). `(uint64_t)` is a cast, a request to treat the value as a 64-bit unsigned number, so the
multiplication cannot overflow. Seconds x 1000 plus nanoseconds / 1 000 000 gives milliseconds. The
`u` after a number just says "unsigned".

**Finding the font (lines 70-80).** The LCD library ends the program if the font file is missing,
and the module must keep working without a screen. So `find_font()` looks first.

```c
static const char *candidates[] = { "../../fonts/ILGH16XB.FNT", "/home/student/...", NULL};
const char *env = getenv("RYB_FONT");
if (env != NULL && access(env, R_OK) == 0) return env;
```

* `const char *` is "a pointer to text that must not be changed".
* `candidates[]` is an array of such pointers, ended by `NULL` (a pointer to nothing) as a "the
  list stops here" marker. `static` inside a function means the array lives for the whole program
  instead of being rebuilt on each call.
* `getenv("RYB_FONT")` reads an environment variable, so you can run
  `RYB_FONT=/path/ILGH16XB.FNT ./main`.
* `access(path, R_OK)` returns 0 if the file exists and can be read.

**Send helper (lines 83-93).** Covered in 3.5.

**`main()` set-up (lines 95-132).**

* `int main(int argc, char **argv)`: `argc` is the number of command-line words, `argv` the list of
  them (`char **` is "an array of text strings"). The loop at lines 97-104 accepts `--no-display`
  or `-n` (`strcmp(a, b) == 0` means the two texts are equal) and exits with code 2 for anything
  else, before any hardware is touched.
* Lines 108-113 install the Ctrl+C handler with `sigaction`. The comment explains why not
  `signal()`: under strict C11 `signal()` would reset the handler after the first signal, and
  `timeout` sends the interrupt twice. `memset(&sa, 0, sizeof sa)` zeroes the struct first;
  `sizeof` gives its size in bytes. `SIGINT` is Ctrl+C, `SIGTERM` is a polite "please stop".
* Lines 115-119 are libpynq calls:

| Call | What it does on the board |
|---|---|
| `pynq_init()` | Starts libpynq: sets up the switchbox (which routes pins to hardware blocks) and GPIO. |
| `adc_init()` | Maps the XADC's registers so they can be read. `pynq_init` does not do this. |
| `switchbox_set_pin(IO_AR1, SWB_UART1_TX)` | Connects pin AR1 to the transmit output of UART1. (It was A1 first; the shield does not pass outputs on the A pins.) |
| `uart_init(UART1)` | Opens UART1. Its speed is fixed by the FPGA image: **9600 baud, 8 data bits, no parity, 1 stop bit** (`docs/pynq/the-pynq-explained.md`). |
| `uart_reset_fifos(UART1)` | Empties the UART's send and receive buffers (a FIFO is a first-in-first-out queue of bytes). |

* Lines 121-132 start the display if wanted and if the font was found. `ui_t ui;` is a struct
  (a bundle of related variables, see `ui.h`); `ui_init(&ui, font)` takes its address so it can fill
  it in.
* Lines 134-137: `ld_config_t cfg; ld_default_config(&cfg); ld_t ld; ld_init(&ld, &cfg);` build the
  settings and the state of the loudness logic.
* Lines 139-145 create counters and the schedule variables: `unsigned long sent, dropped,
  overruns` (messages sent, messages the UART had no room for, updates that ran too slow),
  `raw_min`/`raw_max` start at 1e9 and -1e9 (that is 1 x 10^9: "bigger/smaller than anything real", so the first real
  reading replaces them), and `next_tick`, `last_update`, `next_log`, `next_display` hold times in ms.

### 3.3 One turn of the loop, step 1: read a window of audio (`main.c:147-156`)

```c
while (!g_stop) {
  ld_win_t w;
  ld_win_start(&w);
  uint64_t window_end = now_ms() + WINDOW_MS;
  do {
    for (int i = 0; i < 64; i++) ld_win_add(&ld, &w, adc_read_channel(CRY_ADC)); /* volts */
  } while (now_ms() < window_end);
```

* `while (!g_stop)`: run until Ctrl+C sets the flag.
* `ld_win_t w` is a "window" struct that collects sums (3.4). It is reset with `ld_win_start`.
* `adc_read_channel(ADC0)` is the libpynq call that reads the newest XADC result on A0 and returns
  it **in volts** (as a `double`). Per `docs/pynq/the-pynq-explained.md` it is the raw reading x 3.23 / 65536.
  The XADC converts on its own all the time and the register always holds the latest value;
  reading it does not start a conversion.
* `do { ... } while (...)` runs the body once, then repeats while the condition is true. Inside, 64
  readings are taken before the (slow) clock is read again, so the clock does not dominate the time.
* `&w` and `&ld` pass the addresses, so `ld_win_add` can change `w` directly.

The program can read the register about 2.4 million times per second but a new value only arrives
about 135 000 times per second (`docs/pynq/the-pynq-explained.md`), so many readings repeat the
same sample. The README argues this does not change an RMS. Nothing is stored: only running sums.

Lines 155-156 keep the smallest and largest voltage seen since the last log line (for the "raw"
part of the log).

### 3.4 Step 1b: what `ld_win_add` keeps (`loudness.c:163-184`)

```c
void ld_win_add(const ld_t *ld, ld_win_t *w, double v) {
  const ld_config_t *c = &ld->cfg;
  if (!isfinite(v) || v < c->adc_min_v || v > c->adc_max_v) return;
  if (v <= c->adc_min_v + c->sat_margin_v || v >= c->adc_max_v - c->sat_margin_v) w->edge++;
  double d = v - 0.5 * (c->adc_min_v + c->adc_max_v);
  w->sum += d;
  w->sumsq += d * d;
```

* `const ld_t *ld`: a pointer to the logic state that this function promises not to modify.
  `ld_win_t *w` is a pointer it may modify.
* `ld->cfg` means "the `cfg` field of the struct that `ld` points to" (`->` is "go through the
  pointer, then take this field"). `&ld->cfg` is the address of that field, so `c` points at the
  settings and `c->adc_min_v` is one setting.
* Line 176: a reading that is not a number, or below 0.0 V, or above 3.3 V, is ignored (`return`).
  `isfinite` is false for NaN and infinity. The 0 and 3.3 limits come from the libpynq docs.
* Line 177: if the reading is within `sat_margin_v` = 50 mV of either end, count it in `edge`
  (a sign that the circuit is clipping).
* Line 178: `d` is the reading minus the middle of the range, 0.5 x (0 + 3.3) = 1.65 V.
  The comment says why: sums around the middle stay small, so no digits are lost to the large DC
  bias. The answer does not depend on this choice, because the RMS is later taken around the
  window's own mean.
* `w->sum += d;` is shorthand for `w->sum = w->sum + d;`. Likewise `sumsq` adds d squared.
  The rest of the function keeps the min, max and count of good readings (`w->good`).

### 3.5 Step 2: work out the loudness (`main.c:158-163` and `loudness.c:194-269`)

```c
uint64_t now = now_ms();
uint64_t dt = now - last_update;
if (dt > MAX_DT_MS) dt = MAX_DT_MS;
last_update = now;
bool send = ld_update_window(&ld, &w, (unsigned)dt, &pct);
```

`dt` is the real time since the last update (about 50 ms), clipped at 1 s. It is passed as an
`unsigned` (a cast) to `ld_update_window`, which returns `true` if a value must be sent, and
writes the percentage into `pct` through the pointer `&pct`. That is how a C function returns two
things at once.

Now the function itself, in the order it works.

**What is RMS, in plain words?** RMS (root mean square) is a way to say how big a wave is, ignoring
that it goes up and down. Square every sample (so negatives become positive), take the average of
those squares, then take the square root. A steady 0 V has RMS 0. A louder cry has a larger RMS.
It is the same idea as the RMS voltage of mains power.

**Loudness of the window (`loudness.c:207-213`).**

```c
ld->saturated = (w->good > 0 && w->edge >= 2 && w->edge * 100 >= w->good);
if (w->good < c->min_valid_samples) {
  return handle_invalid(ld, dt_ms, pct_out);
}
double mean = w->sum / (double)w->good;
double var = w->sumsq / (double)w->good - mean * mean;
double level = var > 0.0 ? sqrt(var) : 0.0;
```

* Line 207: the ADC is "saturated" if at least 2 readings, and at least 1 % of the good ones
  (`edge * 100 >= good` avoids a division), were at the edge of the range.
  `&&` is "and".
* `min_valid_samples` is 4: fewer good readings than that means the window is bad (a real one has
  thousands).
* `(double)w->good` casts the count to a decimal number so the division is not an integer division.
* `mean` is the average reading. `var` is "mean of the squares minus square of the mean", which is
  the variance, the mean of the squared distance from the window's own mean. Its square root is the
  **RMS around the window's own mean**. Subtracting the mean removes the DC bias (and slow drift),
  which is why no voltage has to be calibrated.
* `var > 0.0 ? sqrt(var) : 0.0` is the **ternary operator**: `condition ? value_if_true :
  value_if_false`. Here it guards against a tiny negative number from rounding, which would make
  `sqrt` fail. A steady DC voltage gives `var` = 0 and `level` = 0, which counts as no signal.
* `level` is in volts RMS.

**Remember this window and take the median (`loudness.c:215-237`).**

```c
ld->hist[ld->hist_next] = level;
ld->hist_next = (ld->hist_next + 1) % c->guard_bursts;
if (ld->hist_count < c->guard_bursts) ld->hist_count++;
```

`hist` is a **ring buffer**: a fixed array used as if it were a circle. `hist_next` is where the
next value goes. `% guard_bursts` is the **remainder** operator: `(i + 1) % 5` counts 1, 2, 3, 4,
0, 1, 2, ... so after the last slot the index wraps back to the first, and the newest value
overwrites the oldest. `guard_bursts` is 5, so `hist` holds the loudness of the last 5 windows
(250 ms). `hist_count` counts how many slots have really been filled, up to 5.

```c
bool window_full = (ld->hist_count == c->guard_bursts);
if (window_full) {
  ld->v_level = median(ld->hist, c->guard_bursts);
```

Once 5 windows exist, the **current loudness** `v_level` is their **median**: sort the 5 values
and take the middle one (`t[n / 2]`, line 135; integer division 5/2 = 2, the third of five). One
spike among 5 values never reaches the middle, which is why a very short noise spike hardly
changes the percentage. The helper `median()` (lines 123-136) copies the values into a local
array `t` (so the history is not reordered) and sorts them with an insertion sort. Guard sizes
must be odd (line 41) so there is a true middle.

**The baseline (`loudness.c:227-236`).** The baseline `v_ref` is "the 100 % level".

```c
ld->lvl[ld->lvl_next] = ld->v_level;
ld->lvl_next = (ld->lvl_next + 1) % c->sustain_updates;
...
double sustained = ld->lvl[0];
for (size_t i = 1; i < ld->lvl_count; i++) {
  if (ld->lvl[i] < sustained) sustained = ld->lvl[i];
}
if (sustained > ld->v_ref) ld->v_ref = sustained;
```

A second ring buffer `lvl` holds the last 10 current-loudness values (`sustain_updates` = 10, which
is 500 ms). The loop finds the **smallest** of them. That smallest value is the loudness that was
held for the whole 500 ms. The baseline only moves **up**, and only to a level that was held that
long. A spike lasts only a few updates, so it can never be the smallest of ten and can never raise
the baseline. At start-up the rule is relaxed: three values (`sustain_min` = 150 ms) are enough, so
the baby's initial loud cry sets the baseline quickly (the idea is that the baby starts at maximum
loudness). `size_t` is the unsigned integer type for sizes and array indices.

Notice that nothing here ever lowers the baseline: it stays at the loudest sustained level until
the program restarts (`ld_init` resets it to 0; FAULT does not reset it, see below).

`baseline_ready` (line 238) is true when the history is full and the baseline is at least
`min_ref_v` = 5 mV. 5 mV is about 6 ADC steps (3.3 V / 4096 = 0.8 mV each), so pure noise is never
scaled up to "100 %".

**The percentage (`loudness.c:240-249`).**

```c
double pct = c->pct_max;
if (baseline_ready) {
  pct = 100.0 * ld->v_level / ld->v_ref;
  if (pct < c->pct_min - c->pct_floor_tol) {
    return handle_invalid(ld, dt_ms, pct_out);
  }
  if (pct < c->pct_min) pct = c->pct_min;
  if (pct > c->pct_max) pct = c->pct_max;
}
```

* percent = current loudness / baseline x 100. The two voltages cancel, so the result is a pure
  ratio with no unit. Example: current 0.30 V, baseline 0.55 V gives 54.5 %.
* Below 5 % (`pct_min` 10 minus `pct_floor_tol` 5) there is "no signal": the update is treated as
  bad input.
* From 5 % to 10 % the value is raised to 10 %, because the spec says 10 % is the minimum.
  Above 100 % it is cut to 100.

**State, good and bad input (`loudness.c:251-268` and `139-161`).** There are four states
(`loudness.h:37-42`):

| State | Meaning | What is sent |
|---|---|---|
| `LD_STARTING` | No trusted baseline yet | nothing |
| `LD_OK` | Fresh, valid value | the new value |
| `LD_HOLD` | Short bad input | the last good value again |
| `LD_FAULT` | Bad input for too long | nothing |

`typedef enum { ... } ld_state_t;` defines an **enum**: a type whose values are named constants
(here 0, 1, 2, 3 in order). `typedef struct { ... } ld_t;` similarly gives a struct type a short
name. A **struct** is a bundle of named variables.

When the input is bad, `handle_invalid` (lines 139-161) adds `dt_ms` to `invalid_ms`. Up to
`hold_ms` = 500 ms it resends the last good percentage (HOLD). After that it goes to FAULT,
forgets the old value and the history, and returns `false` so nothing is sent: the decision module
sees silence, which it can interpret as a fault. In FAULT it stays silent until 3 good windows in
a row (`recover_good`, 150 ms) have been seen. Because the history was cleared, the 5-window median
must also refill, so the first value goes out on the 5th good window (250 ms; the test
"after FAULT the first value is sent on the 5th good burst" checks this). It **keeps the old
baseline**, so recovery uses the same 100 % level.

At the end of a good update (lines 253-268): the bad-time counter is reset; `good_streak` is
incremented (`0xFFFFu` is the number 65535 in hexadecimal, `u` for unsigned: the counter stops
there instead of overflowing); if the baseline is not ready nothing is sent; if the module is still
starting or recovering and the streak is under 3, nothing is sent; otherwise it sets `LD_OK`,
stores `last_valid_pct`, updates the trend and returns `true`.

Start-up time from this logic: 5 windows to fill the median plus 2 more to get 3 levels, about
7 x 50 ms = 0.35 s (the README says "about 0.35 s when the baby is already loud").

### 3.6 The trend (`loudness.c:63-95`)

The trend is for the display only; it does not go on the wire. Every 0.5 s (`trend_every_ms`) the
current percentage is stored as one point; 12 points are kept (6 s). With 12 points the program fits
a straight line through them by **least squares** (the line that minimises the sum of squared
errors). The slope of that line is in percent per second.

```c
double dx = c->trend_every_ms / 1000.0;          /* 0.5 s between points */
...
ld->slope = sxy / sxx;
```

`sxy` is the sum of (x - mean x) x (y - mean y) and `sxx` is the sum of (x - mean x) squared, the
standard least-squares slope formula. The thresholds (`ld_default_config`, lines 20-21): above
+1.5 %/s is RISING (9 percent in 6 s), below -1.5 %/s is FALLING, between -0.7 and +0.7 is STABLE,
and in between the previous answer is kept (hysteresis, so the label does not flicker). Until 6 s
of data exist the trend is UNKNOWN (`--`).

### 3.7 Step 3: send the message (`main.c:165-174`)

```c
if (send) {
  char msg[VL_MAX_MSG + 1];
  int len = vl_format(msg, sizeof msg, pct);
  if (len > 0 && send_bytes(msg, len)) {
    sent++;
  } else {
    dropped++;
  }
}
```

`msg` is a text buffer of 11 bytes (`VL_MAX_MSG` is 10, plus one for the invisible "end of text"
zero that C strings carry). `vl_format` writes the text into it and returns the number of bytes.
`sizeof msg` is the size of the array (11).

**`vl_format` (`volume_link.c:5-16`).**

```c
if (!isfinite(pct) || size < VL_MAX_MSG + 1) return -1;
if (pct < VL_MIN_PCT) pct = VL_MIN_PCT;
if (pct > VL_MAX_PCT) pct = VL_MAX_PCT;
uint32_t scaled = (uint32_t)(pct * 100000.0 + 0.5);
unsigned whole = (unsigned)(scaled / 100000u);
unsigned frac = (unsigned)(scaled % 100000u);
int n = snprintf(buf, size, "%u.%05u\n", whole, frac);
```

* Not-a-number or a too-small buffer returns -1; the value is clamped to 10..100.
* `pct * 100000.0 + 0.5` shifts five decimals into the integer part, and `+ 0.5` makes the cast
  (which cuts off decimals) round to nearest instead of rounding down. Example: 87.5 becomes
  8 750 000. `uint32_t` is an unsigned integer of exactly 32 bits (max about 4.29 billion; 100 %
  becomes 10 000 000, which fits).
* `scaled / 100000u` (integer division) gives the whole part, 87. `scaled % 100000u` gives the five
  decimals, 50000.
* The reason for doing it with integers: the comment says the result "never depends on the
  locale". With `%f` a computer set to a language that writes a decimal comma could send `87,50000`.
* `snprintf(buf, size, format, ...)` is `printf` into a text buffer, and never writes more than `size`
  bytes. The format `"%u.%05u\n"`: `%u` prints an unsigned integer; `%05u` prints one padded
  with zeros to 5 digits (so 50 becomes `00050`); `.` is a literal dot; `\n` is the newline character.
  It returns the number of characters written (not counting the final zero).
* The function returns -1 if `snprintf` failed or did not fit.

**`send_bytes` (`main.c:83-93`).**

```c
for (int i = 0; i < len; i++) {
  int waited = 0;
  while (!uart_has_space(CRY_UART)) {
    if (++waited > UART_WAIT_MS) return false;
    sleep_msec(1);
  }
  uart_send(CRY_UART, (uint8_t)msg[i]);
}
```

`uart_has_space` is true if the UART's transmit buffer can take another byte. If not, the loop
sleeps 1 ms (`sleep_msec(1)`, a libpynq wrapper around `usleep`) and tries again, at most 5 times,
then gives up and returns `false` (the message counts as `dropped`). `++waited` adds 1 first and
then compares. `uart_send` writes one byte to the UART hardware (per its header comment it itself
waits for space; the check is there so the program can give up instead of waiting forever).
`(uint8_t)msg[i]` casts a character to an unsigned 8-bit byte. At 9600 baud a byte takes about 1.04 ms
(`docs/pynq/the-pynq-explained.md`), so a 9-byte message takes about 9.4 ms of the 50 ms slot.

### 3.8 Step 4: the display and the log (`main.c:176-195`)

```c
if (ui_on && now >= next_display) {
  ui_data_t u = {pct, ld.state, ld.v_ref, ld.v_level, ld.trend, ld.slope,
                 ld.saturated, sent, dropped, overruns};
  ui_update(&ui, &u);
  next_display = now + DISPLAY_PERIOD_MS;
}
```

The braces fill the struct fields in the order they are declared in `ui.h`. The display is
redrawn only every 200 ms because drawing on the LCD is slow. Details of the screen are in
section 4. Once per second a log line is printed with `printf` (formats in section 4).

### 3.9 Step 5: wait for the next slot (`main.c:197-205`)

```c
next_tick += PERIOD_MS;
now = now_ms();
if (now < next_tick) {
  sleep_msec((int)(next_tick - now));
} else {
  overruns++;
  next_tick = now;
}
```

`next_tick` is the planned start time of the next update. Adding 50 each time (instead of "sleep 50
ms") means the slots do not drift, because the time spent working is subtracted. If the loop is
late, `overruns` counts it (the "slow" counter) and the schedule restarts. The README says the loop
is busy about 80 % of the time (40 ms of 50 ms spent reading the ADC).

### 3.10 Shutdown (`main.c:208-214`)

After Ctrl+C the loop ends and the program prints counters, closes the display (`ui_close` calls
`display_destroy`), then `uart_destroy`, `adc_destroy`, `pynq_destroy`, which release the hardware
(`pynq_destroy` is libpynq's counterpart of `pynq_init`; it is called here but I did not check its
header). The last line printed is `stopped cleanly`.

### 3.11 The display code (`ui.c`), briefly

* `#define BAR_X2 (DISPLAY_WIDTH - 1 - MARGIN)`: a macro with an expression; the brackets matter
  so it behaves as one value. `DISPLAY_WIDTH` is 240 (libpynq).
* `clamp_px(v, max)` forces a number into 0..max, so nothing is ever drawn off screen.
* `draw_line` pads the text with `snprintf(padded, sizeof padded, "%-*.*s", CHARS, CHARS, text)`.
  In that format `%s` prints text; `-` means left-aligned; `*` means "take the width from the next
  argument"; `.*` means "and the maximum length too". So the text is padded with spaces up to 26
  characters (which erases old text) and cut at 26. It only redraws if the text changed
  (`strcmp(...) == 0` means equal), because drawing is slow.
* `draw_bar` draws a grey rectangle, then a coloured one on top for the filled part.
* `ui_init` calls `display_init`, `displayFillScreen`, `InitFontx` (loads the font file),
  `displaySetFontDirection` and `displaySetFontFill` (text with a black background).
* In `ui_update`, `switch (u->state) { case ...: ...; break; }` picks the colour for each state.
  `u->trend == LD_TREND_UNKNOWN ? "" : ld_trend_name(...)` is another ternary: show no trend word
  until it exists.

---

## 4. What goes out

### 4.1 The message on the UART wire

The text, from `volume_link.h`:

```
<whole part> "." <exactly 5 digits> "\n"
```

Examples: `87.50000\n` is 9 bytes, `100.00000\n` is 10 bytes (the longest). The lowest is `10.00000\n`
(9 bytes). The message always has 5 decimals and no leading zeros.

Byte by byte for `87.50000\n` (ASCII codes; ASCII is the standard table that gives each character a
number):

| Byte # | Character | ASCII (hex) | Meaning |
|---|---|---|---|
| 1 | `8` | 38 | tens digit |
| 2 | `7` | 37 | units digit |
| 3 | `.` | 2E | decimal point |
| 4 | `5` | 35 | first decimal |
| 5-8 | `0` `0` `0` `0` | 30 | other four decimals |
| 9 | newline | 0A | end of message |

For `100.00000\n` there is one more digit at the front and the message is 10 bytes. On the wire each
byte is sent as 8N1 at 9600 baud: a start bit, 8 data bits (least significant first, the usual UART
way; I did not check this in the repo), no parity, 1 stop bit. So 10 bits per byte, about 1.04 ms.

Rules (from `volume_link.h` and the README):

* Value from 10 to 100, sent 20 times per second when the state is OK or HOLD. Section 2 of the
  course design document asks for at least every 100 ms.
* **No checksum**, so the receiver must check the text itself.
* FAULT and STARTING send nothing. The receiver sees silence, and the README says that if no valid message
  arrives for more than 100 ms the value is old.

**The receiver side** (for the decision team): `vl_rx_byte()` (`volume_link.c:45-62`) is fed one byte
at a time. Carriage returns are ignored. Other bytes are stored in a 12-byte line buffer
(`VL_MAX_MSG + 2`); if the line gets longer, `overflow` is set. At a newline it asks `vl_parse` to
check the line, counts a bad line if it fails, and starts a fresh line. `vl_parse`
(`volume_link.c:18-37`) accepts only 8 or 9 characters, a `.` exactly 6 from the end, no leading
`0`, only digits elsewhere, and a value from 10 to 100. It returns the value by converting
digits itself (`whole * 10 + d`, one digit at a time; `s[i] - '0'` turns the character `'7'` into
the number 7), so it does not depend on the locale either. `'0'` is the character zero; writing a
character in single quotes gives its ASCII number.

### 4.2 The screen (LCD, 240 x 240)

Five text lines and a bar (`ui.c:16`, text rows at y = 26, 56, 136, 166, 196; bar from y = 84 to
112):

| Line | Text | Colour |
|---|---|---|
| 1 | `CRYING VOLUME` | white |
| 2 | `87.5 %  RISING` (percent with 1 decimal and trend, or `-- %` when STARTING or FAULT) | state colour |
| bar | filled to percent x bar width (224 pixels), over a grey background | state colour |
| 3 | `STATE OK` (adds ` ADC FULL` when saturated) | state colour |
| 4 | `base 0.550V now 0.300V` (baseline and current loudness, in volts RMS) | white |
| 5 | `tx 220 drop 0 slow 0` (messages sent, dropped, slow updates) | cyan |

State colours: green OK, yellow HOLD, red FAULT, grey STARTING, purple if the ADC is saturated
(`ui.c:64-71`). The counters are shown modulo 100000 and 1000 (`%` again: the remainder, so the
number wraps instead of getting too wide). Format `"%.1f %%"` prints a number with 1 decimal;
`%%` prints a literal percent sign.

The once-per-second log line on the console (`main.c:186-190`) uses `%-8s` (text, left-aligned,
8 wide), `%6.2f` (decimal number, at least 6 characters wide, 2 decimals), `%.4f` (4 decimals),
`%lu` (an `unsigned long`) and `%+.2f` (decimals with an explicit plus or minus sign). It shows state, percent,
rms, baseline, the smallest and largest raw voltage, the counters and the trend.

---

## 5. How it is tested

Run `sh tests/run_tests.sh` in `submodules/crying/` (or `make test` from the repository root). It
needs gcc and python3 and takes about 30 seconds. It does not need a PYNQ or the circuit.

| Step | What it checks |
|---|---|
| 1. `test_loudness.c` | The logic: known levels give the right percent (e.g. 0.4 V against baseline 0.8 V gives 50 %), spikes of 100, 250 and 450 ms never move the baseline, a level held 700 ms does, HOLD then FAULT on bad input, recovery, steady DC is not loudness, saturation flag, trend (rising, stable, falling, hysteresis), bad settings rejected |
| 2. `test_link.c` | `vl_format` (rounding, limits, NaN) and `vl_parse` (valid and about 15 kinds of invalid text), and the byte-by-byte receiver with noise and glued messages |
| 3. Build | The real `main.c`, `ui.c` etc. compile with `-Werror` against a PC stand-in for libpynq (`tests/sim/`) |
| 4-8. Simulated board | A scripted baby (a 440 Hz tone with a harmonic, about 1.65 V, a new conversion every 7.4 us; loud start, calm down, a 100 ms spike, an unplugged microphone) runs on a fake ADC for about 15 s; `analyze_sender.py` checks the bytes sent and the display text. Also: a spike at six timings (baseline must stay 0.55 V), no font file (must keep sending), saturated ADC (warning on log and display) |
| 5. Receiver | The sent bytes are replayed into `examples/receiver_test` as the decision board would see them |

The tests prove the code logic against a simulated ADC. They do **not** prove anything about the
real circuit or real libpynq timing (the README says so).

---

## 6. Things we don't know yet

From the READMEs and from my own reading:

* **Not tested on real hardware, circuit not built.** First checks listed in the README: the `raw`
  range looks sensible, the baseline settles within a second, the receiver example prints valid
  values, the display shows the percentage.
* **TX pin.** It was `IO_A1`; on 17 December the shield did not pass A-pin outputs, so it moved to `IO_AR1` (GAPS.md item 1).
* **The microphone level.** The docs say 80 to 100 dB SPL at the microphone is 2.9 to 29 mV peak
  to peak (team 32's calculation, "not measured by us yet"). I tried to reproduce it with 1.6 mV/Pa:
  80 dB SPL is 0.2 Pa RMS, which is 0.32 mV RMS or about 0.9 mV peak to peak; 100 dB would be about
  9 mV peak to peak. That is 10 dB lower than the quoted figures. I do not know which is right; the
  scope measurement will tell. It matters for whether proposal A has enough gain.
* **ADC scale.** libpynq's `adc_read_channel` multiplies by 3.23 V / 65536 and carries a "TODO we
  need to calibrate this"; the repo notes it may read about 2.7 % low. It does not change the
  percentage (a ratio), but it changes the volts shown on the display and in the log.
* **A shield may behave differently** from the course description (see `CLAUDE.md`): the A0 load
  (about 3.3 kohm to ground) was measured on one board only.
* **Start the program with the baby.** If it starts when the baby is calm, it takes that calm level
  as 100 % until something louder is held for 500 ms (`README.md`, known limits). The baseline can
  rise but never fall while the program runs.
* **A spike** cannot change the baseline but can make the sent value jump for up to about 150 ms
  (`README.md`).
* **Does the decision module expect this exact text?** The format follows the course design document
  (Section 2); the receiver code here is ours, not yet run against the real decision board.
