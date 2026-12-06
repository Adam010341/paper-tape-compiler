#include "tape.h"

uint8_t crc8_update(uint8_t crc, uint8_t b)
{
    uint8_t i;
    crc ^= b;
    for (i = 0; i < 8; i++)
        crc = (uint8_t)((crc & 0x80) ? ((crc << 1) ^ 0x07) : (crc << 1));
    return crc;
}

uint8_t tape_crc(const uint8_t *code, uint8_t n)
{
    uint8_t crc = crc8_update(0xFF, n), i;
    for (i = 0; i < n; i++)
        crc = crc8_update(crc, code[i]);
    return crc;
}

uint16_t tape_total_bytes(uint8_t n)
{
    return (uint16_t)(TAPE_LEAD_BYTES + 4 + 1 + 2) + n;
}

uint8_t tape_byte(const uint8_t *code, uint8_t n, uint8_t crc, uint16_t i)
{
    if (i < TAPE_LEAD_BYTES) return 0x00;
    i -= TAPE_LEAD_BYTES;
    if (i == 0) return TAPE_START1;
    if (i == 1) return TAPE_START2;
    if (i == 2) return n;
    if (i == 3) return (uint8_t)~n;
    i -= 4;
    if (i < n) return code[i];
    if (i == n) return crc;
    return (i == (uint16_t)n + 1u) ? TAPE_END1 : TAPE_END2;
}

uint16_t tape_total_cells(uint8_t n)
{
    return (uint16_t)(tape_total_bytes(n) * 8u);
}

uint8_t tape_cell(const uint8_t *code, uint8_t n, uint8_t crc, uint16_t k)
{
    uint8_t b = tape_byte(code, n, crc, (uint16_t)(k >> 3));
    return (uint8_t)((uint8_t)(b >> (uint8_t)(7u - (uint8_t)(k & 7u))) & 1u);
}
