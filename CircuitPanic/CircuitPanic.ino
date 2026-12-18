// Circuit Panic — Arduboy / Arduboy FX-C demo (2 room layouts, looping, harder each lap)
//
// Run room to room. Shoot the robots, don't touch the electrified walls,
// and leave before the Floor Polisher comes to clean you up.
//
// Controls
//   D-pad          move
//   A + D-pad      stand still and shoot that way (A alone shoots where you face)
//   B (title)      sound on/off
//
// Note: functions take plain ints, never custom types, because the Arduino IDE
// writes its own prototypes above the type definitions.

#include <Arduboy2.h>

Arduboy2 arduboy;

// ---------------------------------------------------------------------------
// Tuning
// ---------------------------------------------------------------------------
const uint8_t  CRACKLE_FRAMES = 60;   // tuned on hardware
const uint16_t MAX_TOGGLE_US  = 200;  // tuned on hardware
const uint8_t  START_LIVES    = 3;
const uint8_t  MAX_ROBOTS     = 8;

// ---------------------------------------------------------------------------
// Room geometry. Maze is x 0..103, y 0..63. HUD strip is x 105..127.
// Every wall is x, y, w, h.
// ---------------------------------------------------------------------------
const uint8_t OUTER[] PROGMEM = {
  0, 0, 44, 1,   60, 0, 44, 1,     // top, gap x 44..59
  0, 63, 44, 1,  60, 63, 44, 1,    // bottom
  0, 0, 1, 24,   0, 40, 1, 24,     // left, gap y 24..39
  103, 0, 1, 24, 103, 40, 1, 24    // right
};
const uint8_t OUTER_N = 8;

// Door seals, by side: 0 top, 1 right, 2 bottom, 3 left
const uint8_t DOORS[] PROGMEM = {
  44, 0, 16, 1,
  103, 24, 1, 16,
  44, 63, 16, 1,
  0, 24, 1, 16
};

// Room layout A: "The Hallway"
const uint8_t ROOM_A[] PROGMEM = {
  34, 1, 1, 20,
  34, 20, 14, 1,
  70, 40, 1, 23,
  56, 40, 14, 1,
  10, 48, 14, 1,
  86, 12, 1, 16
};
const uint8_t ROOM_A_N = 6;

// Room layout B: "The Break Room"
const uint8_t ROOM_B[] PROGMEM = {
  20, 10, 1, 18,
  20, 10, 20, 1,
  52, 22, 1, 26,
  52, 47, 18, 1,
  80, 6, 1, 16,
  80, 40, 16, 1,
  12, 52, 22, 1
};
const uint8_t ROOM_B_N = 7;

// ---------------------------------------------------------------------------
// Death animation frames: x, y, w, h, color. Grid puts the player's
// top-left at (6, 5).
// ---------------------------------------------------------------------------
const uint8_t F_TOUCH[] PROGMEM = {
  7,5,1,1,1, 6,6,3,2,1, 6,8,1,2,1, 8,8,1,2,1, 9,5,1,1,1, 4,7,1,1,1
};
const uint8_t F_JOLT[] PROGMEM = {
  5,4,5,7,1, 7,5,1,1,0, 6,6,3,2,0, 6,8,1,2,0, 8,8,1,2,0,
  3,3,1,1,1, 2,8,1,1,1, 7,1,1,1,1, 11,6,1,1,1
};
const uint8_t F_CRACKLE[] PROGMEM = {
  7,5,1,1,1, 6,6,3,2,1, 5,8,1,2,1, 9,8,1,2,1,
  6,4,1,1,1, 8,4,1,1,1, 7,3,1,1,1,
  4,5,1,1,1, 3,10,1,1,1, 9,2,1,1,1, 11,9,1,1,1
};
const uint8_t F_FIZZ[] PROGMEM = {
  7,8,1,1,1, 6,9,3,1,1, 6,10,1,1,1, 8,10,1,1,1, 7,5,1,1,1, 8,3,1,1,1
};
const uint8_t F_PILE[] PROGMEM = {
  6,9,3,1,1, 5,10,5,1,1, 6,10,1,1,0, 8,10,1,1,0
};

