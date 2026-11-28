# Homemade remote for my Yamaha CDC-585

I didn’t have the original remote for my Yamaha CDC-585 five-disc CD changer, so I built my own. I used a XIAO SAMD21 I already had, eight pushbuttons, and an IR LED I salvaged from a generic lighting puck remote. I built it on generic perfboards and used heat-shrink tubing to hold the whole thing together.

![The prototype on a green cutting mat, with the IR LED at the left and the XIAO board at the right.](photos/component-side.jpg)

*Component side*

![Reverse view showing the perfboards and bands of black heat-shrink tubing.](photos/reverse-side.jpg)

*Reverse side*

It runs on a CR2032 coin cell. I can pause a CD, turn on shuffle, and use the top-right button to switch inputs on my JVC receiver.

**Button layout on both versions, viewed from the front with the emitter at the top**

| Left button | Right button |
| --- | --- |
| Play / Pause | Receiver input |
| Previous track | Next track |
| Previous disc | Next disc |
| One disc / All discs | Shuffle |

## Custom PCB

I also designed a 134 × 22.5 mm board for the remote. The build guide includes the Gerbers and drill file, parts list, PCB button layout, and a rotatable model with the XIAO installed.

[![Open the interactive 3D assembly](pcb/assembled-board.png)](https://thatoneguydavid.github.io/Custom-IR-Remote/)

[Custom PCB build guide, fabrication files, and 3D assembly](pcb/README.md)

### Battery-saving plan for the V1 PCB

On the perfboard prototype, the XIAO wakes about every 16 milliseconds to check the buttons, even when the remote is sitting on the shelf. To save the CR2032, I changed the V1 firmware so those checks stop about five seconds after I let go of the last button. Seven of the eight buttons can then wake the XIAO and send their usual command in one press.

For example, if I tap Play/Pause while the remote is asleep, the switch pulls pin D2 low. That triggers an interrupt and wakes the XIAO. The interrupt handler records which pin fired, so even if I let go right away, the main loop can look up D2 and send the Play/Pause IR command once. I expect that to feel like a normal single press. I’ll check the response time and measure standby current when the boards arrive.

**The limit comes from the pins I chose for the V1 PCB.** The SAMD21 has 16 external interrupt lines plus a separate non-maskable interrupt. Of the eight pins I wired to buttons, two share an internal line. D5 (Next Disc) and D7 (One Disc / All Discs) both connect to interrupt line 9. Only one pin can use that line at a time. I chose D5, so One Disc / All Discs is the only button that needs the remote to be awake first.

### Input selector update for the V1 PCB

I use CD and TV most often. The V1 battery firmware (`pcb_v1_battery`) remembers the last input the remote sent. On the first Input press after standby, it selects **CD if I last selected TV**, or **TV if I last selected CD, Phono, or DVD**. That works even if I wake the remote with another button first.

While the remote is awake, successive Input presses cycle through CD → TV → Phono → DVD → CD. The first Input press after a reset or battery change selects CD. I’ve checked the selection logic in software. Testing on the V1 board is still to come.

## Experimental PLA enclosure

I designed a two-piece case for the custom PCB. **It’s completely experimental, and I haven’t printed it yet.** I want to see whether three layers of PLA can flex enough to press a switch and spring back when I let go. All eight buttons print as part of the lid, each with a small plunger underneath to press its switch. My PCBs are due next week, so that’s when I’ll be able to test the fit and see how the buttons feel.

I plan to print both halves face down at a 0.2 mm layer height. On the lid, the first two layers outline each button and the third bridges the opening. That leaves a 0.4 mm recess on the outside. I’d like to squeegee a thin rubber coating into those recesses, flush with the surrounding plastic. Each button has a short flat along the side of the case, a detail I ended up liking.

[![CAD preview of the experimental lid showing eight recessed buttons with clipped outer edges](enclosure/experimental-lid.png)](https://thatoneguydavid.github.io/Custom-IR-Remote/enclosure/)

Click the preview and select **Button cross-section** to see how the flexible face, plunger, and PCB switch line up.

Print files: [Experimental lid STL](enclosure/experimental-lid.stl) · [Matching base STL](enclosure/base.stl)

## Firmware

For the custom PCB, use <code>pcb_v1_debug</code> for wired testing or <code>pcb_v1_battery</code> for the CR2032. Both keep the button positions shown above. See the [PCB pin map and upload instructions](pcb/README.md#button-check).

I used the three builds below as I put the perfboard prototype together. Both USB builds use a serial monitor at 115200 baud.

### Button mapping

I connected the remote over USB and pressed each button in turn. The serial monitor showed which pin was pressed and when it was released. Sending `?` printed the state of all eight pins.

Build with `pio run -e xiao`.

<details><summary>View firmware</summary>

#### src/main.cpp

```cpp
#include <Arduino.h>

struct Button {
  int sample;
  int stable;
  unsigned long changed;
};

Button buttons[8];

void report(int pin) {
  Serial.print('D');
  Serial.print(pin);
  Serial.println(buttons[pin].stable == LOW ? " pressed" : " released");
}

void setup() {
  for (int pin = 0; pin < 8; ++pin) {
    pinMode(pin, INPUT_PULLUP);
    buttons[pin].sample = buttons[pin].stable = digitalRead(pin);
  }
  Serial.begin(115200);
}

void loop() {
  static bool connected = false;
  bool online = Serial;
  bool snapshot = online && !connected;
  connected = online;
  if (Serial.available()) {
    int key = Serial.read();
    if (key == '?') snapshot = true;
  }
  unsigned long now = millis();
  constexpr unsigned long debounce = 20;
  for (int pin = 0; pin < 8; ++pin) {
    Button &button = buttons[pin];
    int level = digitalRead(pin);
    if (level != button.sample) {
      button.sample = level;
      button.changed = now;
    }
    bool changed = level != button.stable && now - button.changed >= debounce;
    if (changed) button.stable = level;
    if (online && (changed || snapshot)) report(pin);
  }
}
```

</details>

### In-circuit debug over USB

With the IR LED wired in, I could press a button and see the command name in the serial monitor. Typing a digit from `0` to `7` sent the command for D0 through D7, so I could test the IR output independently of the switches.

Build with `pio run -e remote`.

<details><summary>View firmware</summary>

#### src/main.cpp

```cpp
#include <Arduino.h>

#define DISABLE_CODE_FOR_RECEIVER
#define IR_SEND_PIN 10
#include <IRremote.hpp>

struct Command {
  const char *name;
  int code;
};

constexpr int inputCycle = -1;
const Command receiverInputs[] = {
  {"CD", 61}, {"TV", 16}, {"Phono", 60}, {"DVD", 67}
};
// Indexed by GPIO. Right column is D3..D0, left column is D4..D7.
const Command commands[] = {
  {"Shuffle", 0x1B}, {"Next disc", 0x4F}, {"Next track", 0x07}, {"Input", inputCycle},
  {"Play/Pause", 0x55}, {"Previous track", 0x04}, {"Previous disc", 0x50}, {"Disk/All", 0x00}
};

void transmit(int pin) {
  const Command *command = &commands[pin];
  if (command->code == inputCycle) {
    static size_t nextInput = 0;
    command = &receiverInputs[nextInput];
    IrSender.sendJVC(uint8_t{163}, static_cast<uint8_t>(command->code), int_fast8_t{1});
    nextInput = (nextInput + 1) % (sizeof(receiverInputs) / sizeof(receiverInputs[0]));
  } else {
    IrSender.sendNEC(0x79, command->code, 0);
  }
  if (Serial) {
    Serial.print("Sent ");
    Serial.println(command->name);
  }
}

struct Button {
  int sample;
  int stable;
  unsigned long changed;
};

Button buttons[8];

void report(int pin) {
  Serial.print('D');
  Serial.print(pin);
  Serial.println(buttons[pin].stable == LOW ? " pressed" : " released");
}

void setup() {
  digitalWrite(IR_SEND_PIN, LOW);
  pinMode(IR_SEND_PIN, OUTPUT);
  IrSender.begin();
  for (int pin = 0; pin < 8; ++pin) {
    pinMode(pin, INPUT_PULLUP);
    buttons[pin].sample = buttons[pin].stable = digitalRead(pin);
  }
  Serial.begin(115200);
}

void loop() {
  static bool connected = false;
  bool online = Serial;
  bool snapshot = online && !connected;
  connected = online;
  if (Serial.available()) {
    int key = Serial.read();
    if (key == '?') snapshot = true;
    if (key >= '0' && key <= '7') transmit(key - '0');
  }
  unsigned long now = millis();
  constexpr unsigned long debounce = 20;
  for (int pin = 0; pin < 8; ++pin) {
    Button &button = buttons[pin];
    int level = digitalRead(pin);
    if (level != button.sample) {
      button.sample = level;
      button.changed = now;
    }
    bool changed = level != button.stable && now - button.changed >= debounce;
    if (changed) button.stable = level;
    if (changed && level == LOW) transmit(pin);
    if (online && (changed || snapshot)) report(pin);
  }
}
```

</details>

### Final firmware for the CR2032

For battery use, the firmware disables USB and turns off the board’s controllable LEDs. The XIAO sleeps in standby between button scans. Its real-time clock wakes it about every 16 milliseconds to check for a press.

Build with `pio run -e battery`.

<details><summary>View firmware</summary>

#### src/main.cpp

```cpp
#include <Arduino.h>
#include "battery.h"

#define DISABLE_CODE_FOR_RECEIVER
#define IR_SEND_PIN 10
#include <IRremote.hpp>

struct Command {
  const char *name;
  int code;
};

constexpr int inputCycle = -1;
const Command receiverInputs[] = {
  {"CD", 61}, {"TV", 16}, {"Phono", 60}, {"DVD", 67}
};
// Indexed by GPIO. Right column is D3..D0, left column is D4..D7.
const Command commands[] = {
  {"Shuffle", 0x1B}, {"Next disc", 0x4F}, {"Next track", 0x07}, {"Input", inputCycle},
  {"Play/Pause", 0x55}, {"Previous track", 0x04}, {"Previous disc", 0x50}, {"Disk/All", 0x00}
};

void transmit(int pin) {
  const Command *command = &commands[pin];
  if (command->code == inputCycle) {
    static size_t nextInput = 0;
    command = &receiverInputs[nextInput];
    IrSender.sendJVC(uint8_t{163}, static_cast<uint8_t>(command->code), int_fast8_t{1});
    nextInput = (nextInput + 1) % (sizeof(receiverInputs) / sizeof(receiverInputs[0]));
  } else {
    IrSender.sendNEC(0x79, command->code, 0);
  }
}

struct Button {
  int sample;
  int stable;
  unsigned long changed;
};

Button buttons[8];

void report(int pin) {
  Serial.print('D');
  Serial.print(pin);
  Serial.println(buttons[pin].stable == LOW ? " pressed" : " released");
}

void setup() {
  digitalWrite(IR_SEND_PIN, LOW);
  pinMode(IR_SEND_PIN, OUTPUT);
  IrSender.begin();
  for (int pin = 0; pin < 8; ++pin) {
    pinMode(pin, INPUT_PULLUP);
    buttons[pin].sample = buttons[pin].stable = digitalRead(pin);
  }
  startBatteryClock();
}

void loop() {
  sleepBetweenScans();
  unsigned long now = buttonTicks;
  constexpr unsigned long debounce = 2; // two full RTC ticks after first observation
  for (int pin = 0; pin < 8; ++pin) {
    Button &button = buttons[pin];
    int level = digitalRead(pin);
    if (level != button.sample) {
      button.sample = level;
      button.changed = now;
    }
    bool changed = level != button.stable && now - button.changed >= debounce;
    if (changed) button.stable = level;
    if (changed && level == LOW) transmit(pin);
  }
}
```

#### src/battery.h

```cpp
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
```

</details>

[Download the prototype and PCB firmware (PlatformIO source ZIP)](ir-remote-firmware.zip)
