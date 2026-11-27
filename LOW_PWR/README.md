# STM32F401CCU6 Low-Power Register Tutorial and Mode Comparison

Combined notes from the register-configuration tutorial and the Sleep/Stop/Standby comparison.

## Overview to enter low-power mode
```c++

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

```

## Part 1 — Comparison of the three low-power modes

### What stays on, what turns off, and what is retained

| Feature | Sleep | Stop | Standby |
|---|---|---|---|
| CPU | Execution stopped | Execution stopped | Core power removed |
| HSI, HSE, PLL | Can keep running | Stopped | Stopped |
| Ordinary peripherals: TIM, UART, SPI, etc. | Can continue if their clocks are enabled | Their normal clocks stop | Powered off |
| SRAM and CPU/peripheral state | Retained | Retained | Lost, except retained backup-domain/PWR state |
| Flash program contents | Retained | Retained | Retained |
| Internal voltage regulator | On | Main or low-power regulator selected | Off |
| RTC / LSE / LSI / IWDG | Can continue | Can continue if enabled | Can continue if enabled |
| Relative power consumption | Highest of these three | Lower | Lowest |
| After wake-up | Resume execution | Resume execution; SYSCLK initially uses HSI | Restart through reset/startup |

**Flash retained** means your program is **not erased**, even when the core is powered off.

### Wake-up methods

| Mode | What can wake it? | Example |
|---|---|---|
| Sleep | Eligible enabled interrupts with WFI; eligible events/interrupts with WFE | SysTick, TIM interrupt, UART receive interrupt, GPIO EXTI |
| Stop | Configured EXTI interrupt/event lines, including internal lines from peripherals with wake-up capability | PA6 → EXTI6; RTC wake-up timer → EXTI22 |
| Standby | PA0/WKUP rising edge; RTC alarm/wake-up timer/tamper/timestamp; NRST reset; IWDG reset | PA0 button or periodic RTC wake-up |

An ordinary timer cannot count you out of Stop because its clock has stopped. Likewise, **PA6 EXTI cannot wake Standby**; PA0 has a dedicated WKUP path.

### Mode selection before WFI / WFE

| Mode | SCB->SCR.SLEEPDEEP | PWR->CR.PDDS |
|---|---|---|
| Sleep | 0 | Ignored |
| Stop | 1 | 0 |
| Standby | 1 | 1 |

**SLEEPONEXIT controls when you sleep after interrupt handling**, rather than selecting a fourth power mode.


# Examples
### 1. PA0 wakes the MCU from Standby

PA0 has a dedicated **WKUP** function. This path does **not** require EXTI0 or an NVIC interrupt.

**Wiring:** PA0 should normally be low; a button connecting it to 3.3 V creates the rising edge. This differs from an active-low button configuration.

| Order | Register operation | Purpose |
|---|---|---|
| 1 | Enable RCC_APB1ENR.PWREN | Access PWR registers |
| 2 | Clear PWR_CSR.EWUP, bit 8 | Disable WKUP while preparing |
| 3 | Ensure PA0 is low | Avoid detecting an existing high level as a wake-up |
| 4 | Set PWR_CR.CWUF, bit 2 | Clear the previous wake-up flag |
| 5 | Set PWR_CSR.EWUP | Enable PA0's dedicated WKUP function |
| 6 | Set PWR_CR.PDDS, bit 1 | Select Standby |
| 7 | Clear SCB_SCR.SLEEPONEXIT; set SLEEPDEEP | Explicit deep-sleep entry |
| 8 | Execute DSB, then WFI | Enter Standby |

Enabling EWUP forces the pin into **input with pull-down** for the wake-up function. The wake-up edge is rising; it is not selected using EXTI trigger registers.

The final entry instructions are:

```c
PWR->CR |= PWR_CR_PDDS;

SCB->SCR &= ~SCB_SCR_SLEEPONEXIT_Msk;
SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;

__DSB();    // Complete outstanding explicit memory accesses
__WFI();
```

