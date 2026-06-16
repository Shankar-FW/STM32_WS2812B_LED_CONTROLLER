#include "lcd_i2c.h"
#include <stdio.h>
#include <string.h>

/*
 * PCF8574 pin mapping (standard backpack):
 *   P0 = RS  (Register Select: 0=command, 1=data)
 *   P1 = RW  (always 0 — write only)
 *   P2 = EN  (Enable, latch on falling edge)
 *   P3 = BL  (Backlight: 1=on)
 *   P4 = D4
 *   P5 = D5
 *   P6 = D6
 *   P7 = D7
 */
#define LCD_RS  (1 << 0)
#define LCD_RW  (1 << 1)
#define LCD_EN  (1 << 2)
#define LCD_BL  (1 << 3)

static I2C_HandleTypeDef *lcd_hi2c;
static const uint8_t backlight = LCD_BL;   /* Backlight always ON */

/* ------------------------------------------------------------------ */
/* Low-level PCF8574 write                                             */
/* ------------------------------------------------------------------ */
static void LCD_WritePCF(uint8_t byte)
{
    HAL_I2C_Master_Transmit(lcd_hi2c, LCD_ADDR, &byte, 1, HAL_MAX_DELAY);
}

/* Toggle EN pin HIGH then LOW to latch one nibble */
static void LCD_PulseEN(uint8_t data)
{
    LCD_WritePCF(data | LCD_EN);    /* EN HIGH */
    HAL_Delay(1);
    LCD_WritePCF(data & ~LCD_EN);   /* EN LOW — data latched */
    HAL_Delay(1);
}

/*
 * Send one nibble (upper 4 bits of `nibble` go to D7:D4 via P7:P4).
 * mode = RS bit (0 for command, LCD_RS for data)
 */
static void LCD_SendNibble(uint8_t nibble, uint8_t mode)
{
    uint8_t data = (nibble & 0xF0) | mode | backlight;
    LCD_PulseEN(data);
}

/* Send full byte as two nibbles (high nibble first) */
static void LCD_SendByte(uint8_t byte, uint8_t mode)
{
    LCD_SendNibble( byte & 0xF0,        mode);  /* High nibble */
    LCD_SendNibble((byte << 4) & 0xF0,  mode);  /* Low nibble  */
}

static void LCD_Cmd(uint8_t cmd)
{
    LCD_SendByte(cmd, 0);       /* RS=0 → command register */
}

static void LCD_Data(uint8_t ch)
{
    LCD_SendByte(ch, LCD_RS);   /* RS=1 → data register */
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void LCD_Init(I2C_HandleTypeDef *hi2c)
{
    lcd_hi2c = hi2c;
    HAL_Delay(50);          /* Wait for LCD power-on */

    /* HD44780 4-bit init sequence (from datasheet) */
    LCD_SendNibble(0x30, 0); HAL_Delay(5);  /* Function set — 8-bit (x3) */
    LCD_SendNibble(0x30, 0); HAL_Delay(2);
    LCD_SendNibble(0x30, 0); HAL_Delay(2);
    LCD_SendNibble(0x20, 0); HAL_Delay(2);  /* Switch to 4-bit mode */

    LCD_Cmd(0x28); HAL_Delay(1);   /* 4-bit, 2 lines, 5×8 font */
    LCD_Cmd(0x08); HAL_Delay(1);   /* Display OFF */
    LCD_Cmd(0x01); HAL_Delay(2);   /* Clear display */
    LCD_Cmd(0x06); HAL_Delay(1);   /* Entry: cursor increment, no shift */
    LCD_Cmd(0x0C); HAL_Delay(1);   /* Display ON, cursor OFF, blink OFF */
}

void LCD_Clear(void)
{
    LCD_Cmd(0x01);
    HAL_Delay(2);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    /* Row 0 starts at DDRAM 0x00, Row 1 starts at DDRAM 0x40 */
    const uint8_t row_addr[2] = {0x00, 0x40};
    LCD_Cmd(0x80 | (row_addr[row % 2] + (col % LCD_COLS)));
}

void LCD_Print(const char *str)
{
    while (*str) {
        LCD_Data((uint8_t)(*str++));
    }
}

/*
 * Update both LCD lines:
 *   Line 1: "Mode 1: AUTO    "  or  "Mode 2: MANUAL  "
 *   Line 2: "Color: RED      "  or  "Color: GREEN    "  etc.
 */
void LCD_Update(uint8_t mode, WS2812B_Color_t color)
{
    char line1[LCD_COLS + 1];
    char line2[LCD_COLS + 1];

    /* Line 1 — mode indicator */
    if (mode == 0) {
        snprintf(line1, sizeof(line1), "Mode 1: AUTO    ");
    } else {
        snprintf(line1, sizeof(line1), "Mode 2: MANUAL  ");
    }

    /* Line 2 — current color (padded to 16 chars to clear old content) */
    snprintf(line2, sizeof(line2), "Color: %-9s", WS2812B_ColorName(color));

    LCD_SetCursor(0, 0);
    LCD_Print(line1);

    LCD_SetCursor(1, 0);
    LCD_Print(line2);
}
