/* 
 * Project battleship - neoPixels
 * Author: Jamie DowdenDuarte
 * Date: 12.02.2026
 * For comprehensive documentation and examples, please visit:
 * https://docs.particle.io/firmware/best-practices/firmware-template/
 */

// Include Particle Device OS APIs
#include "Particle.h"
#include "IoTClassroom_CNM.h"
#include <credentials.h>
#include "neopixelFunctions.h"
#include "encoderFunctions.h"
#include "oledFunctions.h"
#include "testFunctions.h"

// Let Device OS manage the connection to the Particle Cloud
SYSTEM_MODE(SEMI_AUTOMATIC);

// ---------- Game settings ----------
const int NUM_SHIP_CELLS = 15;        // ships: 2 + 3 + 4 + 6
const bool DEBUG_BUTTONS = false;     // true = print raw button levels to serial


// ---------- Game state ----------
bool ships[MATRIX_H][MATRIX_W];       // hidden: where your ships are
bool guessed[MATRIX_H][MATRIX_W];     // cells the opponent already guessed
int shipCellsHit = 0;

// ---------- Debug ----------
void debugButtons() {
  static unsigned long lastPrint = 0;
  if (DEBUG_BUTTONS && millis() - lastPrint > 250) {
    Serial.printf("MI(enc sw): %i   D5(shoot): %i\n",
                  digitalRead(ENC_SW), digitalRead(SHOOTER));
    lastPrint = millis();
  }
}

// ---------- Placement ----------
void drawPlacement(int cx, int cy) {
  pixel.clear();
  for (int y = 0; y < MATRIX_H; y++) {
    for (int x = 0; x < MATRIX_W; x++) {
      if (ships[y][x]) setXY(x, y, COLOR_PLACED);
    }
  }
  setXY(cx, cy, ships[cy][cx] ? COLOR_OVER : COLOR_CURSOR);
  pixel.show();
}

void placeShips() {
  int placed = 0;
  int lastPos = -1;

  while (placed < NUM_SHIP_CELLS) {
    int pos = getCursorPos();
    int cx = pos % MATRIX_W;
    int cy = pos / MATRIX_W;

    if (buttonClicked()) {            // encoder switch places ships
      if (ships[cy][cx]) {
        ships[cy][cx] = false;       // click again to remove
        placed--;
      } else {
        ships[cy][cx] = true;
        placed++;
      }
      lastPos = -1;                  // force redraw
    }

    if (pos != lastPos) {
      drawPlacement(cx, cy);
      showStatus("PLACE", cx, cy, placed, NUM_SHIP_CELLS);
      lastPos = pos;
    }

    debugButtons();
    delay(5);
  }

  // Hide ships: board starts dark
  for (int y = 0; y < MATRIX_H; y++) {
    for (int x = 0; x < MATRIX_W; x++) {
      board[y][x] = 0;
    }
  }
  renderBoard();

  showMessage("READY!");
  Serial.printf("Ships placed. Type a guess (A1-J10) or SHOW.\n");
  delay(1500);
}

// ---------- Opponent guess ----------
// Returns true on a hit. Red only appears when a ship is actually hit.
bool opponentGuess(int x, int y) {
  if (x < 0 || x >= MATRIX_W || y < 0 || y >= MATRIX_H) return false;
  if (guessed[y][x]) return board[y][x] == COLOR_HIT;   // already guessed

  guessed[y][x] = true;
  bool hit = ships[y][x];
  board[y][x] = hit ? COLOR_HIT : COLOR_MISS;
  if (hit) shipCellsHit++;
  renderBoard();

  showGuessResult(hit, x, y, shipCellsHit >= NUM_SHIP_CELLS);
  return hit;
}

// ---------- Setup / Loop ----------
void setup() {
  Serial.begin(9600);

  encoderBegin();

  pixel.begin();
  pixel.setBrightness(40);
  pixel.clear();
  pixel.show();

  oledBegin();

  placeShips();
}

void loop() {
  static int lastPos = -1;

  debugButtons();

  // --- TEST: serial guesses ("B3", "j10", "SHOW") ---
  char line[16];
  if (readSerialLine(line, sizeof(line))) {
    int gx, gy;
    if (strcasecmp(line, "SHOW") == 0) {
      printShips(ships, guessed);
    } else if (parseGuess(line, gx, gy)) {
      if (guessed[gy][gx]) {
        Serial.printf("%s already guessed\n", line);
      } else {
        bool hit = opponentGuess(gx, gy);
        Serial.printf("%s -> %s  (%i/%i hit)\n", line, hit ? "HIT" : "MISS",
                      shipCellsHit, NUM_SHIP_CELLS);
      }
      lastPos = -1;                        // redraw cursor
    } else {
      Serial.printf("Bad input: %s  (use A1-J10 or SHOW)\n", line);
    }
  }

  // --- Aim with the encoder, fire with the SHOOT button ---
  int pos = getCursorPos();
  int cx = pos % MATRIX_W;
  int cy = pos / MATRIX_W;

  if (pos != lastPos) {
    renderBoard();                         // hits/misses only, ships stay hidden
    if (!guessed[cy][cx]) {
      setXY(cx, cy, COLOR_CURSOR);
      pixel.show();
    }
    lastPos = pos;
  }

  if (shootClicked()) {
    opponentGuess(cx, cy);
    lastPos = -1;
  }
}