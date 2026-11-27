//
// Created by Arcana on 18/11/26.
//

#ifndef FLASH_PROGRAMMER_LOWPWR_H
#define FLASH_PROGRAMMER_LOWPWR_H

#define bit(x)         (1UL << x)
#define SLEEPDEEP      bit(2)
#define SLEEPONEXIT    bit(1)
#define PDDS           bit(1) // used in PWR->CR to select StandBy
#define WUF             bit(0) // in PWR->CSR set when A wake-up event was received from the WKUP pin or from the RTC alarm
#define CWUF            bit(2) // PWR_CR write one to clear WUF

#define EWUP            bit(8) //PWR_CSR enable wake up pin PA0



typedef enum {
    SLEEP,
    STOP,
    STANDBY,
}LOW_PWR_MODE;


void enter_low_pwr(LOW_PWR_MODE);
void low_pwr_case_one(void);
#endif //FLASH_PROGRAMMER_LOWPWR_H
