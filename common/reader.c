#include "reader.h"

enum { ST_SEEK = 0, ST_START1, ST_START2, ST_LEN, ST_NLEN, ST_CODE, ST_CRC, ST_END1, ST_END2 };

void reader_reset(reader_t *r)
{
    r->state = ST_SEEK;
    r->zeros = 0;
    r->nbits = 0;
    r->len = 0;
    r->count = 0;
}

uint8_t reader_busy(const reader_t *r)
{
    return r->state != ST_SEEK;
}

static rd_event_t on_byte(reader_t *r, uint8_t b)
{
    switch (r->state) {
    case ST_START1:
        if (b == TAPE_START1) { r->state = ST_START2; return RD_EV_NONE; }
        break;
    case ST_START2:
        if (b == TAPE_START2) { r->state = ST_LEN; return RD_EV_START; }
        break;
    case ST_LEN:
        r->len = b;
        r->state = ST_NLEN;
        return RD_EV_NONE;
    case ST_NLEN:
        if (b == (uint8_t)~r->len && r->len != 0) {
            r->count = 0;
            r->crc = crc8_update(0xFF, r->len);
            r->state = ST_CODE;
            return RD_EV_NONE;
        }
        reader_reset(r);
        return RD_EV_LEN_ERROR;
    case ST_CODE:
        r->buf[r->count++] = b;
        r->crc = crc8_update(r->crc, b);
        if (r->count >= r->len) r->state = ST_CRC;
        return RD_EV_PROGRESS;
    case ST_CRC:
        if (b == r->crc) { r->state = ST_END1; return RD_EV_NONE; }
        reader_reset(r);
        return RD_EV_CRC_ERROR;
    case ST_END1:
        if (b == TAPE_END1) { r->state = ST_END2; return RD_EV_NONE; }
        reader_reset(r);
        return RD_EV_END_ERROR;
    default: /* ST_END2 */
        r->state = ST_SEEK;
        r->zeros = 0;
        r->nbits = 0;
        return (b == TAPE_END2) ? RD_EV_DONE : RD_EV_END_ERROR;
    }
    reader_reset(r);
    return RD_EV_NONE;
}

rd_event_t reader_feed_bit(reader_t *r, uint8_t bit)
{
    if (r->state == ST_SEEK) {
        if (!bit) {
            if (r->zeros < 255) r->zeros++;
        } else {
            if (r->zeros >= TAPE_MIN_ZERO_CELLS) {   /* the first 1 after the blank lead-in starts the frame */
                r->state = ST_START1;
                r->sh = 1;
                r->nbits = 1;
            }
            r->zeros = 0;
        }
        return RD_EV_NONE;
    }
    r->sh = (uint8_t)((uint8_t)(r->sh << 1) | (bit ? 1u : 0u));
    if (++r->nbits < 8) return RD_EV_NONE;
    r->nbits = 0;
    return on_byte(r, r->sh);
}

rd_event_t reader_feed_byte(reader_t *r, uint8_t b)
{
    rd_event_t ev = RD_EV_NONE, e;
    uint8_t i;
    for (i = 0; i < 8; i++) {
        e = reader_feed_bit(r, (uint8_t)((uint8_t)(b >> (uint8_t)(7u - i)) & 1u));
        if (e != RD_EV_NONE) ev = e;
    }
    return ev;
}
