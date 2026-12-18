// CircuitPanicZap — wall-zap death test bench for Arduboy / Arduboy FX-C
// Plays the 6-frame zap death with the piezo crackle, at 1x in a mini room
// and 4x in a zoom box so the pixels are easy to judge.
//
// Controls
//   A          zap
//   B          sound on/off (saved by Arduboy2's audio settings)
//   UP/DOWN    crackle length in frames (60 fps)
//   LEFT/RIGHT toggle interval ceiling: low = hissy/papery, high = buzzy/crunchy

#include <Arduboy2.h>

Arduboy2 arduboy;

// ---- pixel frames (12x12 grid, wall is column 10) -------------------------
struct R { int8_t x, y, w, h; uint8_t c; };

const R F_STAND[] PROGMEM = {
  {7,5,1,1,1},{6,6,3,2,1},{9,7,1,1,1},{6,8,1,2,1},{8,8,1,2,1}
};
const R F_TOUCH[] PROGMEM = {
  {7,5,1,1,1},{6,6,3,2,1},{9,7,1,1,1},{6,8,1,2,1},{8,8,1,2,1},{9,5,1,1,1}
};
const R F_JOLT[] PROGMEM = {          // inverted flash
  {5,4,5,7,1},{7,5,1,1,0},{6,6,3,2,0},{6,8,1,2,0},{8,8,1,2,0},
  {3,3,1,1,1},{2,8,1,1,1},{7,1,1,1,1}
};
const R F_CRACKLE[] PROGMEM = {       // hair up, legs splayed, sparks
  {7,5,1,1,1},{6,6,3,2,1},{9,7,1,1,1},{5,8,1,2,1},{9,8,1,2,1},
  {6,4,1,1,1},{8,4,1,1,1},{7,3,1,1,1},
  {4,5,1,1,1},{3,10,1,1,1},{9,2,1,1,1}
};
const R F_FIZZ[] PROGMEM = {
  {7,8,1,1,1},{6,9,3,1,1},{6,10,1,1,1},{8,10,1,1,1},{7,5,1,1,1},{8,3,1,1,1}
};
const R F_PILE[] PROGMEM = {
  {6,9,3,1,1},{5,10,5,1,1},{6,10,1,1,0},{8,10,1,1,0}
};

#define COUNT(a) (sizeof(a) / sizeof(a[0]))

// ---- layout ----------------------------------------------------------------
const int8_t ROOM_X = 48, ROOM_Y = 26;   // 1x view
const int8_t ZOOM_X = 74, ZOOM_Y = 8;    // 4x view
const uint8_t ZOOM = 4;

void px(int8_t x, int8_t y, int8_t w, int8_t h, uint8_t c) {
  arduboy.fillRect(ROOM_X + x, ROOM_Y + y, w, h, c);
  arduboy.fillRect(ZOOM_X + x * ZOOM, ZOOM_Y + y * ZOOM, w * ZOOM, h * ZOOM, c);
}

void drawFrame(const R *f, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) {
    px(pgm_read_byte(&f[i].x), pgm_read_byte(&f[i].y),
       pgm_read_byte(&f[i].w), pgm_read_byte(&f[i].h),
       pgm_read_byte(&f[i].c));
  }
}

void drawWall(bool dotted) {
  // full-height wall in the room view
  for (uint8_t y = 0; y < HEIGHT; y++) {
    if (!dotted || (y & 1) == 0) arduboy.drawPixel(ROOM_X + 10, y, WHITE);
  }
  // 12-row wall in the zoom view
  for (uint8_t y = 0; y < 12; y++) {
    if (!dotted || (y & 1) == 0)
      arduboy.fillRect(ZOOM_X + 10 * ZOOM, ZOOM_Y + y * ZOOM, ZOOM, ZOOM, WHITE);
  }
}

// ---- sound -----------------------------------------------------------------
uint8_t  crackleFrames = 60;   // ~1 s at 60 fps (tuned on hardware)
uint16_t maxToggleUs   = 200;  // toggle interval ceiling (tuned on hardware)

void speakerInit() {
  pinMode(PIN_SPEAKER_1, OUTPUT);
  pinMode(PIN_SPEAKER_2, OUTPUT);
  SPEAKER_2_PORT &= ~_BV(SPEAKER_2_BIT);
}

void speakerOff() {
  SPEAKER_1_PORT &= ~_BV(SPEAKER_1_BIT);
}

// One sharp burst when you touch the wall.
void zapClick() {
  if (!arduboy.audio.enabled()) return;
  for (uint8_t i = 0; i < 40; i++) {
    SPEAKER_1_PORT ^= _BV(SPEAKER_1_BIT);
    delayMicroseconds(random(40, 120));
  }
  speakerOff();
}

