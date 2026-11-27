#include "GPIO/gpio.h"
#include "main.h"
#include "SYSTICK/systick.h"
//#include "stm32f4xx.h"
#include "EXTI/exti.h"
#include "TIM & PWM/timer.h"
#include "UART/uart.h"
#include "ADC/adc.h"
#include "SPI/spi.h"
#include "BMP280/bmp280.h"
#include "MPU6500/mpu6500_i2c.h"
#include "I2C/i2c.h"
#include "DMA/dma_adc.h"
#include "RTC/rtc.h"
#include "LOW_PWR/lowpwr.h"
#include <stdint.h>
struct this{
    volatile int a;
    volatile int b;
};
struct this that = {0,0};
#include "main.h" // Ensures correct CMSIS core headers are included

extern uint16_t ADC_data[1000];

static uint8_t dma_test_message[] = "DMA TX works\r\n";

static void dma_uart_test_start(void)
{
    const uint32_t stream_enable = 1UL;
    const uint32_t chsel_mask = 0x7UL << 25;
    const uint32_t dir_mask = 0x3UL << 6;

    init_uart();
    RCC->AHB1ENR |= RCC_AHB1ENR_DMA1EN;

    DMA1_Stream6->CR &= ~stream_enable;
    while ((DMA1_Stream6->CR & stream_enable) != 0U) {
    }

    /* Clear Stream 6's FIFO, direct-mode, transfer, half-transfer and
       complete flags before configuring and starting the stream. */
    DMA1->HIFCR = 0x003D0000UL;
    DMA1_Stream6->CR = (DMA1_Stream6->CR & ~(chsel_mask | dir_mask |
                              (1UL << 10) | (1UL << 4) |
                              (3UL << 11) | (3UL << 13))) |
                       (4UL << 25) | (1UL << 6) | (1UL << 10);
    DMA1_Stream6->NDTR = sizeof(dma_test_message) - 1U;
    DMA1_Stream6->PAR = (uint32_t)&USART2->DR;
    DMA1_Stream6->M0AR = (uint32_t)dma_test_message;

    /* Enable USART2's DMA transmit request only after USART2 is initialized. */
    USART2->CR3 |= 1UL << 7;
    DMA1_Stream6->CR |= stream_enable;
}

static void print_address(const void *address)
{
    static const char hex[] = "0123456789ABCDEF";
    uintptr_t value = (uintptr_t)address;
    char digits[2U * sizeof(value)];

    for (unsigned int i = 0; i < sizeof(digits); ++i) {
        unsigned int shift = (unsigned int)((sizeof(digits) - 1U - i) * 4U);
        digits[i] = hex[(value >> shift) & 0xFU];
    }

    print("ADC_data address: 0x");
    for (unsigned int i = 0; i < sizeof(digits); ++i) {
        uart_write(digits[i]);
    }
    print("\r\n");
}

const uint8_t spi_data[] = {
    0xFF, 0x08, 0x04, 0xCB
};

void DWT_Init(void) {
    // 1. Enable the trace and debug block (DEMCR register)
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;

    // 2. Unlock DWT access (Required ONLY for Cortex-M7/M33 cores like STM32F7, STM32H7)
    // Writing 0xC5ACCE55 unlocks the CoreSight lock mechanism
#if defined(STM32H7) || defined(STM32F7)
    DWT->LAR = 0xC5ACCE55;e
#endif

    // 3. Reset the cycle counter register
    DWT->CYCCNT = 0;

    // 4. Enable the cycle counter inside the DWT control register
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void fpu_enable(void)
{
    SCB->CPACR |= (0xFUL << 20);  // Enable CP10 and CP11
    __DSB();
    __ISB();
}

volatile int start = 10302;
volatile int end;
volatile int gap;
float decimal;
uint8_t id;

int main(void) {
    // Enable specific fault handlers (BusFault, UsageFault, MemManage)
    // to prevent escalation to HardFault
    SCB->SHCSR |= (1 << 16) | (1 << 17) | (1 << 18);
    gpio_init(GPIOC, 13, INPUT);
    //configure a pullup on PA0
    //GPIOA -> PUPDR |= (1UL << 0);
    //fpu_enable();
    //spi_init();
    //init_uart();
    //repeater();
    //adc_init();
    //iic_init();
    dma_adc_timer_start();
    //rtc_test();0x20000084
    //low_pwr_case_one();

    while (1) {
        //id = iic_read(MPU_6500, 0x75);
        //delay(500);
    }
}



void EXTI0_IRQHandler(void) {
    if (EXTI -> PR & EXTI0) {
        delay(5);
        EXTI -> PR = EXTI0;
    }
    end = DWT->CYCCNT;
    gap = end - start;
}
