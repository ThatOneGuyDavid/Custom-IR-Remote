#include <Arduino.h>
#ifdef BATTERY_REMOTE
#include "battery.h"
#ifdef CUSTOM_PCB
#include "pcb_wake.h"
#endif
#endif

#ifdef YAMAHA_REMOTE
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
constexpr Command playPause{"Play/Pause", 0x55};
constexpr Command input{"Input", inputCycle};
constexpr Command previousTrack{"Previous track", 0x04};
constexpr Command nextTrack{"Next track", 0x07};
constexpr Command previousDisc{"Previous disc", 0x50};
constexpr Command nextDisc{"Next disc", 0x4F};
constexpr Command discMode{"Disk/All", 0x00};
constexpr Command shuffle{"Shuffle", 0x1B};

// Indexed by XIAO pin, D0 through D7.
#ifdef CUSTOM_PCB
constexpr Command commands[] = {
  previousDisc, previousTrack, playPause, input, nextTrack, nextDisc, shuffle, discMode
};
#else
constexpr Command commands[] = {
  shuffle, nextDisc, nextTrack, input, playPause, previousTrack, previousDisc, discMode
};
#endif

#if defined(CUSTOM_PCB) && defined(BATTERY_REMOTE)
static bool firstInputAfterStandby;
#endif

void transmit(int pin) {
  const Command *command = &commands[pin];
  if (command->code == inputCycle) {
    static size_t nextInput = 0;
#if defined(CUSTOM_PCB) && defined(BATTERY_REMOTE)
    constexpr size_t cd = 0, tv = 1;
    static size_t nextAfterStandby = cd;
    if (firstInputAfterStandby) {
      nextInput = nextAfterStandby;
      firstInputAfterStandby = false;
    }
    nextAfterStandby = nextInput == tv ? cd : tv;
#endif
    command = &receiverInputs[nextInput];
    IrSender.sendJVC(uint8_t{163}, static_cast<uint8_t>(command->code), int_fast8_t{1});
    nextInput = (nextInput + 1) % (sizeof(receiverInputs) / sizeof(receiverInputs[0]));
  } else {
    IrSender.sendNEC(0x79, command->code, 0);
  }
#ifndef BATTERY_REMOTE
  if (Serial) {
    Serial.print("Sent ");
    Serial.println(command->name);
  }
#endif
}
#endif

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
#ifdef YAMAHA_REMOTE
  digitalWrite(IR_SEND_PIN, LOW);
  pinMode(IR_SEND_PIN, OUTPUT);
  IrSender.begin();
#endif
  for (int pin = 0; pin < 8; ++pin) {
    pinMode(pin, INPUT_PULLUP);
    buttons[pin].sample = buttons[pin].stable = digitalRead(pin);
  }
#ifdef BATTERY_REMOTE
  startBatteryClock();
#ifdef CUSTOM_PCB
  startButtonWake();
#endif
#else
  Serial.begin(115200);
#endif
}

void loop() {
#ifdef BATTERY_REMOTE
#ifdef CUSTOM_PCB
  static uint32_t lastActivity;
  constexpr uint32_t idleTicks = 5 * 64;
  if (buttonTicks - lastActivity >= idleTicks) {
    uint8_t wakePresses = waitForButton();
    firstInputAfterStandby = true;
    lastActivity = buttonTicks;
    for (int pin = 0; pin < 8; ++pin) {
      if (wakePresses & (1u << pin)) {
        buttons[pin] = {LOW, LOW, lastActivity};
        transmit(pin);
      }
    }
  }
#endif
  sleepBetweenScans();
  unsigned long now = buttonTicks;
  constexpr unsigned long debounce = 2; // two full RTC ticks after first observation
#else
  static bool connected = false;
  bool online = Serial;
  bool snapshot = online && !connected;
  connected = online;
  if (Serial.available()) {
    int key = Serial.read();
    if (key == '?') snapshot = true;
#ifdef YAMAHA_REMOTE
    if (key >= '0' && key <= '7') transmit(key - '0');
#endif
  }
  unsigned long now = millis();
  constexpr unsigned long debounce = 20;
#endif
  for (int pin = 0; pin < 8; ++pin) {
    Button &button = buttons[pin];
    int level = digitalRead(pin);
#if defined(BATTERY_REMOTE) && defined(CUSTOM_PCB)
    if (level == LOW || button.stable == LOW) lastActivity = now;
#endif
    if (level != button.sample) {
      button.sample = level;
      button.changed = now;
    }
    bool changed = level != button.stable && now - button.changed >= debounce;
    if (changed) button.stable = level;
#ifdef YAMAHA_REMOTE
    if (changed && level == LOW) transmit(pin);
#endif
#ifndef BATTERY_REMOTE
    if (online && (changed || snapshot)) report(pin);
#endif
  }
}
