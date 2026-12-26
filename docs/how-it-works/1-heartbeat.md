# How the heartbeat module works (a beginner's guide)

This guide explains `submodules/heartbeat/` from the light sensor to the number on the wire. It
assumes you know basic C and basic circuits. Everything else (bit tricks, `%` ring buffers,
threads, library calls, magic numbers) is explained where it shows up.

Every claim here comes from the code or from the repo documents (`submodules/heartbeat/README.md`,
`hardware/README.md`, `submodules/communication/README.md`, the libpynq headers in `vendor/`).
Where the sources do not say, this guide says so. Line numbers are the ones in the files as
they were when this was written. The module has **not been run on a board yet** and the circuit
is **not built yet** (README, "Status, 5 December"), so all performance numbers below are from
the laptop tests and a computer model, not from real hardware.

One note before you start: you will not find any bit shifts (`<<`, `>>`) in this module. All the
scaling is done with plain multiplication and division by named constants, so there is nothing
of that kind to explain. The `%`, `&&`, `?:` and pointer tricks that are there are explained below.

## 1. What the module does

A small LED in the simulated baby's wrist blinks like a heartbeat. A photodiode on the wrist turns
that light into a voltage, and a PYNQ board reads the voltage 1000 times a second. A program finds
the beats in that signal, works out the heart rate in beats per minute (BPM) and whether it is
rising, falling or stable, and shows both on the LCD together with the last 1.5 seconds of the
signal. Ten times a second it sends the BPM as text over a UART wire to the decision board, and it
sends nothing while it has no valid BPM.

## 2. The circuit

### 2.1 The signal path in one line

    LED on the wrist  ->  photodiode D1  ->  RV1 (current becomes voltage) + C1 (smoothing)
                      ->  LM324 follower  ->  pin A1 (ADC1) of the PYNQ

Source: `hardware/README.md` and the netlist in `tools/breadboard/heartbeat.py`. This is
"proposal A", the recommended one. Proposals B and C are alternatives, mentioned in section 6.

### 2.2 Part by part

| Part | Value | What it does |
| --- | --- | --- |
| D1 | BPW34 photodiode | Light makes a small current flow. Cathode to terminal HB1 (+3.3 V), anode to HB2 (the node called SENSE). |
| RV1 | 1 MOhm trimmer, wired as a variable resistor from SENSE to GND | The photodiode current flows through it; V = I x R. Turning it sets the gain. |
| C1 | 10 nF, SENSE to GND | Together with RV1 a low-pass filter. Removes the LED's 4.4 kHz dimming (PWM). |
| U1 | LM324N, section B, as a follower | Copies the SENSE voltage to pin A1 with a strong output. |
| C2 | 100 nF, 5 V to GND at U1 | Decoupling: keeps the chip's supply steady. |

Supplies: 3.3 V (breadboard connector "Power 3 +") for the photodiode, 5 V ("Power 2 +") for U1.

In the netlist, U1 pin 5 (the + input of section B) is on SENSE, and pin 6 (the - input) is tied
to pin 7 (the output) and to A1. Tying the output to the - input is what makes it a follower: the
output copies the + input.

### 2.3 Why the photodiode is wired this way

The photodiode is reverse biased: its cathode is at 3.3 V and its anode is the SENSE node, which
RV1 pulls toward GND. Light makes a current flow from the cathode through the diode to SENSE and
down through RV1. The voltage across RV1 is the signal. Because SENSE hangs below the 3.3 V
cathode, it can never go above 3.3 V, so the PYNQ pin can never see more than 3.3 V (the README
states this).

### 2.4 Why RV1 is a trimmer, and the gain numbers

The photodiode current depends on how bright the LED is and how well the sensor is lined up, which
nobody knows in advance. So the gain is adjustable. The setup instruction (`hardware/README.md`,
"Setting it up") is: with `./main` running, turn RV1 until the log's signal top is about 2.5 V at
the brightest part of a beat, and never above 3 V because it clips.

An example worked out here (it is arithmetic, not a measurement): if RV1 ends up at 150 kOhm, a
2.5 V top needs a photocurrent of 2.5 V / 150 kOhm = about 16.7 uA.

### 2.5 Why C1 is 10 nF: the time constant

The README says the LED is dimmed by a PWM at 4.4 kHz. It must be removed before the ADC, because
the ADC takes only 1000 readings per second. A 4.4 kHz signal sampled at 1 kHz would turn into slow
false waves (this is called aliasing). So a low-pass filter takes it out first.

The filter is RV1 and C1. Its time constant is tau = R x C:

| RV1 | C1 | tau | corner 1/(2 pi tau) |
| --- | --- | --- | --- |
| 150 kOhm | 10 nF | 150e3 x 10e-9 = 1.5 ms | about 106 Hz (README: "about 100 Hz") |
| 1 MOhm (trimmer fully up) | 10 nF | 10 ms | about 16 Hz |

The target is tau of about 1.5 ms, so that the beat's fast parts (see section 3.1) get through but
the 4.4 kHz does not. How much of the 4.4 kHz is left: for a first-order low-pass the amplitude is
multiplied by 1 / sqrt(1 + (2 pi f tau)^2). At 4.4 kHz and 1.5 ms, 2 pi f tau = 41.5, so the PWM
ripple is cut to about 1/41.5 = 2.4 % of its size. The README says "1 to 2 % of the signal is
left"; that is the same order, and how large the ripple is before filtering is not stated, so do
not rely on the exact figure.

