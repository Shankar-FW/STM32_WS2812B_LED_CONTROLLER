#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

#include "stm32l1xx_hal.h"

/* Hardware: PH0, active HIGH (0 V idle, 3.3 V pressed via R70 pull-up) */
#define BUTTON_PORT             GPIOH
#define BUTTON_PIN              GPIO_PIN_0

/* Timing thresholds */
#define BUTTON_POLL_MS          10U     /* Poll interval                 */
#define BUTTON_DEBOUNCE_MS      50U     /* Minimum valid press duration  */
#define BUTTON_LONG_PRESS_MS    3000U   /* Long-press threshold          */

typedef enum {
    BTN_NONE        = 0,
    BTN_SHORT_PRESS,
    BTN_LONG_PRESS
} ButtonEvent_t;

void          Button_Init(void);
ButtonEvent_t Button_Poll(void);

#endif /* INC_BUTTON_H_ */
