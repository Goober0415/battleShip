#ifndef _ENCODERFUNCTIONS_H_
#define _ENCODERFUNCTIONS_H_

#include "Particle.h"
#include "neopixelFunctions.h"
#include "Button.h"

// ---------- Pins ----------
const int ENC_A   = D8;
const int ENC_B   = D9;
const int ENC_SW  = MISO;             // "MI" pin on the Photon 2
const int SHOOTER = D5;               // D3 is shared with SPI1 (NeoPixels)

// Encoder switch wired to 3.3V -> HIGH (uses INPUT_PULLDOWN)
// Encoder switch wired to GND  -> LOW  (uses INPUT_PULLUP)
const int SW_PRESSED = HIGH;

const int COUNTS_PER_DETENT = 4;      // most encoders: 4 counts per click

// Shoot button wired to GND, internal pullup
Button SHOOT(SHOOTER, true);

// ---------- Encoder state ----------
volatile int encCount = 0;
volatile uint8_t encState = 0;
const int8_t QUAD_TABLE[16] = {0,-1,1,0, 1,0,0,-1, -1,0,0,1, 0,1,-1,0};

void encoderISR() {
  encState = ((encState << 2) | (digitalRead(ENC_A) << 1) | digitalRead(ENC_B)) & 0x0F;
  encCount += QUAD_TABLE[encState];
}

// Call once in setup()
void encoderBegin() {
  pinMode(ENC_A, INPUT_PULLUP);
  pinMode(ENC_B, INPUT_PULLUP);
  pinMode(ENC_SW, SW_PRESSED == HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
  attachInterrupt(ENC_A, encoderISR, CHANGE);
  attachInterrupt(ENC_B, encoderISR, CHANGE);
}

// Encoder position wrapped to 0-99 (one grid cell per detent)
int getCursorPos() {
  int pos = encCount / COUNTS_PER_DETENT;
  return ((pos % PIXELCOUNT) + PIXELCOUNT) % PIXELCOUNT;
}

// Encoder switch: ship placement (debounced, once per press)
bool buttonClicked() {
  static bool lastState = false;
  static unsigned long lastChange = 0;
  bool pressed = (digitalRead(ENC_SW) == SW_PRESSED);
  if (pressed != lastState && millis() - lastChange > 30) {
    lastChange = millis();
    lastState = pressed;
    if (pressed) return true;
  }
  return false;
}

// Shoot button: fire guesses during the game
bool shootClicked() {
  return SHOOT.isClicked();
}

#endif