After waking, startup code runs again. Check `PWR->CSR & PWR_CSR_SBF` early to determine whether the MCU was in Standby. Clear that history using `PWR_CR.CSBF` after recording it.

### 2. PA6 EXTI interrupt wakes the MCU from Stop

PA6 uses the ordinary **GPIO → EXTI6 → NVIC** interrupt path.

Assume a button connecting PA6 to ground: **pull-up input, falling-edge trigger**.

| Order | Register operation | Purpose |
|---|---|---|
| 1 | Set RCC_AHB1ENR.GPIOAEN, bit 0 | Enable GPIOA |
| 2 | Set RCC_APB2ENR.SYSCFGEN, bit 14 | Enable EXTI port routing |
| 3 | Set GPIOA_MODER[13:12] = 00 | PA6 input mode |
| 4 | Set GPIOA_PUPDR[13:12] = 01 | PA6 pull-up |
| 5 | Set SYSCFG_EXTICR2[11:8] = 0000 | Connect PA6 to EXTI6 |
| 6 | Clear EXTI_RTSR bit 6; set EXTI_FTSR bit 6 | Falling-edge detection |
| 7 | Write 1 << 6 directly to EXTI_PR | Clear stale EXTI6 pending status |
| 8 | Set EXTI_IMR bit 6 | Unmask EXTI6 interrupt |
| 9 | Enable EXTI9_5_IRQn in NVIC | Enable its shared interrupt vector |
| 10 | Enable PWR; clear PWR_CR.PDDS | Select Stop |
| 11 | Set PWR_CR.LPDS, bit 0 | Choose low-power regulator in Stop |
| 12 | Clear SLEEPONEXIT; set SLEEPDEEP | Configure core |
| 13 | Execute DSB, then WFI | Enter Stop |

`SYSCFG_EXTICR2` is accessed as **`SYSCFG->EXTICR[1]`** in CMSIS.

The routing and interrupt setup looks like this, after enabling the GPIOA and SYSCFG clocks:

```c
GPIOA->MODER &= ~(3U << 12);
GPIOA->PUPDR = (GPIOA->PUPDR & ~(3U << 12)) | (1U << 12);

SYSCFG->EXTICR[1] &= ~(0xFU << 8);  // EXTI6 selects port A

EXTI->RTSR &= ~(1U << 6);
EXTI->FTSR |=  (1U << 6);

EXTI->PR = (1U << 6);              // W1C: direct write
EXTI->IMR |= (1U << 6);

NVIC_EnableIRQ(EXTI9_5_IRQn);
```

The handler must clear its pending flag:

```c
void EXTI9_5_IRQHandler(void)
{
    if (EXTI->PR & (1U << 6)) {
        EXTI->PR = (1U << 6);      // Acknowledge EXTI6
        // Record that the button was pressed.
    }
}
```

Then enter Stop:

```c
PWR->CR &= ~PWR_CR_PDDS;
PWR->CR |= PWR_CR_LPDS;

SCB->SCR &= ~SCB_SCR_SLEEPONEXIT_Msk;
SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;

__DSB();
__WFI();

// Execution resumes here after the interrupt handler.
SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
```

After Stop, **HSI is selected as SYSCLK**. Restore your PLL/HSE clock configuration before using peripherals whose timing depends on it. Keep the wake-up ISR compatible with the initial HSI clock.

An already-pending interrupt can prevent sleeping. Handle other pending sources too; do not indiscriminately clear unrelated EXTI flags. Normal interrupt delivery must be enabled for this ISR-based example.

### 3. RTC periodically wakes the MCU from Standby

Use the RTC's **wake-up timer**, rather than an ordinary TIM peripheral.

For a concrete example:

- RTC clock: **32.768 kHz LSE crystal**.
- Wake-up clock: **RTCCLK / 16 = 2048 Hz**.
- Interval: **10 seconds**.
- Reload: **10 × 2048 − 1 = 20479**.

