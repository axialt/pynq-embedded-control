# How the decision-making module works (a beginner's guide)

This guide explains the program on the decision-making board: what it does, how it reads the
other boards, how it decides, and what it sends out. It assumes you know basic C (variables,
`if`, loops, arrays, functions, `printf`). Everything beyond that is explained where it first
appears.

Files (all in `submodules/decision-making/`):

| File | What it holds |
| --- | --- |
| `firmware/decide.h` | the `#define` numbers, the structs, the function list |
| `firmware/decide.c` | the whole "brain": stress estimate, search algorithm, simulated baby, text parser. No libpynq, so it also runs on a laptop |
| `firmware/decision_making.c` | `main`: reads the UART pins, calls the brain once per second, sends the region, draws the LCD |
| `tests/test_decide.c` | laptop tests |

`file:line` references below are to the files as they were on 5-6 Dec 2026. If you edit the files,
the line numbers will drift.

## 1. What the module does

The module is the "brain" of the cradle. Every second it looks at the baby's heart rate (from the
heartbeat board) and crying loudness (from the crying board), turns them into one number, the
stress, and decides which rocking motion the cradle should use next. It sends that choice to the
motor board.

The problem: the cradle has 5 frequencies (F1 to F5) and 5 amplitudes (A1 to A5), so 25 possible
motions. Each motion ("cell") has a hidden stress level K1 to K9 (Main Document, Chapter 4 and
Figure 4). The baby starts in the worst cell, F5 A5 (K9). Exactly one path of neighbouring cells
leads K9, K8, ... K1, and K1 is always F1 A1. We do not know the matrix, so the program has to
find the path by trying cells and watching the baby. The rubric asks for a calm baby in under
10 minutes (`docs/specs/demo-rubric.md`), and moving to a cell that is much calmer than the baby's
current state "panics" the baby (Main Document, Figure 3), which costs time.

## 2. The inputs: from text to a stress number

### 2.1 What arrives

The heartbeat board sends the heart rate in BPM as text such as `72.00000\n` on UART0 (pin `IO_A0`).
The crying board sends the loudness in percent the same way on UART1 (pin `IO_A2`). The format
`"%.5f\n"` comes from `submodules/communication/README.md`. A UART is a serial line: one byte at a
time, here at 9600 baud (same README). The board's hardware keeps arriving bytes in a small queue
(the FIFO) until the program reads them.

### 2.2 The parser (`input_byte`)

A separate **thread** called `reader` (in `decision_making.c`) reads every waiting byte and hands
it to `input_byte`. A thread is a part of the program that runs on its own, next to the main loop.
It is needed because the UART keeps only 16 received bytes, and the main loop sleeps 100 ms and
draws the screen, while the crying board sends about 20 bytes every 100 ms. The thread empties
both queues every 1 ms:

```c
while (keep_reading == 1) {
    pthread_mutex_lock(&input_lock);
    while (uart_has_data(UART0)) {
        input_byte(&hr, uart_recv(UART0));
    }
    while (uart_has_data(UART1)) {
        input_byte(&cry, uart_recv(UART1));
    }
    pthread_mutex_unlock(&input_lock);
    sleep_msec(1);
}
```

- `pthread_mutex_lock` / `unlock`: a **mutex** is a lock that only one thread can hold at a time.
  The main loop takes the same lock before it reads `hr` or `cry`, so it never sees a reading that
  is only half added.
- `keep_reading` is `volatile`: it tells the compiler that another thread changes it (main sets it
  to 0 when BTN3 stops the program), so it must really read it every time round the loop.

- `uart_has_data(UART0)` returns true if the receive queue holds at least one byte.
- `uart_recv(UART0)` takes one byte out of the queue (it would wait if empty, which is why the
  `while` checks first).
- `&hr` is the address of the `struct input` called `hr`. A **struct** groups related variables
  (here: the text collected so far, the readings, the limits) under one name. The function gets
  a **pointer** to it, so it can change the original instead of a copy.

Inside `input_byte` (`decide.c:569-604`) the pointer is called `in`, and `in->len` means "the field
`len` of the struct that `in` points to" (`->` is the pointer version of the `.` dot).

The parser works one character at a time:

```c
if ((c >= '0' && c <= '9') || c == '.' || c == '-') {     // decide.c:572
    if (in->len < 15) { in->text[in->len] = c; in->len = in->len + 1; }
    else { in->len = 0; }
    return;
}
```

