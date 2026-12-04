#pragma once
#include <Arduino.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

enum RoboMood : uint8_t { RE_DEFAULT = 0, RE_TIRED, RE_ANGRY, RE_HAPPY };
enum RoboPos  : uint8_t { RE_CENTER = 0, RE_N, RE_NE, RE_E, RE_SE, RE_S, RE_SW, RE_W, RE_NW };

class RoboEyesEngine {
public:
  using PxFn = void (*)(int x, int y, bool on);

  void begin(PxFn pxFn) {
    _px = pxFn;
    reset();
  }

  void reset() {
    mood = RE_DEFAULT;
    curiosity = false;
    cyclops = false;
    sweat = false;
    hflicker = false;
    vflicker = false;
    hfAmp = 2;
    vfAmp = 2;
    autoblinker = true;
    idle = true;

    eyeWDef = 36;
    eyeHDef = 36;
    radiusDef = 8;
    spaceDef = 10;

    eyeLWCur = eyeWDef; eyeLHCur = 2; eyeLWTgt = eyeWDef; eyeLHTgt = eyeHDef;
    eyeRWCur = eyeWDef; eyeRHCur = 2; eyeRWTgt = eyeWDef; eyeRHTgt = eyeHDef;
    radLCur = radiusDef; radLTgt = radiusDef;
    radRCur = radiusDef; radRTgt = radiusDef;
    spaceCur = spaceDef; spaceTgt = spaceDef;

    eyeLXDef = (128 - (eyeWDef * 2 + spaceDef)) / 2;
    eyeLYDef = (64 - eyeHDef) / 2;
    eyeRXDef = eyeLXDef + eyeWDef + spaceDef;
    eyeRYDef = eyeLYDef;

    eyeLXCur = eyeLXDef; eyeLYCur = eyeLYDef;
    eyeLXTgt = eyeLXDef; eyeLYTgt = eyeLYDef;
    eyeRXCur = eyeRXDef; eyeRYCur = eyeRYDef;
    eyeRXTgt = eyeRXDef; eyeRYTgt = eyeRYDef;

    eyeLOpen = true; eyeROpen = true;
    lidsTiredCur = 0; lidsTiredTgt = 0;
    lidsAngryCur = 0; lidsAngryTgt = 0;
    lidsHappyCur = 0; lidsHappyTgt = 0;

    laughActive = false; confusedActive = false;
    uint32_t now = millis();
    blinkTimer = now + 2000;
    idleTimer = now + 1500;
    laughTimer = 0; confusedTimer = 0;
    sweatX[0] = 6; sweatX[1] = 64; sweatX[2] = 118;
    sweatY[0] = 2; sweatY[1] = 10; sweatY[2] = 6;
  }

  void setMood(RoboMood m) {
    mood = m;
    lidsTiredTgt = (m == RE_TIRED) ? eyeHDef / 2 : 0;
    lidsAngryTgt = (m == RE_ANGRY) ? eyeHDef / 2 : 0;
    lidsHappyTgt = (m == RE_HAPPY) ? eyeHDef / 2 : 0;
  }

  void setPosition(RoboPos p) {
    recalcDefaults();
    int maxX = getScreenConstraintX();
    int maxY = getScreenConstraintY();
    int dx = 0, dy = 0;
    switch (p) {
      case RE_N:  dx = 0; dy = -maxY; break;
      case RE_NE: dx = maxX; dy = -maxY; break;
      case RE_E:  dx = maxX; dy = 0; break;
      case RE_SE: dx = maxX; dy = maxY; break;
      case RE_S:  dx = 0; dy = maxY; break;
      case RE_SW: dx = -maxX; dy = maxY; break;
      case RE_W:  dx = -maxX; dy = 0; break;
      case RE_NW: dx = -maxX; dy = -maxY; break;
      default:    dx = 0; dy = 0; break;
    }
    setOffset(dx, dy);
  }

  void setOffset(int dx, int dy) {
    recalcDefaults();
    int maxX = getScreenConstraintX();
    int maxY = getScreenConstraintY();
    dx = constrain(dx, -maxX, maxX);
    dy = constrain(dy, -maxY, maxY);
    eyeLXTgt = eyeLXDef + dx;
    eyeLYTgt = eyeLYDef + dy;
    eyeRXTgt = eyeRXDef + dx;
    eyeRYTgt = eyeRYDef + dy;
    if (curiosity) {
      if (dx < -4) eyeLHTgt = eyeHDef + 8; else eyeLHTgt = eyeHDef;
      if (dx > 4)  eyeRHTgt = eyeHDef + 8; else eyeRHTgt = eyeHDef;
    } else {
      eyeLHTgt = eyeHDef;
      eyeRHTgt = eyeHDef;
    }
  }

