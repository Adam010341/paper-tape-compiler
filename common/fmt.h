/* Small number-to-text helpers (printf would cost several kB of flash). */
#ifndef FMT_H
#define FMT_H
#include <stdint.h>

/* decimal, no leading zeros; returns a pointer to the terminating NUL */
char *fmt_u16(char *dst, uint16_t v);
/* decimal, exactly `digits` digits with leading zeros (digits <= 5) */
char *fmt_pad(char *dst, uint16_t v, uint8_t digits);
char *fmt_hex8(char *dst, uint8_t v);
char *fmt_str(char *dst, const char *s);

#endif
