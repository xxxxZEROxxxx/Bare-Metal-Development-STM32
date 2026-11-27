#include "iwdg.h"
#include "../chip_headers/CMSIS/Device/stm32f4xx.h"
#include "../GPIO/gpio.h"
#include "../UART/uart.h"

#define IWDG_RESET_FLAGS (RCC_CSR_LPWRRSTF | RCC_CSR_WWDGRSTF | \
                          RCC_CSR_IWDGRSTF | RCC_CSR_SFTRSTF | \
                          RCC_CSR_PORRSTF | RCC_CSR_PINRSTF | \
                          RCC_CSR_BORRSTF)

static volatile uint32_t g_ms;
/* This demo polls PA0; no EXTI handler or external button flag is required. */
static volatile uint32_t g_btn_press;

void iwdg_init(void)
{
    /* No APB1ENR watchdog clock gate: the counter uses independent LSI. */
    RCC->CSR |= RCC_CSR_LSION;
    while ((RCC->CSR & RCC_CSR_LSIRDY) == 0U) {
    }

    IWDG->KR = 0xCCCCU;             /* Start watchdog. */
    IWDG->KR = 0x5555U;             /* Unlock PR/RLR writes. */

    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U) {
    }
    IWDG->PR = IWDG_EXAMPLE_PRESCALER;
    IWDG->RLR = IWDG_EXAMPLE_RELOAD;
    while ((IWDG->SR & (IWDG_SR_PVU | IWDG_SR_RVU)) != 0U) {
    }

    iwdg_feed();                    /* Load new RLR; also relock PR/RLR. */
}

void iwdg_feed(void)
{
    IWDG->KR = 0xAAAAU;
}

uint32_t iwdg_get_reset_flags(void)
{
    return RCC->CSR & IWDG_RESET_FLAGS;
}

void iwdg_clear_reset_flags(void)
{
    /* RMVF clears ALL reset flags. Preserve LSION and other CSR state. */
    RCC->CSR |= RCC_CSR_RMVF;
}

/* The interrupt keeps time ONLY. Feeding here would hide a hung main loop. */
void SysTick_Handler(void)
{
    ++g_ms;
}

static void led_on(void)
{
    gpio_set(GPIOC, 13U, false);     /* PC13 LED is active low. */
}

static void led_off(void)
{
    gpio_set(GPIOC, 13U, true);
}

static void check_reset_source(void)
{
    /* Snapshot first: flags can accumulate and are not mutually exclusive. */
    const uint32_t reset_flags = iwdg_get_reset_flags();
    iwdg_clear_reset_flags();

    if ((reset_flags & RCC_CSR_WWDGRSTF) != 0U) {
        print("Reset flag: window watchdog\r\n");
    }
    if ((reset_flags & RCC_CSR_SFTRSTF) != 0U) {
        print("Reset flag: software reset\r\n");
    }
    if ((reset_flags & RCC_CSR_PORRSTF) != 0U) {
        print("Reset flag: power-on/power-down\r\n");
    }
    if ((reset_flags & RCC_CSR_PINRSTF) != 0U) {
        print("Reset flag: NRST pin\r\n");
    }
    if ((reset_flags & RCC_CSR_BORRSTF) != 0U) {
        print("Reset flag: brownout\r\n");
    }
    if ((reset_flags & RCC_CSR_LPWRRSTF) != 0U) {
        print("Reset flag: low-power reset\r\n");
    }
    if (reset_flags == 0U) {
        print("No reset flags available (possibly already cleared).\r\n");
    }

    if ((reset_flags & RCC_CSR_IWDGRSTF) == RCC_CSR_IWDGRSTF) {
        led_on();
        /* Use the repo's UART print(), so printf retargeting is unnecessary. */
        print("RESET was caused by IWDG.....\r\n");
        print("Release PA0, then press it to acknowledge.\r\n");

        /* Software-start mode: IWDG has not been restarted yet.
         * SysTick wakes WFI every millisecond; these are not delay loops.
         * Do not use this indefinite wait with hardware-start IWDG enabled.
         */
        while (!gpio_read(GPIOA, 0U)) {
            __WFI();
        }
        g_btn_press = 0U;
        while (g_btn_press != 1U) {
            if (!gpio_read(GPIOA, 0U)) {
                g_btn_press = 1U;
            } else {
                __WFI();
            }
        }
        while (!gpio_read(GPIOA, 0U)) {
            __WFI();
        }
        g_btn_press = 0U;
        led_off();
    }
}

void iwdg_example_main_loop(void)
{
    /* Demo assumptions: reset-default HSI clock, software-start watchdog,
     * interrupts usable, no other SysTick owner, no RTC output on PC13.
     */
    init_uart();                    /* Existing driver: 16 MHz / 57600 baud. */
    gpio_init(GPIOC, 13U, OUTPUT);
    led_off();
    gpio_init(GPIOA, 0U, INPUT);
    GPIOA->PUPDR = (GPIOA->PUPDR & ~3U) | 1U;  /* PA0 pull-up. */

    /* Own SysTick for this demonstration; do not call blocking delay(). */
    SysTick->CTRL = 0U;
    g_ms = 0U;
    SysTick->LOAD = 16000U - 1U;
    SysTick->VAL = 0U;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
    __enable_irq();

    check_reset_source();          /* Must precede watchdog initialization. */
    iwdg_init();
    uint32_t last_feed_ms = g_ms;

    print("IWDG running. Press PA0 to simulate a stuck main loop.\r\n");
    while (1) {
        /* Put bounded, essential application work here. Reaching the feed
         * below demonstrates progress through this simple main loop.
         * For multiple tasks, also check each task's progress before feeding.
         */
        if (!gpio_read(GPIOA, 0U)) {
            print("Simulated hang: feeding stopped; waiting for IWDG reset.\r\n");
            while (1) {
                __WFI();           /* SysTick runs, but nobody feeds IWDG. */
            }
        }

        const uint32_t now_ms = g_ms;
        /* Unsigned subtraction also handles the millisecond counter wrap. */
        if ((uint32_t)(now_ms - last_feed_ms) >= IWDG_FEED_INTERVAL_MS) {
            iwdg_feed();
            last_feed_ms = now_ms;
            gpio_toggle(GPIOC, 13U); /* Visible main-loop heartbeat. */
        }

        __WFI();                   /* Sleep until an interrupt; no busy delay. */
    }
}