// ---------------------------------------------------------------------------
// Robot heckles
// ---------------------------------------------------------------------------
const char W0[] PROGMEM = "BEEP?";
const char W1[] PROGMEM = "HALT!";
const char W2[] PROGMEM = "NERD";
const char W3[] PROGMEM = "OOPS";
const char W4[] PROGMEM = "FLESH";
const char W5[] PROGMEM = "BZZT";
const char W6[] PROGMEM = "HI :)";
const char W7[] PROGMEM = "UH OH";   // used when the Polisher shows up
const char* const WORDS[] PROGMEM = { W0, W1, W2, W3, W4, W5, W6, W7 };
const uint8_t WORD_RANDOM = 7;       // pick randomly from the first 7
const uint8_t WORD_UHOH   = 7;

// Tiny 3x5 digits, one byte per column, bit 0 = top row
const uint8_t DIGITS[] PROGMEM = {
  0x1F,0x11,0x1F, 0x12,0x1F,0x10, 0x1D,0x15,0x17, 0x15,0x15,0x1F, 0x07,0x04,0x1F,
  0x17,0x15,0x1D, 0x1F,0x15,0x1D, 0x01,0x01,0x1F, 0x1F,0x15,0x1F, 0x17,0x15,0x1F
};

const int8_t BOOM[] PROGMEM = { -1,-1, 1,-1, -1,1, 1,1, 0,-2, 0,2, -2,0, 2,0 };

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
const uint8_t ST_TITLE = 0, ST_PLAY = 1, ST_DYING = 2, ST_OVER = 3;
uint8_t state = ST_TITLE;

uint16_t score;
uint8_t  lives;
uint8_t  roomNum;       // rooms entered this run; layout = roomNum & 1
uint8_t  entrySide;     // side the door sealed behind you

int16_t  px, py;        // player top-left, 3x5
int8_t   fdx = 1, fdy = 0;
uint8_t  shotCool;

// robots: 5x5
int8_t   rx[MAX_ROBOTS], ry[MAX_ROBOTS];
uint8_t  rState[MAX_ROBOTS];   // 0 gone, 1 alive, 2 exploding
uint8_t  rT[MAX_ROBOTS];       // explosion timer
uint8_t  rCool[MAX_ROBOTS];    // fire cooldown
uint8_t  robotCount;
uint8_t  robotStep;            // frames between robot steps
uint8_t  fireBase;
bool     clearAwarded;

// shots: index 0..1 player, 2..4 robots
const uint8_t SHOTS = 5;
int8_t   sx[SHOTS], sy[SHOTS], sdx[SHOTS], sdy[SHOTS];
bool     sOn[SHOTS];

// Floor Polisher: 6x4, ignores walls
bool     vacOn;
int16_t  vx, vy;
uint16_t vacTimer, vacTotal;

// heckle bubble
int8_t   heckleBot = -1;
uint8_t  heckleWord, heckleT;

uint8_t  msgT;          // "CLEAR" banner timer
uint8_t  dieT;
bool     diePose;
uint8_t  overT;

// ---------------------------------------------------------------------------
// Sound (direct piezo toggling, blocking but short)
// ---------------------------------------------------------------------------
void speakerOff() { SPEAKER_1_PORT &= ~_BV(SPEAKER_1_BIT); }

void noise(uint8_t n, uint16_t lo, uint16_t hi) {
  if (!arduboy.audio.enabled()) return;
  for (uint8_t i = 0; i < n; i++) {
    SPEAKER_1_PORT ^= _BV(SPEAKER_1_BIT);
    delayMicroseconds(random(lo, hi));
  }
  speakerOff();
}

