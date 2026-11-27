# IWDG — STM32F401CCU6 independent watchdog

Register-level example using the repository's CMSIS headers and GPIO/UART drivers; no HAL. The watchdog counts using LSI, independently of the CPU clock. If software stops feeding it, the MCU resets.

## Quick initialization sequence

Read reset flags early, before any code clears them. The example reports and clears them before calling `iwdg_init()`.

| Order | Register/action | Purpose |
| --- | --- | --- |
| 1 | `RCC->CSR |= RCC_CSR_LSION` | Enable LSI explicitly. Starting IWDG also forces LSI on. |
| 2 | Poll `RCC->CSR & RCC_CSR_LSIRDY` until nonzero | Wait for LSI readiness. |
| 3 | `IWDG->KR = 0xCCCC` | Start the watchdog. The counter is now running. |
| 4 | `IWDG->KR = 0x5555` | Unlock writes to `PR` and `RLR`. |
| 5 | Wait until `SR.PVU == 0` and `SR.RVU == 0` | Ensure no earlier configuration update is pending. |
| 6 | Write `IWDG->PR = 4` | Select the LSI divider `/64`; the register stores an encoding, not 64. |
| 7 | Write `IWDG->RLR = 999` | Select the 12-bit reload value, range 0–4095. |
| 8 | Wait until both `SR` update flags are zero | Confirm the settings have reached the watchdog. |
| 9 | `IWDG->KR = 0xAAAA` | Load the configured reload value into the counter; protects `PR/RLR` again. |

No IWDG enable bit in `RCC_APB1ENR` is needed. IWDG cannot be stopped by software after starting; a reset is required. Initialization waits are short hardware synchronization waits, not periodic feeding delays. If initialization stalls after starting IWDG, the watchdog can reset the MCU.

`PVU` (bit 0) and `RVU` (bit 1) are read-only update-busy flags: 1 means busy; hardware clears them when complete. Wait for the corresponding flag before rewriting that setting. Waiting after the final writes provides an explicit completion point before the first reload; ordinary unrelated execution need not wait. Changing `RLR` and loading the running counter are separate operations.

## Timeout and periodic feeding

Approximate timeout:

`timeout_seconds = (RLR + 1) * divider / f_LSI`

With the example settings, `(999 + 1) * 64 / 32000 = 2 seconds` at nominal LSI frequency. The F401 nominal LSI is 32 kHz, even though some RM drawings/descriptions say 40 kHz. LSI varies: use the current device datasheet limits or a measured clock when choosing a guaranteed timeout. A faster LSI produces a shorter timeout.

Feeding sequence:

1. Complete/check essential application work.
2. Read the millisecond timestamp and compare unsigned elapsed time with 500 ms.
3. If the interval has elapsed and required work progressed, call `iwdg_feed()` (`KR = 0xAAAA`).
4. Record the current timestamp and continue working.

There is no unlock or `SR` polling needed for a normal feed. Feeding does not change `RLR` or set `RVU`. Do not put delays around it. This example's SysTick interrupt increments a timestamp only; main performs the feed. A stuck main loop therefore stops feeding even while interrupts continue. In an RTOS, use a supervisor that checks progress from every required task. An unconditional timer-ISR feed can conceal a hung application.

The demo toggles the LED after each feed. It sleeps with `WFI` between interrupts, so it does not spin waiting for the next 500 ms. The normal loop wakes on the 1 ms SysTick. Keep each work item and other blocking calls within the available watchdog budget.

## Reset source and RCC status

`RCC_CSR` is at RCC base `0x40023800` + offset `0x74` = `0x40023874`.

| Bit | CMSIS name | Meaning |
| --- | --- | --- |
| 0 | `RCC_CSR_LSION` | Software request to enable LSI. |
| 1 | `RCC_CSR_LSIRDY` | LSI oscillator ready. This does not mean the watchdog is enabled. |
| 24 | `RCC_CSR_RMVF` | Write 1 to clear all RCC reset-cause flags. |
| 25 | `RCC_CSR_BORRSTF` | Brownout reset flag. |
| 26 | `RCC_CSR_PINRSTF` | NRST pin reset flag. |
| 27 | `RCC_CSR_PORRSTF` | Power-on/power-down reset flag. |
| 28 | `RCC_CSR_SFTRSTF` | Software reset flag. |
| 29 | `RCC_CSR_IWDGRSTF` | Independent watchdog reset flag. |
| 30 | `RCC_CSR_WWDGRSTF` | Window watchdog reset flag. |
| 31 | `RCC_CSR_LPWRRSTF` | Low-power reset flag. |

