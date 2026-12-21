/* Laptop tests of drive.c: make (or make test at the top of the repository). */
#include <stdio.h>
#include "drive.h"

static int fails;
#define CHECK(cond, ...) do { if (!(cond)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void feed(struct channel *c, const char *bytes, int n, double *t) {
    int i;
    for (i = 0; i < n; i++, *t += 100) ch_byte(c, (uint8_t)bytes[i], *t);
}

int main(void) {
    struct channel c;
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
    ch_init(&c);
    feed(&c, "\x05", 1, &t);
    CHECK(c.region == 0, "one byte is not enough");
    feed(&c, "\x05", 1, &t);
    CHECK(c.region == 5, "two bytes set it");
    feed(&c, "\x05\x03\x05\x05", 4, &t);
    CHECK(c.region == 5, "a single stray 3 does not move it");
    feed(&c, "\x04\x04", 2, &t);
    CHECK(c.region == 4, "4 then 4 moves it");

    /* garbage is ignored and counted */
    feed(&c, "\x00\x07\xff\n x", 6, &t);
    CHECK(c.region == 4 && c.rejected == 6, "garbage rejected (%lu)", c.rejected);
    feed(&c, "22", 2, &t);
    CHECK(c.region == 2, "ASCII digits work too");

    /* link quiet: kept, flagged */
    CHECK(!ch_quiet(&c, t), "link fresh");
    CHECK(ch_quiet(&c, t + 1500), "link quiet after 1.5 s");
    CHECK(c.region == 2, "region kept while quiet");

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
