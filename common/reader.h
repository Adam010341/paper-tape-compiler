/* Turns the cells coming off the tape (one bit each) back into a checked program. */
#ifndef READER_H
#define READER_H
#include <stdint.h>
#include "tape.h"

typedef enum {
    RD_EV_NONE = 0,
    RD_EV_START,        /* both start codes seen                        */
    RD_EV_PROGRESS,     /* one more code byte stored (count / len)      */
    RD_EV_LEN_ERROR,    /* length and its inverse disagree, or length 0 */
    RD_EV_CRC_ERROR,    /* program read, checksum wrong: do not run     */
    RD_EV_END_ERROR,    /* checksum right but the end code is wrong: a cell was lost or doubled */
    RD_EV_DONE          /* buf[0..len) is a verified program            */
} rd_event_t;

typedef struct {
    uint8_t state, zeros, sh, nbits, len, count, crc;
    uint8_t buf[CODE_MAX];
} reader_t;

void       reader_reset(reader_t *r);
rd_event_t reader_feed_bit(reader_t *r, uint8_t bit);
/* a whole byte at once, MSB first (the "virtual tape" over the UART); returns the last event that was not NONE */
rd_event_t reader_feed_byte(reader_t *r, uint8_t b);
/* 1 while a frame is being received (used for the "tape stopped" time-out) */
uint8_t    reader_busy(const reader_t *r);

#endif
