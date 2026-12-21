/* Decision logic against the simulated baby (Figure 4 and random matrices) and the UART parser.
 * Simulated time: one dm_step per second, Ts = 30 s, nothing sleeps. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef SIMPLE
/* the same tests against ../simple/main.c: its globals and functions, through a few small
 * wrappers that give them the names the tests below use */
#define main board_main
#include "../simple/main.c"
#undef main
#define NO_READING (-100.0)
#define MODE_DONE 5
#define MODE_ERROR 6
#define MODE_SETTLING 7
#define ERR_HR_FAULT 1
struct input { int ch; };
static void input_init(struct input *in, float min, float max) {
    in_min[0] = min; in_max[0] = max; in_len[0] = 0; in_count[0] = 0; in_last[0] = 0; in_has[0] = 0; in->ch = 0;
}
static void input_byte_t(struct input *in, unsigned char c) { input_byte(in->ch, c); }
static float input_average_t(struct input *in) { return input_average(in->ch); }
#define input_byte input_byte_t
#define input_average input_average_t
#define INPUT_HAS(in) in_has[0]
#define INPUT_LAST(in) in_last[0]
#else
#include "decide.h"
#define INPUT_HAS(in) (in).has_valid
#define INPUT_LAST(in) (in).last_valid
#endif

static int failures;
#define CHECK(c) do { if (!(c)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct run { int rest; long seconds; int panics; int moves; int mode; int error; };

/* the path rules of system-requirements.md: one path K9..K1, every K appears on it */
static int valid_matrix(int m[5][5]) {
    int seen[10] = {0}, f, a;
    CHECK(m[0][0] == 1 && m[4][4] == 9);
    for (a = 0; a < 5; a++) for (f = 0; f < 5; f++) seen[m[a][f]] = 1;
    for (f = 1; f <= 9; f++) if (!seen[f]) return 0;
    return 1;
}

/* shock_path: once the path is this long, throw the baby into panic (stress 100) from outside;
 * 0 = never. blank_at / blank_len: from that second on, no reading at all for blank_len s. */
struct opts { float hr_rate; int shock_path; int blank_at; int blank_len; };

#ifdef SIMPLE
static struct run simulate_with(int m[5][5], float nbpm, float ncry, long limit, struct opts o) {
    struct run r;
    float bpm, cry;
    long t = 0;
    int shocked = 0;

    ts = 30;
    conv_rate = 0.33; hr_rate = 0.25;
    baby_start(m);
    noise_bpm = nbpm;
    noise_cry = ncry;
    if (o.hr_rate > 0) hr_rate = o.hr_rate;
    reset();
    while (t < limit && mode != MODE_DONE && (mode != MODE_ERROR || err_code == ERR_HR_FAULT)) {
        baby_rock(region_F, region_A);
        if (o.shock_path > 0 && !shocked && path_len >= o.shock_path && mode != MODE_SETTLING) {
            baby_stress = 100; baby_level = 9; shocked = 1;
        }
        baby_measure(&bpm, &cry);
        if (o.blank_len > 0 && t >= o.blank_at && t < o.blank_at + o.blank_len) {
            bpm = NO_READING; cry = NO_READING;
        }
        step(bpm, cry);
        t++;
    }
    r.rest = (mode == MODE_DONE && region_F == 1 && region_A == 1 && baby_level == 1);
    r.seconds = t; r.panics = panics; r.moves = moves; r.mode = mode; r.error = err_code;
    return r;
}
#else
static struct run simulate_with(int m[5][5], float nbpm, float ncry, long limit, struct opts o) {
    struct decision_state s;
    struct baby b;
    struct run r;
    float bpm, cry;
    long t = 0;
    int shocked = 0;

    ts_steps = 30;
    baby_start(&b, m);
    b.noise_bpm = nbpm;
    b.noise_cry = ncry;
    if (o.hr_rate > 0) b.hr_rate = o.hr_rate;
    dm_init(&s);
    while (t < limit && s.mode != MODE_DONE && (s.mode != MODE_ERROR || s.error == ERR_HR_FAULT)) {
        baby_rock(&b, s.region_F, s.region_A);
        if (o.shock_path > 0 && !shocked && s.path_len >= o.shock_path && s.mode != MODE_SETTLING) {
            b.stress = STRESS_PANIC; b.level = 9; shocked = 1;
        }
        baby_measure(&b, &bpm, &cry);
        if (o.blank_len > 0 && t >= o.blank_at && t < o.blank_at + o.blank_len) {
            bpm = NO_READING; cry = NO_READING;
        }
        dm_step(&s, bpm, cry);
        t++;
    }
    r.rest = (s.mode == MODE_DONE && s.region_F == 1 && s.region_A == 1 && b.level == 1);
    r.seconds = t; r.panics = s.panics; r.moves = s.moves; r.mode = s.mode; r.error = s.error;
    return r;
}
#endif

static struct run simulate(int m[5][5], float nbpm, float ncry, long limit) {
    struct opts o = { 0, 0, 0, 0 };
    return simulate_with(m, nbpm, ncry, limit, o);
}

static int cmp_long(const void *a, const void *b) {
    long x = *(const long *)a, y = *(const long *)b;
    return (x > y) - (x < y);
}