`iwdg_get_reset_flags()` returns a snapshot of bits 31:25. `check_reset_source()` saves that snapshot, calls `iwdg_clear_reset_flags()`, then reports every set cause. Flags can accumulate until cleared, and several may be set together: do not treat them as a single exclusive reason. With flags cleared each boot, an IWDGRSTF observed on the next boot identifies an intervening watchdog reset. The function must run before other startup code clears the flags.

Use `RCC->CSR |= RCC_CSR_RMVF`, rather than assigning only `RMVF`, so that clearing reset history does not unintentionally clear the software LSI enable request. RMVF clears all reset flags, not just IWDGRSTF. Neither RCC_CSR nor IWDG_SR provides a readable watchdog-running bit or the live counter value; `SR` describes configuration updates.

On an IWDG reset, the example turns the LED on and waits for PA0 release, press, and release before restarting the watchdog. `g_btn_press` is local to this module and set by polling the button. It uses the existing UART `print()` instead of `printf()`, so no new libc/UART retargeting is required.

**The interactive demo requires software-start IWDG (`IWDG_SW = 1` in the option bytes).** With hardware-start selected, the watchdog already runs at boot; an indefinite acknowledgement wait would cause repeated resets. In that mode, remove/bound that wait and configure/service the already-running watchdog early. Do not change option bytes just to run this example without understanding the setting.

## Run the standalone example

Assumptions match the existing GPIO/UART examples:

- HCLK and PCLK1 remain at reset-default 16 MHz HSI. SysTick uses HCLK and `LOAD = 15999`; the existing UART driver assumes PCLK1 = 16 MHz.
- PC13 is an active-low LED; PA0 is a button connected to ground with an internal pull-up. Change the pin/polarity if your board differs. Do not use RTC output on PC13 simultaneously.
- UART2 TX is PA2, AF7, at 57600 baud, 8 data bits, no parity, 1 stop bit. Connect a compatible USB-UART adapter and common ground.
- CMSIS device headers must be installed in the repository's existing `chip_headers` paths, with the STM32F401xC device selected (`STM32F401xC` when using ST's standard selector header).

`IWDG/iwdg.c` and `IWDG/iwdg.h` are included in `CMakeLists.txt`. In `main.c`, include `IWDG/iwdg.h` and call:

```c
int main(void)
{
    iwdg_example_main_loop();
}
```

Use this instead of `rtc_test()` or other demo initialization. The function owns SysTick and supplies a strong `SysTick_Handler`; the existing startup vector provides the weak default. Do not combine it with a second SysTick handler or the repository's `delay()`, which reconfigures and disables SysTick. When integrating into an existing application, move the tick increment into its existing 1 ms handler and keep just one handler. The driver functions themselves do not require SysTick; only this demonstration does.

### Observe a watchdog reset

1. Boot: terminal reports reset flags; LED toggles every 500 ms while main feeds IWDG.
2. Press PA0: main enters a simulated hang and stops feeding. SysTick interrupts still run.
3. After the watchdog expires, the MCU reboots and prints `RESET was caused by IWDG.....`; LED stays on.
4. Release PA0, press it again, then release it to acknowledge and restart the demo.

Button handling is intentionally simple polling without production debounce. When debugging, `DBGMCU_APB1_FZ.DBG_IWDG_STOP` (bit 12) can freeze IWDG while the CPU is halted; otherwise a breakpoint may lead to a watchdog reset. This demo does not set the freeze bit. The watchdog remains active during Stop/Standby; normal SysTick feeding is intended for Run/Sleep here.

## References

- [ST RM0368 reference manual](https://www.st.com/resource/en/reference_manual/rm0368-stm32f401xbc-and-stm32f401xde-advanced-armbased-32bit-mcus-stmicroelectronics.pdf): chapter 15 (IWDG), section 6.3.18 (RCC_CSR), and debug freeze registers.
- [ST STM32F401xB/xC datasheet](https://www.st.com/resource/en/datasheet/stm32f401cc.pdf): LSI oscillator characteristics and device limits.

The example needs on-device validation for oscillator tolerance, LED/button wiring, and actual reset timing. Host compilation cannot verify these hardware behaviors.