void beep(uint8_t n, uint16_t us) {
  if (!arduboy.audio.enabled()) return;
  for (uint8_t i = 0; i < n; i++) {
    SPEAKER_1_PORT ^= _BV(SPEAKER_1_BIT);
    delayMicroseconds(us);
  }
  speakerOff();
}

uint8_t crackleChunk(uint8_t t, uint8_t total) {
  if (!arduboy.audio.enabled()) return random(0, 2);
  uint8_t bursts = 0;
  int16_t budget = 9000;
  uint16_t fade = (uint16_t)t * 255 / total;
  while (budget > 1500) {
    int16_t burst = random(600, 3000);
    if (burst > budget) burst = budget;
    int16_t spent = 0;
    while (spent < burst) {
      uint16_t d = random(60, MAX_TOGGLE_US);
      SPEAKER_1_PORT ^= _BV(SPEAKER_1_BIT);
      delayMicroseconds(d);
      spent += d;
    }
    speakerOff();
    budget -= spent;
    bursts++;
    int16_t gap = random(800, 2500) + fade * 30;
    if (gap >= budget) break;
    delayMicroseconds(gap);
    budget -= gap;
  }
  return bursts;
}

// ---------------------------------------------------------------------------
// Walls
// ---------------------------------------------------------------------------
bool overlap(int16_t x, int16_t y, uint8_t w, uint8_t h,
             int16_t ox, int16_t oy, uint8_t ow, uint8_t oh) {
  return x < ox + ow && x + w > ox && y < oy + oh && y + h > oy;
}

bool hitList(const uint8_t *list, uint8_t n, int16_t x, int16_t y, uint8_t w, uint8_t h) {
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t *r = list + i * 4;
    if (overlap(x, y, w, h, pgm_read_byte(r), pgm_read_byte(r + 1),
                pgm_read_byte(r + 2), pgm_read_byte(r + 3))) return true;
  }
  return false;
}

bool hitsWall(int16_t x, int16_t y, uint8_t w, uint8_t h) {
  if (hitList(OUTER, OUTER_N, x, y, w, h)) return true;
  if (hitList(DOORS + entrySide * 4, 1, x, y, w, h)) return true;
  if (roomNum & 1) return hitList(ROOM_B, ROOM_B_N, x, y, w, h);
  return hitList(ROOM_A, ROOM_A_N, x, y, w, h);
}

void drawList(const uint8_t *list, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t *r = list + i * 4;
    arduboy.fillRect(pgm_read_byte(r), pgm_read_byte(r + 1),
                     pgm_read_byte(r + 2), pgm_read_byte(r + 3), WHITE);
  }
}

void drawRoom() {
  drawList(OUTER, OUTER_N);
  if (roomNum & 1) drawList(ROOM_B, ROOM_B_N);
  else             drawList(ROOM_A, ROOM_A_N);
  // sealed door: dotted
  const uint8_t *d = DOORS + entrySide * 4;
  uint8_t x = pgm_read_byte(d), y = pgm_read_byte(d + 1);
  uint8_t w = pgm_read_byte(d + 2), h = pgm_read_byte(d + 3);
  for (uint8_t i = 0; i < w; i += 2) arduboy.drawPixel(x + i, y, WHITE);
  for (uint8_t i = 0; i < h; i += 2) arduboy.drawPixel(x, y + i, WHITE);
}

// ---------------------------------------------------------------------------
// Sprites
// ---------------------------------------------------------------------------
void drawPlayer(int16_t x, int16_t y) {
  arduboy.drawPixel(x + 1, y, WHITE);
  arduboy.fillRect(x, y + 1, 3, 2, WHITE);
  arduboy.fillRect(x, y + 3, 1, 2, WHITE);
  arduboy.fillRect(x + 2, y + 3, 1, 2, WHITE);
}

