/*
 * Motor stage test without the decision board or the switches.
 *   ./main            steps both channels through 0, 5, 20, 40, 60, 80 % (5 s each), then 0
 *   ./main 40         holds 40 % on both channels until Ctrl+C
 * 1 kHz PWM on AR10 (F) and AR11 (A), the motor program's pins. Never above 85 %.
 * With the Darlington stage (hardware/darlington): a multimeter on Motor F + to GND (DC) reads
 * about 12 V x duty, so 0, 0.6, 2.4, 4.8, 7.2, 9.6 V, and the setup's gauges follow the duty.
 * Ctrl+C sets both duties to 0.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <libpynq.h>

#define PERIOD 100000                      /* 1 kHz in 10 ns ticks */
static volatile sig_atomic_t stop_flag;
static void on_signal(int sig) { (void)sig; stop_flag = 1; }

static void set_duty(double pct)
{
    if (pct > 85) pct = 85;
    if (pct < 0) pct = 0;
    pwm_set_duty_cycle(PWM0, (uint32_t)(pct / 100.0 * PERIOD));
    pwm_set_duty_cycle(PWM1, (uint32_t)(pct / 100.0 * PERIOD));
    printf("duty %4.1f %%  (Motor + should read about %.1f V DC)\n", pct, 12.0 * pct / 100.0);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    const double steps[] = {0, 5, 20, 40, 60, 80};
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    pynq_init();
    pwm_init(PWM0, PERIOD);
    pwm_init(PWM1, PERIOD);
    set_duty(0);
    switchbox_set_pin(IO_AR10, SWB_PWM0);
    switchbox_set_pin(IO_AR11, SWB_PWM1);
    if (argc == 2) {
        set_duty(atof(argv[1]));
        while (!stop_flag) sleep_msec(100);
    } else {
        for (int i = 0; i < 6 && !stop_flag; i++) {
            set_duty(steps[i]);
            for (int t = 0; t < 50 && !stop_flag; t++) sleep_msec(100);
        }
    }
    set_duty(0);
    pwm_destroy(PWM0);
    pwm_destroy(PWM1);
    pynq_destroy();
    printf("stopped, duty 0\n");
    return 0;
}
