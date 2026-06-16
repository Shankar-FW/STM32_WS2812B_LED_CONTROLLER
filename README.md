# STM32L151 WS2812B Dual LED Strip Controller

> PWM + DMA driven WS2812B LED strips with I2C LCD status display, UART debug logging, and a debounced mode-select button — all on an STM32L151RCTb running at 32 MHz.

---

## Features

- **Dual WS2812B strips** driven simultaneously via TIM3 PWM + DMA (PC8 and PC9)
- **AUTO mode** — cycles RED → GREEN → BLUE every 5 seconds automatically
- **MANUAL mode** — short-press button picks a random color
- **Mode toggle** — hold button 3 seconds to switch AUTO ↔ MANUAL
- **16×2 I2C LCD** shows current mode and color in real time
- **UART debug log** at 115200 baud with timestamped events (color change, mode change, button press)
- Zero busy-waiting in the main loop — DMA handles the LED data stream entirely in the background

---

## Hardware

| Component | Part |
|-----------|------|
| MCU | STM32L151RCTb (LQFP-64) |
| LED Strip 1 | WS2812B, 10 LEDs, connected to PC8 |
| LED Strip 2 | WS2812B, 10 LEDs, connected to PC9 (LED_TEST / J33) |
| LCD | 16×2 HD44780 with PCF8574 I2C backpack (address 0x27) |
| UART adapter | Any USB–TTL (CP2102, CH340, FT232, etc.) on PA9 / PA10 |
| Button | Tactile switch on PH0, active HIGH |

### Clock

```
HSI 16 MHz → PLL ×4 ÷2 = 32 MHz SYSCLK
```

---

## Pin Connections

### WS2812B LED Strips

```
STM32         Strip
------        -----
PC8  ──────►  Strip 1  DIN     (TIM3_CH3, DMA1_Ch2)
PC9  ──────►  Strip 2  DIN     (TIM3_CH4, DMA1_Ch3)
5V   ──────►  Strip 1  +5V
5V   ──────►  Strip 2  +5V
GND  ──────►  Strip 1  GND
GND  ──────►  Strip 2  GND
```

> Add a 330–470 Ω series resistor between the MCU pin and each strip DIN to protect against ringing.
> Add a 100 µF electrolytic capacitor across the 5V/GND of each strip near the connector.

### 16×2 I2C LCD (PCF8574 backpack)

```
STM32         LCD backpack
------        -----------
PB6  ──────►  SCL        (I2C1, 100 kHz, open-drain, GPIO_AF4)
PB7  ──────►  SDA        (I2C1, 100 kHz, open-drain, GPIO_AF4)
3.3V ──────►  VCC (via level shifter if backpack is 5V-only)
GND  ──────►  GND
```

LCD I2C address: **0x27** (A0=A1=A2=1 on PCF8574)

### UART Debug Log

```
STM32         USB–TTL adapter
------        ---------------
PA9  ──────►  RX            (USART1_TX, AF7, 115200 8N1)
PA10 ──────►  TX            (USART1_RX, AF7)
GND  ──────►  GND
```

### Mode Button

```
STM32         Button
------        ------
PH0  ──────►  One side of button
3.3V ──────►  Other side of button (via R70 pull-up on board)
              Internal GPIO_PULLDOWN keeps pin LOW when released
```

Button behaviour:
- Short press (≥ 50 ms, released before 3 s) → MANUAL: pick random color
- Long press (≥ 3 s, still held) → toggle AUTO ↔ MANUAL

---

## WS2812B Protocol — Timing

TIM3 is configured at **800 kHz** (1.25 µs period) using no prescaler at 32 MHz, ARR = 39.

| Bit | CCR value | HIGH time | LOW time |
|-----|-----------|-----------|----------|
| 1   | 26        | 0.8125 µs | 0.4375 µs |
| 0   | 13        | 0.40625 µs | 0.84375 µs |
| RST | 0         | — | 125 µs (100 periods) |

Data order per LED: **GRB**, MSB first, 24 bits total.

### DMA Transfer Sequence (Sequential Chain)

```
WS2812B_Send()
  │
  ├─ Build pwmData[] buffer  (480 bit-periods + 100 reset zeros)
  │
  ├─ Reset TIM3 counter to 0
  │
  └─ Start DMA1_Channel2 → TIM3_CH3 → CCR3 → PC8 (Strip 1)
       │
       │  ~725 µs later (580 × 1.25 µs)
       │
       └─ TC interrupt (DMA done) ──► Stop timer, reset counter to 0
                                      Start DMA1_Channel2 → TIM3_CH4 → CCR4 → PC9 (Strip 2)
                                           │
                                           │  ~725 µs later
                                           │
                                           └─ TC interrupt ──► Stop timer
                                                               Both strips latched ✓
```

PC9 is held LOW during Strip 1 transmission (~725 µs > 50 µs WS2812B reset threshold), so no extra reset pulse is needed before Strip 2's data.

---

## Software Architecture

