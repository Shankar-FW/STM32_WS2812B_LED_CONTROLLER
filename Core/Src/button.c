#include "button.h"

/*
 * State machine:
 *
 *  IDLE ──(pin HIGH)──► PRESSED ──(pin LOW, t ≥ 50ms)──► SHORT_PRESS event → IDLE
 *                                └─(pin HIGH, t ≥ 5000ms)─► LONG_PRESS event → HELD
 *  HELD ──(pin LOW)──► IDLE   (wait for release so long press fires only once)
 */

typedef enum {
    BTN_STATE_IDLE = 0,
    BTN_STATE_PRESSED,
    BTN_STATE_HELD          /* Long press fired; waiting for release */
} ButtonState_t;

static ButtonState_t state         = BTN_STATE_IDLE;
static uint32_t      press_tick    = 0U;
static uint32_t      last_poll_tick = 0U;

void Button_Init(void)
{
    state          = BTN_STATE_IDLE;
    press_tick     = 0U;
    last_poll_tick = 0U;
}

ButtonEvent_t Button_Poll(void)
{
    uint32_t now = HAL_GetTick();

    /* Enforce poll interval to reduce CPU load */
    if ((now - last_poll_tick) < BUTTON_POLL_MS) {
        return BTN_NONE;
    }
    last_poll_tick = now;

    GPIO_PinState pin = HAL_GPIO_ReadPin(BUTTON_PORT, BUTTON_PIN);
    ButtonEvent_t event = BTN_NONE;

    switch (state) {
        case BTN_STATE_IDLE:
            if (pin == GPIO_PIN_SET) {
                /* Rising edge detected — record press time */
                press_tick = now;
                state = BTN_STATE_PRESSED;
            }
            break;

        case BTN_STATE_PRESSED:
            if (pin == GPIO_PIN_RESET) {
                /* Released: emit SHORT_PRESS only if held long enough for debounce */
                if ((now - press_tick) >= BUTTON_DEBOUNCE_MS) {
                    event = BTN_SHORT_PRESS;
                }
                state = BTN_STATE_IDLE;
            } else if ((now - press_tick) >= BUTTON_LONG_PRESS_MS) {
                /* Still held past long-press threshold */
                event = BTN_LONG_PRESS;
                state = BTN_STATE_HELD;
            }
            break;

        case BTN_STATE_HELD:
            /* Wait for release; do not fire again until next press */
            if (pin == GPIO_PIN_RESET) {
                state = BTN_STATE_IDLE;
            }
            break;
    }

    return event;
}
