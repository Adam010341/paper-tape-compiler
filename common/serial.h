/* EUSART on RC6 (TX) / RC7 (RX), 8N1. Sending is done here; each machine has
 * its own receive code in its low-priority interrupt. */
#ifndef SERIAL_H
#define SERIAL_H
#include <stdint.h>

void serial_init(void);              /* also enables the receive interrupt (low priority) */
void serial_putc(char c);
void serial_puts(const char *s);
void serial_hex8(uint8_t v);
void serial_u16(uint16_t v);
void serial_crlf(void);

#endif
