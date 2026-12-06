#include "board.h"
#include "lcd.h"

#define LCD_MASK ((uint8_t)(0x0Fu << LCD_DATA_SHIFT))

static void nibble(uint8_t n)
{
    LATA = (uint8_t)((LATA & (uint8_t)~LCD_MASK) | (uint8_t)((n & 0x0Fu) << LCD_DATA_SHIFT));
    LCD_E = 1;
    __delay_us(2);
    LCD_E = 0;
    __delay_us(50);
}

static void send(uint8_t rs, uint8_t b)
{
    LCD_RS = rs ? 1 : 0;
    nibble((uint8_t)(b >> 4));
    nibble(b);
}

void lcd_clear(void)
{
    send(0, 0x01);
    __delay_ms(2);
}

void lcd_init(void)
{
    __delay_ms(50);              /* the LCD needs time after power-up */
    LCD_RS = 0;
    nibble(0x3); __delay_ms(5);
    nibble(0x3); __delay_ms(1);
    nibble(0x3);
    nibble(0x2);                 /* 4-bit interface */
    send(0, 0x28);               /* 2 lines, 5x8 font */
    send(0, 0x0C);               /* display on, no cursor */
    send(0, 0x06);               /* cursor moves right */
    lcd_clear();
}

void lcd_goto(uint8_t row, uint8_t col)
{
    send(0, (uint8_t)(0x80u | (row ? 0x40u : 0x00u) | col));
}

void lcd_putc(char c) { send(1, (uint8_t)c); }

void lcd_puts(const char *s)
{
    while (*s) lcd_putc(*s++);
}

void lcd_line(uint8_t row, const char *s)
{
    uint8_t n = 0;
    lcd_goto(row, 0);
    while (*s && n < 16) { lcd_putc(*s++); n++; }
    while (n < 16) { lcd_putc(' '); n++; }
}