A digit, a dot or a minus sign is added to the text buffer `in->text` (16 characters, so at most
15 plus the end marker). If the number gets too long (more than 15 characters) the buffer is
emptied and the number is lost. Any other byte (normally the newline `\n`) means "the number is
finished": the buffer is closed with `'\0'` (the end-of-string marker in C), converted with
`atof` (text to `float`), and checked. Garbage bytes in the middle of a line also end a number, so
they cannot build a long wrong number, and an empty buffer is ignored (`decide.c:581`).

### 2.3 The edge clamp

A sensor that works at the edge of its range may read slightly outside it. The comment at
`decide.c:587-588` gives the example of a baby at rest measuring 59.8 BPM when the lowest valid
value is 60. So (`decide.c:589-597`):

| Reading | What happens |
| --- | --- |
| inside the range | kept as is |
| up to 10 % of the range outside it | held at the edge (59.8 becomes 60) |
| further outside | thrown away as nonsense |

The ranges are in `decide.h:12-15`: heart rate 60 to 240 BPM (Main Document Section 2.1) and
crying 10 to 100 % (the crying graph in Section 2.2 reaches down to 10 %; the program takes 10 as the
lowest). 10 % of the heart-rate range (180 BPM wide) is 18 BPM, so 42 to 258 BPM is still accepted;
for crying (90 wide) it is 9, so 1 to 109 %.

### 2.4 The median per second

Several readings arrive each second (the heartbeat board sends one every 100 ms; the crying board 20 per second, and `INPUT_MAX` is 64 so there is room). They are stored in `in->values[]`. Once per second `main`
calls `input_average` (`decide.c:609-625`), which returns the **median**: the middle value after
sorting. A median ignores a single wild value, while a mean (average) would be dragged by it. The
comment at `decide.c:606-608` says why this was chosen: a corrupted byte once still parsed as an
in-range number and made the mean look like a panic.

```c
for (i = 1; i < n; i++) {              // insertion sort, decide.c:613
    float x = in->values[i];
    for (j = i; j > 0 && in->values[j - 1] > x; j--) {
        in->values[j] = in->values[j - 1];     // shift bigger values up
    }
    in->values[j] = x;                 // drop x into the gap
}
if (n > 0) {
    avg = (n % 2) ? in->values[n / 2] : (in->values[n / 2 - 1] + in->values[n / 2]) / 2.0f;
}
```

Insertion sort is simple: each new value slides left past the larger ones. `qsort` is not used.
The last line uses the **ternary operator** `cond ? a : b`, a one-line `if/else` that gives a value.
`n % 2` is the remainder after dividing by 2, so it is true (non-zero) for an odd count: take the
middle value. For an even count, take the mean of the two middle values. With no readings the
result stays `NO_READING` (-100, `decide.h:36`), a value that no real reading can have. The `f`
after `2.0` makes it a `float` constant.

### 2.5 From readings to stress

`estimate_stress` (`decide.c:27-65`) is called every second with the heart rate and crying values.

| Conversion | Formula | Source |
| --- | --- | --- |
| heart rate to stress | `S = BPM / 2 - 20` (`decide.c:10`) | Main Document Figure 1: 60 BPM at 10 %, 240 BPM at 100 %. The README writes it the other way round, `BPM = 2 S + 40`, which gives the same two end points |
| crying to stress | `S = 10 + 40 * (vol - 10) / 90` (`decide.c:17`) | Figure 2: loudness 100 % means S of 50 or more, so the crying only covers stress 10 to 50 |

The code returns `STRESS_INVALID` (-1) when a value is out of range, so negative means "no valid
stress".

Which one is used? The heart rate, whenever it is valid (`decide.c:58-60`). The crying is only a
fallback when the heart rate is missing that second, and only if it is below 95 % (`CRY_SATURATED`,
`decide.h:16`): above that the loudness is stuck at its maximum, so it cannot tell stress 50 from
stress 100. The comment at `decide.c:55-57` and the README say the crying is too coarse to steer
by: it saturates above S = 50 (Main Document Section 2.2) and the crying board of the system test answers in
steps of about 10 s (README, not checked here).

