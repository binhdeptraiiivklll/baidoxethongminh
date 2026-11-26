#ifndef __I2C_LCD_H
#define __I2C_LCD_H

#include "stm32f4xx_hal.h" // Thay đổi dòng này tùy theo dòng chip bạn dùng (f1, f4, etc.)

// Địa chỉ mặc định của LCD I2C thường là 0x4E hoặc 0x7E
#define LCD_ADDR (0x27 << 1)

void lcd_init(I2C_HandleTypeDef *hi2c);
void lcd_send_cmd(char cmd);
void lcd_send_data(char data);
void lcd_send_string(char *str);
void lcd_put_cur(int row, int col);
void lcd_clear(void);

#endif