Because tau depends on where the trimmer ends up, the README says to re-pick C1 afterwards:
C1 is about 1.5 ms / RV1. Its examples: 330 kOhm with 4.7 nF, 68 kOhm with 22 nF, and 150 kOhm
with 10 nF. Measure RV1 out of the circuit.

### 2.6 Why the follower (U1)

The README says the PYNQ's analog input loads the signal, like about 3.3 kOhm to ground. A 150 kOhm
source feeding a 3.3 kOhm load would be divided down to roughly 2 % of its value (3.3 / (150 + 3.3)),
and the load would change the filter too. The follower has a very high input resistance, so SENSE is
not disturbed, and a low output resistance, so it can drive A1.

The LM324 is chosen because its inputs and output can reach 0 V on a single supply. The README
explains why an LM741 does not work: on one supply its inputs must stay 2 to 3 V above the
negative rail and its output cannot go below about 1 to 1.5 V, so it cannot follow a 0 to 3 V signal.

The three spare sections of the LM324 are wired as followers with their + input on GND, "as the
datasheet advises" (README). That stops unused sections from oscillating.

### 2.7 Where this 0 to 3.3 V goes

`adc_read_channel()` returns a voltage between 0.0 and 3.3 V (libpynq `adc.h`). The PYNQ board
manual (`docs/pynq/io-map.md`) says the analog pins have a divider so the converter chip itself sees
0 to 1 V for 0 to 3.3 V in; the library hides that and gives the value in volts.

## 3. The program

### 3.1 The files

| File | What it is for |
| --- | --- |
| `firmware/main.c` | The program that runs on the board: start-up, the 1 kHz sampling thread, sending on the UART, buttons, the LCD calls, `rr.csv`, the status line. |
| `firmware/beat.c`, `beat.h` | The beat detector. Plain C that never touches libpynq. It gets (time, voltage) pairs and answers "is this a beat?", "what is the BPM?", "what is the trend?". Because it has no board code, the same file also runs in the laptop tests and in the web simulator. |
| `firmware/ui.c`, `ui.h` | The LCD screen: the live view and the R-R plot. |
| `firmware/Makefile` | Includes libpynq's shared make files, adds `-Werror` (a warning stops the build) and `-lpthread` (links the thread library). |
| `tests/test_beat.c`, `tests/Makefile` | Runs the detector on simulated and recorded signals on a laptop (section 5). |

The reason for splitting `beat.c` out is stated in its header: "No libpynq in here, so the same
code runs on the board, in the tests and in the web simulator".

Why 1 kHz? (README, "Why 1 kHz") The fastest thing the detector must see is the R wave of the
simulated ECG: 2 of the 101 steps of one beat, which is 5 ms at 240 BPM. Reading every 1 ms puts
5 readings on it. The sampling rule (Nyquist) says to sample at more than twice the highest
frequency you care about; the R wave has content up to about 1 / (2 x 5 ms) = 100 Hz, so the
minimum is 200 Hz and 1 kHz is 5 times that.

### 3.2 Start-up: `main()` in `main.c`

First, the settings at the top of the file. A line like `#define NAME value` is a macro: before the
compiler runs, every `NAME` in the file is replaced by `value`. It is a named constant with no
variable behind it.

```c
#define HB_ADC     ADC1          /* analog input = pin IO_A1 */
#define HB_UART    UART0
#define HB_TX_PIN  IO_AR1
#define HB_TX_FUNC SWB_UART0_TX
#define SAMPLE_US     1000       /* 1 kHz */
#define SEND_MS       100
```
`main.c:43-49`

`ADC1`, `UART0`, `IO_AR1` and `SWB_UART0_TX` are names from libpynq. `ADC1` is the analog channel that
belongs to pin A1. `SAMPLE_US` is the sample period in microseconds: 1000 us = 1 ms = 1 kHz.

The program starts like this (`main.c:174-200`):

```c
signal(SIGINT, on_signal);
signal(SIGTERM, on_signal);
pynq_init();
adc_init();
buttons_init();
switchbox_set_pin(HB_TX_PIN, HB_TX_FUNC);
uart_init(HB_UART);
uart_reset_fifos(HB_UART);
```
`main.c:192-200`

| Call | What it does |
| --- | --- |
| `signal(SIGINT, on_signal)` | When you press Ctrl+C (SIGINT) or the program is told to end (SIGTERM), run `on_signal` instead of dying at once. `on_signal` (`main.c:70-73`) only sets `stop = 1`. All loops check `stop`, so the program ends cleanly. |
| `pynq_init()` | libpynq: sets up access to the FPGA's hardware blocks and the pin switchbox. Must be called first. |
| `adc_init()` | libpynq: prepares the analog-to-digital converter. |
| `buttons_init()` | libpynq: makes the board's buttons readable. |
| `switchbox_set_pin(IO_AR1, SWB_UART0_TX)` | The PYNQ's FPGA can connect any of its internal blocks to many pins. This one connects the transmit line of UART0 to pin AR1. Without it, nothing would come out on AR1. |
| `uart_init(UART0)` | Prepares the serial port UART0 (libpynq: 4096-byte buffer). |
| `uart_reset_fifos(UART0)` | Empties the UART's hardware queues so no old bytes get sent. |

