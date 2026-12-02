#ifndef _OLEDFUNCTIONS_H_
#define _OLEDFUNCTIONS_H_

#include "Particle.h"
#include "Adafruit_SSD1306.h"
#include "Adafruit_GFX.h"

const int OLED_RESET = -1;
const int DIS = 0x3C;
Adafruit_SSD1306 display(OLED_RESET);

// Call once in setup()
void oledBegin() {
  display.begin(SSD1306_SWITCHCAPVCC, DIS);
  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.clearDisplay();
  display.display();
}

// Single message, e.g. "READY!"
void showMessage(const char *msg) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.printf("%s", msg);
  display.display();
}

// Placement screen: label, grid coordinate, progress
void showStatus(const char *line1, int cx, int cy, int count, int total) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.printf("%s\n", line1);
  display.printf("%c%i\n", 'A' + cy, cx + 1);   // rows A-J, columns 1-10
  display.printf("%i/%i", count, total);
  display.display();
}

// Result of an opponent guess
void showGuessResult(bool hit, int x, int y, bool allSunk) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.printf("%s\n%c%i", hit ? "HIT!" : "MISS!", 'A' + y, x + 1);
  if (allSunk) display.printf("\nSUNK ALL");
  display.display();
}

#endif