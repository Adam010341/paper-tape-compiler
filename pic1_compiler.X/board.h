/* PIC #1, the compiler machine: pins and tuning numbers.
 * Everything you are likely to change after measuring the real machine is here. */
#ifndef BOARD_H
#define BOARD_H
#include <xc.h>
#include <stdint.h>

/* The PIC sits on a breadboard without a crystal: internal 8 MHz oscillator x 4 PLL = 32 MHz.
 * Comment this line out if you add an 8 MHz crystal (more accurate, not needed at 57600 baud). */
#define USE_INTOSC

#define _XTAL_FREQ 32000000UL
#define SERIAL_BAUD  57600UL
#define SERIAL_SPBRG ((uint16_t)((_XTAL_FREQ / 4UL + SERIAL_BAUD / 2UL) / SERIAL_BAUD - 1UL))   /* 138 -> 57,554 baud */

/* ---- pins ---- */
/* The LCD is optional on this machine (the PC terminal shows the same text). Nothing is read back from it. */
#define LCD_RS          LATEbits.LATE0
#define LCD_E           LATEbits.LATE1
#define LCD_DATA_SHIFT  0                   /* LCD D4..D7 on RA0..RA3 */

/* RD4..RD7 = ULN2003 IN1..IN4 of the take-up motor, written only by the timer interrupt */
#define PUNCH0_LAT      LATCbits.LATC2      /* solenoid of track 0 (bit 0): RC2 = CCP1, high = on */
#define PUNCH1_LAT      LATCbits.LATC1      /* solenoid of track 1 (bit 1): RC1 = CCP2, high = on */
#define BUTTON_DOWN()   (PORTBbits.RB2 == 0)   /* push button to GND, internal pull-up */

/* ---- take-up: 28BYJ-48 winding the tape onto a cardboard tube (about 32 mm across) ----
 * Measure the tube: half-steps per cell = 5.5 mm / (diameter x 3.1416) x 4076.   30 mm -> 238, 32 mm -> 223, 35 mm -> 204 */
#ifndef FEED_HALFSTEPS_PER_CELL
#define FEED_HALFSTEPS_PER_CELL 223 /* about 5.5 mm on a 32 mm tube; the tape must move at least 5 mm per cell */
#endif
#ifndef FEED_REVERSE
#define FEED_REVERSE         0      /* 1 if the motor unwinds instead of winding */
#endif
#ifndef FLUSH_CELLS
#define FLUSH_CELLS          14     /* after the last hole: wind on until it has passed the reader (48 mm away) */
#endif

/* ---- punch ---- */
#ifndef PUNCH_MS
#define PUNCH_MS             50     /* solenoid on-time, at most 65 */
#endif
#ifndef PUNCH_RETRACT_MS
#define PUNCH_RETRACT_MS     130    /* wait for the pin to come out of the cork before the tape moves */
#endif

#ifndef DRY_BYTE_MS
#define DRY_BYTE_MS          100    /* dry run: time per byte */
#endif

#endif