The speed of the UART is not set by this program. According to `submodules/communication/README.md`
and `docs/pynq/board-facts.md` it is fixed in the FPGA's bitstream at 9600 baud, 8 data bits, no
parity, 1 stop bit ("8N1").

Next the display (`main.c:202-211`). `find_font` looks for the font files, because "the display library
ends the program when a font file is missing" (comment, `main.c:126`). If the fonts are not found, the
program prints a message and runs without display. Then `beat_init(&det)` clears the detector,
`new_run()` clears the R-R list and opens `rr.csv`, and the sampling thread is created:

```c
if (pthread_create(&thread, NULL, sampler, NULL) != 0) {
```
`main.c:215`

`pthread_create` starts a second flow of execution that runs the function `sampler` at the same
time as `main`. It returns 0 if it worked, so `!= 0` means failure, and the program cleans up and
quits. The `&` passes the *address* of the variable `thread`, so the function can fill it in. A
function that takes an address like this is how C returns extra values.

Why a thread? (`main.c:3-8`, and README) Drawing the LCD takes tens of milliseconds. In one single
loop, the sampling would stall during each drawing, and at 240 BPM about one beat in ten would be
lost (the "LCD stalls" scenario in the tests shows this on a model). With a thread, the sampling
goes on while the main loop draws.

### 3.3 Data shared between the two threads

```c
static volatile sig_atomic_t stop = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct beat det;
```
`main.c:56-60`

Three C keywords appear here for the first time.

- `static` on a global variable or function means "private to this file". Nobody else can link to it.
  (`static` inside a function, as in `find_font`, means something else: the variable keeps its
  value between calls. Both uses are in this file.)
- `volatile` tells the compiler "this can change behind your back, always read it from memory". The
  signal handler changes `stop` while the loops are running; without `volatile`, the compiler might
  read `stop` once and keep it in a register, and the loop would never end. `sig_atomic_t` is a
  type that is guaranteed to be read and written in one piece, which is what signal handlers need.
- A *mutex* (`pthread_mutex_t`) is a lock. A thread calls `pthread_mutex_lock(&lock)` before
  touching the shared data and `pthread_mutex_unlock(&lock)` when done. If the other thread holds the
  lock, the caller waits. This keeps the main loop from reading `det` while the sampler is half-way
  through changing it. `PTHREAD_MUTEX_INITIALIZER` sets up a mutex ready for use.

The shared variables are the detector `det`, the signal strip for the LCD (`wave`, `wave_beat`,
`wave_head`), the lowest and highest voltage of the last second (`vmin`, `vmax`), a counter `late`, and
the R-R list (`rr_t`, `rr_ms`, `rr_n`). All are touched only under the lock. (`stop` is the exception: it
needs no lock because it is only ever set to 1.)

### 3.4 The sampling thread: `sampler()` in `main.c`

**Keeping time exactly.** The thread must wake every 1 ms with little drift.

```c
struct timespec next;
...
clock_gettime(CLOCK_MONOTONIC, &next);
while (!stop) {
    next.tv_nsec += SAMPLE_US * 1000;
    if (next.tv_nsec >= 1000000000) {
        next.tv_nsec -= 1000000000;
        next.tv_sec++;
    }
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);
```
`main.c:82-95`

- `struct timespec` is a struct (a bundle of named fields) with seconds `tv_sec` and nanoseconds
  `tv_nsec`. `.` reads a field of a struct; `->` (used a lot later) reads a field through a pointer.
- `clock_gettime(CLOCK_MONOTONIC, &next)` puts the current time in `next`. `CLOCK_MONOTONIC` is a
  clock that only counts upward and is not changed when someone sets the date.
- `SAMPLE_US * 1000` turns microseconds into nanoseconds (1000 ns per us): 1 000 000 ns = 1 ms.
- The `if` carries over when the nanoseconds reach one second (1 000 000 000 ns). It keeps `tv_nsec` below one
  second, because `clock_nanosleep` requires that.
- `clock_nanosleep(..., TIMER_ABSTIME, &next, NULL)` sleeps *until* the moment `next`. "Absolute" is
  the important word: a sleep of "1 ms from now" would add up small delays every round and the
  rate would drift; sleeping until fixed moments 1 ms apart does not drift. The last argument
  `NULL` means "do not tell me how much time was left if interrupted".

**One sample.**

```c
t = now_ms();
v = adc_read_channel(HB_ADC);

pthread_mutex_lock(&lock);
if (t - (next.tv_sec * 1000.0 + next.tv_nsec / 1e6) > 1.0) late++;
if (beat_sample(&det, t, v)) {
```
`main.c:97-102`

- `now_ms()` (`main.c:75-79`) returns the current time in milliseconds as a `double`:
  `ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6`. The `1000.0` (not `1000`) forces floating-point maths,
  and `1e6` is the number 1 000 000 (nanoseconds in a millisecond).
- `adc_read_channel(ADC1)` reads pin A1 and returns the voltage in volts, 0.0 to 3.3.
- Line 101 counts how many samples woke more than 1 ms later than planned (`late++`; shown in the log
  as `late`). It compares the real time `t` with the planned deadline `next`, converted to ms the same way.
