#include "haptic.h"
#include "pins.h"
#include <Arduino.h>
#include <algorithm>

void Haptic::begin() {
  pinMode(hw::PIN_HAPTIC, OUTPUT);
  digitalWrite(hw::PIN_HAPTIC, LOW);
#ifndef HOST_TFT_EMU
  if (!attached) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
    ledcAttach(hw::PIN_HAPTIC, 1000, 8);
#else
    ledcSetup(1, 1000, 8); // Channel 1 keeps Channel 0 free for TFT Backlight
    ledcAttachPin(hw::PIN_HAPTIC, 1);
#endif
    attached = true;
  }
#else
  attached = true;
#endif
  off();
}

void Haptic::setLevel(uint8_t lvl) {
  level = std::min<uint8_t>(3, lvl);
  if (level == 0) off();
}

void Haptic::writeDuty(uint8_t duty) {
#ifndef HOST_TFT_EMU
  if (!attached) return;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(hw::PIN_HAPTIC, duty);
#else
  ledcWrite(1, duty);
#endif
#else
  (void)duty;
#endif
}

void Haptic::off() {
  motorOn = false;
  remPulses = 0;
  writeDuty(0);
}

void Haptic::pulse(uint8_t duty, uint16_t ms, uint16_t pauseMs, uint8_t repeats) {
  if (level == 0 || repeats == 0) return;
  uint16_t scale = (level == 1) ? 140 : ((level == 2) ? 200 : 255);
  curDuty = (uint8_t)(((uint16_t)duty * scale) / 255U);
  if (curDuty < 95) curDuty = 95; // Ensure eccentric coin motor starts crisply
  onDurMs = ms;
  offDurMs = pauseMs;
  remPulses = repeats;
  motorOn = true;
  phaseEnd = millis() + onDurMs;
  writeDuty(curDuty);
}

void Haptic::cue(CueType c) {
  if (level == 0) return;
  switch (c) {
    case CueType::MOVE:    break;
    case CueType::SELECT:  pulse(165, 18); break;
    case CueType::BACK:    pulse(145, 16); break;
    case CueType::JUMP:    pulse(175, 22); break;
    case CueType::SHOOT:   pulse(185, 24); break;
    case CueType::SCORE:   pulse(195, 28); break;
    case CueType::POWERUP: pulse(225, 34, 30, 2); break;
    case CueType::HIT:     pulse(255, 65); break;
    case CueType::EXPLODE: pulse(255, 85, 35, 2); break;
    case CueType::WIN:     pulse(235, 45, 35, 2); break;
    case CueType::OVER:    pulse(255, 110); break;
  }
}

void Haptic::update(uint32_t nowMs) {
  if (remPulses == 0) return;
  if ((int32_t)(nowMs - phaseEnd) < 0) return;

  if (motorOn) {
    writeDuty(0);
    motorOn = false;
    remPulses--;
    if (remPulses > 0 && offDurMs > 0) {
      phaseEnd = nowMs + offDurMs;
    } else if (remPulses > 0) {
      motorOn = true;
      phaseEnd = nowMs + onDurMs;
      writeDuty(curDuty);
    }
  } else {
    motorOn = true;
    phaseEnd = nowMs + onDurMs;
    writeDuty(curDuty);
  }
}