The function also counts seconds in a row without a valid heart rate (`hr_invalid_count`) and
without valid crying (`cry_invalid_count`), up to `MAX_INVALID` = 3. Its pattern
`else if (count < MAX_INVALID) count = count + 1;` stops counting at 3.

## 3. The algorithm

### 3.1 The big idea

From any cell on the path, only two neighbours could be lower: F-1 (one frequency region down)
or A-1 (one amplitude region down). One of them is the next cell on the path (K one lower). The
other has the *same* K as the current cell (Main Document, Chapter 4: "the other column will have the same
number"), so moving there changes nothing. So a trial ends in one of two ways:

- the stress falls: right cell, keep it;
- nothing happens: wrong cell, go back and try the other one.

The only trouble is that the baby (and the heart-rate sensor) needs time to react, and moving
while the baby is still adjusting can trigger a panic. So the program only starts a trial when the
readings are steady, and it judges the trial as soon as the answer is clear.

### 3.2 The matrix and the `-1`

The simulated baby stores its matrix as `int matrix[5][5]` (`decide.h:101`). A C array of size 5 has
indexes 0 to 4, but the regions are named 1 to 5. So the program writes `matrix[A - 1][F - 1]`
(`decide.c:516`): the row is the amplitude, the column is the frequency, and both are shifted by
one. K1 is therefore `matrix[0][0]` and K9 `matrix[4][4]`. The same convention is used for the list of
failed cells, `failed[A-1][F-1]` (`decide.h:75`). Be careful: the row comes first, so it is `[A][F]`,
not `[F][A]`.

### 3.3 The modes

The state of the algorithm is one number, `s->mode`, with values from `#define`s
(`decide.h:39-46`). A `#define NAME value` makes the preprocessor replace the name by the value
before compiling: it gives names to numbers. `dm_step` then uses `if`/`else if` on the mode,
which makes it a **state machine**: at any time the program is in exactly one mode, and each mode
decides what happens with the next reading and which mode follows.

| Code name | LCD text | Simple meaning |
| --- | --- | --- |
| `MODE_SETTLING` | SETTLING | wait in the current cell until the readings are steady |
| `MODE_JUST_MOVED` | JUST MOVED | a trial just began (first 2 seconds) |
| `MODE_JUDGING` | JUDGING | the trial goes on, watching for a fall |
| `MODE_GOING_BACK` | GOING BACK | back in the last good cell, waiting for steady readings |
| `MODE_RECOVERY` | RECOVERY | after a panic: sitting in the second path cell (K8) until calm |
| `MODE_REPLAYING` | REPLAYING | after a panic: walking the remembered path again |
| `MODE_DONE` | DONE | steady at F1 A1 |
| `MODE_ERROR` | ERROR | something failed; the cause is in `s->error` |

The mode texts come from `mode_name` (`decide.c:628`). Note: the README's step names (settle, try,
judge, keep, go back, panic recovery, replay, done, error) are the same ideas. "Try" and "keep" have no
mode of their own: "try" is the moment `choose_next` starts a `JUST_MOVED` trial and "keep" is the
function `accept`.

### 3.4 Overview

```
             steady readings                      4 s average falls for 2 s
 SETTLING ---------------> choose_next ---> JUST_MOVED/JUDGING ---------------> accept
    ^   (new baseline)        (try F-1,           |                                |
    |                         else A-1)           | nothing after the wait         v
    |                                             v                         SETTLING again
    |                                         GOING_BACK                  (does it hold?)
    |                                  (return, wait steady, try          yes: next cell
    |                                   the other cell)                   no : undo, GOING_BACK
    |
    +-- panic (stress >= 1.5 levels above baseline) --> RECOVERY (K8) --> REPLAYING ... --> SETTLING
    +-- at F1 A1 and steady --> DONE
    +-- no next move / 4th panic / 3 s without heart rate --> ERROR
```

### 3.5 The clock: `dm_step` once per second

`main` calls `dm_step` once per second (`decision_making.c:300-317`). It uses `time(NULL)` (the
current time in whole seconds) and a `next_step` variable that goes up by exactly 1 each time, so
the calls do not slowly drift. Between calls the loop spins every 100 ms (`sleep_msec(100)`, which
pauses the program for that many milliseconds) to read bytes and send the region.

Inside `dm_step` (`decide.c:387-433`), in order:

1. Count the step and compute the stress `S`.
2. If the heart rate has been missing 3 seconds in a row: go to ERROR (cause `ERR_HR_FAULT`,
   "HEART RATE FAULT") but remember the mode in `mode_before_error`; the region is kept. When
   readings return, the old mode comes back (`decide.c:394-404`).
3. In DONE or ERROR: nothing more to do.
4. If `S < 0` (no valid stress this second): return without touching any timer. A missing second
   is simply skipped, not counted.
5. Otherwise store `S` in the history and add 1 to `wait_count` (seconds spent in this mode).
6. Hand over to the function for the current mode.

### 3.6 The history: a ring buffer, `%`, and averages

The last 8 stresses are kept in `s->hist[HIST]`, where `HIST = 2 * WIN` and `WIN = 4`
(`decide.h:31-32`). Writing is done with (`decide.c:412-413`):

```c
s->hist[s->hist_n % HIST] = S;
s->hist_n = s->hist_n + 1;
```

`%` is the remainder after division. `hist_n` counts all readings ever taken, and `hist_n % 8`
cycles 0, 1, ..., 7, 0, 1, ... so the newest reading overwrites the oldest. This is a **ring
buffer**: fixed memory, always the last 8 values.

Reading goes backwards from the newest. `mean_of` (`decide.c:86-93`):

```c
sum = sum + s->hist[(s->hist_n - 1 - skip - i + 8 * HIST) % HIST];
```

