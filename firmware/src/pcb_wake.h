#pragma once
#include "wiring_private.h"

// D0..D6, including PA08/NMI on D4. D7 stays a GPIO: D5 owns EXTINT9.
static constexpr int nmiPin = 4;
static constexpr uint8_t wakePins = 7;
static volatile bool waitingForButton;
static volatile uint8_t externalPresses;
static volatile bool nmiPress;

// The NMI can preempt EIC_Handler, so the two handlers have separate latches.
extern "C" void NMI_Handler() {
  EIC->NMIFLAG.reg = EIC_NMIFLAG_NMI;
  if (waitingForButton) {
    nmiPress = true;
    // Keep a maskable interrupt pending if the NMI lands just before WFI.
    NVIC_SetPendingIRQ(EIC_IRQn);
  }
}

extern "C" void EIC_Handler() {
  const uint32_t flags = EIC->INTFLAG.reg;
  EIC->INTFLAG.reg = flags;
  if (waitingForButton) {
    for (int pin = 0; pin < wakePins; ++pin) {
      if (pin != nmiPin && (flags & (1u << g_APinDescription[pin].ulExtInt))) {
        externalPresses |= 1u << pin;
      }
    }
  }
}

static void startButtonWake() {
  PM->APBAMASK.reg |= PM_APBAMASK_EIC;
  EIC->NMICTRL.reg = EIC_NMICTRL_NMISENSE_FALL | EIC_NMICTRL_NMIFILTEN;
  // Generator 2 is the standby-capable 32 kHz clock set up for the RTC.
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_EIC | GCLK_CLKCTRL_GEN_GCLK2 | GCLK_CLKCTRL_CLKEN;
  while (GCLK->STATUS.bit.SYNCBUSY) {}
  uint32_t mask = 0;
  for (int pin = 0; pin < wakePins; ++pin) {
    pinPeripheral(pin, PIO_EXTINT);
    if (pin == nmiPin) continue;
    const uint32_t line = g_APinDescription[pin].ulExtInt;
    EIC->CONFIG[line / 8].reg |=
        (EIC_CONFIG_SENSE0_FALL | EIC_CONFIG_FILTEN0) << (4 * (line % 8));
    mask |= 1u << line;
  }
  EIC->WAKEUP.reg = mask;
  EIC->INTFLAG.reg = mask;
  EIC->INTENSET.reg = mask;
  NVIC_ClearPendingIRQ(EIC_IRQn);
  NVIC_EnableIRQ(EIC_IRQn);
  EIC->CTRL.bit.ENABLE = 1;
  while (EIC->STATUS.bit.SYNCBUSY) {}
}

// Enter after all keys have been released. Return the pins that woke us,
// including a short press released before the foreground loop resumes.
static uint8_t waitForButton() {
  externalPresses = 0;
  nmiPress = false;
  waitingForButton = true;
  RTC->MODE1.INTENCLR.reg = RTC_MODE1_INTENCLR_OVF;
  SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;
  SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
  uint8_t pressed = 0;
  for (int pin = 0; pin < 8; ++pin) {
    if (digitalRead(pin) == LOW) pressed |= 1u << pin;
  }
  while (!(pressed || externalPresses || nmiPress)) {
    __disable_irq();
    if (!(externalPresses || nmiPress)) {
      __DSB();
      __WFI();
    }
    __enable_irq();
    __ISB();
  }
  waitingForButton = false;
  SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
  SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
  RTC->MODE1.INTFLAG.reg = RTC_MODE1_INTFLAG_OVF;
  RTC->MODE1.INTENSET.reg = RTC_MODE1_INTENSET_OVF;
  return pressed | externalPresses | (nmiPress ? 1u << nmiPin : 0u);
}
