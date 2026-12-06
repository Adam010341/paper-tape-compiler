/* Configuration bits, the same for both PIC18F4520s. Include from main.c only.
 * Clock: 8 MHz crystal x 4 PLL = 32 MHz.  Building with -DUSE_INTOSC uses the
 * internal 8 MHz oscillator x 4 PLL instead (no crystal needed, about 2% less
 * accurate: fine for the motors, borderline for 115200 baud). */
#ifndef CONFIG_BITS_H
#define CONFIG_BITS_H

#ifdef USE_INTOSC
#pragma config OSC = INTIO67
#else
#pragma config OSC = HSPLL
#endif
#pragma config FCMEN = OFF, IESO = OFF
#pragma config PWRT = ON
#pragma config BOREN = SBORDIS, BORV = 1    /* brown-out reset on, 4.3 V step */
#pragma config WDT = OFF                    /* default is ON: the PIC would reset every ~2 minutes */
#pragma config CCP2MX = PORTC
#pragma config PBADEN = OFF                 /* PORTB pins start as digital */
#pragma config LPT1OSC = OFF
#pragma config MCLRE = ON
#pragma config STVREN = ON
#pragma config LVP = OFF                    /* frees RB5 */
#pragma config XINST = OFF

#endif
