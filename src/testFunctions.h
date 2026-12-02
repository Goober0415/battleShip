#ifndef _TESTFUNCTIONS_H_
#define _TESTFUNCTIONS_H_

#include "Particle.h"
#include "neopixelFunctions.h"

// Collects serial chars into a line. Returns true when a full line is ready.
bool readSerialLine(char *out, int maxLen) {
  static char buf[16];
  static int len = 0;

  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (len == 0) continue;          // ignore blank lines / CRLF pairs
      buf[len] = '\0';
      strncpy(out, buf, maxLen);
      out[maxLen - 1] = '\0';
      len = 0;
      return true;
    }
    if (len < (int)sizeof(buf) - 1) buf[len++] = c;
  }
  return false;
}

// Parses "B3" / "j10" into x (column 0-9) and y (row 0-9)
bool parseGuess(const char *s, int &x, int &y) {
  char row = toupper(s[0]);
  if (row < 'A' || row > 'A' + MATRIX_H - 1) return false;
  int col = atoi(s + 1);
  if (col < 1 || col > MATRIX_W) return false;
  y = row - 'A';
  x = col - 1;
  return true;
}

// Prints the hidden ship grid to serial (S = ship, X = hit, o = miss, . = water)
void printShips(bool ships[MATRIX_H][MATRIX_W], bool guessed[MATRIX_H][MATRIX_W]) {
  Serial.printf("\n   ");
  for (int x = 0; x < MATRIX_W; x++) Serial.printf("%2i", x + 1);
  Serial.printf("\n");
  for (int y = 0; y < MATRIX_H; y++) {
    Serial.printf(" %c ", 'A' + y);
    for (int x = 0; x < MATRIX_W; x++) {
      char c = '.';
      if (ships[y][x] && guessed[y][x]) c = 'X';
      else if (ships[y][x])             c = 'S';
      else if (guessed[y][x])           c = 'o';
      Serial.printf(" %c", c);
    }
    Serial.printf("\n");
  }
}

#endif