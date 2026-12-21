/*
 * drive.h - the motor board's logic, without libpynq so it is tested on a laptop.
 *
 * In:  one byte per region, 1 to 5, every 100 ms from the decision board: F on one UART,
 *      A on the other. ASCII '1' to '5' are accepted too, for testing from a terminal.
 * Out: the duty cycle of each 1 kHz PWM, at the middle of the region's band
 *      (docs/specs/system-requirements.md: 0-10, 10-30, 30-50, 50-70, 70-90 %).
 *
 * A region changes only after the same new value arrives twice in a row, so one corrupted
 * byte never moves the cradle. Before the first valid byte the duty is 0. When the link goes
 * quiet the last region is kept (the baby keeps rocking) and the LCD says so.
 */
#ifndef DRIVE_H
#define DRIVE_H

#include <stdint.h>

#define DRIVE_PERIOD    100000     /* 1 kHz: period in 10 ns ticks of the 100 MHz PWM clock */
#define DRIVE_LIMIT_PCT 85.0       /* never more; the cradle's emergency light trips at 90 % */
#define DRIVE_QUIET_MS  1000.0     /* no valid byte for this long: link lost */

struct channel {
    int region;                    /* 0 until the first command, then 1..5 */
    int pending, pending_n;        /* a new value waiting for its confirmation */
    double last_ms;                /* time of the last valid byte */
    unsigned long bytes, rejected;
};

void ch_init(struct channel *c);
int ch_byte(struct channel *c, uint8_t b, double now_ms);    /* 1 if the region changed */
int ch_quiet(const struct channel *c, double now_ms);         /* no valid byte for a while */
double region_duty(int region);                                /* percent, 0 for region 0 */
uint32_t duty_ticks(double pct);                               /* for pwm_set_duty_cycle */
double region_freq_hz(int region);                             /* what the cradle does with F */
int region_amp_pct(int region);                                /* ... and with A */
int sweep_region(double now_ms, int phase);                    /* test mode: 1..5..1, 3 s a step */

#endif
