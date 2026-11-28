#include <Arduino.h>
#ifdef BATTERY_REMOTE
#include "battery.h"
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
#else
  Serial.begin(115200);
#endif
}

void loop() {
#ifdef BATTERY_REMOTE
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
