/* Empty stand-ins for the libpynq functions the board program calls, so that
 * simple/main.c links on a laptop. No libpynq header here, so only the names matter. */
void pynq_init(void) {}
void pynq_destroy(void) {}
void switches_init(void) {}
void switches_destroy(void) {}
int get_switch_state(int s) { (void)s; return 0; }
void pwm_init(int c, unsigned p) { (void)c; (void)p; }
void pwm_set_duty_cycle(int c, unsigned d) { (void)c; (void)d; }
void switchbox_set_pin(int p, int f) { (void)p; (void)f; }
void uart_init(int u) { (void)u; }
void uart_destroy(int u) { (void)u; }
void uart_reset_fifos(int u) { (void)u; }
int uart_has_data(int u) { (void)u; return 0; }
unsigned char uart_recv(int u) { (void)u; return 0; }
void sleep_msec(unsigned m) { (void)m; }
void display_init(void *x) { (void)x; }
void display_destroy(void *x) { (void)x; }
void displayFillScreen(void *x, int c) { (void)x; (void)c; }
void InitFontx(void *f, const char *a, const char *b) { (void)f; (void)a; (void)b; }
void displaySetFontDirection(void *x, int d) { (void)x; (void)d; }
void displaySetFontFill(void *x, int c) { (void)x; (void)c; }
int displayDrawString(void *x, void *f, int a, int b, void *s, int c) { (void)x; (void)f; (void)a; (void)b; (void)s; (void)c; return 0; }
int displayDrawFillRect(void *x, int a, int b, int c, int d, int e) { (void)x; (void)a; (void)b; (void)c; (void)d; (void)e; return 0; }
int displayDrawRect(void *x, int a, int b, int c, int d, int e) { (void)x; (void)a; (void)b; (void)c; (void)d; (void)e; return 0; }
int displayDrawLine(void *x, int a, int b, int c, int d, int e) { (void)x; (void)a; (void)b; (void)c; (void)d; (void)e; return 0; }