  void setGeometry(int w, int h, int r, int space) {
    eyeWDef = constrain(w, 12, 56);
    eyeHDef = constrain(h, 12, 56);
    radiusDef = constrain(r, 0, 20);
    spaceDef = constrain(space, 2, 32);
    eyeLWTgt = eyeWDef; eyeLHTgt = eyeHDef;
    eyeRWTgt = eyeWDef; eyeRHTgt = eyeHDef;
    radLTgt = radiusDef; radRTgt = radiusDef;
    spaceTgt = spaceDef;
    recalcDefaults();
    eyeLXTgt = eyeLXDef; eyeLYTgt = eyeLYDef;
    eyeRXTgt = eyeRXDef; eyeRYTgt = eyeRYDef;
    setMood(mood);
  }

  void blink() {
    eyeLOpen = false;
    eyeROpen = false;
  }

  void animLaugh() {
    laughActive = true;
    laughTimer = millis() + 500;
  }

  void animConfused() {
    confusedActive = true;
    confusedTimer = millis() + 500;
  }

  void applyCommand(const char* cmd) {
    if (!cmd || !*cmd) return;
    if (strncmp(cmd, "M:", 2) == 0) {
      const char* v = cmd + 2;
      if (!strcmp(v, "HAPPY")) setMood(RE_HAPPY);
      else if (!strcmp(v, "ANGRY")) setMood(RE_ANGRY);
      else if (!strcmp(v, "TIRED")) setMood(RE_TIRED);
      else setMood(RE_DEFAULT);
    } else if (strncmp(cmd, "P:", 2) == 0) {
      const char* v = cmd + 2;
      if (!strcmp(v, "N")) setPosition(RE_N);
      else if (!strcmp(v, "NE")) setPosition(RE_NE);
      else if (!strcmp(v, "E")) setPosition(RE_E);
      else if (!strcmp(v, "SE")) setPosition(RE_SE);
      else if (!strcmp(v, "S")) setPosition(RE_S);
      else if (!strcmp(v, "SW")) setPosition(RE_SW);
      else if (!strcmp(v, "W")) setPosition(RE_W);
      else if (!strcmp(v, "NW")) setPosition(RE_NW);
      else setPosition(RE_CENTER);
    } else if (strncmp(cmd, "J:", 2) == 0) {
      int jx = 0, jy = 0;
      if (sscanf(cmd + 2, "%d,%d", &jx, &jy) == 2) setOffset(jx, jy);
    } else if (strncmp(cmd, "A:", 2) == 0) {
      const char* v = cmd + 2;
      if (!strcmp(v, "laugh")) animLaugh();
      else if (!strcmp(v, "confused")) animConfused();
      else blink();
    } else if (strncmp(cmd, "T:", 2) == 0) {
      const char* v = cmd + 2;
      if (!strncmp(v, "cur:", 4)) curiosity = atoi(v + 4) != 0;
      else if (!strncmp(v, "cyc:", 4)) { cyclops = atoi(v + 4) != 0; recalcDefaults(); eyeLXTgt = eyeLXDef; eyeLYTgt = eyeLYDef; }
      else if (!strncmp(v, "swt:", 4)) sweat = atoi(v + 4) != 0;
      else if (!strncmp(v, "hf:", 3)) hflicker = atoi(v + 3) != 0;
      else if (!strncmp(v, "vf:", 3)) vflicker = atoi(v + 3) != 0;
      else if (!strncmp(v, "auto:", 5)) { bool on = atoi(v + 5) != 0; autoblinker = on; idle = on; }
    } else if (strncmp(cmd, "G:", 2) == 0) {
      int w = eyeWDef, h = eyeHDef, r = radiusDef, s = spaceDef;
      if (sscanf(cmd + 2, "%d,%d,%d,%d", &w, &h, &r, &s) == 4) setGeometry(w, h, r, s);
    } else if (!strcmp(cmd, "RESET")) {
      reset();
    }
  }

