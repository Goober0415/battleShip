#ifndef _FUNCTIONS_H_
#define _FUNCTIONS_H_

//---------------------------------------------------------------------functions
void MQTT_connect();
bool MQTT_ping();
int shipsLeft();
const char *stateText();
void serviceDashboard();
int pix(int base, int x, int y);
uint32_t col(float r, float g, float b);
void pcaWrite(uint8_t reg, uint8_t val);
void pcaInit();
void servoSet(uint8_t ch, uint16_t ticks);
void closeAllHatches();
void dfCmd(uint8_t cmd, uint16_t arg);
void playTrack(uint16_t n);
void queueTrack(uint16_t n, uint32_t delayMs);
bool fireBoom();
void rumble(uint32_t ms);
void mist(uint32_t ms);
void serviceOutputs();
void startExplosion(int base, bool full, int ship, const uint8_t *cells, int n);
void startSplash(int base, int cell);
void serviceExplosion();
void encISR();
int readEncoder();
void pub(const char *evt, const char *data);
void publishReady();
void publishShot();
void startBattle();
bool canPlace(int s, int cx, int cy, bool horiz);
void newGame();
void handleShot(const String &from, int x, int y, int seq);
void handleResult(const String &from, int x, int y, const String &r, const String &cells, int n);
void onEvent(const char *event, const char *data);
void handleInput();
void serviceNetwork();
uint32_t waterColor(int x, int y, uint32_t now);
uint32_t fireColor();
uint32_t emberColor(uint32_t now, int g);
void drawOcean(uint32_t now);
void drawTarget(uint32_t now);
void drawGameOver(uint32_t now);
void drawSplash(uint32_t now);
void drawExplosion(uint32_t now);
void render();