This clock selection bypasses the calendar prescalers, so **RTC_PRER and calendar initialization are not needed just for this wake-up timer**. The board must have a suitable LSE crystal fitted.

#### A. Enable the RTC clock

| Order | Register operation | Purpose |
|---|---|---|
| 1 | Enable RCC_APB1ENR.PWREN | Access PWR |
| 2 | Set PWR_CR.DBP, bit 8; wait until readable as 1 | Unlock backup-domain writes |
| 3 | Set RCC_BDCR.LSEON, bit 0 | Start LSE |
| 4 | Wait for RCC_BDCR.LSERDY, bit 1 | Crystal ready |
| 5 | Set RCC_BDCR.RTCSEL[1:0] = 01 | Select LSE |
| 6 | Set RCC_BDCR.RTCEN, bit 15 | Enable RTC |

If RTCSEL already selects a different source, changing it requires a **backup-domain reset**, which erases RTC/backup-domain state. Do not reset that domain on every wake-up.

#### B. Configure the 10-second wake-up timer

| Order | Register operation | Purpose |
|---|---|---|
| 1 | Write 0xCA, then 0x53 to RTC_WPR | Unlock RTC writes |
| 2 | Clear RTC_CR.WUTE, bit 10, and WUTIE, bit 14 | Disable timer and its wake-up interrupt output |
| 3 | Wait for RTC_ISR.WUTWF, bit 2, to become 1 | Permit timer configuration |
| 4 | Set RTC_CR.WUCKSEL[2:0] = 000 | Select RTCCLK / 16 |
| 5 | Write RTC_WUTR = 20479 | Set 10-second interval |
| 6 | Clear RTC_ISR.WUTF, bit 10 | Remove old RTC wake-up indication |
| 7 | Set PWR_CR.CWUF | Clear old PWR wake-up indication |
| 8 | Set RTC_CR.WUTIE and WUTE | Enable wake-up generation and counting |
| 9 | Write 0xFF to RTC_WPR | Restore protection |

The timer period is:

```text
T = (WUTR + 1) / (f_RTCCLK / 16)
  = 20480 / 2048
  = 10 seconds
```

Follow the disable → wait for WUTWF → program → enable sequence.

**WUTF is cleared by writing 0, not 1.** ST's flag-clearing pattern preserves INIT and leaves other clearable flags unchanged:

```c
RTC->ISR = (~(RTC_ISR_WUTF | RTC_ISR_INIT))
         | (RTC->ISR & RTC_ISR_INIT);
```

This is different from `EXTI_PR`, where writing 1 clears a pending flag.

#### C. Enter Standby

Use the same `PDDS = 1`, `SLEEPDEEP = 1`, `DSB`, `WFI` entry as example 1.

For **Standby**, RTC wake-up does **not require EXTI22/NVIC configuration**. WUTIE must still be enabled. EXTI22 is needed when routing this RTC source as an interrupt to wake from **Stop**.

#### D. Repeat after each reset

At boot:

1. Record PWR_CSR.SBF and RTC_ISR.WUTF.
2. Perform your measurement or other work.
3. Unlock RTC; disable WUTIE.
4. Clear WUTF, then clear PWR WUF. Clear the recorded Standby history using CSBF when appropriate.
5. Re-enable WUTIE, relock RTC, and enter Standby again.

Leaving WUTE running preserves its periodic schedule. Disabling/reloading it each boot instead starts a fresh interval after your work.

### Entry precautions for all three examples

- Configure wake-up sources before sleeping and avoid clearing a newly arrived event during entry.
- CWUF requests clearing of PWR_CSR.WUF after two system-clock cycles; do not poll CWUF itself, because it always reads zero.
- Your **IWDG continues running in Stop/Standby**: its timeout must accommodate the sleep duration.
- These are register-sequence teaching examples, not complete race-proof application entry functions. Account for other interrupts, pending application work, and source-specific flags when integrating them.
