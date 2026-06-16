#include "app.h"
#include <stdlib.h>

static uint8_t          current_mode  = APP_MODE_AUTO;
static WS2812B_Color_t  current_color = WS2812B_COLOR_RED;

static uint32_t last_led_tick   = 0U;
static uint32_t last_cycle_tick = 0U;

/* ------------------------------------------------------------------ */
/* Internal helpers                                                    */
/* ------------------------------------------------------------------ */

static void App_ApplyColor(WS2812B_Color_t new_color)
{
    WS2812B_Color_t old_color = current_color;
    current_color = new_color;
    WS2812B_SetColor(current_color);
    /* Send immediately so the strip updates at once, not after next 50 ms tick.
     * DMA completes in ~400 µs — well before LCD_Update returns (~136 ms). */
    if (WS2812B_IsTransferDone()) {
        WS2812B_Send();
        last_led_tick = HAL_GetTick();
    }
    LCD_Update(current_mode, current_color);
    if (old_color != new_color) {
        UART_Log_ColorChange(old_color, new_color);
    }
}

static void App_ApplyMode(uint8_t new_mode)
{
    uint8_t old_mode = current_mode;
    current_mode = new_mode;
    LCD_Update(current_mode, current_color);
    UART_Log_ModeChange(old_mode, new_mode);
    if (new_mode == APP_MODE_AUTO) {
        /* Reset the 5 s cycle timer when returning to AUTO */
        last_cycle_tick = HAL_GetTick();
    }
}

static WS2812B_Color_t App_RandomColor(void)
{
    return (WS2812B_Color_t)(rand() % (int)WS2812B_COLOR_COUNT);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void App_Init(TIM_HandleTypeDef *htim3,
              I2C_HandleTypeDef *hi2c1,
              UART_HandleTypeDef *huart1)
{
    /* Initialise all modules */
    UART_Log_Init(huart1);
    UART_Log_SystemStart();

    WS2812B_Init(htim3);
    LCD_Init(hi2c1);
    Button_Init();

    /* Apply power-on defaults */
    WS2812B_SetColor(current_color);
    LCD_Update(current_mode, current_color);

    /* Seed pseudo-random generator with current tick for variety */
    srand((unsigned int)HAL_GetTick());

    last_led_tick   = HAL_GetTick();
    last_cycle_tick = HAL_GetTick();
}

void App_Run(void)
{
    uint32_t now = HAL_GetTick();

    /* ── Button ─────────────────────────────────────────────────── */
    ButtonEvent_t btn = Button_Poll();

    if (btn == BTN_SHORT_PRESS) {
        UART_Log_ButtonEvent("Short press detected");
        if (current_mode == APP_MODE_MANUAL) {
            WS2812B_Color_t rnd = App_RandomColor();
            UART_Log("[%08lu] BUTTON  | Random color selected -> %s\r\n",
                     HAL_GetTick(), WS2812B_ColorName(rnd));
            App_ApplyColor(rnd);
        } else {
            UART_Log("[%08lu] BUTTON  | Short press ignored (Mode AUTO)\r\n",
                     HAL_GetTick());
        }
    }

    if (btn == BTN_LONG_PRESS) {
        UART_Log_ButtonEvent("Long press detected (3000 ms) — toggling mode");
        uint8_t new_mode = (current_mode == APP_MODE_AUTO)
                         ? APP_MODE_MANUAL : APP_MODE_AUTO;
        App_ApplyMode(new_mode);
    }

    /* ── Mode 1: Auto-cycle RED → GREEN → BLUE → RED every 5 s ─── */
    if (current_mode == APP_MODE_AUTO) {
        if ((now - last_cycle_tick) >= APP_AUTO_CYCLE_MS) {
            last_cycle_tick = now;
            WS2812B_Color_t next =
                (WS2812B_Color_t)((current_color + 1U) % (uint8_t)WS2812B_COLOR_COUNT);
            App_ApplyColor(next);
        }
    }

    /* ── LED DMA refresh every 50 ms ───────────────────────────── */
    if ((now - last_led_tick) >= APP_LED_REFRESH_MS) {
        last_led_tick = now;
        if (WS2812B_IsTransferDone()) {
            WS2812B_Send();
        }
    }
}
