/* Just enough of libpynq for ../../simple/main.c to compile on a laptop. The tests never call
 * these: they only use the decision, baby and input parts of main.c. */
#include <stdint.h>
typedef int display_t;
typedef int FontxFile;
#define RGB_BLACK 0
#define RGB_WHITE 1
#define RGB_YELLOW 2
#define RGB_GREEN 3
#define RGB_RED 4
#define IO_A0 0
#define IO_A1 1
#define IO_A2 2
#define IO_A3 3
#define IO_AR1 21
#define IO_AR3 23
#define SWB_UART0_RX 0
#define SWB_UART0_TX 1
#define SWB_UART1_RX 2
#define SWB_UART1_TX 3
#define UART0 0
#define UART1 1
#define SWITCH0 0
#define SWITCH1 1
#define BUTTON3 3
static inline void pynq_init(void) {}
static inline void pynq_destroy(void) {}
static inline void switches_init(void) {}
static inline void buttons_init(void) {}
static inline int get_switch_state(int n) { return n * 0; }
static inline int get_button_state(int n) { return n * 0; }
static inline void display_init(display_t *d) { (void)d; }
static inline void display_destroy(display_t *d) { (void)d; }
static inline void displayFillScreen(display_t *d, int c) { (void)d; (void)c; }
static inline void displayDrawFillRect(display_t *d, int a, int b, int c, int e, int f) { (void)d; (void)a; (void)b; (void)c; (void)e; (void)f; }
static inline void displayDrawString(display_t *d, FontxFile *f, int x, int y, uint8_t *s, uint16_t c) { (void)d; (void)f; (void)x; (void)y; (void)s; (void)c; }
static inline void InitFontx(FontxFile *f, const char *p, const char *q) { (void)f; (void)p; (void)q; }
static inline void switchbox_set_pin(int a, int b) { (void)a; (void)b; }
static inline void uart_init(int u) { (void)u; }
static inline void uart_destroy(int u) { (void)u; }
static inline void uart_reset_fifos(int u) { (void)u; }
static inline int uart_has_data(int u) { return u * 0; }
static inline int uart_has_space(int u) { return u * 0 + 1; }
static inline uint8_t uart_recv(int u) { return (uint8_t)(u * 0); }
static inline void uart_send(int u, uint8_t b) { (void)u; (void)b; }
static inline void sleep_msec(int ms) { (void)ms; }
