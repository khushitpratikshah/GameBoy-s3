#include "input.h"
#include "pins.h"
#include <Arduino.h>
#include <stdlib.h>

void Input::begin() {
  pinMode(hw::PIN_JOY_SW, INPUT_PULLUP);
  pinMode(hw::PIN_BTN_A,  INPUT_PULLUP);
  pinMode(hw::PIN_BTN_B,  INPUT_PULLUP);
#ifndef HOST_TFT_EMU
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
#endif
  rawX = prevStableRawX = 2048;
  rawY = prevStableRawY = 2048;
  seenMidX = seenMidY = false;
  stickMuted = false;
  lastActMs = millis();
}

uint16_t Input::readStableAdc(int pin, uint16_t& outSpread, uint16_t prevVal) {
  int r[4];
  r[0] = analogRead(pin);
  r[1] = analogRead(pin);
  r[2] = analogRead(pin);
  r[3] = analogRead(pin);
  int mn = r[0], mx = r[0], sum = 0;
  for (int i = 0; i < 4; i++) {
    if (r[i] < mn) mn = r[i];
    if (r[i] > mx) mx = r[i];
    sum += r[i];
  }
  outSpread = (uint16_t)(mx - mn);
  // Drop min and max -> average middle 2 samples
  uint16_t med = (uint16_t)((sum - mn - mx) / 2);
  // Floating pin guard: unplugged analog wires exhibit huge inter-sample noise
  // (>260 counts within microseconds). Ignore wild erratic samples to prevent phantom motion.
  if (outSpread > 260) {
    return prevVal;
  }
  return med;
}

static float normalizeAxis(uint16_t raw, uint16_t mn, uint16_t ctr, uint16_t mx, uint16_t dz) {
  int32_t d = (int32_t)raw - (int32_t)ctr;
  if ((uint32_t)abs(d) <= dz) return 0.0f;
  int32_t span = (d > 0) ? ((int32_t)mx - (int32_t)ctr - (int32_t)dz)
                         : ((int32_t)ctr - (int32_t)mn - (int32_t)dz);
  if (span < 120) span = 120;
  float s = (float)(abs(d) - (int32_t)dz) / (float)span;
  if (s > 1.0f) s = 1.0f;
  return (d > 0) ? s : -s;
}

void Input::injectSerialChar(char c, uint32_t nowMs) {
  switch (c) {
    case 'w': case 'W': serDirX = 0;  serDirY = -1; serDirUntilMs = nowMs + 180; lastActMs = nowMs; break;
    case 's': case 'S': serDirX = 0;  serDirY =  1; serDirUntilMs = nowMs + 180; lastActMs = nowMs; break;
    case 'a': case 'A': serDirX = -1; serDirY =  0; serDirUntilMs = nowMs + 180; lastActMs = nowMs; break;
    case 'd': case 'D': serDirX =  1; serDirY =  0; serDirUntilMs = nowMs + 180; lastActMs = nowMs; break;
    case 'j': case 'J': case '1': case ' ':
      serAUtilMs = nowMs + 140; lastActMs = nowMs; break;
    case 'k': case 'K': case 'b': case 'B': case '2':
      serBUntilMs = nowMs + 140; lastActMs = nowMs; break;
    case 'p': case 'P': case 'm': case 'M': case '3':
      serSWUntilMs = nowMs + 140; lastActMs = nowMs; break;
    case 'x': case 'X': case '0':
      serAUtilMs = nowMs + 850; serBUntilMs = nowMs + 850; lastActMs = nowMs; break;
    case 'u': case 'U':
      stickMuted = !stickMuted; serHelpFlag = true; break;
    case '~':
      serDumpFlag = true; break;
    case '?': case 'h': case 'H':
      serHelpFlag = true; break;
    default: break;
  }
}

bool Input::serialHelpRequested() {
  bool f = serHelpFlag;
  serHelpFlag = false;
  return f;
}

bool Input::serialDumpRequested() {
  bool f = serDumpFlag;
  serDumpFlag = false;
  return f;
}

void Input::pollSerial(uint32_t nowMs) {
#ifndef HOST_TFT_EMU
  while (Serial.available() > 0) {
    int ch = Serial.read();
    if (ch >= 0) injectSerialChar((char)ch, nowMs);
  }
#else
  (void)nowMs;
#endif
}

