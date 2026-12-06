/* Finds the holes in the two analog sensor signals.
 *
 * Each track has an IR LED under the tape and a phototransistor above it.
 * Paper gives a high voltage, a hole a low one. Call dec_sample() once per
 * millisecond with the two ADC readings (0..1023). Each track is watched on
 * its own, so the two punches do not have to be lined up with each other:
 * a hole is reported once, when it STARTS, and the bits come out in the order
 * the holes arrive.
 *
 *   hole starts:  reading below 1/2 of the paper level for DEC_IN_MS samples in a row
 *   hole ends:    reading above 4/5 of the paper level for DEC_OUT_MS samples in a row
 *
 * The paper level follows slow drift (only while the track sees paper). */
#ifndef CELLS_H
#define CELLS_H
#include <stdint.h>

#ifndef DEC_IN_MS
#define DEC_IN_MS  3
#endif
#ifndef DEC_OUT_MS
#define DEC_OUT_MS 8
#endif
#define DEC_PAPER_MIN 300       /* ADC counts (about 1.5 V): below this the track is not looking at paper */

#define DEC_HOLE0 1             /* a hole started in track 0: the next bit is 0 */
#define DEC_HOLE1 2             /* a hole started in track 1: the next bit is 1 */

typedef struct {
    uint16_t paper;             /* reading with paper over the sensor */
    uint16_t sum;
    uint8_t  n, in_hole, run;
} dec_ch_t;

typedef struct { dec_ch_t ch[2]; } dec_t;

void    dec_init(dec_t *d, uint16_t paper0, uint16_t paper1);
uint8_t dec_sample(dec_t *d, uint16_t a0, uint16_t a1);

#endif