void drawRobot(int16_t x, int16_t y, uint8_t step) {
  arduboy.fillRect(x, y, 5, 4, WHITE);
  arduboy.fillRect(x + 1, y + 1, 3, 1, BLACK);
  if (step) {
    arduboy.drawPixel(x, y + 4, WHITE);
    arduboy.drawPixel(x + 4, y + 4, WHITE);
  } else {
    arduboy.drawPixel(x + 1, y + 4, WHITE);
    arduboy.drawPixel(x + 3, y + 4, WHITE);
  }
}

void drawPolisher(int16_t x, int16_t y, uint8_t spin) {
  arduboy.fillRect(x + 1, y, 4, 1, WHITE);
  arduboy.fillRect(x, y + 1, 6, 2, WHITE);
  arduboy.drawPixel(x + 1, y + 1, BLACK);
  arduboy.drawPixel(x + 4, y + 1, BLACK);
  for (uint8_t i = spin & 1; i < 6; i += 2) arduboy.drawPixel(x + i, y + 3, WHITE);
}

void drawBoom(int16_t cx, int16_t cy, uint8_t t) {
  int8_t s = t / 3 + 1;
  for (uint8_t i = 0; i < 8; i++) {
    int8_t ex = pgm_read_byte(&BOOM[i * 2]);
    int8_t ey = pgm_read_byte(&BOOM[i * 2 + 1]);
    arduboy.drawPixel(cx + ex * s, cy + ey * s, WHITE);
  }
}

void drawFrame(const uint8_t *f, uint8_t n, int16_t ox, int16_t oy) {
  for (uint8_t i = 0; i < n; i++) {
    const uint8_t *r = f + i * 5;
    arduboy.fillRect(ox + pgm_read_byte(r), oy + pgm_read_byte(r + 1),
                     pgm_read_byte(r + 2), pgm_read_byte(r + 3), pgm_read_byte(r + 4));
  }
}

void tinyNum(int16_t x, int16_t y, uint16_t v, uint8_t digits) {
  for (int8_t d = digits - 1; d >= 0; d--) {
    uint8_t n = v % 10;
    v /= 10;
    for (uint8_t c = 0; c < 3; c++) {
      uint8_t col = pgm_read_byte(&DIGITS[n * 3 + c]);
      for (uint8_t r = 0; r < 5; r++)
        if (col & (1 << r)) arduboy.drawPixel(x + d * 4 + c, y + r, WHITE);
    }
  }
}

// ---------------------------------------------------------------------------
// Room setup
// ---------------------------------------------------------------------------
void placePlayer(uint8_t side) {
  switch (side) {
    case 0: px = 50; py = 3;  fdx = 0;  fdy = 1;  break;
    case 1: px = 98; py = 29; fdx = -1; fdy = 0;  break;
    case 2: px = 50; py = 56; fdx = 0;  fdy = -1; break;
    default: px = 3; py = 29; fdx = 1;  fdy = 0;  break;
  }
}

void enterRoom(uint8_t side) {
  entrySide = side;
  placePlayer(side);
  for (uint8_t i = 0; i < SHOTS; i++) sOn[i] = false;

  uint8_t lap = roomNum;
  robotCount = 5 + (lap > 3 ? 3 : lap);
  robotStep  = lap > 4 ? 4 : 8 - lap;
  fireBase   = lap > 4 ? 50 : 120 - lap * 15;
  vacTotal   = lap > 3 ? 60 * 8 : 60 * (14 - lap * 2);
  vacTimer   = vacTotal;
  vacOn      = false;
  heckleT    = 0;
  heckleBot  = -1;
  msgT       = 0;
  clearAwarded = false;
  shotCool   = 0;

  for (uint8_t i = 0; i < MAX_ROBOTS; i++) {
    rState[i] = 0;
    if (i >= robotCount) continue;
    for (uint8_t tries = 0; tries < 30; tries++) {
      int8_t x = random(4, 96), y = random(4, 56);
      if (hitsWall(x - 2, y - 2, 9, 9)) continue;
      if (abs(x - px) < 26 && abs(y - py) < 22) continue;
      bool crowded = false;
      for (uint8_t j = 0; j < i; j++)
        if (rState[j] && overlap(x - 2, y - 2, 9, 9, rx[j], ry[j], 5, 5)) crowded = true;
      if (crowded) continue;
      rx[i] = x; ry[i] = y; rState[i] = 1;
      rCool[i] = fireBase + random(0, 60);   // grace period on entry
      break;
    }
  }
}