// ---------------------------------------------------------------- Adafruit IO
// Non-blocking: one connect attempt every 5 s so the LEDs and game keep running.
void MQTT_connect() {
    static uint32_t lastTry = 0;
    if (mqtt.connected() || !WiFi.ready()) return;
    if (lastTry && millis() - lastTry < 5000) return;
    lastTry = millis();
    Serial.printf("Connecting to MQTT... ");
    int8_t ret = mqtt.connect();   // 0 = connected
    if (ret != 0) {
        Serial.printf("Error: %s (retry in 5 s)\n", mqtt.connectErrorString(ret));
        mqtt.disconnect();
    } else {
        Serial.printf("MQTT Connected!\n");
    }
}
bool MQTT_ping() {
    static uint32_t last = 0;
    bool pingStatus = true;
    if (millis() - last > 120000) {
        Serial.printf("Pinging MQTT\n");
        pingStatus = mqtt.ping();
        if (!pingStatus) {
            Serial.printf("Disconnecting\n");
            mqtt.disconnect();
        }
        last = millis();
    }
    return pingStatus;
}
int shipsLeft() {
    int n = 0;
    for (int s = 0; s < SHIPS; s++) if (!shipSunk[s]) n++;
    return n;
}
const char *stateText() {           // shown from player one's point of view
    switch (state) {
        case PLACE:        return "PLACING FLEETS";
        case WAIT_READY:   return "P1 READY";
        case MY_TURN:
        case AWAIT_RESULT: return "P1 TURN";
        case THEIR_TURN:   return "P2 TURN";
        case GAME_OVER:    return iWon ? "P1 WINS" : "P2 WINS";
    }
    return "";
}
void serviceDashboard() {
    MQTT_connect();
    if (!mqtt.connected()) return;
    MQTT_ping();

    // newgame button (press value = 1)
    Adafruit_MQTT_Subscribe *sub;
    while ((sub = mqtt.readSubscription(10))) {
        if (sub == &newgame && atoi((char *)newgame.lastread) == 1) {
            Log.info("dashboard: new game");
            newGame();
        }
    }

    if (!roleKnown) return;          // player 1/2 is set at first battle start

    // ships-left gauge: each board publishes only its own fleet
    int left = shipsLeft();
    if (left != lastShipsPub) {
        Adafruit_MQTT_Publish &feed = amPlayerOne ? playeroneships : playertwoships;
        if (feed.publish((int32_t)left)) lastShipsPub = left;
    }

    // state text: player one only, so the two boards don't overwrite each other
    if (amPlayerOne) {
        const char *txt = stateText();
        if (strcmp(txt, lastStatePub) != 0 && stateFeed.publish(txt)) {
            strncpy(lastStatePub, txt, sizeof(lastStatePub) - 1);
            lastStatePub[sizeof(lastStatePub) - 1] = 0;
        }
    }
}
int pix(int base, int x, int y) {               // serpentine wiring
    return base + y * GRID + ((y % 2 == 0) ? x : (GRID - 1 - x));
}
void pcaWrite(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(PCA_ADDR);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
}
uint32_t col(float r, float g, float b) {
    return strip.Color((uint8_t)constrain(r, 0.0f, 255.0f),
                       (uint8_t)constrain(g, 0.0f, 255.0f),
                       (uint8_t)constrain(b, 0.0f, 255.0f));
}
void pcaInit() {
    Wire.begin();
    pcaWrite(0x00, 0x10);   // sleep
    pcaWrite(0xFE, 121);    // prescale for 50 Hz
    pcaWrite(0x00, 0x20);   // wake, auto-increment
    delay(5);
    pcaWrite(0x00, 0xA0);   // restart
}
void servoSet(uint8_t ch, uint16_t ticks) {
    Wire.beginTransmission(PCA_ADDR);
    Wire.write(0x06 + 4 * ch);
    Wire.write(0);
    Wire.write(0);
    Wire.write(ticks & 0xFF);
    Wire.write(ticks >> 8);
    Wire.endTransmission();
}
void closeAllHatches() {
    for (int s = 0; s < SHIPS; s++) { servoSet(s, LATCH_CLOSED); delay(150); }  // one at a time
}
// ---------------------------------------------------------------- DFPlayer
void dfCmd(uint8_t cmd, uint16_t arg) {
    uint8_t b[10] = {0x7E, 0xFF, 0x06, cmd, 0x00, (uint8_t)(arg >> 8), (uint8_t)arg, 0, 0, 0xEF};
    int16_t sum = -(b[1] + b[2] + b[3] + b[4] + b[5] + b[6]);
    b[7] = (uint8_t)(sum >> 8);
    b[8] = (uint8_t)sum;
    Serial1.write(b, 10);
}
void playTrack(uint16_t n) { dfCmd(0x12, n); }   // plays /mp3/000n.mp3
void queueTrack(uint16_t n, uint32_t delayMs) { queuedTrack = n; queuedTrackAt = millis() + delayMs; }
bool fireBoom() {
    if (boomOn || millis() - lastBoom < BOOM_COOLDOWN_MS) return false;
    digitalWrite(BOOM_PIN, HIGH);
    boomOn = true;
    boomStart = lastBoom = millis();
    return true;
}
// ---------------------------------------------------------------- timed outputs
void rumble(uint32_t ms) { digitalWrite(RUMBLE_PIN, HIGH); rumbleOffAt = millis() + ms; }
void mist(uint32_t ms)   { digitalWrite(MIST_PIN, HIGH);   mistOffAt = millis() + ms; }
void serviceOutputs() {
    uint32_t now = millis();
    if (boomOn) {
        uint32_t on = now - boomStart;
        if (on >= BOOM_PULSE_MS || on >= BOOM_MAX_MS) { digitalWrite(BOOM_PIN, LOW); boomOn = false; }
    }
    if (rumbleOffAt && (int32_t)(now - rumbleOffAt) >= 0) { digitalWrite(RUMBLE_PIN, LOW); rumbleOffAt = 0; }
    if (mistOffAt && (int32_t)(now - mistOffAt) >= 0)     { digitalWrite(MIST_PIN, LOW);   mistOffAt = 0; }
    if (queuedTrack && (int32_t)(now - queuedTrackAt) >= 0) { playTrack(queuedTrack); queuedTrack = 0; }
}
void startExplosion(int base, bool full, int ship, const uint8_t *cells, int n) {
    fx.active = true; fx.full = full; fx.base = base; fx.ship = ship; fx.n = n;
    fx.servoDone = fx.rumbleDone = fx.mistDone = false;
    fx.start = millis();
    for (int i = 0; i < n; i++) fx.cells[i] = cells[i];
    playTrack(1);
    if (full) fireBoom();
}
void startSplash(int base, int cell) {
    splash.active = true; splash.base = base; splash.cell = cell; splash.start = millis();
}
void serviceExplosion() {
    if (!fx.active) return;
    uint32_t t = millis() - fx.start;
    if (fx.full) {
        if (t >= 50 && !fx.servoDone)    { servoSet(fx.ship, LATCH_OPEN); fx.servoDone = true; }
        if (t >= 50 && !fx.rumbleDone)   { rumble(800); fx.rumbleDone = true; }
        if (t >= 1500 && !fx.mistDone)   { mist(3000); fx.mistDone = true; }
    }
    if (t >= 2500) fx.active = false;
    if (splash.active && millis() - splash.start >= 450) splash.active = false;
}
// ---------------------------------------------------------------- input
void encISR() {
    uint8_t s = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
    encState = ((encState << 2) | s) & 0x0F;
    encAccum += ENC_TABLE[encState];
}
int readEncoder() {               // detents since last call
    noInterrupts();
    int steps = encAccum / 4;
    encAccum -= steps * 4;
    interrupts();
    return steps;
}
// ---------------------------------------------------------------- cloud
void pub(const char *evt, const char *data) {
    char name[64];
    snprintf(name, sizeof(name), "%s%s", GAME_ID, evt);
    Particle.publish(name, data);
    Log.info("pub %s %s", name, data);
}
void publishReady() {
    char b[64];
    snprintf(b, sizeof(b), "{\"from\":\"%s\"}", myId.c_str());
    pub("ready", b);
    lastReadyPub = millis();
}
void publishShot() {
    char b[128];
    snprintf(b, sizeof(b), "{\"from\":\"%s\",\"x\":%d,\"y\":%d,\"seq\":%d}",
             myId.c_str(), pendingCell % GRID, pendingCell / GRID, mySeq);
    pub("shot", b);
    shotSentAt = millis();
}
void startBattle() {
    amPlayerOne = (myId < oppId);   // same rule that picks who shoots first
    roleKnown = true;
    state = amPlayerOne ? MY_TURN : THEIR_TURN;
    cursor = 0;
    playTrack(4);
    Log.info("battle start, %s", state == MY_TURN ? "I shoot first" : "they shoot first");
}
// ---------------------------------------------------------------- game logic
bool canPlace(int s, int cx, int cy, bool horiz) {
    for (int i = 0; i < SHIP_LEN[s]; i++) {
        int x = cx + (horiz ? i : 0), y = cy + (horiz ? 0 : i);
        if (x >= GRID || y >= GRID) return false;
        if (ocean[y * GRID + x] != -1) return false;
    }
    return true;
}
void newGame() {
    for (int i = 0; i < CELLS; i++) { ocean[i] = -1; oceanShot[i] = false; target[i] = T_UNKNOWN; }
    for (int s = 0; s < SHIPS; s++) { shipHits[s] = 0; shipSunk[s] = false; }
    placingShip = 0; placeHoriz = true; cursor = 0;
    mySeq = 0; lastSeqIn = 0; pendingCell = -1; lastResult[0] = 0;
    oppReady = false; oppId = ""; iWon = false;
    fx.active = false; splash.active = false;
    lastShipsPub = -1; lastStatePub[0] = 0;   // force gauges/state to refresh
    closeAllHatches();
    state = PLACE;
    Log.info("new game: place your fleet");
}
void handleShot(const String &from, int x, int y, int seq) {
    if (from != oppId) return;
    if (seq == lastSeqIn && lastResult[0]) { pub("result", lastResult); return; }   // cloud redelivery / retry
    if (seq <= lastSeqIn || state != THEIR_TURN) return;
    lastSeqIn = seq;

    int c = y * GRID + x;
    oceanShot[c] = true;
    int s = ocean[c];
    const char *r = "miss";
    char cellList[24] = "";

    if (s < 0) {
        startSplash(OCEAN_BASE, c);
        playTrack(2);
    } else if (++shipHits[s] >= SHIP_LEN[s]) {
        shipSunk[s] = true;
        r = "sunk";
        uint8_t cells[5]; int n = 0;
        for (int i = 0; i < CELLS; i++) if (ocean[i] == s) cells[n++] = i;
        for (int i = 0; i < n; i++) {
            char tmp[6];
            snprintf(tmp, sizeof(tmp), i ? ",%d" : "%d", cells[i]);
            strncat(cellList, tmp, sizeof(cellList) - strlen(cellList) - 1);
        }
        startExplosion(OCEAN_BASE, true, s, cells, n);
    } else {
        r = "hit";
        playTrack(3);
        rumble(200);
    }

    snprintf(lastResult, sizeof(lastResult),
             "{\"from\":\"%s\",\"x\":%d,\"y\":%d,\"r\":\"%s\",\"ship\":%d,\"cells\":\"%s\",\"seq\":%d}",
             myId.c_str(), x, y, r, s, cellList, seq);
    pub("result", lastResult);

    bool allSunk = true;
    for (int i = 0; i < SHIPS; i++) if (!shipSunk[i]) allSunk = false;
    if (allSunk) {
        char b[64];
        snprintf(b, sizeof(b), "{\"winner\":\"%s\"}", oppId.c_str());
        pub("over", b);
        state = GAME_OVER; iWon = false;
        queueTrack(6, 2600);
    } else {
        state = MY_TURN;
    }
}
void handleResult(const String &from, int x, int y, const String &r, const String &cells, int seq) {
    if (from != oppId || state != AWAIT_RESULT || seq != mySeq) return;
    int c = y * GRID + x;
    if (r == "miss") {
        target[c] = T_MISS;
        startSplash(TARGET_BASE, c);
        playTrack(2);
    } else if (r == "hit") {
        target[c] = T_HIT;
        playTrack(3);
    } else if (r == "sunk") {
        uint8_t list[5]; int n = 0, start = 0;
        while (n < 5 && start < (int)cells.length()) {
            int comma = cells.indexOf(',', start);
            if (comma < 0) comma = cells.length();
            int idx = cells.substring(start, comma).toInt();
            if (idx >= 0 && idx < CELLS) { target[idx] = T_SUNK; list[n++] = idx; }
            start = comma + 1;
        }
        startExplosion(TARGET_BASE, false, -1, list, n);   // visual only, no boom
    }
    pendingCell = -1;
    state = THEIR_TURN;
}
void onEvent(const char *event, const char *data) {
    const char *evt = event + strlen(GAME_ID);
    JSONValue root = JSONValue::parseCopy(data);
    JSONObjectIterator it(root);
    String from, r, cells, winner;
    int x = -1, y = -1, seq = -1;
    while (it.next()) {
        if (it.name() == "from")        from = it.value().toString().data();
        else if (it.name() == "x")      x = it.value().toInt();
        else if (it.name() == "y")      y = it.value().toInt();
        else if (it.name() == "seq")    seq = it.value().toInt();
        else if (it.name() == "r")      r = it.value().toString().data();
        else if (it.name() == "cells")  cells = it.value().toString().data();
        else if (it.name() == "winner") winner = it.value().toString().data();
    }
    if (from == myId) return;   // our own echo

    if (strcmp(evt, "ready") == 0) {
        if (from.length() == 0 || state == GAME_OVER) return;
        bool firstTime = !oppReady;
        oppId = from; oppReady = true;
        if (state == WAIT_READY) {
            if (firstTime) publishReady();   // make sure they know us; once only
            startBattle();
        }
    } else if (strcmp(evt, "shot") == 0) {
        if (x >= 0 && x < GRID && y >= 0 && y < GRID) handleShot(from, x, y, seq);
    } else if (strcmp(evt, "result") == 0) {
        if (x >= 0 && x < GRID && y >= 0 && y < GRID) handleResult(from, x, y, r, cells, seq);
    } else if (strcmp(evt, "over") == 0) {
        if (winner == myId && state != GAME_OVER) {
            state = GAME_OVER; iWon = true;
            queueTrack(5, 2600);
        }
    }
}
// ---------------------------------------------------------------- input handling
void handleInput() {
    int steps = readEncoder();
    encBtn.update();
    fireBtn.update();

    switch (state) {
    case PLACE:
        if (steps) cursor = (cursor + steps % CELLS + CELLS) % CELLS;
        if (encBtn.pressed) placeHoriz = !placeHoriz;
        if (fireBtn.pressed) {
            int cx = cursor % GRID, cy = cursor / GRID;
            if (canPlace(placingShip, cx, cy, placeHoriz)) {
                for (int i = 0; i < SHIP_LEN[placingShip]; i++) {
                    int x = cx + (placeHoriz ? i : 0), y = cy + (placeHoriz ? 0 : i);
                    ocean[y * GRID + x] = placingShip;
                }
                Log.info("placed %s", SHIP_NAME[placingShip]);
                if (++placingShip >= SHIPS) {
                    state = WAIT_READY;
                    publishReady();
                    if (oppReady) startBattle();
                }
            } else {
                rumble(120);   // invalid spot
            }
        }
        break;

    case MY_TURN:
        if (steps) cursor = (cursor + steps % CELLS + CELLS) % CELLS;
        if (fireBtn.pressed) {
            if (target[cursor] != T_UNKNOWN) { rumble(120); break; }   // already shot there
            pendingCell = cursor;
            mySeq++;
            publishShot();
            state = AWAIT_RESULT;
        }
        break;

    case GAME_OVER:
        if (fireBtn.held(3000)) newGame();
        break;

    default:
        break;
    }
}
void serviceNetwork() {
    uint32_t now = millis();
    if (state == WAIT_READY && now - lastReadyPub > 10000) publishReady();
    if (state == AWAIT_RESULT && now - shotSentAt > 15000) publishShot();   // same seq; defender dedupes
}
// ---------------------------------------------------------------- rendering
uint32_t waterColor(int x, int y, uint32_t now) {
    float w = 0.55f + 0.45f * sinf(now / 700.0f + y * 0.8f + x * 0.3f);
    return col(0, 18 * w, 70 * w);
}
uint32_t fireColor() {
    float f = random(55, 101) / 100.0f;
    return col(255 * f, random(40, 120) * f, 0);
}
uint32_t emberColor(uint32_t now, int g) {
    float e = 0.6f + 0.4f * sinf(now / 900.0f + g);
    return col(90 * e, 8 * e, 0);
}
void drawOcean(uint32_t now) {
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++) {
        int g = y * GRID + x, s = ocean[g];
        uint32_t c;
        if (oceanShot[g] && s >= 0)  c = shipSunk[s] ? emberColor(now, g) : fireColor();
        else if (oceanShot[g])       c = col(30, 70, 80);
        else if (s >= 0)             c = col(90, 90, 80);
        else                         c = waterColor(x, y, now);
        strip.setPixelColor(pix(OCEAN_BASE, x, y), c);
    }
    if (state == PLACE) {   // ship preview
        int cx = cursor % GRID, cy = cursor / GRID;
        bool ok = canPlace(placingShip, cx, cy, placeHoriz);
        float p = 0.5f + 0.5f * sinf(now / 1000.0f * 6.283f * (ok ? 1.0f : 4.0f));
        for (int i = 0; i < SHIP_LEN[placingShip]; i++) {
            int x = cx + (placeHoriz ? i : 0), y = cy + (placeHoriz ? 0 : i);
            if (x >= GRID || y >= GRID) continue;
            strip.setPixelColor(pix(OCEAN_BASE, x, y),
                                ok ? col(180 * p + 40, 180 * p + 40, 180 * p + 40) : col(255 * p, 120 * p, 0));
        }
    }
}
void drawTarget(uint32_t now) {
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++) {
        int g = y * GRID + x;
        uint32_t c;
        switch (target[g]) {
            case T_MISS: c = col(60, 140, 160); break;
            case T_HIT:  c = fireColor(); break;
            case T_SUNK: c = emberColor(now, g); break;
            default:     c = waterColor(x, y, now);
        }
        if (state == WAIT_READY && y == (int)((now / 150) % GRID) && target[g] == T_UNKNOWN)
            c = col(0, 60, 20);   // sonar sweep while waiting
        strip.setPixelColor(pix(TARGET_BASE, x, y), c);
    }
    if (state == MY_TURN) {
        float p = 0.5f + 0.5f * sinf(now / 1000.0f * 6.283f * 2.0f);
        strip.setPixelColor(pix(TARGET_BASE, cursor % GRID, cursor / GRID),
                            col(60 + 195 * p, 60 + 195 * p, 60 + 195 * p));
    }
}
void drawGameOver(uint32_t now) {
    for (int base = 0; base <= TARGET_BASE; base += TARGET_BASE)
        for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++) {
            uint32_t c;
            if (iWon) {
                float v = 0.5f + 0.5f * sinf(now / 200.0f - (x + y) * 0.6f);
                c = col(0, 200 * v, 120 * v);
            } else {
                float e = 0.4f + 0.3f * sinf(now / 1200.0f + x + y);
                c = col(70 * e, 0, 0);
            }
            strip.setPixelColor(pix(base, x, y), c);
        }
}
void drawSplash(uint32_t now) {
    if (!splash.active) return;
    uint32_t t = now - splash.start;
    int radius = t / 150;
    float k = 1.0f - t / 450.0f;
    int sx = splash.cell % GRID, sy = splash.cell / GRID;
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++)
        if (max(abs(x - sx), abs(y - sy)) == radius)
            strip.setPixelColor(pix(splash.base, x, y), col(120 * k, 200 * k, 255 * k));
}
void drawExplosion(uint32_t now) {
    if (!fx.active) return;
    uint32_t t = now - fx.start;
    if (t < 100 && fx.full) {   // white flash
        for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++)
            strip.setPixelColor(pix(fx.base, x, y), col(255, 255, 255));
        return;
    }
    if (t >= 1500) return;      // ships fall back to ember glow
    float maxR = fx.full ? 7.0f : 3.0f;
    float r = (t - 100) / 1400.0f * maxR;
    float fade = 1.0f - t / 1500.0f;
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++) {
        float d = 99;
        for (int i = 0; i < fx.n; i++) {
            float dx = x - fx.cells[i] % GRID, dy = y - fx.cells[i] / GRID;
            d = min(d, sqrtf(dx * dx + dy * dy));
        }
        if (d > r) continue;
        float heat = constrain(1.0f - (r - d) / 3.0f, 0.0f, 1.0f);   // hottest at the front
        strip.setPixelColor(pix(fx.base, x, y), col(255 * fade, 180 * heat * fade, 20 * heat * fade));
    }
}
void render() {
    static uint32_t lastFrame = 0;
    uint32_t now = millis();
    if (now - lastFrame < 20) return;   // 50 fps
    lastFrame = now;
    if (state == GAME_OVER && !fx.active) {
        drawGameOver(now);
    } else {
        drawOcean(now);
        drawTarget(now);
    }
    drawSplash(now);
    drawExplosion(now);
    strip.show();
}
#endif