  void update() {
    if (!_px) return;
    uint32_t now = millis();

    if (autoblinker && now >= blinkTimer) {
      blink();
      blinkTimer = now + 2200 + (random(0, 4) * 900);
    }
    if (idle && now >= idleTimer) {
      int maxX = getScreenConstraintX();
      int maxY = getScreenConstraintY();
      setOffset(random(-maxX, maxX + 1), random(-maxY, maxY + 1));
      idleTimer = now + 1400 + (random(0, 4) * 700);
    }

    if (!eyeLOpen && eyeLHCur <= 3) eyeLOpen = true;
    if (!eyeROpen && eyeRHCur <= 3) eyeROpen = true;

    int lHGoal = eyeLOpen ? eyeLHTgt : 2;
    int rHGoal = eyeROpen ? eyeRHTgt : 2;

    eyeLXCur = (eyeLXCur + eyeLXTgt) / 2;
    eyeLYCur = (eyeLYCur + eyeLYTgt) / 2;
    eyeRXCur = (eyeRXCur + eyeRXTgt) / 2;
    eyeRYCur = (eyeRYCur + eyeRYTgt) / 2;

    eyeLWCur = (eyeLWCur + eyeLWTgt) / 2;
    eyeLHCur = (eyeLHCur + lHGoal) / 2;
    eyeRWCur = (eyeRWCur + eyeRWTgt) / 2;
    eyeRHCur = (eyeRHCur + rHGoal) / 2;

    radLCur = (radLCur + radLTgt) / 2;
    radRCur = (radRCur + radRTgt) / 2;
    spaceCur = (spaceCur + spaceTgt) / 2;

    lidsTiredCur = (lidsTiredCur + lidsTiredTgt) / 2;
    lidsAngryCur = (lidsAngryCur + lidsAngryTgt) / 2;
    lidsHappyCur = (lidsHappyCur + lidsHappyTgt) / 2;

    int lx = eyeLXCur, ly = eyeLYCur;
    int rx = eyeRXCur, ry = eyeRYCur;

    if (hflicker) { int d = ((now / 45) & 1) ? hfAmp : -hfAmp; lx += d; rx += d; }
    if (vflicker) { int d = ((now / 45) & 1) ? vfAmp : -vfAmp; ly += d; ry += d; }

    if (laughActive) {
      if (now >= laughTimer) laughActive = false;
      else { int d = ((now / 50) & 1) ? 3 : -3; ly += d; ry += d; }
    }
    if (confusedActive) {
      if (now >= confusedTimer) confusedActive = false;
      else { int d = ((now / 55) & 1) ? 4 : -4; lx += d; rx += d; }
    }

    // Draw Left (or Cyclops center) Eye
    fillRoundRect(lx, ly, eyeLWCur, eyeLHCur, radLCur, true);
    drawEyelids(lx, ly, eyeLWCur, eyeLHCur, true);

    if (!cyclops) {
      fillRoundRect(rx, ry, eyeRWCur, eyeRHCur, radRCur, true);
      drawEyelids(rx, ry, eyeRWCur, eyeRHCur, false);
    }

    if (sweat) {
      for (int i = 0; i < 3; i++) {
        sweatY[i] += 2;
        if (sweatY[i] > 56) { sweatY[i] = 2; sweatX[i] = (i == 0) ? 4 : (i == 1 ? 64 : 118); }
        fillRoundRect(sweatX[i], sweatY[i], 3, 5, 1, true);
      }
    }
  }

  RoboMood mood = RE_DEFAULT;
  bool curiosity = false, cyclops = false, sweat = false;
  bool hflicker = false, vflicker = false;
  bool autoblinker = true, idle = true;
  int hfAmp = 2, vfAmp = 2;

private:
  PxFn _px = nullptr;
  int eyeWDef = 36, eyeHDef = 36, radiusDef = 8, spaceDef = 10;
  int eyeLXDef = 23, eyeLYDef = 14, eyeRXDef = 69, eyeRYDef = 14;
  int eyeLXCur = 23, eyeLYCur = 14, eyeLXTgt = 23, eyeLYTgt = 14;
  int eyeRXCur = 69, eyeRYCur = 14, eyeRXTgt = 69, eyeRYTgt = 14;
  int eyeLWCur = 36, eyeLHCur = 36, eyeLWTgt = 36, eyeLHTgt = 36;
  int eyeRWCur = 36, eyeRHCur = 36, eyeRWTgt = 36, eyeRHTgt = 36;
  int radLCur = 8, radLTgt = 8, radRCur = 8, radRTgt = 8;
  int spaceCur = 10, spaceTgt = 10;
  bool eyeLOpen = true, eyeROpen = true;
  int lidsTiredCur = 0, lidsTiredTgt = 0;
  int lidsAngryCur = 0, lidsAngryTgt = 0;
  int lidsHappyCur = 0, lidsHappyTgt = 0;
  bool laughActive = false, confusedActive = false;
  uint32_t blinkTimer = 0, idleTimer = 0, laughTimer = 0, confusedTimer = 0;
  int sweatX[3] = {6, 64, 118}, sweatY[3] = {2, 10, 6};

