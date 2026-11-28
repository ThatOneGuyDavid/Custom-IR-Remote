#pragma once

// Original XIAO SAMD21: D5 and D7 share EXTINT9, D4 is NMI.
// Scan all eight existing switch wires on a low-power RTC tick.
static volatile uint32_t buttonTicks;

extern "C" void RTC_Handler() {
  RTC->MODE1.INTFLAG.reg = RTC_MODE1_INTFLAG_OVF;
  ++buttonTicks;
}

static void startBatteryClock() {
  USBDevice.detach();
  USB->DEVICE.CTRLA.bit.ENABLE = 0;
  while (USB->DEVICE.SYNCBUSY.bit.ENABLE) {}
  for (int pin = 11; pin <= 13; ++pin) { // active-low TX, RX and user LEDs
    digitalWrite(pin, HIGH);
    pinMode(pin, OUTPUT);
  }

  PM->APBAMASK.reg |= PM_APBAMASK_RTC;
  GCLK->GENDIV.reg = GCLK_GENDIV_ID(2);
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  GCLK->GENCTRL.reg = GCLK_GENCTRL_ID(2) | GCLK_GENCTRL_SRC_OSCULP32K |
                       GCLK_GENCTRL_GENEN | GCLK_GENCTRL_RUNSTDBY;
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_RTC | GCLK_CLKCTRL_GEN_GCLK2 | GCLK_CLKCTRL_CLKEN;
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  RTC->MODE1.CTRL.reg = RTC_MODE1_CTRL_SWRST;
  while (RTC->MODE1.STATUS.bit.SYNCBUSY || RTC->MODE1.CTRL.bit.SWRST) {}
  RTC->MODE1.CTRL.reg = RTC_MODE1_CTRL_MODE_COUNT16 | RTC_MODE1_CTRL_PRESCALER_DIV32;
  while (RTC->MODE1.STATUS.bit.SYNCBUSY) {}
  RTC->MODE1.PER.reg = 15; // 16 clocks at 1024 Hz per scan
  while (RTC->MODE1.STATUS.bit.SYNCBUSY) {}
  RTC->MODE1.INTENSET.reg = RTC_MODE1_INTENSET_OVF;
  NVIC_ClearPendingIRQ(RTC_IRQn);
  NVIC_EnableIRQ(RTC_IRQn);
  RTC->MODE1.CTRL.bit.ENABLE = 1;
  while (RTC->MODE1.STATUS.bit.SYNCBUSY) {}
  // SAM D21 standby wake erratum: keep flash readable during wake-up.
  NVMCTRL->CTRLB.bit.SLEEPPRM = NVMCTRL_CTRLB_SLEEPPRM_DISABLED_Val;
}

static void sleepBetweenScans() {
  SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;
  SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
  __DSB();
  __WFI();
  SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
  SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
}
