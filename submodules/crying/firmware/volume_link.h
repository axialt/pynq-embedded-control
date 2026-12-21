/*
 * volume_link.h - the message that carries the crying volume from the
 * Crying board (UART1 TX) to the Decision Making board (UART1 RX).
 *
 * Format, from Section 2 of the design document (".5f, 10 to 100 %"):
 *
 *     <integer part> "." <exactly 5 digits> "\n"        e.g.  "87.50000\n"
 *
 * It is plain text, 9 or 10 bytes long ("100.00000\n" is the longest), sent
 * at least every 100 ms. No checksum exists, so the receiver MUST validate:
 * exactly 5 decimals, digits only, value in 10..100. vl_rx_byte() does that.
 *
 * No libpynq calls in here: the Decision Making team can copy this file pair
 * as is, and it can be tested on any computer.
 */
#ifndef VOLUME_LINK_H
#define VOLUME_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VL_MIN_PCT 10.0 /* lowest valid volume  (spec: 10 .. 100 %)  */
#define VL_MAX_PCT 100.0
#define VL_MAX_MSG 10   /* "100.00000\n" */

/*
 * Writes the message for `pct` into buf (needs VL_MAX_MSG + 1 bytes, the last
 * one is a text terminator that is NOT part of the message).
 * pct is limited to 10..100. Returns the number of bytes to send, or -1 when
 * pct is not a number or the buffer is too small.
 * Only integers are formatted, so the result never depends on the locale.
 */
int vl_format(char *buf, size_t size, double pct);

/* Checks one received line WITHOUT its newline. True and *pct_out on success. */
bool vl_parse(const char *s, size_t len, double *pct_out);

/* Receiver: feed it the bytes from uart_recv() one by one. */
typedef struct {
  char line[VL_MAX_MSG + 2];
  size_t len;
  bool overflow;          /* the current line is already too long        */
  unsigned long bad_lines; /* lines that were rejected (noise, truncated) */
} vl_rx_t;

void vl_rx_init(vl_rx_t *rx);

/* Returns true when this byte completed a VALID message (value in *pct_out). */
bool vl_rx_byte(vl_rx_t *rx, uint8_t byte, double *pct_out);

#endif /* VOLUME_LINK_H */
