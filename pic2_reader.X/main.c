/* PIC #2: the tape computer (two-track tape).
 *
 *   holes --2 IR pairs--> AN0, AN1 --> hole detector --> frame check --> stack machine --> LCD
 *
 * It does not know when the paper moves. Every millisecond the timer interrupt
 * measures the two phototransistors; common/cells.c turns the two voltages into
 * holes (each track on its own), and every hole is one bit: track 0 = 0,
 * track 1 = 1. common/reader.c finds the start code, checks length, checksum
 * and end code, and only then is the program run.
 *
 * At power-on the two sensors must see paper: their voltages are shown and
 * taken as the "paper" level. Keep the button held to use that screen as a
 * live meter while setting the trimmers. Without paper (or without the reader
 * head at all) the sensors are switched off and only the UART is used.
 *
 * The UART is for development: every bit is echoed, and a line ":A5" typed
 * (or sent by PIC #1) is taken as a byte of tape, so the whole chain can be
 * tested without the reader head.
 */
#include "board.h"
#include "config_bits.h"
#include "tape.h"
#include "reader.h"
#include "cells.h"
#include "vm.h"
#include "lcd.h"
#include "serial.h"
#include "fmt.h"

#define Q_SIZE 64                        /* power of two; one entry = one bit seen by the sensors */
static volatile uint8_t  q[Q_SIZE], q_in, q_out;
#define VQ_SIZE 128                      /* power of two; one entry = one byte of virtual tape from the UART */
static volatile uint8_t  vq[VQ_SIZE], vq_in, vq_out;
static volatile uint16_t adc0, adc1;     /* latest readings, 0..1023 */
static volatile uint16_t idle_ms;        /* time since the last bit */
static volatile uint8_t  tick;           /* counts milliseconds, wraps */
static volatile uint8_t  dec_on;
static volatile uint8_t  vt_on, vt_n, vt_hi;     /* ":HH" parser for the virtual tape */

static dec_t    dec;                     /* used by the timer interrupt only while dec_on is 1 */
static reader_t rd;
static uint16_t cells_seen;

#define Q_PUSH(v) do { uint8_t n_ = (uint8_t)((q_in + 1u) & (Q_SIZE - 1u)); \
                       if (n_ != q_out) { q[q_in] = (v); q_in = n_; } } while (0)

/* one conversion: 12 TAD acquisition + 11 TAD at 2 us = about 46 us */
#define ADC_READ(ch, dst) do { ADCON0 = (uint8_t)(((ch) << 2) | 0x01); ADCON0bits.GO = 1; \
                               while (ADCON0bits.GO) { } \
                               (dst) = (uint16_t)(((uint16_t)ADRESH << 8) | ADRESL); } while (0)

void __interrupt(high_priority) isr_high(void)
{
    uint16_t a0, a1;
    uint8_t f;

    if (PIR1bits.TMR2IF) {               /* every 1 ms */
        PIR1bits.TMR2IF = 0;
        ADC_READ(TRACK0_ADC_CH, a0);
        ADC_READ(TRACK1_ADC_CH, a1);
        adc0 = a0;
        adc1 = a1;
        tick++;
        if (idle_ms < 60000u) idle_ms++;
        if (dec_on) {
            f = dec_sample(&dec, a0, a1);
            if (f & DEC_HOLE0) Q_PUSH(0);
            if (f & DEC_HOLE1) Q_PUSH(1);
        }
    }
}

