/* Laptop tests of simple/main.c: the board program is #included here with main renamed, and
 * the libpynq functions it calls are stubs in stubs.c (nothing is run on a board). */
#define main board_main
#include "../simple/main.c"
#undef main

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* feed bytes to channel 0 like the UART would, 100 ms apart */
static void feed(const char *b, int n, double *t) {
    int i;
    for (i = 0; i < n; i++, *t += 100) take_byte(0, (uint8_t)b[i], *t);
}
static double region_duty(int r) { return duty_table[r]; }
static int quiet(double now) { return now - last_ms[0] > quiet_ms; }

int test_main(void) {
    double t = 0;
    int r, seen[6] = {0};
    /* the duty table: band middles, 1 kHz, never at or above 90 % */
    CHECK(region_duty(0) == 0, "no command: duty 0");
    CHECK(region_duty(1) == 5 && region_duty(3) == 40 && region_duty(5) == 80, "band middles");
    CHECK(duty_ticks(region_duty(5)) == 80000, "80 %% of 100000 ticks");
    CHECK(duty_ticks(150) == 85000, "anything above the limit is held at 85 %%");
    CHECK(duty_ticks(-3) == 0, "negative is 0");
    for (r = 1; r <= 5; r++) {
        double lo[] = {0, 0, 10, 30, 50, 70}, d = region_duty(r);
        CHECK(d > lo[r] + 4 && d < lo[r] + 16, "region %d duty %.0f inside its band with margin", r, d);
    }

    /* a new region needs two equal bytes */
    last_ms[0] = -1e9;
    feed("\x05", 1, &t);
    CHECK(region[0] == 0, "one byte is not enough");
    feed("\x05", 1, &t);
    CHECK(region[0] == 5, "two bytes set it");
    feed("\x05\x03\x05\x05", 4, &t);
    CHECK(region[0] == 5, "a single stray 3 does not move it");
    feed("\x04\x04", 2, &t);
    CHECK(region[0] == 4, "4 then 4 moves it");

    /* garbage is ignored and counted */
    feed("\x00\x07\xff\n x", 6, &t);
    CHECK(region[0] == 4 && rejected[0] == 6, "garbage rejected (%lu)", rejected[0]);
    feed("22", 2, &t);
    CHECK(region[0] == 2, "ASCII digits work too");

    /* link quiet: kept, flagged */
    CHECK(!quiet(t), "link fresh");
    CHECK(quiet(t + 1500), "link quiet after 1.5 s");
    CHECK(region[0] == 2, "region kept while quiet");

    /* the test sweep visits every region and steps by one */
    for (t = 0; t < 30000; t += 100) {
        int a = sweep_region(t, 0), b = sweep_region(t + 100, 0);
        seen[a]++;
        CHECK(a >= 1 && a <= 5, "sweep in range");
        CHECK(b - a <= 1 && a - b <= 1, "sweep steps by one");
    }
    CHECK(seen[1] && seen[2] && seen[3] && seen[4] && seen[5], "sweep visits all five");

    printf(fails ? "%d CHECKS FAILED\n" : "motor driver: all checks passed\n", fails);
    return fails != 0;
}

int main(void) { return test_main(); }
