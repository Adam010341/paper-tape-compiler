#include "board.h"
#include "motion.h"

/* Timer2 ticks every 400 us; the motor gets one half-step every 5 ticks = 500 half-steps/s. */
#define TICKS_PER_FEED_STEP 5

static volatile uint8_t  feed_run, feed_div, feed_phase;
static volatile uint16_t feed_left;

/* half-step sequence on RD4..RD7 */
static const uint8_t feed_tab[8] = { 0x10, 0x30, 0x20, 0x60, 0x40, 0xC0, 0x80, 0x90 };

void __interrupt(high_priority) isr_high(void)
{
    if (PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        if (feed_run && ++feed_div >= TICKS_PER_FEED_STEP) {
            feed_div = 0;
#if FEED_REVERSE
            feed_phase = (uint8_t)((feed_phase - 1u) & 7u);
#else
            feed_phase = (uint8_t)((feed_phase + 1u) & 7u);
#endif
            LATD = (uint8_t)((LATD & 0x0Fu) | feed_tab[feed_phase]);
            if (--feed_left == 0) feed_run = 0;
        }
    }
}

void motion_init(void)
{
    /* Timer2: Fosc/4 = 8 MHz, prescaler 16 -> 2 us per count, period 200 counts = 400 us */
    PR2 = 199;
    T2CON = 0x06;                   /* postscaler 1:1, timer on, prescaler 16 */
    IPR1bits.TMR2IP = 1;
    PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
    /* Timer1: prescaler 8 -> 1 us per count. Both CCP modules compare against Timer1
       (T3CON is left at its reset value) and end the solenoid pulse in hardware. */
    T1CON = 0xB0;                   /* 16-bit read/write, prescaler 8, internal clock, stopped */
    CCP1CON = 0;
    CCP2CON = 0;
}

void feed_cells(uint8_t n)
{
    if (!n) return;
    INTCONbits.GIEH = 0;            /* 16-bit value shared with the interrupt */
    feed_left = (uint16_t)n * FEED_HALFSTEPS_PER_CELL;
    feed_div = 0;
    feed_run = 1;
    INTCONbits.GIEH = 1;
    while (feed_run) { }
    __delay_ms(20);
    INTCONbits.GIEH = 0;
    LATD &= 0x0F;                   /* coils off so the motor does not heat up; the gearbox holds the tape */
    INTCONbits.GIEH = 1;
}

void punch(uint8_t track)
{
    /* CCP compare mode 1001: the pin goes high now and the hardware pulls it
       low when Timer1 reaches CCPRx, even if the program is busy elsewhere. */
    TMR1H = 0; TMR1L = 0;
    if (track) {
        CCPR2H = (uint8_t)((PUNCH_MS * 1000UL) >> 8);
        CCPR2L = (uint8_t)((PUNCH_MS * 1000UL) & 0xFF);
        PIR2bits.CCP2IF = 0;
        T1CONbits.TMR1ON = 1;
        CCP2CON = 0x09;
        while (!PIR2bits.CCP2IF) { }
        CCP2CON = 0;                /* back to a plain output pin, which is low */
        PUNCH1_LAT = 0;
    } else {
        CCPR1H = (uint8_t)((PUNCH_MS * 1000UL) >> 8);
        CCPR1L = (uint8_t)((PUNCH_MS * 1000UL) & 0xFF);
        PIR1bits.CCP1IF = 0;
        T1CONbits.TMR1ON = 1;
        CCP1CON = 0x09;
        while (!PIR1bits.CCP1IF) { }
        CCP1CON = 0;
        PUNCH0_LAT = 0;
    }
    T1CONbits.TMR1ON = 0;
    __delay_ms(PUNCH_RETRACT_MS);
}
