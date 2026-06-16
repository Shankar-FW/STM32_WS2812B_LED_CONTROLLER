#ifndef INC_WS2812B_H_
#define INC_WS2812B_H_

#include "stm32l1xx_hal.h"

/* 32 MHz clock, ARR=39 → 1.25 µs period */
#define WS2812B_NUM_LEDS    20
#define WS2812B_BIT1        26          /* 26/40 × 1.25µs = 0.8125µs HIGH */
#define WS2812B_BIT0        13          /* 13/40 × 1.25µs = 0.4063µs HIGH */
#define WS2812B_RESET_CNT   100         /* 100 × 1.25µs = 125µs LOW reset   */
#define WS2812B_BUF_SIZE    ((24 * WS2812B_NUM_LEDS) + WS2812B_RESET_CNT)  /* 340 */

typedef enum {
    WS2812B_COLOR_RED   = 0,
    WS2812B_COLOR_GREEN = 1,
    WS2812B_COLOR_BLUE  = 2,
    WS2812B_COLOR_COUNT = 3
} WS2812B_Color_t;

void        WS2812B_Init(TIM_HandleTypeDef *htim);
void        WS2812B_SetColor(WS2812B_Color_t color);
void        WS2812B_Send(void);
uint8_t     WS2812B_IsTransferDone(void);
const char *WS2812B_ColorName(WS2812B_Color_t color);

#endif /* INC_WS2812B_H_ */
