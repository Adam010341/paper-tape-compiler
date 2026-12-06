#include "board.h"
#include "serial.h"
#include "fmt.h"

void serial_init(void)
{
    TRISCbits.TRISC6 = 1;            /* the EUSART takes over both pins */
    TRISCbits.TRISC7 = 1;
    BAUDCONbits.BRG16 = 1;
    TXSTAbits.BRGH = 1;
    SPBRGH = (uint8_t)(SERIAL_SPBRG >> 8);
    SPBRG  = (uint8_t)(SERIAL_SPBRG & 0xFF);
    TXSTAbits.SYNC = 0;
    TXSTAbits.TXEN = 1;
    RCSTAbits.CREN = 1;
    RCSTAbits.SPEN = 1;
    IPR1bits.RCIP = 0;               /* receive: low priority */
    PIE1bits.RCIE = 1;
}

void serial_putc(char c)
{
    while (!PIR1bits.TXIF) { }
    TXREG = (uint8_t)c;
}

void serial_puts(const char *s)
{
    while (*s) serial_putc(*s++);
}

void serial_hex8(uint8_t v)
{
    char b[3];
    fmt_hex8(b, v);
    serial_puts(b);
}

void serial_u16(uint16_t v)
{
    char b[6];
    fmt_u16(b, v);
    serial_puts(b);
}

void serial_crlf(void) { serial_puts("\r\n"); }
