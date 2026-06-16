#ifndef INC_UART_LOG_H_
#define INC_UART_LOG_H_

#include "stm32l1xx_hal.h"
#include "ws2812b.h"

void UART_Log_Init(UART_HandleTypeDef *huart);
void UART_Log(const char *fmt, ...);
void UART_Log_SystemStart(void);
void UART_Log_ModeChange(uint8_t old_mode, uint8_t new_mode);
void UART_Log_ColorChange(WS2812B_Color_t old_color, WS2812B_Color_t new_color);
void UART_Log_LedUpdate(uint8_t mode, WS2812B_Color_t color);
void UART_Log_ButtonEvent(const char *event);

#endif /* INC_UART_LOG_H_ */