void Input::sampleHardware(const JoyCalib& cal, uint32_t nowMs) {
  pollSerial(nowMs);
  // Leading-edge debounce + 18ms bounce lockout: zero input lag & never drops quick taps
  bool rA  = (digitalRead(hw::PIN_BTN_A)  == LOW) || (nowMs < serAUtilMs);
  bool rB  = (digitalRead(hw::PIN_BTN_B)  == LOW) || (nowMs < serBUntilMs);
  bool rSW = (digitalRead(hw::PIN_JOY_SW) == LOW) || (nowMs < serSWUntilMs);

  auto stepBtn = [&](bool raw, bool& stable, uint32_t& tMs, bool& latched) {
    if (raw != stable && (nowMs - tMs) >= 18) {
      stable = raw;
      tMs = nowMs;
      if (stable) {
        latched = true;
        lastActMs = nowMs;
      }
    }
  };
  stepBtn(rA,  curA,  debAMs,  latA);
  stepBtn(rB,  curB,  debBMs,  latB);
  stepBtn(rSW, curSW, debSWMs, latSW);

  // Sample ADC with floating-pin + boot-rail guard
  uint16_t sx = readStableAdc(hw::PIN_JOY_X, spreadX, prevStableRawX);
  uint16_t sy = readStableAdc(hw::PIN_JOY_Y, spreadY, prevStableRawY);

  if (spreadX <= 220 && sx >= 1450 && sx <= 2650) seenMidX = true;
  if (spreadY <= 220 && sy >= 1450 && sy <= 2650) seenMidY = true;

  if (spreadX > 220 || spreadY > 220 || !seenMidX || !seenMidY) {
    if (floatStrikes < 20) floatStrikes++;
  } else {
    if (floatStrikes > 0) floatStrikes--;
    prevStableRawX = sx;
    prevStableRawY = sy;
  }
  suspectFloat = (floatStrikes >= 4) || !seenMidX || !seenMidY;

  rawX = sx;
  rawY = sy;

  float fx = normalizeAxis(sx, cal.minX, cal.centerX, cal.maxX, cal.deadzone);
  float fy = normalizeAxis(sy, cal.minY, cal.centerY, cal.maxY, cal.deadzone);

  if (cal.swapXY) {
    float tmp = fx;
    fx = fy;
    fy = tmp;
  }
  if (cal.invertX) fx = -fx;
  if (cal.invertY) fy = -fy;

  if (suspectFloat || stickMuted) {
    fx = 0.0f;
    fy = 0.0f;
  }
  if (nowMs < serDirUntilMs) {
    fx = (float)serDirX;
    fy = (float)serDirY;
  }

  normX = fx;
  normY = fy;

  int8_t njx = (fx > 0.28f) ? 1 : ((fx < -0.28f) ? -1 : 0);
  int8_t njy = (fy > 0.28f) ? 1 : ((fy < -0.28f) ? -1 : 0);

  if (njx != 0 && prevJx == 0) latEdgeX = njx;
  if (njy != 0 && prevJy == 0) latEdgeY = njy;
  if (njx != 0 || njy != 0) lastActMs = nowMs;

  prevJx = jx = njx;
  prevJy = jy = njy;
}

void Input::beginFrame(uint32_t nowMs) {
  edgeA  = latA;  latA  = false;
  edgeB  = latB;  latB  = false;
  edgeSW = latSW; latSW = false;

  edgeDirX = latEdgeX; latEdgeX = 0;
  edgeDirY = latEdgeY; latEdgeY = 0;

  auto stepRep = [&](int8_t dir, int8_t& outRep, uint32_t& tStart, uint32_t& tLast) {
    outRep = 0;
    if (dir == 0) {
      tStart = 0;
      return;
    }
    if (tStart == 0 || ((dir > 0) != (tLast > 0))) {
      outRep = dir;
      tStart = nowMs;
      tLast = nowMs;
      return;
    }
    if ((nowMs - tStart) >= 240 && (nowMs - tLast) >= 85) {
      outRep = dir;
      tLast = nowMs;
    }
  };
  // Track repeat direction sign using edge or steady hold
  if (jx != lastHeldX) { repXStartMs = 0; lastHeldX = jx; }
  if (jy != lastHeldY) { repYStartMs = 0; lastHeldY = jy; }
  stepRep(jx, repXVal, repXStartMs, repXLastMs);
  stepRep(jy, repYVal, repYStartMs, repYLastMs);

  expireP2(nowMs);
}

void Input::clearAllEdges() {
  latA = latB = latSW = false;
  edgeA = edgeB = edgeSW = false;
  latEdgeX = latEdgeY = 0;
  edgeDirX = edgeDirY = 0;
  repXVal = repYVal = 0;
  p2.edgeA = p2.edgeB = false;
}

void Input::updateP2(int8_t dx, int8_t dy, bool a, bool b, uint32_t nowMs) {
  p2.active = true;
  p2.dx = (dx > 0) ? 1 : ((dx < 0) ? -1 : 0);
  p2.dy = (dy > 0) ? 1 : ((dy < 0) ? -1 : 0);
  if (a && !p2.prevA) p2.edgeA = true;
  if (b && !p2.prevB) p2.edgeB = true;
  p2.btnA = p2.prevA = a;
  p2.btnB = p2.prevB = b;
  p2.lastSeenMs = nowMs;
  lastActMs = nowMs;
}

void Input::expireP2(uint32_t nowMs) {
  if (p2.active && (nowMs - p2.lastSeenMs) > 1500) {
    p2.active = false;
    p2.dx = p2.dy = 0;
    p2.btnA = p2.btnB = p2.prevA = p2.prevB = false;
  }
}
