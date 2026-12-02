#ifndef _NEOPIXELFUNCTIONS_H_
#define _NEOPIXELFUNCTIONS_H_

#include "Particle.h"
#include "neopixel.h"

const int MATRIX_H = 10;
const int MATRIX_W = 10;
const int PIXELCOUNT = MATRIX_H * MATRIX_W;

uint32_t board[MATRIX_H][MATRIX_W];
Adafruit_NeoPixel pixel(PIXELCOUNT, SPI1, WS2812B);

// Serpentine: even rows left→right, odd rows right→left
int xyToIndex(int x, int y) {
  if (y % 2 == 0) {
    return y * MATRIX_W + x;
  } else {
    return y * MATRIX_W + (MATRIX_W - 1 - x);
  }
}

void setXY(int x, int y, uint32_t color) {
  if (x < 0 || x >= MATRIX_W || y < 0 || y >= MATRIX_H) return;
  pixel.setPixelColor(xyToIndex(x, y), color);
}

void renderBoard() {
  for (int y = 0; y < MATRIX_H; y++) {
    for (int x = 0; x < MATRIX_W; x++) {
      pixel.setPixelColor(xyToIndex(x, y), board[y][x]);
    }
  }
  pixel.show();
}

#endif