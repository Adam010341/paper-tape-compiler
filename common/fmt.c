#include "fmt.h"

char *fmt_pad(char *dst, uint16_t v, uint8_t digits)
{
    uint8_t i = digits;
    while (i) {
        dst[--i] = (char)('0' + v % 10);
        v /= 10;
    }
    dst[digits] = 0;
    return dst + digits;
}

char *fmt_u16(char *dst, uint16_t v)
{
    uint8_t digits = 1;
    uint16_t t = v;
    while (t >= 10) { t /= 10; digits++; }
    return fmt_pad(dst, v, digits);
}

char *fmt_hex8(char *dst, uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    dst[0] = hex[v >> 4];
    dst[1] = hex[v & 0x0F];
    dst[2] = 0;
    return dst + 2;
}

char *fmt_str(char *dst, const char *s)
{
    while (*s) *dst++ = *s++;
    *dst = 0;
    return dst;
}
