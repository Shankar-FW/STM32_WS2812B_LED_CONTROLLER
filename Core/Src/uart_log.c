#include "uart_log.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

static UART_HandleTypeDef *log_huart = NULL;

static const char *mode_labels[2] = { "AUTO  ", "MANUAL" };

/* ------------------------------------------------------------------ */

void UART_Log_Init(UART_HandleTypeDef *huart)
{
    log_huart = huart;
}

/* Printf-style transmit over USART1 (blocking) */
void UART_Log(const char *fmt, ...)
{
    if (log_huart == NULL) return;

    static char buf[160];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (len > 0) {
        HAL_UART_Transmit(log_huart, (uint8_t *)buf, (uint16_t)len, HAL_MAX_DELAY);
    }
}

void UART_Log_SystemStart(void)
{
    UART_Log("\r\n");
    UART_Log("===========================================\r\n");
    UART_Log("  WS2812B LED Strip Controller\r\n");
    UART_Log("  MCU  : STM32L151RCTx @ 32 MHz\r\n");
    UART_Log("  Strip: PC8(CH3) + PC9(CH4) | 10 LEDs each\r\n");
    UART_Log("  LCD  : 16x2 I2C @ 0x27\r\n");
    UART_Log("  UART : USART1 115200 baud\r\n");
    UART_Log("  Modes: 1=AUTO cycle 5s | 2=MANUAL button | Hold 3s to switch\r\n");
    UART_Log("===========================================\r\n");
    UART_Log("[%08lu] INIT    | System started | Mode:AUTO | Color:RED\r\n\r\n",
             HAL_GetTick());
}

void UART_Log_ModeChange(uint8_t old_mode, uint8_t new_mode)
{
    UART_Log("[%08lu] MODE    | %s -> %s (long press 3 s)\r\n",
             HAL_GetTick(),
             mode_labels[old_mode & 1U],
             mode_labels[new_mode & 1U]);
}

void UART_Log_ColorChange(WS2812B_Color_t old_color, WS2812B_Color_t new_color)
{
    UART_Log("[%08lu] COLOR   | %-5s -> %-5s\r\n",
             HAL_GetTick(),
             WS2812B_ColorName(old_color),
             WS2812B_ColorName(new_color));
}

void UART_Log_LedUpdate(uint8_t mode, WS2812B_Color_t color)
{
    UART_Log("[%08lu] LED_UPD | Mode:%-6s Color:%-5s Strip1:PC8 Strip2:PC9\r\n",
             HAL_GetTick(),
             mode_labels[mode & 1U],
             WS2812B_ColorName(color));
}

void UART_Log_ButtonEvent(const char *event)
{
    UART_Log("[%08lu] BUTTON  | %s\r\n", HAL_GetTick(), event);
}