  void recalcDefaults() {
    int totalW = cyclops ? eyeWDef : (eyeWDef * 2 + spaceDef);
    eyeLXDef = (128 - totalW) / 2;
    eyeLYDef = (64 - eyeHDef) / 2;
    eyeRXDef = eyeLXDef + eyeWDef + spaceDef;
    eyeRYDef = eyeLYDef;
  }

  int getScreenConstraintX() const {
    int totalW = cyclops ? eyeWDef : (eyeWDef * 2 + spaceDef);
    return max(4, (128 - totalW) / 2 - 2);
  }
  int getScreenConstraintY() const {
    return max(4, (64 - eyeHDef) / 2 - 2);
  }

  void fillRect(int x, int y, int w, int h, bool on) {
    for (int yy = y; yy < y + h; yy++)
      for (int xx = x; xx < x + w; xx++)
        _px(xx, yy, on);
  }

  void fillRoundRect(int x, int y, int w, int h, int r, bool on) {
    if (w <= 0 || h <= 0) return;
    r = min(r, min(w / 2, h / 2));
    if (r <= 0) { fillRect(x, y, w, h, on); return; }
    fillRect(x + r, y, w - 2 * r, h, on);
    fillRect(x, y + r, r, h - 2 * r, on);
    fillRect(x + w - r, y + r, r, h - 2 * r, on);
    int r2 = r * r;
    for (int dy = 0; dy <= r; dy++) {
      for (int dx = 0; dx <= r; dx++) {
        if (dx * dx + dy * dy <= r2) {
          _px(x + r - dx, y + r - dy, on);
          _px(x + w - 1 - r + dx, y + r - dy, on);
          _px(x + r - dx, y + h - 1 - r + dy, on);
          _px(x + w - 1 - r + dx, y + h - 1 - r + dy, on);
        }
      }
    }
  }

  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, bool on) {
    if (y0 > y1) { int t=y0;y0=y1;y1=t; t=x0;x0=x1;x1=t; }
    if (y1 > y2) { int t=y1;y1=y2;y2=t; t=x1;x1=x2;x2=t; }
    if (y0 > y1) { int t=y0;y0=y1;y1=t; t=x0;x0=x1;x1=t; }
    if (y0 == y2) return;
    for (int y = y0; y <= y2; y++) {
      int xa = x0 + ((y - y0) * (x2 - x0)) / (y2 - y0);
      int xb;
      if (y < y1) xb = (y1 == y0) ? x0 : x0 + ((y - y0) * (x1 - x0)) / (y1 - y0);
      else        xb = (y2 == y1) ? x1 : x1 + ((y - y1) * (x2 - x1)) / (y2 - y1);
      if (xa > xb) { int t = xa; xa = xb; xb = t; }
      for (int x = xa; x <= xb; x++) _px(x, y, on);
    }
  }

  void drawEyelids(int x, int y, int w, int h, bool isLeft) {
    if (lidsTiredCur > 0) {
      if (isLeft) fillTriangle(x, y, x + w, y, x, y + lidsTiredCur, false);
      else        fillTriangle(x, y, x + w, y, x + w, y + lidsTiredCur, false);
    }
    if (lidsAngryCur > 0) {
      if (isLeft) fillTriangle(x, y, x + w, y, x + w, y + lidsAngryCur, false);
      else        fillTriangle(x, y, x + w, y, x, y + lidsAngryCur, false);
    }
    if (lidsHappyCur > 0) {
      fillRoundRect(x - 1, (y + h) - lidsHappyCur, w + 2, lidsHappyCur + 2, radLCur, false);
    }
  }
};
