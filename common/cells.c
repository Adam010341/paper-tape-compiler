#include "cells.h"

void dec_init(dec_t *d, uint16_t paper0, uint16_t paper1)
{
    uint8_t i;
    d->ch[0].paper = paper0;
    d->ch[1].paper = paper1;
    for (i = 0; i < 2; i++) {
        d->ch[i].sum = 0;
        d->ch[i].n = 0;
        d->ch[i].in_hole = 0;
        d->ch[i].run = 0;
    }
}

/* returns 1 when a hole starts on this channel */
static uint8_t step(dec_ch_t *c, uint16_t a)
{
    uint16_t enter = (uint16_t)(c->paper >> 1);
    uint16_t leave = (uint16_t)(c->paper - c->paper / 5u);

    if (!c->in_hole) {
        if (a < enter) {
            if (++c->run >= DEC_IN_MS) {
                c->in_hole = 1;
                c->run = 0;
                c->n = 0;
                c->sum = 0;
                return 1;
            }
        } else {
            c->run = 0;
            if (a >= leave) {               /* clearly paper: let the level follow slow drift */
                c->sum = (uint16_t)(c->sum + a);
                if (++c->n >= 32) {         /* 32 x 1023 fits in 16 bits */
                    c->paper = (uint16_t)((3u * c->paper + (c->sum >> 5)) >> 2);
                    c->sum = 0;
                    c->n = 0;
                }
            }
        }
    } else {
        if (a > leave) {
            if (++c->run >= DEC_OUT_MS) {
                c->in_hole = 0;
                c->run = 0;
            }
        } else {
            c->run = 0;
        }
    }
    return 0;
}

uint8_t dec_sample(dec_t *d, uint16_t a0, uint16_t a1)
{
    uint8_t f = 0;
    if (step(&d->ch[0], a0)) f |= DEC_HOLE0;
    if (step(&d->ch[1], a1)) f |= DEC_HOLE1;
    return f;
}
