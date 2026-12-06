/* PIC #1: the compiler machine (two-track tape).
 *
 *   PC --UART--> one line of source --> bytecode --> holes in the tape
 *
 * A line arrives over the UART (or the button starts a built-in demo line),
 * it is compiled, and the frame is punched one bit per cell: a hole in
 * track 0 for a 0, in track 1 for a 1. After every hole the take-up motor
 * winds the tape on by one cell.
 *
 * Hold the button while powering up for a DRY RUN: nothing moves, the bytes
 * are only reported over the UART. Wire this TX pin (and GND) to the RX pin
 * of PIC #2 and the tape computer reads that "virtual tape" instead of holes.
 *
 * Bench commands (type them like a program):
 *   !0   fire the track-0 solenoid 50 times      !1   the same for track 1
 *   !f   wind the tape on by 20 cells
 */
#include "board.h"
#include "config_bits.h"
#include "tape.h"
#include "compiler.h"
#include "vm.h"
#include "lcd.h"
#include "serial.h"
#include "fmt.h"
#include "motion.h"

#if PUNCH_MS > 65
#error "PUNCH_MS must fit in Timer1 (at most 65 ms)"
#endif

#define LINE_MAX 200

static volatile char    line[LINE_MAX + 1];
static volatile uint8_t line_len, line_ready;

static uint8_t code[CODE_MAX];
static uint8_t code_len;
static uint8_t dry_run;

static const char *const demo[] = { "x=3*(4+5);print x", "y=6*7;print y", "z=(2+8)*10;print z" };
#define DEMO_COUNT 3

void __interrupt(low_priority) isr_low(void)
{
    char c;
    if (PIR1bits.RCIF) {
        if (RCSTAbits.OERR) {           /* overrun: the receiver stops until CREN is toggled */
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
        }
        c = (char)RCREG;
        if (line_ready) return;         /* a job is running: what is typed meanwhile is dropped */
        if (c == '\r' || c == '\n') {
            if (line_len) { line[line_len] = 0; line_ready = 1; }
        } else if (c == 8 || c == 127) {
            if (line_len) line_len--;
        } else if (line_len < LINE_MAX) {
            line[line_len++] = c;
        }
    }
}

static void io_init(void)
{
#ifdef USE_INTOSC
    OSCCON = 0x70;                      /* internal 8 MHz ... */
    OSCTUNEbits.PLLEN = 1;              /* ... x 4 = 32 MHz */
#endif
    ADCON1 = 0x0F;                      /* all pins digital */
    CMCON = 0x07;                       /* comparators off */
    LATA = 0; TRISA &= 0xF0;            /* RA0..RA3: LCD data (optional) */
    LATE = 0;
    TRISEbits.TRISE0 = 0;               /* set single bits only: bit 4 of TRISE is PSPMODE */
    TRISEbits.TRISE1 = 0;
    LATD = 0x00;                        /* motor coils off */
    TRISD = 0x00;
    PUNCH0_LAT = 0;                     /* both solenoids off BEFORE the pins become outputs */
    PUNCH1_LAT = 0;
    TRISCbits.TRISC2 = 0;
    TRISCbits.TRISC1 = 0;
    TRISB |= 0x07;                      /* RB2 button (RB0, RB1 spare inputs) */
    INTCON2bits.RBPU = 0;               /* PORTB pull-ups on */
}

static void say(const char *top, const char *bottom)
{
    lcd_line(0, top);
    lcd_line(1, bottom);
}

/* punch one byte, MSB first: one hole and one step of the take-up motor per bit */
static void punch_byte(uint8_t b)
{
    uint8_t k;

    if (dry_run) { __delay_ms(DRY_BYTE_MS); return; }
    for (k = 0; k < 8; k++) {
        punch((uint8_t)((uint8_t)(b >> (uint8_t)(7u - k)) & 1u));
        feed_cells(1);
    }
}

/* "!0", "!1", "!f": try the hardware without punching a program */
static void bench(char what)
{
    uint8_t i;

    if (dry_run) { serial_puts("DRY RUN: nothing moves\r\n"); return; }
    if (what == '0' || what == '1') {
        say(what == '0' ? "TEST SOLENOID 0" : "TEST SOLENOID 1", "50 STRIKES");
        for (i = 0; i < 50; i++) { punch((uint8_t)(what - '0')); __delay_ms(200); }
        serial_puts("DONE 50 strikes\r\n");
    } else if (what == 'f' || what == 'F') {
        say("TEST TAKE-UP", "20 CELLS");
        feed_cells(20);
        serial_puts("DONE 20 cells\r\n");
    } else {
        serial_puts("ERR bench commands: !0  !1  !f\r\n");
    }
    say("TAPE COMPILER", "READY");
}

