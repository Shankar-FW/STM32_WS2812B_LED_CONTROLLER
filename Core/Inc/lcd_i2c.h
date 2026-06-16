#ifndef INC_LCD_I2C_H_
#define INC_LCD_I2C_H_

#include "stm32l1xx_hal.h"
#include "ws2812b.h"

/* PCF8574 backpack I2C address (7-bit 0x27, shifted for HAL) */
#define LCD_ADDR    (0x27 << 1)
#define LCD_COLS    16
#define LCD_ROWS    2

void LCD_Init(I2C_HandleTypeDef *hi2c);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_Print(const char *str);
void LCD_Update(uint8_t mode, WS2812B_Color_t color);

#endif /* INC_LCD_I2C_H_ */