void __interrupt(low_priority) isr_low(void)
{
    uint8_t c, h, n;

    if (PIR1bits.RCIF) {
        if (RCSTAbits.OERR) {
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        c = RCREG;
        if (c == ':') {
            vt_on = 1; vt_n = 0;
        } else if (vt_on) {
            if (c >= '0' && c <= '9') h = (uint8_t)(c - '0');
            else if (c >= 'A' && c <= 'F') h = (uint8_t)(c - 'A' + 10);
            else if (c >= 'a' && c <= 'f') h = (uint8_t)(c - 'a' + 10);
            else h = 0xFF;
            if (h == 0xFF) {
                vt_on = 0;
            } else if (vt_n == 0) {
                vt_hi = h; vt_n = 1;
            } else {
                vt_on = 0;
                n = (uint8_t)((vq_in + 1u) & (VQ_SIZE - 1u));
                if (n != vq_out) { vq[vq_in] = (uint8_t)((uint8_t)(vt_hi << 4) | h); vq_in = n; }
            }
        }
    }
}

static void io_init(void)
{
#ifdef USE_INTOSC
    OSCCON = 0x70;
    OSCTUNEbits.PLLEN = 1;
#endif
    ADCON1 = 0x0D;                       /* AN0 and AN1 analog, the rest digital */
    ADCON2 = 0xAE;                       /* right justified, 12 TAD acquisition, Fosc/64 */
    ADCON0 = 0x01;                       /* ADC on */
    CMCON = 0x07;
    LATA = 0; TRISA = (uint8_t)((TRISA & 0xC3u) | 0x03u);   /* RA2..RA5: LCD data; RA0, RA1 analog inputs */
    LATE = 0;
    TRISEbits.TRISE0 = 0;                /* single bits only: bit 4 of TRISE is PSPMODE */
    TRISEbits.TRISE1 = 0;
    LATB = 0;
    TRISB = 0xC7;                        /* RB2 button in (RB0, RB1 spare); RB3..RB5 lights out */
    INTCON2bits.RBPU = 0;                /* pull-up for the button */
}

static void timer_init(void)
{
    /* Timer2: 8 MHz / 16 = 2 us per count, 250 counts, postscaler 2 -> 1 ms */
    PR2 = 249;
    T2CON = 0x0E;
    IPR1bits.TMR2IP = 1;
    PIR1bits.TMR2IF = 0;
    PIE1bits.TMR2IE = 1;
}

static void wait_ms_ticks(uint8_t n)     /* wait n timer interrupts (n fresh ADC readings) */
{
    uint8_t t0 = tick;
    while ((uint8_t)(tick - t0) < n) { }
}

static char *put_volts(char *p, uint16_t raw)    /* "3.81" */
{
    uint16_t mv = (uint16_t)(((uint32_t)raw * 5000UL) / 1023UL);
    p = fmt_u16(p, mv / 1000u);
    *p++ = '.';
    return fmt_pad(p, (mv % 1000u) / 10u, 2);
}

/* Measure both sensors (64 ms average), show them, and use them as the paper level.
   Returns 1 and starts the hole detector when both see paper. */
static uint8_t calibrate(void)
{
    char m[17], *p;
    uint16_t s0 = 0, s1 = 0;
    uint8_t i, ok;

    dec_on = 0;
    for (i = 0; i < 64; i++) {
        wait_ms_ticks(1);
        INTCONbits.GIEH = 0;
        s0 = (uint16_t)(s0 + adc0);
        s1 = (uint16_t)(s1 + adc1);
        INTCONbits.GIEH = 1;
    }
    s0 >>= 6;
    s1 >>= 6;
    p = fmt_str(m, "T0 ");
    p = put_volts(p, s0);
    p = fmt_str(p, " T1 ");
    put_volts(p, s1);
    lcd_line(0, m);
    serial_puts(m); serial_crlf();
    ok = (s0 >= DEC_PAPER_MIN && s1 >= DEC_PAPER_MIN) ? 1 : 0;
    lcd_line(1, ok ? "PAPER OK" : "NO PAPER: UART");
    if (ok) {
        dec_init(&dec, s0, s1);
        dec_on = 1;
    }
    return ok;
}

static void lights(uint8_t load, uint8_t check, uint8_t run)
{
    LED_LOAD = load ? 1 : 0;
    LED_CHECK = check ? 1 : 0;
    LED_RUN = run ? 1 : 0;
}

static void waiting(void)
{
    reader_reset(&rd);
    cells_seen = 0;
    lights(0, 0, 0);
    lcd_line(0, "TAPE COMPUTER");
    lcd_line(1, dec_on ? "WAITING FOR TAPE" : "SENSORS OFF:UART");
}

static void show_cells(void)
{
    char m[17], *p;
    p = fmt_str(m, "CELLS ");
    fmt_u16(p, cells_seen);
    lcd_line(1, m);
}

static void run_program(void)
{
    char top[17], bottom[17], *p, num[6];
    vm_result_t res;
    vm_err_t ve;
    uint8_t i, used;

    ve = vm_run(rd.buf, rd.len, &res);
    p = fmt_str(top, "RUN ");
    p = fmt_u16(p, rd.len);
    fmt_str(p, ve == VM_OK ? " B  OK" : " B  FAIL");

    serial_puts(ve == VM_OK ? "OUT" : "FAIL");
    if (ve != VM_OK) {
        fmt_str(bottom, vm_err_text(ve));
        serial_putc(' '); serial_puts(vm_err_text(ve));
    } else if (res.n_out == 0) {
        fmt_str(bottom, "NO OUTPUT");
    } else {
        p = fmt_str(bottom, "OUT:");
        used = 4;
        for (i = 0; i < res.n_out && i < VM_OUT_MAX; i++) {
            uint8_t w = (uint8_t)(fmt_u16(num, res.out[i]) - num);
            serial_putc(' '); serial_puts(num);
            if (used + 1u + w <= 16u) {          /* show as many results as fit on the line */
                *p++ = ' ';
                p = fmt_str(p, num);
                used = (uint8_t)(used + 1u + w);
            }
        }
    }
    serial_crlf();
    lcd_line(0, top);
    lcd_line(1, bottom);
    lights(0, 1, ve == VM_OK);
}

static void refuse(const char *why)
{
    lights(0, 0, 0);
    lcd_line(0, why);
    lcd_line(1, "NOT RUN");
    serial_crlf(); serial_puts(why); serial_crlf();
}

static void on_bit(uint8_t bit)
{
    char m[17], *p;
    rd_event_t ev;

    cells_seen++;
    serial_putc(bit ? '1' : '0');
    ev = reader_feed_bit(&rd, bit);
    switch (ev) {
    case RD_EV_START:
        lights(1, 0, 0);
        lcd_line(0, "START CODE");
        serial_puts(" START\r\n");
        break;
    case RD_EV_PROGRESS:
        p = fmt_str(m, "LOAD ");
        p = fmt_pad(p, rd.count, 3);
        *p++ = '/';
        fmt_pad(p, rd.len, 3);
        lcd_line(0, m);
        break;
    case RD_EV_LEN_ERROR: refuse("LENGTH ERROR"); return;
    case RD_EV_CRC_ERROR: refuse("CRC ERROR");    return;
    case RD_EV_END_ERROR: refuse("END CODE ERROR"); return;
    case RD_EV_DONE:
        serial_crlf();
        run_program();
        return;
    default:
        break;
    }
    if (!(cells_seen & 7u) || ev != RD_EV_NONE) show_cells();   /* the count shows a dead track at a glance */
}

void main(void)
{
    uint8_t b, k;
    uint16_t idle;

    io_init();
    lcd_init();
    serial_init();
    timer_init();
    RCONbits.IPEN = 1;
    INTCONbits.GIEH = 1;
    INTCONbits.GIEL = 1;

    serial_puts("\r\nTape computer ready.\r\n");
    /* power-on sensor check; keep the button held to use it as a live meter while setting the trimmers */
    do {
        calibrate();
        __delay_ms(BOOT_SHOW_MS / 4);
    } while (BUTTON_DOWN());
    __delay_ms(BOOT_SHOW_MS);
    waiting();

    for (;;) {
        if (q_out != q_in) {
            b = q[q_out];
            q_out = (uint8_t)((q_out + 1u) & (Q_SIZE - 1u));
            INTCONbits.GIEH = 0;
            idle_ms = 0;
            INTCONbits.GIEH = 1;
            on_bit(b);
        }
        if (vq_out != vq_in) {           /* a byte of virtual tape: eight cells, MSB first */
            b = vq[vq_out];
            vq_out = (uint8_t)((vq_out + 1u) & (VQ_SIZE - 1u));
            INTCONbits.GIEH = 0;
            idle_ms = 0;
            INTCONbits.GIEH = 1;
            for (k = 0; k < 8; k++) {
                on_bit((uint8_t)((b & 0x80u) ? 1u : 0u));
                b = (uint8_t)(b << 1);
            }
        }
        INTCONbits.GIEH = 0;
        idle = idle_ms;
        INTCONbits.GIEH = 1;
        if (reader_busy(&rd) && idle >= STOP_MS) {   /* half a program and then nothing */
            refuse("TAPE STOPPED");
            reader_reset(&rd);
        }
        if (BUTTON_DOWN()) {             /* measure the sensors again and start over */
            __delay_ms(30);
            if (BUTTON_DOWN()) {
                do {
                    calibrate();
                    __delay_ms(BOOT_SHOW_MS / 4);
                } while (BUTTON_DOWN());
                __delay_ms(BOOT_SHOW_MS);
                waiting();
            }
        }
    }
}
