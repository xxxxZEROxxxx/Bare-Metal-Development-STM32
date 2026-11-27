#ifndef BARE_METAL_IWDG_H
#define BARE_METAL_IWDG_H

#include <stdint.h>

/* PR = 4 means /64; RLR = 999 gives about 2 s at nominal 32 kHz LSI. */
#define IWDG_EXAMPLE_PRESCALER 4U
#define IWDG_EXAMPLE_RELOAD    999U
#define IWDG_FEED_INTERVAL_MS 500U

/* Start/configure once after reset. IWDG cannot then be stopped in software. */
void iwdg_init(void);
void iwdg_feed(void);

/* Read RCC_CSR reset flags before anyone clears them. Multiple flags may be set. */
uint32_t iwdg_get_reset_flags(void);
void iwdg_clear_reset_flags(void);

/* Standalone main-loop demonstration: HSI/HCLK/PCLK1 = 16 MHz.
 * Uses SysTick, PC13 active-low LED, PA0 active-low button, USART2 at 57600.
 * Call from main instead of other peripheral demos; see README.md.
 */
void iwdg_example_main_loop(void);

#endif