```
Core/Src/
├── main.c          HAL init, peripheral init, calls App_Init() + App_Run() loop
├── app.c           Application logic: mode FSM, color cycling, button dispatch
├── ws2812b.c       WS2812B driver: buffer build, TIM3 PWM+DMA start/stop
├── lcd_i2c.c       HD44780 16×2 LCD driver via PCF8574 I2C expander (4-bit mode)
├── button.c        Debounced button state machine (IDLE → PRESSED → HELD)
├── uart_log.c      Printf-style timestamped UART logging
├── gpio.c          CubeMX-generated GPIO config
├── tim.c           CubeMX-generated TIM3 + DMA channel config
├── i2c.c           CubeMX-generated I2C1 config
├── usart.c         CubeMX-generated USART1 config
└── dma.c           CubeMX-generated DMA1 channel init
```

### Application Flow

```
Power on
   │
   ▼
App_Init()
   ├─ UART_Log_SystemStart()   → prints banner over serial
   ├─ WS2812B_Init(htim3)      → zeroes buffer, waits for first Send()
   ├─ LCD_Init(hi2c1)          → HD44780 4-bit init sequence
   ├─ Button_Init()            → FSM reset
   └─ WS2812B_SetColor(RED) + LCD_Update()   → apply power-on defaults

Loop: App_Run() every ~1 ms (HAL_GetTick based, non-blocking)
   │
   ├─ Button_Poll()
   │     SHORT_PRESS + MANUAL mode → random color → WS2812B_SetColor + Send
   │     LONG_PRESS               → toggle AUTO/MANUAL → LCD_Update + UART log
   │
   ├─ AUTO mode tick (every 5 000 ms)
   │     next color = (current + 1) % 3   (RED→GREEN→BLUE→RED…)
   │     WS2812B_SetColor + Send + LCD_Update + UART log
   │
   └─ LED refresh tick (every 50 ms)
         WS2812B_IsTransferDone() ? WS2812B_Send() : skip
```

### Module APIs

| Module | Key functions |
|--------|---------------|
| `ws2812b` | `WS2812B_Init`, `WS2812B_SetColor`, `WS2812B_Send`, `WS2812B_IsTransferDone` |
| `lcd_i2c` | `LCD_Init`, `LCD_Update`, `LCD_Clear`, `LCD_SetCursor`, `LCD_Print` |
| `button` | `Button_Init`, `Button_Poll` → `BTN_NONE / BTN_SHORT_PRESS / BTN_LONG_PRESS` |
| `uart_log` | `UART_Log`, `UART_Log_SystemStart`, `UART_Log_ColorChange`, `UART_Log_ModeChange` |
| `app` | `App_Init`, `App_Run` |

---

## LCD Display

```
┌────────────────┐
│ Mode 1: AUTO   │   ← current mode (AUTO or MANUAL)
│ Color: RED     │   ← current color
└────────────────┘
```

---

## UART Log (115200 8N1)

Connect a USB–TTL adapter to PA9 (TX) and open a serial terminal. Example output:

```
===========================================
  WS2812B LED Strip Controller
  MCU  : STM32L151RCTx @ 32 MHz
  Strip: PC8(CH3) + PC9(CH4) | 10 LEDs each
  LCD  : 16x2 I2C @ 0x27
  UART : USART1 115200 baud
  Modes: 1=AUTO cycle 5s | 2=MANUAL button | Hold 3s to switch
===========================================
[00000012] INIT    | System started | Mode:AUTO | Color:RED

[00005001] COLOR   | RED   -> GREEN
[00010003] COLOR   | GREEN -> BLUE
[00015002] COLOR   | BLUE  -> RED
[00022341] BUTTON  | Long press detected (3000 ms) — toggling mode
[00022341] MODE    | AUTO   -> MANUAL
[00023100] BUTTON  | Short press detected
[00023100] COLOR   | RED   -> BLUE
```

---

## Build & Flash

This project is generated with **STM32CubeMX** and built with **STM32CubeIDE**.

1. Open STM32CubeIDE → `File → Open Projects from File System` → select the `LED_LCD_UART` folder.
2. Build: `Project → Build All` (or Ctrl+B).
3. Flash: `Run → Debug` (ST-Link) or use STM32CubeProgrammer with the generated `.elf` / `.bin` in the `Debug/` folder.

**Toolchain:** GNU Arm Embedded (arm-none-eabi-gcc), included with CubeIDE.

---

## Adjustable Parameters

| Constant | File | Default | Description |
|----------|------|---------|-------------|
| `WS2812B_NUM_LEDS` | `ws2812b.h` | 20 | LEDs per strip |
| `WS2812B_RESET_CNT` | `ws2812b.h` | 100 | Reset pulse periods (×1.25 µs) |
| `APP_AUTO_CYCLE_MS` | `app.h` | 5000 | AUTO mode color interval (ms) |
| `APP_LED_REFRESH_MS` | `app.h` | 50 | DMA refresh rate (ms) |
| `BUTTON_LONG_PRESS_MS` | `button.h` | 3000 | Long-press threshold (ms) |
| `LCD_ADDR` | `lcd_i2c.h` | 0x27 | PCF8574 I2C address |
| `WS2812B_BR_GREEN/RED/BLUE` | `ws2812b.c` | 150/220/220 | Per-channel brightness cap |

---

## License

STM32 HAL drivers and CMSIS are licensed by STMicroelectronics (see `Drivers/*/LICENSE.txt`).  
Application code (`Core/Src/app.c`, `ws2812b.c`, `lcd_i2c.c`, `button.c`, `uart_log.c`) is released under the MIT License.
