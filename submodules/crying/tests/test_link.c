#include <math.h>
#include <stdio.h>
#include <string.h>
#include "volume_link.h"

static int failures = 0;

#define CHECK(cond, msg)                                            \
  do {                                                              \
    if (cond) {                                                     \
      printf("ok    %s\n", msg);                                    \
    } else {                                                        \
      printf("FAIL  %s  (line %d)\n", msg, __LINE__);               \
      failures++;                                                   \
    }                                                               \
  } while (0)

static bool fmt_is(double pct, const char *expected) {
  char buf[VL_MAX_MSG + 1];
  int n = vl_format(buf, sizeof buf, pct);
  return n == (int)strlen(expected) && memcmp(buf, expected, (size_t)n) == 0;
}

static bool parses(const char *s, double expect) {
  double v = -1.0;
  return vl_parse(s, strlen(s), &v) && fabs(v - expect) < 1e-9;
}

static bool rejects(const char *s) {
  double v;
  return !vl_parse(s, strlen(s), &v);
}

/* Feeds a whole string; returns how many valid values came out. */
static int feed(vl_rx_t *rx, const char *s, double *last) {
  int count = 0;
  for (size_t i = 0; s[i] != '\0'; i++) {
    if (vl_rx_byte(rx, (uint8_t)s[i], last)) count++;
  }
  return count;
}

int main(void) {
  char buf[VL_MAX_MSG + 1];

  /* --- sender: exact text format, always 5 decimals --- */
  CHECK(fmt_is(87.5, "87.50000\n"), "87.5 is sent as 87.50000");
  CHECK(fmt_is(10.0, "10.00000\n"), "10 is sent as 10.00000");
  CHECK(fmt_is(100.0, "100.00000\n"), "100 is sent as 100.00000 (10 bytes)");
  CHECK(fmt_is(55.555555, "55.55556\n"), "55.555555 rounds to 55.55556");
  CHECK(fmt_is(99.999999, "100.00000\n"), "99.999999 rounds up to 100.00000");
  CHECK(fmt_is(150.0, "100.00000\n"), "above 100 is limited to 100");
  CHECK(fmt_is(3.0, "10.00000\n"), "below 10 is limited to 10");
  CHECK(vl_format(buf, sizeof buf, NAN) == -1, "NaN is refused");
  CHECK(vl_format(buf, sizeof buf, INFINITY) == -1, "infinity is refused");
  CHECK(vl_format(buf, 5, 50.0) == -1, "a too small buffer is refused");
  CHECK(vl_format(buf, sizeof buf, 100.0) <= VL_MAX_MSG, "longest message is 10 bytes");

  /* --- receiver: strict validation --- */
  CHECK(parses("87.50000", 87.5), "valid: 87.50000");
  CHECK(parses("100.00000", 100.0), "valid: 100.00000 (upper limit)");
  CHECK(parses("10.00000", 10.0), "valid: 10.00000 (lower limit)");
  CHECK(rejects("87.5"), "rejected: too few decimals (truncated)");
  CHECK(rejects("87.500000"), "rejected: too many decimals");
  CHECK(rejects("9.99999"), "rejected: below 10 %");
  CHECK(rejects("100.00001"), "rejected: above 100 %");
  CHECK(rejects("-5.00000"), "rejected: negative");
  CHECK(rejects("87,50000"), "rejected: comma instead of point");
  CHECK(rejects("8a.50000"), "rejected: letter inside");
  CHECK(rejects("087.5000"), "rejected: leading zero");
  CHECK(rejects(" 87.5000"), "rejected: leading space");
  CHECK(rejects(""), "rejected: empty");
  CHECK(rejects("87.588.12345"), "rejected: two messages glued together");
  CHECK(rejects("1e2.00000"), "rejected: exponent notation");

  /* --- receiver: byte stream with noise, cuts and joins mid-message --- */
  vl_rx_t rx;
  double v = 0.0;
  vl_rx_init(&rx);
  CHECK(feed(&rx, "87.50000\n", &v) == 1 && fabs(v - 87.5) < 1e-9,
        "stream: one clean message");
  CHECK(feed(&rx, "55.00000\n56.00000\n", &v) == 2 && fabs(v - 56.0) < 1e-9,
        "stream: two messages in one go");
  CHECK(feed(&rx, "XX.junk\n", &v) == 0, "stream: noise line is dropped");
  CHECK(feed(&rx, "70.12345\r\n", &v) == 1 && fabs(v - 70.12345) < 1e-9,
        "stream: an added carriage return is tolerated");

  vl_rx_init(&rx);
  CHECK(feed(&rx, "4567\n", &v) == 0 && rx.bad_lines == 1,
        "joining mid-message: the partial line is counted bad");
  CHECK(feed(&rx, "60.00000\n", &v) == 1 && fabs(v - 60.0) < 1e-9,
        "joining mid-message: the next message is read correctly");

  vl_rx_init(&rx);
  CHECK(feed(&rx, "88.12\n", &v) == 0, "a message cut short is rejected");
  CHECK(feed(&rx, "88.12345\n", &v) == 1, "and the following message is fine");

  vl_rx_init(&rx);
  CHECK(feed(&rx, "123456789012345678901234567890\n", &v) == 0 && rx.len == 0,
        "a very long line cannot overflow the buffer");
  CHECK(feed(&rx, "40.00000\n", &v) == 1, "receiver recovers after a long line");

  /* --- round trip: everything the sender can produce is accepted --- */
  bool all_ok = true;
  for (int i = 0; i <= 9000; i++) {
    double pct = 10.0 + i * 0.01;
    int n = vl_format(buf, sizeof buf, pct);
    double back = 0.0;
    if (n < 0 || !vl_parse(buf, (size_t)n - 1, &back) || fabs(back - pct) > 0.000006) {
      all_ok = false;
      break;
    }
  }
  CHECK(all_ok, "9001 values from 10.00 to 100.00 survive sender -> receiver");

  printf("\n%s (%d failure%s)\n", failures ? "SOME TESTS FAILED" : "ALL PASSED",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