// Spends up to ~9 ms of this frame making random noise bursts.
// Bursts start dense and thin out as t approaches total.
// Returns how many bursts it made, so the caller can swap poses on them.
uint8_t crackleChunk(uint8_t t, uint8_t total) {
  if (!arduboy.audio.enabled()) return random(0, 2);  // still flicker when muted

  uint8_t bursts = 0;
  int16_t budget = 9000;                              // microseconds
  uint16_t fade = (uint16_t)t * 255 / total;          // 0 = start, 255 = end

  while (budget > 1500) {
    // a burst: the speaker flips at random tiny intervals = crinkly noise
    int16_t burst = random(600, 3000);
    if (burst > budget) burst = budget;
    int16_t spent = 0;
    while (spent < burst) {
      uint16_t d = random(60, maxToggleUs);
      SPEAKER_1_PORT ^= _BV(SPEAKER_1_BIT);
      delayMicroseconds(d);
      spent += d;
    }
    speakerOff();
    budget -= spent;
    bursts++;

    // a gap: short at first, longer as it sputters out
    int16_t gap = random(800, 2500) + fade * 30;
    if (gap >= budget) break;
    delayMicroseconds(gap);
    budget -= gap;
  }
  return bursts;
}

// ---- death state machine ---------------------------------------------------
enum Phase : uint8_t { IDLE, TOUCH, CRACKLE, FIZZ, CRISP, SMOKE };

const uint8_t TOUCH_FRAMES = 3;
const uint8_t FIZZ_FRAMES  = 8;
const uint8_t CRISP_FRAMES = 20;
const uint8_t SMOKE_FRAMES = 48;

Phase   phase = IDLE;
uint8_t t     = 0;      // frames into the current phase
bool    pose  = false;  // false = jolt, true = crackle

// Takes uint8_t, not Phase: the Arduino IDE auto-generates function
// prototypes at the top of the file, above the enum, so a Phase parameter
// wouldn't compile there.
void nextPhase(uint8_t p) { phase = (Phase)p; t = 0; }

void drawSmoke(uint8_t tt) {
  int8_t rise = (tt / 8) % 3;
  const int8_t sx[3] = {7, 6, 8};
  const int8_t sy[3] = {7, 5, 3};
  for (uint8_t i = 0; i < 3; i++) {
    int8_t y = sy[i] - rise;
    if (y >= 0) px(sx[i], y, 1, 1, WHITE);
  }
}

void drawHud() {
  arduboy.setCursor(0, 0);  arduboy.print(F("A ZAP"));
  arduboy.setCursor(0, 9);  arduboy.print(arduboy.audio.enabled() ? F("B SND") : F("B MUTE"));
  arduboy.setCursor(0, 24); arduboy.print(F("LEN"));
  arduboy.setCursor(0, 33); arduboy.print(crackleFrames);
  arduboy.setCursor(0, 46); arduboy.print(F("TONE"));
  arduboy.setCursor(0, 55); arduboy.print(maxToggleUs);
  arduboy.drawRect(ZOOM_X - 2, ZOOM_Y - 2, 12 * ZOOM + 4, 12 * ZOOM + 4, WHITE);
}

void handleInput() {
  if (arduboy.justPressed(B_BUTTON)) {
    arduboy.audio.toggle();
    arduboy.audio.saveOnOff();
  }
  if (phase != IDLE) return;
  if (arduboy.justPressed(UP_BUTTON)    && crackleFrames < 90)  crackleFrames += 6;
  if (arduboy.justPressed(DOWN_BUTTON)  && crackleFrames > 12)  crackleFrames -= 6;
  if (arduboy.justPressed(RIGHT_BUTTON) && maxToggleUs < 1200)  maxToggleUs += 50;
  if (arduboy.justPressed(LEFT_BUTTON)  && maxToggleUs > 100)   maxToggleUs -= 50;
  if (arduboy.justPressed(A_BUTTON)) { nextPhase(TOUCH); zapClick(); }
}

void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  arduboy.initRandomSeed();
  speakerInit();
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  handleInput();

  arduboy.clear();

  switch (phase) {
    case IDLE:
      drawWall(false);
      drawFrame(F_STAND, COUNT(F_STAND));
      break;

    case TOUCH:
      drawWall(true);
      drawFrame(F_TOUCH, COUNT(F_TOUCH));
      if (++t >= TOUCH_FRAMES) nextPhase(CRACKLE);
      break;

    case CRACKLE: {
      // sound first, so the pose swaps line up with the bursts we just played
      uint8_t b = crackleChunk(t, crackleFrames);
      if (b & 1) pose = !pose;
      drawWall(pose);  // wall flickers along with the player
      if (pose) drawFrame(F_CRACKLE, COUNT(F_CRACKLE));
      else      drawFrame(F_JOLT,    COUNT(F_JOLT));
      if (++t >= crackleFrames) { speakerOff(); nextPhase(FIZZ); }
      break;
    }

    case FIZZ:
      drawWall(false);
      drawFrame(F_FIZZ, COUNT(F_FIZZ));
      if (++t >= FIZZ_FRAMES) nextPhase(CRISP);
      break;

    case CRISP:
      drawWall(false);
      drawFrame(F_PILE, COUNT(F_PILE));
      if (t >= 10 && t < 14) {        // blink: fill the eye holes
        px(6, 10, 1, 1, WHITE);
        px(8, 10, 1, 1, WHITE);
      }
      if (++t >= CRISP_FRAMES) nextPhase(SMOKE);
      break;

    case SMOKE:
      drawWall(false);
      drawFrame(F_PILE, COUNT(F_PILE));
      drawSmoke(t);
      if (++t >= SMOKE_FRAMES) nextPhase(IDLE);  // in-game: lose a life here
      break;
  }

  drawHud();
  arduboy.display();
}