`hist_n - 1` is the newest reading, `skip` and `i` go further back. The `+ 8 * HIST` is only there so
the number can never be negative (in C, `%` of a negative number is negative, and a negative array
index would be a bug); adding a multiple of `HIST` does not change the result of the `%`. The
function averages `k` readings; `now_stress` is the average of the last `WIN` = 4 seconds, which
smooths the noise (the baby's default noise is plus or minus 2 BPM, which is 1 % of stress). Also
`static` before a function (`static float mean_of`) means "only visible inside this file", and
`const struct decision_state *s` promises the function will not change the struct.

### 3.7 The numbers (thresholds)

Stress is in percent, 10 to 100. The program assumes the 9 levels are equally spaced, so one level
is `LEVEL_GAP = 90 / 8 = 11.25` percent (`decide.h:20`). The README says this equal spacing is the team's
assumption and is still unmeasured. In BPM one stress percent is 2 BPM.

| Name | Value | In stress % | In BPM | Where it comes from / what it means |
| --- | --- | --- | --- | --- |
| `LEVEL_GAP` | 90/8 | 11.25 | 22.5 | 9 levels between 10 % and 100 %: 8 gaps (assumption) |
| `DROP_MIN` | 0.65 level | 7.3 | 14.6 | a fall or rise this big is "a reaction, not noise" (`decide.h:24`). A real step is about 1 level, noise about 1 %, so 0.65 sits in between. The exact value 0.65 is a team choice; no further reason is written in the repo |
| `VERIFY_MIN` | 0.6 level | 6.75 | 13.5 | after a keep, the settled stress must be at least this much lower than before |
| `T_PANIC` | 1.5 level | 16.9 | 33.75 | a rise this big above the baseline is a panic. Matches the 1.5 level border the simulated baby uses for the panic regions (see 5.2); the course gives no number, and the README lists "the bands" as unmeasured |
| `T_BETTER` | 0.5 level | 5.6 | 11.25 | only used for the BPM range shown on the LCD |
| `SETTLE_FLAT` | 1.0 | 1.0 | 2 | steady if the last 4 s average is within this of the 4 s before |
| `SETTLE_RANGE` | 6.0 | 6.0 | 12 | and no reading of the last 6 s is further from the others than this (spikes from sensor glitches) |
| `SETTLE_SECONDS` | 3 | | | steady this many seconds in a row |
| `REPLAY_TOL` | 3.0 | 3.0 | 6 | replay: leave a cell when the stress is within this of what it was there before |
| `DWELL_EXTRA` | 4 | | seconds | extra time added to the wait, see below |
| `WIN` | 4 | | seconds | averaging window |
| `ts_steps` (Ts) | 30 (real), 8 (demo) | | seconds | longest wait for a reaction. See the note below |
| `MAX_PANICS` | 3 | | | panics allowed |
| `MAX_INVALID` | 3 | | seconds | seconds without a heart rate before the fault |

`SETTLE_FLAT` compares the last `WIN` = 4 seconds with the 4 seconds before them.

Where does Ts = 30 s come from? The code calls it `TS_REAL` (`decision_making.c:15`) and GAPS.md
item 5 calls it "only the upper bound". The extracted Main Document text that I read does not
contain a value for it, and I found no other source in the repo, so the origin of 30 s is not
documented. It is best understood as the team's chosen maximum wait for one trial. In the program,
Ts is counted in `dm_step` calls, which are one per second (`decide.h:62`), hence the variable
name `ts_steps`.

### 3.8 SETTLE: wait for steady readings

`settled()` (`decide.c:127-136`) is true when both of these hold:

```c
float d = mean_of(s, 0, WIN) - mean_of(s, WIN, WIN);       // newest 4 s minus the 4 s before
...
return d < SETTLE_FLAT && highest(s, 6) - lowest(s, 6) < SETTLE_RANGE;
```

First it needs 8 readings (`hist_n < 2 * WIN` returns 0). `d` is the change between the two
4-second averages, made positive by flipping its sign (`if (d < 0.0) d = -d;`). Then no spread
larger than 6 over the last 6 readings. The first condition says "the stress is not drifting"; the second says
"no glitch in the last few seconds". In SETTLING and GOING_BACK modes, `dm_step` adds 1 to `s->steady` each time `settled()` is true and resets it to 0
otherwise (`decide.c:421-426`). When `steady` reaches `SETTLE_SECONDS` = 3, or `wait_count` reaches the
upper limit `wait_target` (= Ts), `after_settling` runs. That is why the README says the first
settle takes about 10 s: 8 readings are needed, then 3 steady seconds.

`after_settling` (`decide.c:255-282`) then:

1. stores the current 4 s average as the **baseline** `s->base`;
2. the very first time (`started == 0`) it simply tries the first cell;
3. if the settle follows an accepted move (`settling == 1`), it **verifies** it: if the baseline
   only fell by less than `VERIFY_MIN` (6.75 %) compared to before (`prev_base - base`), the fall was
   noise, the cell is marked as failed, removed from the path, and the program goes back;
   otherwise it stores the settled stress of this cell in `path_stress`;
4. at F1 A1 it goes to DONE;
5. otherwise `choose_next` tries the next cell.

### 3.9 TRY: `choose_next`

```c
if (F > 1 && s->failed[A - 1][F - 2] == 0) {          // decide.c:175
    s->trying_F = F - 1;  s->trying_A = A;
} else if (A > 1 && s->failed[A - 2][F - 1] == 0) {   // decide.c:179
    s->trying_F = F;      s->trying_A = A - 1;
}
```

`F` and `A` are the last cell of the path (`path_F[path_len - 1]`). The first `if` says: if F can
still go down and the cell F-1 has not failed, try it. `failed[A-1][F-2]` is the entry for the cell
(F-1, A): column index `(F-1)-1`. Otherwise try A-1. The order (F first) is the team's arbitrary choice.

If both cells have failed and this was the first round (`attempt == 1`), the program wonders whether the
reaction was just slower than it waited (`decide.c:183-200`): it forgets the failures, sets
`attempt = 2` and tries once more with a wait limit twice as long (`ts_steps * attempt`). If that fails
too, `go_error(s, ERR_NO_MOVE)`, shown as "NO NEXT MOVE".

When a cell is chosen, `command(...)` (`decide.c:138-147`) sets the region that is sent to the motor board, counts a move,
and resets the timers (`wait_count`, `confirm`, `steady`). The mode becomes `JUST_MOVED`.

### 3.10 JUDGE: `judge_trial`

Each second in a trial (`decide.c:331-357`):

```c
float change = now_stress(s) - s->base;   // negative: better
if (change <= -DROP_MIN) { s->confirm = s->confirm + 1; } else { s->confirm = 0; }
```

`change` is how far the 4 s average is from the baseline. If it is at least 7.3 % lower, `confirm`
counts one more second in a row; any second without it resets `confirm` to 0. Then:

| Condition | Action |
| --- | --- |
| `confirm >= 2` (2 seconds in a row clearly lower) | `accept`: the cell is right |
| `change >= T_PANIC` (16.9 % higher) | the cell is marked failed, `start_recovery` (panic) |
| `wait_count >= wait_target` (time is up) | wrong cell: mark failed, result is `RISE` if the stress rose by at least 7.3 %, otherwise `SAME`; `go_back` |

The mode switches from JUST_MOVED to JUDGING after 2 seconds (`wait_count >= 2`), only for the
display.

How long is `wait_target`? `dwell()` (`decide.c:156-162`):

```c
int d = ts_steps * s->attempt;
if (s->resp_max > 0 && s->resp_max + s->resp_max / 2 + DWELL_EXTRA < d) {
    d = s->resp_max + s->resp_max / 2 + DWELL_EXTRA;
}
```

At first it is Ts (30 s; 60 s on the second round). Once a right cell has been found, `resp_max`
holds the slowest reaction (in seconds) seen so far. The wait becomes 1.5 times that plus 4 seconds, but
never more than the limit. `resp_max / 2` uses integer division, so the 1.5 is rounded down by up to
0.5 s. The 1.5 is a safety margin (so a slightly slower reaction is not mistaken for "nothing"), the 4
s is about one averaging window, because the 4 s average needs that long to show a change (the
reason for the 4 is my reading; the code comment only says "a little longer than the slowest reaction").

### 3.11 KEEP: `accept`

`accept` (`decide.c:237-252`) records `wait_count` as the reaction time if it is the slowest so far
(`resp_max`), appends the cell to the path arrays `path_F`/`path_A` (at most 9 cells,
`PATH_MAX_CELLS`), stores the expected settled stress there (`base - LEVEL_GAP`, replaced later by the real
settled value), sets `settling = 1`, and starts SETTLING in the new cell. The new baseline and the
verification then happen in `after_settling` (see 3.8).

### 3.12 GO BACK

`go_back` (`decide.c:213-216`) commands the last good cell again and starts GOING_BACK, which behaves
like SETTLING: wait for steady readings, take a new baseline, `choose_next` tries the other cell.

### 3.13 PANIC RECOVERY and REPLAY

Panic is recognised in two places: in a trial when the 4 s average is 16.9 % or more above the baseline
(`decide.c:345`), and while settling when even the lowest of the last 6 readings is that far above it
(`decide.c:427`).

`start_recovery` (`decide.c:220-235`) counts the panic. If `panics > MAX_PANICS` (more than 3) the
program stops with "TOO MANY PANICS". Otherwise it jumps straight to the second cell of the remembered
path, K8 (`path_F[1]`, `path_A[1]`), because (README, Main Document Figure 3) only that cell takes a baby out of panic. This is mode
RECOVERY. If the path has only the start cell, it just settles where it is.

`replay_step` (`decide.c:361-385`) then walks along the remembered path with no trials: in each cell
it waits until the stress has come down to its old settled value plus `REPLAY_TOL` (at least 3 s
there), or until the time limit. If the limit passes and the stress is still 16.9 % too high, another panic
is counted. When the end of the path is reached, it goes to SETTLING and the normal search continues
from the last known cell.

### 3.14 DONE and the errors

DONE: settled at F1 A1. The error causes (`decide.h:54-57`, texts in `error_name`) are: HEART RATE FAULT
(3 s without a heart rate; cleared when readings return), NO NEXT MOVE (both cells failed twice), TOO MANY
PANICS.

## 4. The outputs

### 4.1 To the motor board

In real mode, every pass of the main loop (about every 100 ms, because of `sleep_msec(100)`)
runs (`decision_making.c:334-341`):

```c
if (uart_has_space(UART0)) { uart_send(UART0, (uint8_t)state.region_F); }
if (uart_has_space(UART1)) { uart_send(UART1, (uint8_t)state.region_A); }
```

`uart_has_space` checks that the transmit queue can take another byte (so the program never blocks),
and `uart_send` puts one byte in it. `(uint8_t)` is a **cast**: it converts the `int` to an unsigned 8-bit
number, which is what `uart_send` expects.

| Item | Value |
| --- | --- |
| Frequency region F | one raw byte, the number 1 to 5 (not the character '1'), on UART0 TX = `IO_AR1` |
| Amplitude region A | one raw byte, 1 to 5, on UART1 TX = `IO_AR3` |
| Rate | about every 100 ms, as long as the transmit queue has room; also at the start, F5 A5 |

"Raw byte 1 to 5" means the byte values 0x01 to 0x05. The loop time is 100 ms plus the work done in
the loop, so the rate is a little lower than 10 per second. Nothing is sent in demo mode.

Before a pin can carry a UART, `switchbox_set_pin(pin, function)` connects the physical pin to the
chip's UART hardware (`decision_making.c:263-266`): the PYNQ board's programmable logic has a
"switch box" that routes signals to pins. Then `uart_init` switches the UART on, and
`uart_reset_fifos` empties the queues. Whether the A pins really work as outputs on our shield is
still to be checked (README, GAPS.md item 1; the course says A0 to A5 are input only with the shield
on, the team's rule is to verify on the board).

### 4.2 On the LCD

`draw_screen` (`decision_making.c:65-143`) writes one text line per 16 pixel row on the 240 pixel wide
display. The lines are: the title (with DEMO in demo mode), STATUS (mode name; green when DONE, red on
ERROR, otherwise yellow), LAST (last result: BETTER, SAME, RISE, PANIC), CELL with F, A and the current level K
(`stress_to_level`), STRESS in percent, HEART in BPM with the K range band in BPM
(`2 * (stress +- T_BETTER) + 40`, kept between 60 and 240), CRYING (with "saturated" if 95 % or more), MOVES and PANICS
counts, TIME as minutes:seconds, and an error or "WARNING crying fault" line in red.

The LCD calls: `displayFillScreen` paints the whole screen one colour, `displayDrawFillRect` draws a
filled rectangle (used to erase one line), `displayDrawString` writes text with the font file.
`draw_line` (`decision_making.c:56-63`) first compares the new text with what it last drew
(`strcmp` is 0 for equal strings) and only redraws if it changed, to avoid flicker.

The font file is looked up by `find_font` in `$RYB_FONT_DIR`, then `../../fonts/`, then the board's
path. `snprintf(path, sizeof path, "%s%s", dir, name)` builds the path text safely: `%s` is replaced
by a string, and `sizeof path` stops it writing beyond the 256-character buffer. `getenv` reads an
environment variable, and `access(path, R_OK)` asks the system whether the file can be read. If no
font is found, the program still runs, only without the LCD. The program prints the same status
every second on the terminal (`print_status`; `%5.1f` means a float, at least 5 wide, 1 decimal;
`%-10s` is a string padded on the right to 10 characters).

`seconds` stops counting when DONE is reached, so the time shown is the time to calm the baby.
BTN3 ends the program (`while (get_button_state(BUTTON3) == 0)`).

## 5. Demo mode and the simulated baby

### 5.1 The switches

The switches are read once at start. `get_switch_state(SWITCH0)` returns 1 when the switch is up.

| SW0 | SW1 | What runs |
| --- | --- | --- |
| down | any | real mode: UART in and out, Ts = 30 s |
| up | down | demo mode, the example matrix of Figure 4, Ts = 8 s |
| up | up | demo mode, a random matrix, Ts = 8 s |

In demo mode nothing is read or sent: the program replaces the two boards with a baby that lives inside
the program, so you can show the algorithm with no other boards.
`DEMO_RATE` of 0.7 is used for both rates (`decision_making.c:17`), so the baby is faster than the
course's one: the rates are about 2 to 2.8 times larger, see 5.2.

### 5.2 The simulated baby (`baby_rock`, `baby_measure`)

Each second `main` first calls `baby_rock` with the region the program currently sends, then
`baby_measure` to produce what the sensors would say.

`baby_rock` (`decide.c:515-532`), simplified:

- The cell has an ideal stress `opt` from its K: `level_to_stress(K) = 10 + (K - 1) * 11.25`.
- `gap` is the baby's stress minus `opt`, in levels.
- If `gap <= -1.5` (the motion is far too wild for such a low stress): panic jump, the stress goes to
  `STRESS_PANIC` = 100 at once.
- If `gap >= 1.5` (far too soft): "panic block", the target is 100 and the stress moves there.
- Otherwise the target is `opt`.
- Each second the stress closes a share `conv_rate` of the distance to the target:
  `stress = stress + (target - stress) * conv_rate`. With 0.33 that is a third of the gap per second
  (`CONV_RATE`, `decide.h:33`). When it is within 0.3 of the target it snaps to it, so it ends.
- The heart rate shown follows the true stress slowly: `bpm_shown` closes 25 % of the gap per second
  (`HR_RATE`), using `BPM = 2 * stress + 40`.

This mimics the Main Document, Figure 3 and Chapter 4 (increasing/decreasing converge "in one or more steps", panic
block, panic jump) and the heart-rate delay of Section 2.1. The real speeds, step size and bands are not
known (README, GAPS.md item 5): the numbers 0.33, 0.25, 0.7 and 1.5 are the team's guesses.

`baby_measure` (`decide.c:534-556`) turns the stress into a crying value, 10 + 90 * (S - 10) / 40 (at
most 100 once S is 50 or more), and adds noise:

```c
float noise(float size) { return ((float)rand() / RAND_MAX * 2.0 - 1.0) * size; }   // decide.c:449
```

`rand()` gives a pseudo-random integer from 0 to `RAND_MAX`. `(float)rand()` is a **cast** to
`float`, so the division is not an integer division (which would give 0). The result of the division
is between 0 and 1, `* 2.0 - 1.0` makes it -1 to +1, and `* size` makes it plus or minus `size`: uniform
noise. The default sizes are 2 BPM and 1 % loudness (`baby_start`). Finally the values are clamped
to their allowed ranges.

`srand(time(NULL))` in `main` seeds the random generator with the clock, so each demo differs. The
laptop tests use a fixed seed, `srand(12345)`, so that they are repeatable.

### 5.3 The random matrix (`make_random_matrix`, `decide.c:453-489`)

It fills the whole matrix with 9, puts the path from (F5, A5) down to (F1, A1), choosing at each step
randomly (`rand() % 2`, remainder 0 or 1) whether to lower F or A (forced when one of them has reached 1), and
gives the cell *beside* the path (the one the path did not take) the same K as the current cell. That
reproduces the rule of Figure 4: one right and one same-K neighbour.

## 6. How it is tested

`make -C tests` (on a laptop, a few seconds) compiles `decide.c` with `test_decide.c`. There is no board;
simulated time runs one `dm_step` per second. The tests use:

- the CHECK macro, which counts a failure and prints the line number when a condition is false;
- the parser: good text, several values per second, split messages, noise, out-of-range values,
  over-long numbers (README; I read the list, not every line);
- the Figure 4 matrix, then 500 random matrices per line for noise 2 BPM/1 %, noise 6 BPM/3 %, no
  noise, a heart rate 3 times slower, panic thrown in from outside, and 2 s or 8 s without readings.
  Each run must end at rest and under 10 minutes, or the test fails.

The README lists the results (for example median 238 s and worst 270 s with the default noise, no panics). The system test in
`integration/tests` runs the real heartbeat detector and motor with the decision code; that is outside this module. The README's latest numbers are from 5-6 Dec 2026 and
are not rerun for this guide.

## 7. What is not known yet (from the README and GAPS.md)

- The TX pins were A1 and A3; on 17 December the shield did not pass them (0 V at the terminal), so they
  moved to AR1 and AR3 (GAPS.md item 1).
- The real delay of the heart rate, the real step size, and the real panic bands are unmeasured; the
  equal spacing of the 9 levels is an assumption. The simulated baby uses guesses (GAPS.md item 5).
- The program has not yet run with the real heartbeat and crying boards.
- Open problem (README): with a heart rate 3 times slower, 298 of 300 random matrices reach rest in the
  whole-system test; 2 end in ERROR, and there are 5 panics in total.
- The origin of Ts = 30 s is not documented.

## Notes on the code (checked 7 December 2026)

Fixed while this guide was written: the README now says that three panics are allowed and the
fourth gives ERROR (`panics > MAX_PANICS`, `decide.c:223`), that one 4 s average is enough for a
panic during a trial, and that recovery still waits at most Ts per cell. The comments of
`SETTLE_FLAT`, `INPUT_MAX` and `TS_DEMO` now match the code.

Left as it is, but good to know:

- The waiting time is `resp_max + resp_max / 2 + DWELL_EXTRA`, at most Ts. `resp_max` is a whole
  number of seconds (`int`), so `/ 2` rounds down: a slowest reaction of 7 s gives 7 + 3 + 4 = 14 s,
  not 14.5 s.
- When a cell is undone after checking (`decide.c:267-273`), `resp_max` keeps the reaction time
  measured on that cell. This can make later waits a bit longer.
- During a heart-rate dropout the LCD keeps showing the last valid BPM on the HEART line, while
  the STRESS line says "no reading".
