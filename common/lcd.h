/* LCD1602 (HD44780), 4-bit mode, write only (tie the RW pin to GND).
 * board.h says where it is wired: LCD_RS, LCD_E and LCD_DATA_SHIFT
 * (D4..D7 sit on four neighbouring PORTA pins starting at RA<LCD_DATA_SHIFT>). */
#ifndef LCD_H
#define LCD_H
#include <stdint.h>

void lcd_init(void);
void lcd_clear(void);
void lcd_goto(uint8_t row, uint8_t col);
void lcd_putc(char c);
void lcd_puts(const char *s);
/* write s at the start of a row and blank the rest of the 16 columns */
void lcd_line(uint8_t row, const char *s);

#endif
