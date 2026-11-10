/*
 * IoT Battleship — Particle Photon 2 firmware
 *
 * One image runs on both boards. Each board keeps its fleet secret and only
 * publishes shots and results through the Particle cloud.
 *
 * Libraries: neopixel, Adafruit_MQTT
 * PCA9685 and DFPlayer are driven directly; no extra libraries.
 *
 * microSD (DFPlayer):  /mp3/0001.mp3 explosion   0002 splash   0003 hit
 *                      /mp3/0004.mp3 sonar ping  0005 victory  0006 defeat
 *
 * Controls:
 *   PLACE:      turn encoder = move ship, push encoder = rotate, FIRE = place
 *   MY_TURN:    turn encoder = move cursor on Target grid, FIRE = shoot
 *   GAME_OVER:  hold FIRE 3 s = new game
 *
 * Adafruit IO dashboard:
 *   state           (publish, player one only)  text block
 *   playeroneships  (publish, player one)       gauge 0-5
 *   playertwoships  (publish, player two)       gauge 0-5
 *   newgame         (subscribe, both boards)    momentary button, press = 1
 */

#include "Particle.h"
#include "neopixel.h"
#include "Adafruit_MQTT.h"
#include "Adafruit_MQTT_SPARK.h"
#include "credentials.h"
//----------------------------------system settings
SYSTEM_MODE(AUTOMATIC);
SerialLogHandler logHandler(LOG_LEVEL_INFO);
TCPClient TheClient;
//-------------------------------------adafruit_mqtt
Adafruit_MQTT_SPARK mqtt(&TheClient, AIO_SERVER, AIO_SERVERPORT, AIO_USERNAME, AIO_KEY);
//----------------------------------------feeds
Adafruit_MQTT_Publish   stateFeed      = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/state");
Adafruit_MQTT_Publish   playeroneships = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/playeroneships");
Adafruit_MQTT_Publish   playertwoships = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/playertwoships");
Adafruit_MQTT_Subscribe newgame        = Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/newgame");
bool amPlayerOne = false, roleKnown = false;   // player one = lower device ID, shoots first
int  lastShipsPub = -1;
char lastStatePub[24] = "";
//--------------------------------------GAME ID
const char *GAME_ID = "bs/game1/";
// ---------------------------------------------------------------- pins
const int ENC_A = D2, ENC_B = D3, ENC_SW = D4, FIRE_BTN = D5;
const int BOOM_PIN = D6, RUMBLE_PIN = A2, MIST_PIN = A5;
// ---------------------------------------------------------------- LEDs
const int GRID = 10, CELLS = 100, PIXELS = 200;
const int OCEAN_BASE = 0, TARGET_BASE = 100;
const uint8_t BRIGHTNESS_CAP = 102;            // 40 % of 255
// ---------------------------------------------------------------- fleet
const int SHIPS = 5;
const int SHIP_LEN[SHIPS] = {5, 4, 3, 3, 2};
const char *SHIP_NAME[SHIPS] = {"carrier", "battleship", "cruiser", "submarine", "destroyer"};
//------------------------------------------------------------------------water/hit/sunk
int8_t  ocean[CELLS];        // -1 = water, else ship index
bool    oceanShot[CELLS];    // opponent has fired here
uint8_t shipHits[SHIPS];
bool    shipSunk[SHIPS];
enum TargetCell : uint8_t { T_UNKNOWN, T_MISS, T_HIT, T_SUNK };
uint8_t target[CELLS];
// ---------------------------------------------------------------- game state
enum State { PLACE, WAIT_READY, MY_TURN, AWAIT_RESULT, THEIR_TURN, GAME_OVER };
State state = PLACE;
String myId, oppId;
bool   oppReady = false;
bool   iWon = false;
int    placingShip = 0;
bool   placeHoriz = true;
int    cursor = 0;
int      mySeq = 0, lastSeqIn = 0, pendingCell = -1;
uint32_t shotSentAt = 0, lastReadyPub = 0;
char     lastResult[160] = "";
uint16_t queuedTrack = 0;
uint32_t queuedTrackAt = 0;
// ---------------------------------------------------------------- PCA9685 servos
const uint8_t  PCA_ADDR = 0x40;
const uint16_t LATCH_CLOSED = 307;   // ~1.5 ms; tune per hatch
const uint16_t LATCH_OPEN   = 410;   // ~2.0 ms
// ---------------------------------------------------------------- boom solenoid (capacitor bank)
const uint32_t BOOM_PULSE_MS = 40;
const uint32_t BOOM_MAX_MS = 60;        // hard ceiling
const uint32_t BOOM_COOLDOWN_MS = 1000;
uint32_t boomStart = 0, lastBoom = 0;
bool boomOn = false;
uint32_t rumbleOffAt = 0, mistOffAt = 0;
// ---------------------------------------------------------------- encoder
volatile int encAccum = 0;
volatile uint8_t encState = 0;
const int8_t ENC_TABLE[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
// ---------------------------------------------------------------- structs
struct Explosion {
    bool active = false, full = false;
    bool servoDone = false, rumbleDone = false, mistDone = false;
    uint32_t start = 0;
    int base = 0, ship = -1, n = 0;
    uint8_t cells[5];
};
struct Splash {
    bool active = false;
    uint32_t start = 0;
    int base = 0, cell = 0;
};
struct Button {
    int pin;
    bool stable = true, lastRead = true, longFired = false;
    uint32_t changedAt = 0, pressedAt = 0;
    bool pressed = false;         // edge, valid for one loop
    void update() {
        pressed = false;
        bool r = digitalRead(pin);
        if (r != lastRead) { lastRead = r; changedAt = millis(); }
        if (millis() - changedAt > 25 && r != stable) {
            stable = r;
            if (!stable) { pressed = true; pressedAt = millis(); longFired = false; }
        }
    }
    bool held(uint32_t ms) {
        if (!stable && !longFired && millis() - pressedAt >= ms) { longFired = true; return true; }
        return false;
    }
};
// -------------------------------------------------------------------objects
Adafruit_NeoPixel strip(PIXELS, SPI, WS2812B); // Photon 2: data on MOSI
Button encBtn{ENC_SW}, fireBtn{FIRE_BTN};
Explosion fx;
Splash splash;

#include "functions.h"
// ---------------------------------------------------------------- setup / loop
void setup() {
    pinMode(BOOM_PIN, OUTPUT);   digitalWrite(BOOM_PIN, LOW);   // gate held low from boot
    pinMode(RUMBLE_PIN, OUTPUT); digitalWrite(RUMBLE_PIN, LOW);
    pinMode(MIST_PIN, OUTPUT);   digitalWrite(MIST_PIN, LOW);
    pinMode(ENC_A, INPUT_PULLUP);
    pinMode(ENC_B, INPUT_PULLUP);
    pinMode(ENC_SW, INPUT_PULLUP);
    pinMode(FIRE_BTN, INPUT_PULLUP);
    attachInterrupt(ENC_A, encISR, CHANGE);
    attachInterrupt(ENC_B, encISR, CHANGE);

    strip.begin();
    strip.setBrightness(BRIGHTNESS_CAP);
    strip.show();

    pcaInit();
    Serial1.begin(9600);
    delay(1500);              // DFPlayer boot
    dfCmd(0x06, 22);          // volume 0-30

    myId = System.deviceID();
    Particle.subscribe(GAME_ID, onEvent);
    mqtt.subscribe(&newgame); // must be before first mqtt.connect()
    randomSeed(micros());
    newGame();
}
// ---------------------------------------------------------------- main
void loop() {
    handleInput();
    serviceNetwork();
    serviceDashboard();
    serviceExplosion();
    serviceOutputs();
    render();
}