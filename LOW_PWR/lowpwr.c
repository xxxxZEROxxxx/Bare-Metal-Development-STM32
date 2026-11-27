//
// Created by Arcana on 18/11/26.
//
#include "lowpwr.h"
#include "../chip_headers/CMSIS/Device/stm32f4xx.h"
#include "../GPIO/gpio.h"


void enter_low_pwr(LOW_PWR_MODE mode) {
    // enable PWR uint clock
    RCC->APB1ENR |= bit(28);

    if (mode == SLEEP) {
        SCB->SCR &= ~SLEEPDEEP;
        __WFI();
    }
    else if (mode == STOP) {
        SCB->SCR |= SLEEPDEEP;
        __WFI();
    }
    else { // STANDBY
        PWR->CR |= CWUF;
        PWR->CR |= PDDS;
        SCB->SCR |= SLEEPDEEP;
        __WFI();
    }
}

void low_pwr_case_one(void) {
    gpio_init(GPIOA, 0, INPUT);
    gpio_init(GPIOC, 13, OUTPUT);
    gpio_set(GPIOC,13, 0);
    // enable PWR uint clock
    RCC->APB1ENR |= bit(28);

    // enable wake up pin for setting
    PWR->CSR |= EWUP;

    while (1) {
        if (gpio_read(GPIOA,0) == 1) {
            gpio_set(GPIOC,13, 1);
            while (gpio_read(GPIOA,0) == 1){}
            enter_low_pwr(STANDBY);
        }
    }
}