- The time `t` that goes into the detector is the *real* time, not "sample number times 1 ms". The
  header of `beat.h` says why: a late sample then does not change the BPM.
- `if (beat_sample(...))`: the function returns 1 when this sample completes a beat, and in C any
  non-zero number counts as true.

**After a beat is found** (`main.c:102-110`):

```c
if (prev_beat >= 0 && det.last_beat - prev_beat < BEAT_MAX_GAP && rr_n < UI_RR_MAX) {
    rr_t[rr_n] = (float)((det.last_beat - run_start) / 1000.0);
    rr_ms[rr_n] = (float)(det.last_beat - prev_beat);
    rr_n++;
}
prev_beat = det.last_beat;
```

This keeps the "R-R interval" (the time between two beats) of every beat for the plot on the LCD
and for `rr.csv`. `&&` is "and", and it stops at the first false part. `(float)` is a cast: it
converts the double to the smaller float type, to save memory in the arrays. The time is divided
by 1000.0 to get seconds since the run started. The conditions: there is a previous beat, the gap is
less than 3000 ms, and the array (4000 entries, `UI_RR_MAX`) is not full.

**The strip for the LCD** (`main.c:111-120`):

```c
if (v < vmin) vmin = (float)v;
if (v > vmax) vmax = (float)v;
if (slot_n == 0 || v > slot_max) slot_max = (float)v;
if (++slot_n == 5) {
    wave[wave_head] = slot_max;
    wave_beat[wave_head] = (unsigned char)slot_beat;
    wave_head = (wave_head + 1) % UI_WAVE;
    slot_n = 0;
    slot_beat = 0;
}
```

The LCD does not need 1000 points per second. Every 5 readings (5 ms), the highest one is stored as
one point. `++slot_n == 5` first adds 1 to `slot_n`, then compares with 5. Keeping the *highest*
reading (not the average) means a narrow peak is not lost.

The `wave` array is a **ring buffer**: it holds the last `UI_WAVE` = 300 points (300 x 5 ms = 1.5 s).
`wave_head` is where the next point goes. `(wave_head + 1) % UI_WAVE` adds 1 and wraps to 0 after 299,
because `%` is the remainder of a division: 300 % 300 = 0. So the oldest point is always overwritten
by the newest, and no moving of data is needed. `slot_beat` remembers if a beat was found within that
5 ms slot, so the screen can draw a tick.

### 3.5 What `beat_sample()` does with one sample (`beat.c`)

This is the heart of the module. Inputs: the time `t` in ms and the voltage `v` in volts. Output: 1 if
a beat just happened. All state is in a `struct beat`, declared in `beat.h`, and passed in as a
pointer `b` (`struct beat *b`). Inside the function, `b->avg` means "the field `avg` of the struct
that `b` points to". Using a pointer means the function changes the caller's own struct instead of a
copy. A `const struct beat *b` (as in `beat_bpm`) promises the function will only read it.

`beat_init` (`beat.c:5-10`) does `memset(b, 0, sizeof *b)`: fill the whole struct with zero bytes,
where `sizeof *b` is the size of the struct. Then it sets three fields to -1, which this code
uses as a marker for "not set yet" (`below_since`, `last_beat`, `bin_start`).

The detector's idea, from the header of `beat.h`: a beat is the signal rising above a threshold that
sits partway between its recent average and its recent peak. Here are the steps in the order the
code does them.

#### Step 1: bins (`beat.c:108-118`)

```c
if (b->bin_start < 0) b->bin_start = t;
if (t - b->bin_start >= BEAT_BIN_MS && b->bin_n > 0) {
    close_bin(b);
    b->bin_start += BEAT_BIN_MS;
    if (t - b->bin_start >= BEAT_BIN_MS) b->bin_start = t; /* after a gap */
    b->bin_n = 0;
}
if (b->bin_n == 0 || v > b->bin_max) b->bin_max = v;
b->bin_sum = b->bin_n == 0 ? v : b->bin_sum + v;
b->bin_n++;
```
`beat.c:116-118`

The readings are collected in 10 ms "bins" (`BEAT_BIN_MS`). For each bin the code keeps the sum, the
count and the maximum. When 10 ms have passed, `close_bin` stores the bin's mean and maximum.
After a long gap (for example the program was stopped), the bin start is reset to now instead of
trying to catch up.

`x ? a : b` is the ternary operator: if `x` is true the result is `a`, otherwise `b`. Line 117 means:
if this is the first reading of the bin, the sum is just `v`; otherwise add `v` to the sum.

#### Step 1b: the averages (`close_bin`, `beat.c:37-55`)

```c
b->mean[b->next_bin] = b->bin_sum / b->bin_n;
b->max[b->next_bin] = b->bin_max;
b->next_bin = (b->next_bin + 1) % BEAT_BINS;
...
for (i = 1; i <= have; i++) {
    k = (b->next_bin - i + BEAT_BINS) % BEAT_BINS;
    if (i <= BEAT_AVG_BINS) sum += b->mean[k];
    if (b->max[k] > peak) peak = b->max[k];
}
b->avg = sum / (have < BEAT_AVG_BINS ? have : BEAT_AVG_BINS);
b->peak = peak;
b->threshold = b->avg + BEAT_LEVEL * (b->peak - b->avg);
```

