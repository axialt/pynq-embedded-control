/* Empty stand-in for libpynq, so simple/main.c compiles on a laptop. Never called. */
#include <stdint.h>
typedef int display_t;
typedef int FontxFile;
#define ADC1 1
#define UART0 0
#define IO_AR1 1
#define SWB_UART0_TX 1
#define TEXT_DIRECTION0 0
#define RGB_BLACK 0
#define RGB_WHITE 1
#define RGB_GRAY 2
#define RGB_GREEN 3
#define RGB_YELLOW 4
#define RGB_CYAN 5
#define RGB_RED 6
static inline void pynq_init(void) {}
static inline void pynq_destroy(void) {}
static inline void adc_init(void) {}
static inline void adc_destroy(void) {}
static inline double adc_read_channel(int c) { (void)c; return 0; }
static inline void buttons_init(void) {}
static inline void buttons_destroy(void) {}
static inline int get_button_state(int b) { (void)b; return 0; }
static inline void switchbox_set_pin(int p, int f) { (void)p; (void)f; }
static inline void uart_init(int u) { (void)u; }
static inline void uart_destroy(int u) { (void)u; }
static inline void uart_reset_fifos(int u) { (void)u; }
static inline int uart_has_space(int u) { (void)u; return 1; }
static inline void uart_send(int u, uint8_t c) { (void)u; (void)c; }
static inline void sleep_msec(int ms) { (void)ms; }
static inline void display_init(display_t *d) { (void)d; }
static inline void display_destroy(display_t *d) { (void)d; }
static inline void displayFillScreen(display_t *d, int c) { (void)d; (void)c; }
static inline void InitFontx(FontxFile *f, const char *p, const char *q) { (void)f; (void)p; (void)q; }
static inline void displaySetFontDirection(display_t *d, int x) { (void)d; (void)x; }
static inline void displaySetFontFill(display_t *d, int c) { (void)d; (void)c; }
static inline void displayDrawString(display_t *d, FontxFile *f, int x, int y, uint8_t *s, int c) { (void)d; (void)f; (void)x; (void)y; (void)s; (void)c; }
static inline void displayDrawFillRect(display_t *d, int a, int b, int c, int e, int col) { (void)d; (void)a; (void)b; (void)c; (void)e; (void)col; }
static inline void displayDrawRect(display_t *d, int a, int b, int c, int e, int col) { (void)d; (void)a; (void)b; (void)c; (void)e; (void)col; }
static inline void displayDrawLine(display_t *d, int a, int b, int c, int e, int col) { (void)d; (void)a; (void)b; (void)c; (void)e; (void)col; }