static void report_bytecode(void)
{
    vm_result_t res;
    vm_err_t ve;
    uint8_t i;

    serial_puts("OK "); serial_u16(code_len); serial_puts(" bytes:");
    for (i = 0; i < code_len; i++) { serial_putc(' '); serial_hex8(code[i]); }
    serial_crlf();
    /* run it here too, so the PC shows what the tape computer should print */
    ve = vm_run(code, code_len, &res);
    serial_puts("EXPECT");
    for (i = 0; i < res.n_out && i < VM_OUT_MAX; i++) { serial_putc(' '); serial_u16(res.out[i]); }
    if (ve != VM_OK) { serial_putc(' '); serial_puts(vm_err_text(ve)); }
    serial_crlf();
}

static void run_job(const char *src)
{
    char     msg[17], *p;
    tc_err_t e;
    uint8_t  pos, crc, b;
    uint16_t n, i;

    serial_puts("> "); serial_puts(src); serial_crlf();
    if (src[0] == '!') { bench(src[1]); return; }
    e = tc_compile(src, code, &code_len, &pos);
    if (e != TC_OK) {
        p = fmt_str(msg, "ERROR AT COL ");
        fmt_u16(p, (uint16_t)pos + 1u);
        say(msg, tc_err_text(e));
        serial_puts("ERR "); serial_puts(tc_err_text(e));
        serial_puts(" at column "); serial_u16((uint16_t)pos + 1u); serial_crlf();
        return;
    }
    report_bytecode();
    p = fmt_str(msg, "COMPILED ");
    p = fmt_u16(p, code_len);
    fmt_str(p, " B");

    crc = tape_crc(code, code_len);
    n = tape_total_bytes(code_len);
    for (i = 0; i < n; i++) {
        b = tape_byte(code, code_len, crc, i);
        {
            char st[17], *q;
            q = fmt_str(st, "BYTE ");
            q = fmt_pad(q, i + 1u, 3);
            *q++ = '/';
            q = fmt_pad(q, n, 3);
            q = fmt_str(q, " ");
            fmt_hex8(q, b);
            say(msg, st);
        }
        serial_putc(':'); serial_hex8(b); serial_crlf();   /* the "virtual tape" */
        punch_byte(b);
    }
    if (!dry_run) {
        say(msg, "WINDING ON");
        feed_cells(FLUSH_CELLS);
    }
    p = fmt_str(msg, "DONE ");
    p = fmt_u16(p, (uint16_t)(n * 8u));
    fmt_str(p, " CELLS");
    say(msg, dry_run ? "READY (DRY RUN)" : "READY");
    serial_puts("DONE "); serial_u16((uint16_t)(n * 8u)); serial_puts(" cells\r\n");
}

void main(void)
{
    static char job[LINE_MAX + 1];
    uint8_t next_demo = 0, i;

    io_init();
    lcd_init();
    serial_init();
    motion_init();
    RCONbits.IPEN = 1;                  /* two interrupt priorities */
    INTCONbits.GIEH = 1;
    INTCONbits.GIEL = 1;

    __delay_ms(20);
    /* why did the PIC start? A brown-out means the 5 V supply dipped (motor on a weak USB port). */
    if (!RCONbits.POR) serial_puts("\r\n(power-on)");
    else if (!RCONbits.BOR) serial_puts("\r\n*** BROWN-OUT RESET: the 5 V supply dropped below 4.3 V ***");
    RCONbits.POR = 1;
    RCONbits.BOR = 1;
    dry_run = BUTTON_DOWN() ? 1 : 0;
    say("TAPE COMPILER", dry_run ? "READY (DRY RUN)" : "READY");
    serial_puts("\r\nTape compiler ready. Type one line, for example: x=3*(4+5);print x\r\n");
    while (BUTTON_DOWN()) { }

    for (;;) {
        if (line_ready) {
            for (i = 0; i <= line_len; i++) job[i] = line[i];
            run_job(job);
            line_len = 0;
            line_ready = 0;             /* ready for the next line */
        } else if (BUTTON_DOWN()) {
            __delay_ms(30);
            if (BUTTON_DOWN()) {
                while (BUTTON_DOWN()) { }
                run_job(demo[next_demo]);
                if (++next_demo >= DEMO_COUNT) next_demo = 0;
            }
        }
    }
}