The bins sit in two ring buffers of `BEAT_BINS` = 1000 entries (1000 x 10 ms = 10 s). Same trick as
the LCD strip: `next_bin` is where the next bin goes, and `% BEAT_BINS` wraps it around. In the
loop, `i = 1` is the newest closed bin. The newest is at `next_bin - 1`, so `k = next_bin - i` walks
backwards. Adding `BEAT_BINS` before `%` keeps the number from going negative (a negative number
with `%` gives a negative remainder in C). The loop reads at most `have` bins: only as many as exist so far.

- **avg**: the mean of the bin means over the last `BEAT_AVG_BINS` = 200 bins = 2 s. Two seconds
  is a whole beat even at 30 BPM (`beat.h`).
- **peak**: the highest bin maximum over all 1000 bins = 10 s. The header says why 10 s and not
  less: "with amplitude variation three dim beats in a row would pull a shorter peak down under a
  bright glitch".
- **threshold** = avg + 0.40 x (peak - avg). `BEAT_LEVEL` = 0.40. The README says all tests pass
  for values from 0.37 to 0.42. It is placed above the average so that the ECG's shoulder, P and T waves
  and the setup's glitches stay under it.

The line `have < BEAT_AVG_BINS ? have : BEAT_AVG_BINS` is the ternary again: "the smaller of the two".

(The comment above `close_bin`, `beat.c:36`, says "peak over the last 3 s". The code and `beat.h`
use 10 s. The comment is out of date.)

#### Step 1c: the trend timer (`beat.c:120-125`)

Every 500 ms (`TREND_EVERY_MS`) `update_trend` is called to record one BPM value (see 3.7).
`trend_next == 0` is used as the "not started" marker.

#### Step 2: is there a signal yet? (`beat.c:127-133`)

```c
if (b->bins_seen < BEAT_START_BINS || b->peak - b->avg < BEAT_MIN_SWING) {
    b->armed = 0; ... return 0;
}
```

No beats are looked for until 100 bins (1 s) have been seen (`BEAT_START_BINS`), or while the
peak is less than 0.05 V (`BEAT_MIN_SWING`) above the average, meaning there is no real signal (the
sensor is dark or unplugged). `||` is "or". In this case the function also remembers `last_t` and
`last_v` and returns 0.

#### Step 3: arming (`beat.c:135-145`)

```c
if (v < b->avg) {
    double need = BEAT_ARM_MIN;
    if (b->n_intervals > 0) need = BEAT_ARM_PART * typical_interval(b);
    if (need < BEAT_ARM_MIN) need = BEAT_ARM_MIN;
    if (need > BEAT_ARM_MAX) need = BEAT_ARM_MAX;
    if (b->below_since < 0) b->below_since = t;
    if (t - b->below_since >= need) b->armed = 1;
} else {
    b->below_since = -1;
}
```

A beat only counts if the signal first stayed *below the average* for a while. That is "arming".
It stops the glitches and the double peaks of the ECG from being counted twice. How long: 12 % of
the typical interval (`BEAT_ARM_PART`), but at least 25 ms and at most 60 ms (`BEAT_ARM_MIN`,
`BEAT_ARM_MAX`). The header says "longest glitch is 40 ms" for the upper limit. The two `if`
lines that follow the calculation are a "clamp": they keep `need` between 25 and 60. `below_since` is
the time the signal went below the average, and -1 means "it is above now".

Example (arithmetic from the constants): at 120 BPM the interval is 500 ms; 12 % of that is 60 ms,
so `need` = 60 ms, which is exactly the upper limit. At 240 BPM the interval is 250 ms, 12 % is 30 ms.

#### Step 4: the beat itself (`beat.c:147-163`)

```c
if (b->armed && b->last_v < b->threshold && v >= b->threshold) {
    double tc = b->last_t + (b->threshold - b->last_v) / (v - b->last_v) * (t - b->last_t);
    b->armed = 0;
    if (b->last_beat < 0 || tc - b->last_beat >= BEAT_REFRACTORY) {
```

The test reads: armed, and the previous reading was below the threshold, and this one is at or above
it. That is a "rising crossing". The line with `tc` finds when the signal crossed, *between* the two
readings, by straight-line (linear) interpolation: the fraction of the way is
(threshold - last_v) / (v - last_v), multiplied by the time between the readings. That is how the
beat time is known to a fraction of a millisecond, better than the 1 ms sample steps. The division
cannot be by zero because `last_v < threshold <= v` guarantees `v > last_v`.

The second condition is the "refractory period" (`BEAT_REFRACTORY` = 200 ms): nothing counts within
200 ms of the last beat, because that would be faster than 300 BPM.

When a beat counts (`beat.c:152-162`): the time since the last beat, `ms`, is stored as an
"interval" with `add_interval` if it is at most 3000 ms (`BEAT_MAX_GAP`). If it is longer, the list of
intervals is dropped (`n_intervals = 0`) and starts over. The first beat ever has no interval. `beats` counts
all beats, and `found = 1` is returned. Note `int first = b->last_beat < 0;`: a comparison gives 1 or 0
in C, so `first` is a yes/no flag.

