/*
 * PC stand-in for libpynq, used ONLY by the tests in this folder.
 * It declares just the names and signatures that were checked in the libpynq
 * documentation (5EWC0-2023, v0.2.5/0.2.6) so main.c, ui.c and the receiver
 * example can be built and run on a normal computer. It is NOT the real library.
 */
#ifndef LIBPYNQ_PC_STUB_H
#define LIBPYNQ_PC_STUB_H
#include <stdbool.h>
#include <stdint.h>

typedef enum { ADC0 = 1, ADC1 = 9, ADC2 = 6, ADC3 = 15, ADC4 = 5, ADC5 = 13 } adc_channel_t;
typedef enum { IO_AR0 = 0, IO_AR1 = 1, IO_A0 = 14, IO_A1 = 15 } io_t;
typedef enum { SWB_UART0_RX = 0, SWB_UART0_TX = 1, SWB_UART1_RX = 2, SWB_UART1_TX = 3 } io_configuration_t;
typedef enum { UART0 = 0, UART1 = 1, NUM_UARTS } uart_index_t;

#define DISPLAY_HEIGHT 240
#define DISPLAY_WIDTH 240
enum colors { RGB_RED = 0xf800, RGB_GREEN = 0x07e0, RGB_BLUE = 0x001f, RGB_BLACK = 0x0000,
              RGB_WHITE = 0xffff, RGB_GRAY = 0x8c51, RGB_YELLOW = 0xFFE0, RGB_CYAN = 0x07FF,
              RGB_PURPLE = 0xF81F };
enum directions { TEXT_DIRECTION0 = 0, TEXT_DIRECTION90, TEXT_DIRECTION180, TEXT_DIRECTION270,
                  NUM_TEXT_DIRECTIONS };
typedef struct display_t { int unused; } display_t;
typedef struct FontxFile { const char *path; } FontxFile;

void pynq_init(void);
void pynq_destroy(void);
void adc_init(void);
void adc_destroy(void);
double adc_read_channel(adc_channel_t channel);
void switchbox_set_pin(const io_t pin_number, const io_configuration_t io_type);
void uart_init(const int uart);
void uart_destroy(const int uart);
void uart_send(const int uart, const uint8_t data);
uint8_t uart_recv(const int uart);
bool uart_has_data(const int uart);
bool uart_has_space(const int uart);
void uart_reset_fifos(const int uart);
void sleep_msec(int msec);

void display_init(display_t *display);
void display_destroy(display_t *display);
void displayFillScreen(display_t *display, uint16_t color);
void displayDrawFillRect(display_t *display, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t color);
int displayDrawString(display_t *display, FontxFile *fx, uint16_t x, uint16_t y, uint8_t *ascii, uint16_t color);
void displaySetFontDirection(display_t *display, uint16_t dir);
void displaySetFontFill(display_t *display, uint16_t color);
void InitFontx(FontxFile *fxs, const char *f0, const char *f1);
#endif
