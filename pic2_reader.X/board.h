/* PIC #2, the tape computer: pins and tuning numbers. */
#ifndef BOARD_H
#define BOARD_H
#include <xc.h>
#include <stdint.h>

/* The PIC sits on a breadboard without a crystal: internal 8 MHz oscillator x 4 PLL = 32 MHz.
 * Comment this line out if you add an 8 MHz crystal. */
#define USE_INTOSC

#define _XTAL_FREQ 32000000UL
#define SERIAL_BAUD  57600UL
#define SERIAL_SPBRG ((uint16_t)((_XTAL_FREQ / 4UL + SERIAL_BAUD / 2UL) / SERIAL_BAUD - 1UL))

/* ---- pins ---- */
#define LCD_RS          LATEbits.LATE0
#define LCD_E           LATEbits.LATE1
#define LCD_DATA_SHIFT  2                   /* LCD D4..D7 on RA2..RA5 */

#define TRACK0_ADC_CH   0                   /* RA0/AN0: phototransistor of track 0 (paper = high voltage, hole = low) */
#define TRACK1_ADC_CH   1                   /* RA1/AN1: phototransistor of track 1 */
#define BUTTON_DOWN()   (PORTBbits.RB2 == 0)
#define LED_LOAD        LATBbits.LATB3      /* optional stage lights: loading / checksum ok / ran */
#define LED_CHECK       LATBbits.LATB4
#define LED_RUN         LATBbits.LATB5

/* ---- reading ---- */
#ifndef STOP_MS
#define STOP_MS         3000    /* inside a program: this long without a new hole = the tape has stopped */
#endif
/* the thresholds of the hole detector are in common/cells.h */

/* power-on sensor check */
#ifndef BOOT_SHOW_MS
#define BOOT_SHOW_MS    1200    /* how long the two sensor voltages stay on the LCD */
#endif

#endif