`add_interval` (`beat.c:57-66`) keeps the last 16 intervals. When full, `memmove` slides the array one place
to the left. `b->interval + 1` is pointer arithmetic: the address of element 1, and `memmove` copies
`(16 - 1) * sizeof(double)` bytes from there to the start. `memmove` (and not `memcpy`) because the source and
the destination overlap. Each interval also stores the time it ended (`interval_end`).

### 3.6 From beats to BPM: `typical_interval()` and `beat_bpm()` (`beat.c`)

```c
double beat_bpm(const struct beat *b, double now) {
    if (b->last_beat < 0 || now - b->last_beat > BEAT_MAX_GAP || b->n_intervals < 3) return 0;
    return 60000.0 / typical_interval(b) * BEAT_SETUP_FIX;
}
```
`beat.c:170-173`

It returns 0 ("no BPM") if there was no beat, if the last beat was more than 3 s ago, or if there are fewer
than 3 intervals. Otherwise: 60 000 ms per minute divided by the typical interval in ms gives beats per
minute. Then it is multiplied by 1.01 (`BEAT_SETUP_FIX`). The reason, from `beat.h` and the README: the
setup plays a beat as 101 steps of 600/BPM ms, so its LED runs 1 % slower than the number on its own screen
(team 32's recordings). The module shows the setup's number, so it corrects by 1 %.

`typical_interval` (`beat.c:14-34`) works in three steps.

1. Choose which intervals to use: the ones that ended in the last 4 s (`BEAT_USE_MS`), but at least the last 5
   (`BEAT_USE_MIN`). The loop at lines 18-21 walks back from the newest interval until it finds one that is
   old enough and has already counted at least 5.
2. Sort those intervals into the small array `s`. Lines 22-27 are an *insertion sort*: for each new value
   `x`, shift larger ones one place to the right, then drop `x` into the gap.
3. If there are 5 or more, drop the shortest and the longest (`s[0]` and `s[n-1]`) and average the rest
   (`sum / (n - 2)`), else average all.

Dropping the extremes means one bad interval does not move the BPM, and the setup's beat-to-beat rate
variation of +-8 % (per `beat.h`) averages out.

(The comment on line 12 says "the last 3 s", but the constant is 4000 ms, so it is 4 s.)

### 3.7 The trend: `update_trend()` (`beat.c:68-103`)

Every 0.5 s the current BPM is stored in `trend_bpm[]`, a list of the last 16 values, so it spans
about 8 s (`TREND_POINTS` x `TREND_EVERY_MS`). If there is no BPM at that moment the list is cleared
and the trend is "unknown". Nothing is decided until the list has all 16 values, so after the BPM first
appears it takes about 8 s for the trend to show.

Then it fits a straight line through the 16 points with the "least squares" formula: the slope is
sum((x - mean_x)(y - mean_y)) / sum((x - mean_x)^2), where x is the time in seconds
(`i * TREND_EVERY_MS / 1000`) and y the BPM. The slope is in BPM per second (`b->slope = sxy / sxx`).

```c
if (b->slope > TREND_UP) b->trend = TREND_RISING;
else if (b->slope < -TREND_UP) b->trend = TREND_FALLING;
else if (b->slope < TREND_FLAT && b->slope > -TREND_FLAT) b->trend = TREND_STABLE;
else if (b->trend == TREND_UNKNOWN) b->trend = TREND_STABLE;
```
`beat.c:99-102`

Above +0.6 BPM/s is "rising", below -0.6 "falling". Between -0.3 and +0.3 is "stable". Between 0.3
and 0.6 (either sign) nothing changes: the trend keeps its previous value, unless it was unknown, in which
case it becomes stable. That gap is called hysteresis; it stops the display from flickering between
two states when the slope hovers near one limit.

`enum trend { TREND_UNKNOWN, TREND_STABLE, TREND_RISING, TREND_FALLING };` (`beat.h:51`) is an enum: a
type whose values are names that the compiler numbers 0, 1, 2, 3. `trend_name()` turns a value into text
with a `switch`.

### 3.8 The state: `beat_state()` (`beat.c:175-180`)

It gives a word for the LCD and the log:

| State | When |
| --- | --- |
| STARTING | fewer than 100 bins (1 s) seen |
| NO SIGNAL | peak less than 0.05 V above the average |
| SEARCHING | there is a signal but no valid BPM yet (or none for 3 s) |
| OK | a valid BPM exists |

### 3.9 The main loop (`main.c:226-326`)

After the thread starts, the main thread loops until `stop`:

```c
next_send = next_display = next_log = next_rr = now_ms();
while (!stop) {
    ...
    pthread_mutex_lock(&lock);
    bpm = beat_bpm(&det, now);
    st = beat_state(&det, now);
    tr = det.trend;
    ...
    pthread_mutex_unlock(&lock);
```
`main.c:226-240`

`a = b = c = x;` assigns to all of them (right to left). It takes one quick snapshot of the detector
inside the lock and then works with the copies, so the lock is held only for a moment. At the end of the
loop there is `sleep_msec(10)` (libpynq: wait 10 ms), so it runs about every 10 ms.

The loop does five jobs, each on its own timer. Notice the pattern `next_x += PERIOD`: the next
deadline is the previous deadline plus the period, not "now plus the period", so there is no drift.

| Job | How often | What |
| --- | --- | --- |
| send BPM | every 100 ms (`SEND_MS`) | `snprintf` the BPM to text and send it (section 4) |
| buttons | every loop | BTN0: switch LCD view. BTN1: start a new run |
| rr.csv and R-R plot | when new beats exist | append lines to the file; redraw plot every 2 s |
| LCD | every 250 ms (`DISPLAY_MS`) | copy the strip, call `ui_update` |
| status line | every 1000 ms (`LOG_MS`) | one `printf` with state, BPM, trend, signal range, threshold, counters |

**Sending** (`main.c:242-250`):

```c
if (now >= next_send) {
    if (bpm > 0) {
        char msg[24];
        snprintf(msg, sizeof msg, "%.5f\n", bpm);
        if (send_text(msg)) sent++;
        else dropped++;
    }
    next_send += SEND_MS;
}
```

`snprintf(buffer, size, format, values...)` writes text like `printf` does, but into the character array
`msg`, and never more than `sizeof msg` = 24 bytes (so it cannot overflow). The format string `"%.5f\n"`
means: `%f` print a floating-point number, `.5` with exactly 5 digits after the decimal point, and `\n` a
newline character. If it worked, the `sent` counter goes up; if not, `dropped`.

`send_text` (`main.c:147-158`) sends one character at a time:

```c
for (i = 0; msg[i] != 0; i++) {
    int waited = 0;
    while (!uart_has_space(HB_UART)) {
        if (++waited > UART_WAIT_MS) return 0;
        sleep_msec(1);
    }
    uart_send(HB_UART, (uint8_t)msg[i]);
}
```

In C a string ends with a zero byte, so `msg[i] != 0` means "not at the end yet". `uart_has_space`
(libpynq) says whether the transmit queue can take another byte. If not, the program waits 1 ms
(`sleep_msec(1)`) and tries again, up to 5 times (`UART_WAIT_MS`); then it gives up on this whole
message and returns 0. `uart_send(HB_UART, byte)` puts one byte in the queue; the hardware sends it
out on the wire. `(uint8_t)` is a cast to an unsigned 8-bit number, which is what a byte is.

**Buttons** (`main.c:252-269`): `btn[i]` remembers the state from the previous loop. The test
`b && !btn[i]` means "pressed now, not pressed before", so each press triggers once, not repeatedly while held.
`get_button_state(i)` returns 1 (`BUTTON_PUSHED`) or 0. `view = !view` toggles the view between
0 and 1 (`!` turns 0 into 1 and non-zero into 0).

**The log line** (`main.c:315`): the format `"%-9s bpm %6.1f %-7s | signal %.3f..%.3f V threshold %.3f | sent %lu dropped %lu late %lu\n"`.
In a format, `%-9s` prints a string padded to 9 characters, left-aligned (the `-`); `%6.1f` a number
at least 6 characters wide with 1 decimal; `%lu` an `unsigned long`. The line is the one you use to
tune the trimmer (README: the signal's top should be about 2.5 V).

**`rr.csv`** (`main.c:272-287`): the main loop copies new R-R entries from the shared arrays under the lock
(`copy_t`, `copy_ms`), then writes them outside the lock, so file writing never blocks the sampler. The
line format `"%.3f,%.1f\n"` writes the time in s with 3 decimals and the interval in ms with 1, under the header
`time_s,rr_ms`. `new_run()` (`main.c:160-172`) tries `rr.csv` in the current folder, then
`/home/student/rr.csv` (for a program started at boot from another folder). The stop at the end
(`main.c:328-337`) waits for the thread (`pthread_join`), closes everything in the opposite order of
the set-up, and prints `stopped cleanly`.

`find_font` (`main.c:128-144`) uses two `static char path[2][256]` buffers and a `which` that flips
between them. They are `static` so that the returned pointer stays valid after the function returns. There
are two buffers because the caller calls it twice (16 px font and 32 px font) and keeps both pointers.
`getenv("RYB_FONT_DIR")` reads an environment variable, `access(path, R_OK)` returns 0 if the file is
readable, and `"%s/%s"` splices two strings.

### 3.10 The LCD code: `ui.c`

The display is 240 x 240 pixels. Colors are 16-bit values from libpynq (`RGB_GREEN` is 0x07e0).
A few details:

- `px()` (`ui.c:11-15`) clamps a number into 0..239, because the header says libpynq ends the whole
  program when something is drawn outside the screen.
- `text()` (`ui.c:18-25`) draws a line of text only if it changed since last time. The format
  `"%-*.*s"` pads or cuts the text to exactly `width` characters: `-` left-aligned, the first `*` is a
  width taken from the argument list, `.*` is a maximum length taken from the next one. The padding with
  spaces erases the old, longer text. The last drawn text is kept in `ui->shown[line]`.
- In `ui_update` (`ui.c:38-80`) the strip is scaled so its lowest and highest voltage fill the box:
  `y = WAVE_Y1 - (int)((v - lo) / (hi - lo) * (WAVE_Y1 - WAVE_Y0))`. The `(int)` cast drops the decimals.
  The screen's y axis grows downward, hence `WAVE_Y1 -`. A threshold line is drawn the same way.
- `ui_rr` (`ui.c:96-147`) draws the R-R plot. For each pixel column it keeps only the smallest and largest
  y, and draws one vertical line, so the drawing costs the same however long the run (comment, `ui.c:87`).
  Axes are rounded up to whole 100 ms and whole 60 s by `round_up()`.

## 4. What goes out

### 4.1 On the wire (UART0 TX, pin AR1)

Per the README and `submodules/communication/README.md`: text, format `"%.5f\n"`, every 100 ms, only
while there is a BPM, 9600 baud 8N1. The decision board reads the BPM on its UART0 RX. For example
the README's `"120.00226\n"` is 10 bytes:

| Byte | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Character | `1` | `2` | `0` | `.` | `0` | `0` | `2` | `2` | `6` | newline |
| ASCII, hex | 31 | 32 | 30 | 2E | 30 | 30 | 32 | 32 | 36 | 0A |

- There is no header, no checksum and no length byte. The newline ends the number.
- The zero byte that ends the C string is not sent (the loop stops before it).
- The length depends on the number of digits before the point: `99.50000\n` is 9 bytes, `120.00226\n` is
  10 (this follows from the format; the docs do not state it).
- At 9600 baud each byte takes 10 bits on the wire (1 start, 8 data, 1 stop), so about 1.04 ms per byte
  and about 10.4 ms for the 10-byte message. That fits easily in the 100 ms.
- The receiver, per the communication README, "keeps digits, `.` and `-`, takes any other byte as the end
  of a number, and drops a number outside the accepted range" (60 to 240 for the BPM).
- The trend is **not** sent. It is only on the LCD and in the log (see section 7).

### 4.2 On the LCD

Live view (BTN0 toggles to the plot), top to bottom (`ui.c:38-80`):

| Line | Content |
| --- | --- |
| 1 | `HEARTBEAT  <state>` in white (STARTING, NO SIGNAL, SEARCHING or OK) |
| 2 | the BPM in large digits (`%3.0f`, a rounded whole number, three characters wide), or ` --` if there is none; green when valid, yellow when not |
| 3 | `BPM <trend>` (STABLE, RISING, FALLING or `--`), same colour |
| strip | the last 1.5 s of the signal in cyan, the threshold as a grey line, a short red tick at each detected beat |
| bottom | `lo-hiV  1.5s  tx N` : lowest and highest voltage in the strip, and the number of messages sent (`sent` modulo 100000, so it wraps to 0 after 99999) |

R-R plot (after BTN0): title `R-R INTERVAL n beats`, the R-R interval in ms (vertical) against the time in s
since the run started (horizontal), both axes labelled and scaled to the data, one green vertical line per
pixel column. BTN1 starts a new run: it clears the plot and `rr.csv` (press it when the calming run starts,
README).

## 5. How it is tested

`make test` at the top, or `make -C submodules/heartbeat/tests`, builds `tests/test_beat.c` together with
`beat.c` and the model in `sim/engine.c`, and runs it on the laptop. No board is involved.

The scenarios (`tests/test_beat.c`):

- Steady rates of 60, 120, 180 and 240 BPM, for square and ECG LED shapes, plain and with
  glitches, amplitude variation and rate variation.
- The setup's sweeps (5 BPM steps every 2 s): 60 up to 240, and 240 down to 60, checking the trend.
- Team 32's ten recordings of the real LED, played through the model of our circuit.
- No light on the sensor: no beats, no BPM, state `NO SIGNAL`.
- "LCD stalls": the same, but with the sampling stopped during LCD drawing. It is only shown, not
  checked; it is the evidence for the sampling thread.

A scenario passes when at most 2 % of the beats are missed, at most 2 % are false, and the BPM is within 5 of
the setup's number in at least 90 % of the checks (80 % within 3 % when the rate varies per beat).
README: about 3500 beats, none missed, none false in the recordings. Remember all of this is on a
model: nothing here has run on a real board.

## 6. Other circuits that were considered

`hardware/proposals/` holds B (a phototransistor with a trimmer and 470 nF straight into A1, no chip) and C
(photodiode plus a Schmitt-trigger inverter chip into a digital pin AR2; would need new firmware that counts
edges). The README compares them in a table with simulation results. This guide only describes A, the
recommended circuit.

## 7. Things we do not know yet

From the README and the code:

- **Nothing has run on a board.** The circuit is not built, and the program is "not yet run on a board".
- The real photodiode current, the trimmer position and the real tau are not known. Gain, tau, ambient
  light and noise in the simulation are "our estimates" (`hardware/README.md`).
- Whether the 10 nF / 1.5 ms filter attenuates the narrowest part of the ECG (the R wave, 5 ms at 240 BPM)
  on the real circuit is not stated in the docs. The simulation with the same tau still passed.
- The LED's colour is unknown (that matters only for proposal B).
- Whether the board's `adc_read_channel` call really delivers a reading every 1 ms is not measured. The
  program counts late samples (`late` in the log) so you can check it on the board.
- The trend is computed but not sent to the decision board (see below).

### Notes on the code (checked 7 December 2026)

- Two comments in `beat.c` said "the last 3 s"; they now say 10 s (peak) and 4 s (intervals), as
  the code does.
- `docs/specs/signal-specs.md` lists a `BPM_TREND` signal and a `uint8` BPM. That table is team
  32's proposal, not our format (its first line says so). We send only the BPM, as text.
- The decision board accepts 60 to 240 BPM; the heartbeat program does not limit its own output
  to this range. Whether a value just above 240 can occur on the real setup is not known.
