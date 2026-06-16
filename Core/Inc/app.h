#ifndef INC_APP_H_
#define INC_APP_H_

#include "stm32l1xx_hal.h"
#include "ws2812b.h"
#include "lcd_i2c.h"
#include "button.h"
#include "uart_log.h"

#define APP_MODE_AUTO           0U
#define APP_MODE_MANUAL         1U

#define APP_LED_REFRESH_MS      50U     /* WS2812B data resent every 50 ms  */
#define APP_AUTO_CYCLE_MS       5000U   /* Mode 1 color hold time            */

void App_Init(TIM_HandleTypeDef *htim3,
              I2C_HandleTypeDef *hi2c1,
              UART_HandleTypeDef *huart1);
void App_Run(void);

#endif /* INC_APP_H_ */
