#include "ws2812b.h"
#include <string.h>

/* DMA buffer shared by both strips (same color → same data) */
static uint16_t pwmData[WS2812B_BUF_SIZE];

/* LED GRB values per LED: [LED][G, R, B] */
static uint8_t led_grb[WS2812B_NUM_LEDS][3];

static TIM_HandleTypeDef *ws_htim;

static volatile uint8_t ch3_done = 0;
static volatile uint8_t ch4_done = 0;

static const char *color_names[WS2812B_COLOR_COUNT] = {
    "RED", "GREEN", "BLUE"
};

/* WS2812B data order is GRB. Table: [color][G, R, B]
 *
 * Per-colour brightness limits:
 *   GREEN  150 — G byte is sent FIRST; at 255 the immediate current surge
 *                sags the 5V supply before it has stabilised, causing flicker.
 *   RED    220 — R byte is 2nd (after 8 low-duty G=0 bits); supply is stable.
 *   BLUE   220 — B byte is 3rd (after 16 low-duty bits); supply most stable.
 */
#define WS2812B_BR_GREEN  150U
#define WS2812B_BR_RED    220U
#define WS2812B_BR_BLUE   220U

static const uint8_t color_grb[WS2812B_COLOR_COUNT][3] = {
    {             0, WS2812B_BR_RED,           0 },  /* RED   */
    { WS2812B_BR_GREEN,           0,           0 },  /* GREEN */
    {             0,           0, WS2812B_BR_BLUE }  /* BLUE  */
};

/* ------------------------------------------------------------------ */

void WS2812B_Init(TIM_HandleTypeDef *htim)
{
    ws_htim = htim;
    memset(pwmData, 0, sizeof(pwmData));
    memset(led_grb,  0, sizeof(led_grb));
    ch3_done = 1;   /* allow first Send() immediately */
    ch4_done = 1;
}

void WS2812B_SetColor(WS2812B_Color_t color)
{
    for (int i = 0; i < WS2812B_NUM_LEDS; i++) {
        led_grb[i][0] = color_grb[color][0];   /* G */
        led_grb[i][1] = color_grb[color][1];   /* R */
        led_grb[i][2] = color_grb[color][2];   /* B */
    }
}

static void WS2812B_BuildBuffer(void)
{
    uint32_t idx = 0;

    for (int led = 0; led < WS2812B_NUM_LEDS; led++) {
        /* Pack G[7:0] R[7:0] B[7:0] → 24 bits, send MSB first */
        uint32_t grb = ((uint32_t)led_grb[led][0] << 16) |
                       ((uint32_t)led_grb[led][1] <<  8) |
                       ((uint32_t)led_grb[led][2]);

        for (int bit = 23; bit >= 0; bit--) {
            pwmData[idx++] = (grb & (1UL << bit)) ? WS2812B_BIT1 : WS2812B_BIT0;
        }
    }

    /* Reset pulse: 100 × 1.25 µs = 125 µs LOW — latches the data */
    for (int i = 0; i < WS2812B_RESET_CNT; i++) {
        pwmData[idx++] = 0;
    }
}

void WS2812B_Send(void)
{
    WS2812B_BuildBuffer();
    ch3_done = 0;
    ch4_done = 0;
    __HAL_TIM_SET_COUNTER(ws_htim, 0);
    /* CH3 (PC8) transmits first; CH4 (PC9) is chained from the callback */
    HAL_TIM_PWM_Start_DMA(ws_htim, TIM_CHANNEL_3,
                           (uint32_t *)pwmData, WS2812B_BUF_SIZE);
}

uint8_t WS2812B_IsTransferDone(void)
{
    return (ch3_done && ch4_done) ? 1U : 0U;
}

const char *WS2812B_ColorName(WS2812B_Color_t color)
{
    if (color < WS2812B_COLOR_COUNT) {
        return color_names[color];
    }
    return "UNKNOWN";
}

/* ------------------------------------------------------------------ */
/* HAL DMA Transfer-Complete callback — sequential chain               */
/*                                                                     */
/* CH3 TC: stop timer, reset counter to 0, immediately start CH4.     */
/* PC9 strip was LOW for the entire CH3 transmission (~725 µs),        */
/* which acts as its reset pulse — no explicit reset needed.           */
/*                                                                     */
/* CH4 TC: stop timer, both strips have latched their data.            */
/* ------------------------------------------------------------------ */
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance != TIM3) return;

    if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_3) {
        __HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC3);
        __HAL_TIM_DISABLE(htim);
        ch3_done = 1;
        /* Chain CH4: fresh counter=0, same buffer */
        __HAL_TIM_SET_COUNTER(htim, 0);
        HAL_TIM_PWM_Start_DMA(htim, TIM_CHANNEL_4,
                               (uint32_t *)pwmData, WS2812B_BUF_SIZE);
    }
    else if (htim->Channel == HAL_TIM_ACTIVE_CHANNEL_4) {
        __HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC4);
        __HAL_TIM_DISABLE(htim);
        ch4_done = 1;
    }
}