void newGame() {
  score = 0;
  lives = START_LIVES;
  roomNum = 0;
  enterRoom(3);
  state = ST_PLAY;
}

void killPlayer() {
  state = ST_DYING;
  dieT = 0;
  heckleT = 0;
  noise(40, 40, 120);
}

void explodeRobot(uint8_t i) {
  rState[i] = 2;
  rT[i] = 0;
  if (heckleBot == (int8_t)i) heckleT = 0;
  noise(50, 80, 500);
}

// ---------------------------------------------------------------------------
// Play update
// ---------------------------------------------------------------------------
void fireShot(uint8_t from, uint8_t to, int16_t x, int16_t y, int8_t dx, int8_t dy) {
  for (uint8_t i = from; i < to; i++) {
    if (!sOn[i]) {
      sOn[i] = true; sx[i] = x; sy[i] = y; sdx[i] = dx; sdy[i] = dy;
      return;
    }
  }
}

void updatePlayer() {
  int8_t dx = 0, dy = 0;
  if (arduboy.pressed(LEFT_BUTTON))  dx = -1;
  if (arduboy.pressed(RIGHT_BUTTON)) dx = 1;
  if (arduboy.pressed(UP_BUTTON))    dy = -1;
  if (arduboy.pressed(DOWN_BUTTON))  dy = 1;

  if (shotCool) shotCool--;

  if (arduboy.pressed(A_BUTTON)) {
    if (dx || dy) { fdx = dx; fdy = dy; }
    if (!shotCool) {
      fireShot(0, 2, px + 1 + fdx * 2, py + 2 + fdy * 3, fdx, fdy);
      shotCool = 12;
      beep(20, 180);
    }
    return;
  }

  if (!(dx || dy) || (arduboy.frameCount & 1)) return;
  fdx = dx; fdy = dy;
  px += dx;
  py += dy;

  // walked out through an exit?
  int8_t exitSide = -1;
  if (py < 0) exitSide = 0;
  else if (px + 3 > 104) exitSide = 1;
  else if (py + 5 > 64) exitSide = 2;
  else if (px < 0) exitSide = 3;
  if (exitSide >= 0) {
    roomNum++;
    beep(60, 300);
    enterRoom((exitSide + 2) & 3);
    return;
  }

  if (hitsWall(px, py, 3, 5)) killPlayer();
}

void updateShots() {
  for (uint8_t i = 0; i < SHOTS; i++) {
    if (!sOn[i]) continue;
    bool mine = i < 2;
    uint8_t steps = mine ? 2 : 1;
    for (uint8_t s = 0; s < steps && sOn[i]; s++) {
      sx[i] += sdx[i];
      sy[i] += sdy[i];
      if (sx[i] < 0 || sx[i] > 103 || sy[i] < 0 || sy[i] > 63 || hitsWall(sx[i], sy[i], 1, 1)) {
        sOn[i] = false;
        break;
      }
      for (uint8_t r = 0; r < robotCount; r++) {
        if (rState[r] == 1 && overlap(sx[i], sy[i], 1, 1, rx[r], ry[r], 5, 5)) {
          explodeRobot(r);
          if (mine) score += 50;   // robots shooting robots: no points, still funny
          sOn[i] = false;
          break;
        }
      }
      if (sOn[i] && !mine && overlap(sx[i], sy[i], 1, 1, px, py, 3, 5)) {
        sOn[i] = false;
        killPlayer();
        return;
      }
    }
  }
}

