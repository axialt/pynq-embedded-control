#include "drive.h"

static const double DUTY[6] = {0, 5, 20, 40, 60, 80};
static const double FREQ[6] = {0, 0.20, 0.35, 0.50, 0.65, 0.70};

void ch_init(struct channel *c) {
    c->region = 0;
    c->pending = 0;
    c->pending_n = 0;
    c->last_ms = -1e9;
    c->bytes = 0;
    c->rejected = 0;
}

int ch_byte(struct channel *c, uint8_t b, double now_ms) {
    int r;
    c->bytes++;
    if (b >= 1 && b <= 5) r = b;
    else if (b >= '1' && b <= '5') r = b - '0';
    else {
        c->rejected++;
        return 0;
    }
    c->last_ms = now_ms;
    if (r == c->region) {
        c->pending_n = 0;
        return 0;
    }
    if (r == c->pending) c->pending_n++;
    else {
        c->pending = r;
        c->pending_n = 1;
    }
    if (c->pending_n < 2) return 0;
    c->region = r;
    c->pending_n = 0;
    return 1;
}

int ch_quiet(const struct channel *c, double now_ms) { return now_ms - c->last_ms > DRIVE_QUIET_MS; }

double region_duty(int region) {
    double d = (region >= 1 && region <= 5) ? DUTY[region] : 0;
    return d > DRIVE_LIMIT_PCT ? DRIVE_LIMIT_PCT : d;
}

uint32_t duty_ticks(double pct) {
    if (pct < 0) pct = 0;
    if (pct > DRIVE_LIMIT_PCT) pct = DRIVE_LIMIT_PCT;
    return (uint32_t)(pct / 100.0 * DRIVE_PERIOD + 0.5);
}

double region_freq_hz(int region) { return (region >= 1 && region <= 5) ? FREQ[region] : 0; }

int region_amp_pct(int region) { return (region >= 1 && region <= 5) ? 20 * region : 0; }

int sweep_region(double now_ms, int phase) {
    int step = ((int)(now_ms / 3000.0) + phase) % 8;    /* 1 2 3 4 5 4 3 2 */
    return step < 5 ? step + 1 : 9 - step;
}