static void batch(const char *name, float nbpm, float ncry, int n, struct opts o) {
    long *times = malloc(n * sizeof *times);
    int i, rest = 0, panics = 0, under10 = 0, with_panic = 0, nt = 0;
    int errs[4] = {0};
    for (i = 0; i < n; i++) {
        int m[5][5];
        struct run r;
        make_random_matrix(m);
        CHECK(valid_matrix(m));
        r = simulate_with(m, nbpm, ncry, 3600, o);
        if (r.rest) { rest++; times[nt++] = r.seconds; if (r.seconds < 600) under10++; }
        else errs[r.error]++;
        panics += r.panics;
        if (r.panics) with_panic++;
    }
    qsort(times, nt, sizeof *times, cmp_long);
    printf("%-34s runs %d  rest %d (%.1f%%)  <10min %d (%.1f%%)  median %ld s  worst %ld s  panics %d (in %d runs)",
           name, n, rest, 100.0 * rest / n, under10, 100.0 * under10 / n,
           nt ? times[nt / 2] : -1L, nt ? times[nt - 1] : -1L, panics, with_panic);
    if (rest < n) printf("  errors: hr %d, no-move %d, panics %d", errs[1], errs[2], errs[3]);
    printf("\n");
    CHECK(rest == n);                       /* every valid matrix reaches rest ... */
    CHECK(nt == 0 || times[nt - 1] < 600);  /* ... in under 10 min (rubric: Calming down the baby) */
    free(times);
}

static void feed(struct input *in, const char *t) {
    for (; *t; t++) input_byte(in, (unsigned char)*t);
}

static void test_parser(void) {
    struct input in;
    int i;

    input_init(&in, 60, 240);
    feed(&in, "120.00226\n");
    CHECK(fabsf(input_average(&in) - 120.00226f) < 1e-3f);
    CHECK(input_average(&in) == NO_READING);             /* the sum restarts */

    feed(&in, "100.00000\n120.00000\n140.00000\n");      /* average of several */
    CHECK(fabsf(input_average(&in) - 120.0f) < 1e-3f);

    feed(&in, "12");                                      /* split message */
    CHECK(input_average(&in) == NO_READING);
    feed(&in, "0.5");
    feed(&in, "\n");
    CHECK(fabsf(input_average(&in) - 120.5f) < 1e-3f);

    feed(&in, "\n\n\r\n abc \n");                         /* noise without digits */
    CHECK(input_average(&in) == NO_READING);
    feed(&in, "30\n300\n-5\n0\n41\n259\n");               /* far out of range */
    CHECK(input_average(&in) == NO_READING);
    feed(&in, "59.80000\n240.40000\n");                  /* just past the edge: held at it */
    CHECK(fabsf(input_average(&in) - 150.0f) < 1e-3f);
    feed(&in, "60\n240\n");                               /* limits are valid */
    CHECK(fabsf(input_average(&in) - 150.0f) < 1e-3f);

    feed(&in, "\xff\x01" "99\n");                         /* garbage bytes before a number */
    CHECK(fabsf(input_average(&in) - 99.0f) < 1e-3f);
    for (i = 0; i < 40; i++) input_byte(&in, '1');        /* too long a number is dropped */
    input_byte(&in, '\n');
    CHECK(input_average(&in) == NO_READING);
    feed(&in, "80\n");                                    /* and the parser recovers */
    CHECK(fabsf(input_average(&in) - 80.0f) < 1e-3f);

    input_init(&in, 10, 100);                             /* crying board: 10..100 */
    feed(&in, "55.12345\n9.9\n100.5\n100\n0\n150\n");      /* 9.9 -> 10, 100.5 -> 100, 0 and 150 dropped */
    CHECK(fabsf(input_average(&in) - 77.561725f) < 1e-3f);   /* median of 10, 55.1, 100, 100 */
    CHECK(INPUT_HAS(in) && fabsf(INPUT_LAST(in) - 100.0f) < 1e-3f);
    feed(&in, "50\n51\n49\n99\n50\n");                  /* one garbled value does not move it */
    CHECK(fabsf(input_average(&in) - 50.0f) < 1e-3f);
}

int main(void) {
    struct run r;
    int m[5][5], i, j;

    srand(12345);
    test_parser();

    CHECK(valid_matrix(figure_4));
    CHECK(stress_from_heartrate(120.0f) == 40.0f && stress_from_heartrate(59.0f) < 0);
    CHECK(stress_from_crying(100.0f) == 50.0f && stress_from_crying(5.0f) < 0);

    for (i = 0; i < 5; i++) for (j = 0; j < 5; j++) m[i][j] = figure_4[i][j];
    r = simulate(m, 2.0f, 1.0f, 3600);
    printf("Figure 4: rest %d, %ld s (%.1f min), moves %d, panics %d\n",
           r.rest, r.seconds, r.seconds / 60.0, r.moves, r.panics);
    CHECK(r.rest);
    for (i = 0; i < 100; i++) {
        r = simulate(m, 2.0f, 1.0f, 3600);
        if (!r.rest || r.seconds >= 600) { CHECK(0); break; }
    }

    {
        struct opts none = { 0, 0, 0, 0 };
        struct opts slow = { 0.1f, 0, 0, 0 };       /* the heart rate takes 3 x longer to follow */
        struct opts shock = { 0, 4, 0, 0 };         /* thrown into panic after 3 good moves */
        struct opts blank2 = { 0, 0, 90, 2 };       /* 2 s without any reading */
        struct opts blank8 = { 0, 0, 90, 8 };       /* 8 s: heart rate fault, then it goes on */
        batch("random, noise 2 BPM / 1 %", 2.0f, 1.0f, 500, none);
        batch("random, noise 6 BPM / 3 %", 6.0f, 3.0f, 500, none);
        batch("random, no noise", 0.0f, 0.0f, 500, none);
        batch("random, slow heart rate", 2.0f, 1.0f, 500, slow);
        batch("random, thrown into panic once", 2.0f, 1.0f, 500, shock);
        batch("random, 2 s without reading", 2.0f, 1.0f, 500, blank2);
        batch("random, 8 s without reading", 2.0f, 1.0f, 500, blank8);
    }

    printf(failures ? "FAILED: %d\n" : "all checks passed\n", failures);
    return failures != 0;
}