int8_t sgn(int16_t v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

void updateRobots() {
  bool stepNow = (arduboy.frameCount % robotStep) == 0;
  uint8_t alive = 0;

  for (uint8_t i = 0; i < robotCount; i++) {
    if (rState[i] == 2) {
      if (++rT[i] > 12) rState[i] = 0;
      continue;
    }
    if (rState[i] != 1) continue;
    alive++;

    int16_t dx = (px + 1) - (rx[i] + 2);
    int16_t dy = (py + 2) - (ry[i] + 2);

    if (stepNow) {
      int8_t mx = 0, my = 0;
      if (random(8) == 0) {
        mx = random(-1, 2); my = random(-1, 2);
      } else if (abs(dx) > abs(dy)) {
        mx = sgn(dx);
      } else {
        my = sgn(dy);
      }
      int16_t nx = rx[i] + mx, ny = ry[i] + my;
      if (nx >= 2 && nx <= 97 && ny >= 2 && ny <= 57) {
        if (!hitsWall(nx, ny, 5, 5)) {
          rx[i] = nx; ry[i] = ny;
        } else if (random(14) == 0) {
          rx[i] = nx; ry[i] = ny;     // not every robot is smart
          explodeRobot(i);
          continue;
        }
      }
    }

    if (overlap(rx[i], ry[i], 5, 5, px, py, 3, 5)) { killPlayer(); return; }

    if (rCool[i]) { rCool[i]--; continue; }
    int8_t fx = 0, fy = 0;
    if (abs(dy) <= 1)                          fx = sgn(dx);
    else if (abs(dx) <= 1)                     fy = sgn(dy);
    else if (abs(abs(dx) - abs(dy)) <= 2)    { fx = sgn(dx); fy = sgn(dy); }
    if ((fx || fy) && abs(dx) < 70 && abs(dy) < 50) {
      fireShot(2, SHOTS, rx[i] + 2 + fx * 4, ry[i] + 2 + fy * 4, fx, fy);
      rCool[i] = fireBase + random(0, 40);
      beep(12, 420);
    }
  }

  if (alive == 0 && !clearAwarded) {
    clearAwarded = true;
    score += robotCount * 10;
    msgT = 90;
    beep(80, 150);
  }
}

void updatePolisher() {
  if (!vacOn) {
    if (vacTimer) vacTimer--;
    if (vacTimer == 0) {
      vacOn = true;
      switch (entrySide) {
        case 0: vx = 49; vy = 2;  break;
        case 1: vx = 96; vy = 30; break;
        case 2: vx = 49; vy = 58; break;
        default: vx = 2; vy = 30; break;
      }
      noise(120, 300, 900);
      // somebody always notices
      for (uint8_t i = 0; i < robotCount; i++) {
        if (rState[i] == 1) { heckleBot = i; heckleWord = WORD_UHOH; heckleT = 80; break; }
      }
    }
    return;
  }

  uint8_t every = roomNum >= 4 ? 1 : 2;
  if (arduboy.frameCount % every == 0) {
    vx += sgn((px + 1) - (vx + 3));
    vy += sgn((py + 2) - (vy + 2));
  }
  for (uint8_t i = 0; i < robotCount; i++)
    if (rState[i] == 1 && overlap(vx, vy, 6, 4, rx[i], ry[i], 5, 5)) explodeRobot(i);
  if (overlap(vx, vy, 6, 4, px, py, 3, 5)) killPlayer();
}

void updateHeckle() {
  if (heckleT) { heckleT--; return; }
  if (random(100) != 0) return;
  uint8_t start = random(robotCount);
  for (uint8_t k = 0; k < robotCount; k++) {
    uint8_t i = (start + k) % robotCount;
    if (rState[i] == 1) {
      heckleBot = i;
      heckleWord = random(WORD_RANDOM);
      heckleT = 70;
      return;
    }
  }
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------
void drawHeckle() {
  if (!heckleT || heckleBot < 0 || rState[heckleBot] != 1) return;
  const char *w = (const char *)pgm_read_word(&WORDS[heckleWord]);
  uint8_t len = strlen_P(w);
  int16_t bw = len * 6 + 3, bh = 9;
  int16_t bx = rx[heckleBot] + 2 - bw / 2;
  if (bx < 1) bx = 1;
  if (bx + bw > 103) bx = 103 - bw;
  int16_t by = ry[heckleBot] - 11;
  if (by < 1) by = ry[heckleBot] + 7;
  arduboy.fillRect(bx, by, bw, bh, WHITE);
  arduboy.setTextColor(BLACK);
  arduboy.setTextBackground(WHITE);
  arduboy.setCursor(bx + 2, by + 1);
  arduboy.print((const __FlashStringHelper *)w);
  arduboy.setTextColor(WHITE);
  arduboy.setTextBackground(BLACK);
}

void drawHud() {
  arduboy.drawFastVLine(105, 0, 64, WHITE);
  arduboy.setCursor(108, 0);  arduboy.print(F("RM"));
  tinyNum(108, 9, roomNum + 1, 2);
  arduboy.setCursor(108, 17); arduboy.print(F("PTS"));
  tinyNum(107, 26, score, 5);
  for (uint8_t i = 0; i < lives && i < 4; i++) drawPlayer(108 + i * 5, 34);
  arduboy.setCursor(108, 43); arduboy.print(F("VAC"));
  arduboy.drawRect(107, 53, 20, 7, WHITE);
  if (vacOn) {
    if ((arduboy.frameCount / 6) & 1) arduboy.fillRect(109, 55, 16, 3, WHITE);
  } else {
    uint8_t w = (uint32_t)16 * vacTimer / vacTotal;
    arduboy.fillRect(109, 55, w, 3, WHITE);
  }
}

void drawWorld() {
  drawRoom();
  uint8_t walk = (arduboy.frameCount / 8) & 1;
  for (uint8_t i = 0; i < robotCount; i++) {
    if (rState[i] == 1) drawRobot(rx[i], ry[i], walk ^ (i & 1));
    else if (rState[i] == 2) drawBoom(rx[i] + 2, ry[i] + 2, rT[i]);
  }
  for (uint8_t i = 0; i < SHOTS; i++) {
    if (!sOn[i]) continue;
    uint8_t len = i < 2 ? 3 : 2;
    for (uint8_t k = 0; k < len; k++) {
      int16_t x = sx[i] - sdx[i] * k, y = sy[i] - sdy[i] * k;
      if (x < 104) arduboy.drawPixel(x, y, WHITE);
    }
  }
  if (vacOn) drawPolisher(vx, vy, arduboy.frameCount / 3);
  drawHeckle();
  if (msgT) {
    msgT--;
    arduboy.fillRect(28, 26, 48, 11, BLACK);
    arduboy.drawRect(28, 26, 48, 11, WHITE);
    arduboy.setCursor(38, 28);
    arduboy.print(F("CLEAR"));
  }
  drawHud();
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
void titleScreen() {
  if (arduboy.justPressed(B_BUTTON)) { arduboy.audio.toggle(); arduboy.audio.saveOnOff(); }
  if (arduboy.justPressed(A_BUTTON)) { newGame(); return; }
  arduboy.setTextSize(2);
  arduboy.setCursor(22, 2);  arduboy.print(F("CIRCUIT"));
  arduboy.setCursor(34, 19); arduboy.print(F("PANIC"));
  arduboy.setTextSize(1);
  uint8_t walk = (arduboy.frameCount / 10) & 1;
  for (uint8_t i = 0; i < 4; i++) drawRobot(32 + i * 9, 38, walk ^ (i & 1));
  drawPolisher(74, 39, arduboy.frameCount / 4);
  arduboy.setCursor(37, 47); arduboy.print(F("A: START"));
  arduboy.setCursor(28, 56);
  arduboy.print(arduboy.audio.enabled() ? F("B: SOUND ON") : F("B: SOUND OFF"));
}

void dyingScreen() {
  const uint8_t T_TOUCH = 3, T_CRACK = T_TOUCH + CRACKLE_FRAMES;
  const uint8_t T_FIZZ = T_CRACK + 8, T_CRISP = T_FIZZ + 20, T_SMOKE = T_CRISP + 48;
  int16_t ox = px - 6, oy = py - 5;

  drawRoom();
  for (uint8_t i = 0; i < robotCount; i++)
    if (rState[i] == 1) drawRobot(rx[i], ry[i], 0);
  if (vacOn) drawPolisher(vx, vy, 0);

  if (dieT < T_TOUCH) {
    drawFrame(F_TOUCH, 6, ox, oy);
  } else if (dieT < T_CRACK) {
    uint8_t b = crackleChunk(dieT - T_TOUCH, CRACKLE_FRAMES);
    if (b & 1) diePose = !diePose;
    if (diePose) drawFrame(F_CRACKLE, 11, ox, oy);
    else         drawFrame(F_JOLT, 9, ox, oy);
  } else if (dieT < T_FIZZ) {
    drawFrame(F_FIZZ, 6, ox, oy);
  } else if (dieT < T_SMOKE) {
    drawFrame(F_PILE, 4, ox, oy);
    uint8_t ct = dieT - T_FIZZ;
    if (ct >= 10 && ct < 14) {
      arduboy.drawPixel(ox + 6, oy + 10, WHITE);
      arduboy.drawPixel(ox + 8, oy + 10, WHITE);
    }
    if (dieT >= T_CRISP) {
      int8_t rise = ((dieT - T_CRISP) / 8) % 3;
      arduboy.drawPixel(ox + 7, oy + 7 - rise, WHITE);
      arduboy.drawPixel(ox + 6, oy + 5 - rise, WHITE);
      if (oy + 3 - rise >= 0) arduboy.drawPixel(ox + 8, oy + 3 - rise, WHITE);
    }
  }
  drawHud();

  if (++dieT >= T_SMOKE) {
    speakerOff();
    if (--lives == 0) {
      state = ST_OVER;
      overT = 0;
    } else {
      enterRoom(entrySide);   // try the room again
      state = ST_PLAY;
    }
  }
}

void overScreen() {
  if (overT < 255) overT++;
  arduboy.setTextSize(2);
  arduboy.setCursor(10, 6);
  arduboy.print(F("GAME OVER"));
  arduboy.setTextSize(1);
  arduboy.setCursor(28, 30); arduboy.print(F("SCORE"));
  tinyNum(64, 31, score, 5);
  arduboy.setCursor(28, 40); arduboy.print(F("ROOMS"));
  tinyNum(64, 41, roomNum + 1, 2);
  drawPolisher(60, 52, arduboy.frameCount / 3);
  if (overT > 60 && arduboy.justPressed(A_BUTTON)) state = ST_TITLE;
}

// ---------------------------------------------------------------------------
void setup() {
  arduboy.begin();
  arduboy.setFrameRate(60);
  arduboy.initRandomSeed();
  pinMode(PIN_SPEAKER_1, OUTPUT);
  pinMode(PIN_SPEAKER_2, OUTPUT);
  SPEAKER_2_PORT &= ~_BV(SPEAKER_2_BIT);
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  arduboy.clear();

  switch (state) {
    case ST_TITLE:
      titleScreen();
      break;
    case ST_PLAY:
      updatePlayer();
      if (state == ST_PLAY) updateShots();
      if (state == ST_PLAY) updateRobots();
      if (state == ST_PLAY) updatePolisher();
      if (state == ST_PLAY) updateHeckle();
      drawWorld();
      break;
    case ST_DYING:
      dyingScreen();
      break;
    case ST_OVER:
      overScreen();
      break;
  }

  arduboy.display();
}
