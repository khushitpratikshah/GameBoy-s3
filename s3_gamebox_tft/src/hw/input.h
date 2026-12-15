#pragma once
#include <stdint.h>
#include "../core/types.h"

struct P2ControllerState {
  bool     active     = false;
  int8_t   dx         = 0;
  int8_t   dy         = 0;
  bool     btnA       = false;
  bool     btnB       = false;
  bool     prevA      = false;
  bool     prevB      = false;
  bool     edgeA      = false;
  bool     edgeB      = false;
  uint32_t lastSeenMs = 0;
};

class Input {
public:
  void begin();
  // Polls hardware pins & latches edges so zero taps are lost between frames.
  void sampleHardware(const JoyCalib& cal, uint32_t nowMs);
  // Consumes current latched frame edges cleanly once per logic tick.
  void beginFrame(uint32_t nowMs);

  // Calibrated analog [-1.0f .. +1.0f] and discrete directions [-1, 0, +1]
  float  axisX() const { return normX; }
  float  axisY() const { return normY; }
  int8_t joyX()  const { return jx; }
  int8_t joyY()  const { return jy; }

  // Frame-latched directional edges & repeat
  int8_t dirPressedX() const { return edgeDirX; }
  int8_t dirPressedY() const { return edgeDirY; }
  bool   repX(int8_t dir) const { return repXVal == dir; }
  bool   repY(int8_t dir) const { return repYVal == dir; }

  // Held & frame-latched edge button accessors
  bool downA()    const { return curA; }
  bool downB()    const { return curB; }
  bool downSW()   const { return curSW; }
  bool pressedA() const { return edgeA; }
  bool pressedB() const { return edgeB; }
  bool pressedSW()const { return edgeSW; }

  void clearAllEdges();

  // Raw ADC diagnostics for Calibration & Hardware Test screens
  uint16_t rawAdcX()     const { return rawX; }
  uint16_t rawAdcY()     const { return rawY; }
  uint16_t adcSpreadX()  const { return spreadX; }
  uint16_t adcSpreadY()  const { return spreadY; }
  bool     stickSuspect()const { return suspectFloat; }

  uint32_t lastActivityMs() const { return lastActMs; }
  void     touchActivity(uint32_t nowMs) { lastActMs = nowMs; }

  // Remote 2-Player Phone Controller over Wi-Fi AP
  P2ControllerState p2;
  void updateP2(int8_t dx, int8_t dy, bool a, bool b, uint32_t nowMs);
  void expireP2(uint32_t nowMs);

  // USB Serial Monitor virtual controls (for bench testing without soldered buttons)
  void injectSerialChar(char c, uint32_t nowMs);
  bool serialHelpRequested();
  bool serialDumpRequested();

private:
  uint16_t readStableAdc(int pin, uint16_t& outSpread, uint16_t prevVal);
  void pollSerial(uint32_t nowMs);

  uint16_t rawX = 2048, rawY = 2048;
  uint16_t prevStableRawX = 2048, prevStableRawY = 2048;
  uint16_t spreadX = 0, spreadY = 0;
  uint8_t  floatStrikes = 0;
  bool     suspectFloat = false;
  bool     seenMidX = false, seenMidY = false;
  bool     stickMuted = false;

  float  normX = 0.0f, normY = 0.0f;
  int8_t jx = 0, jy = 0, prevJx = 0, prevJy = 0;
  int8_t lastHeldX = 0, lastHeldY = 0;
  int8_t edgeDirX = 0, edgeDirY = 0;
  int8_t latEdgeX = 0, latEdgeY = 0;

  // Repeat state
  uint32_t repXStartMs = 0, repXLastMs = 0;
  uint32_t repYStartMs = 0, repYLastMs = 0;
  int8_t   repXVal = 0, repYVal = 0;

  // Debounced button states & interrupt-safe/frame-latched edges
  bool curA = false, curB = false, curSW = false;
  uint32_t debAMs = 0, debBMs = 0, debSWMs = 0;
  bool latA = false, latB = false, latSW = false;
  bool edgeA = false, edgeB = false, edgeSW = false;

  // Virtual Serial Monitor hold timers
  uint32_t serAUtilMs = 0, serBUntilMs = 0, serSWUntilMs = 0;
  uint32_t serDirUntilMs = 0;
  int8_t   serDirX = 0, serDirY = 0;
  bool     serHelpFlag = false;
  bool     serDumpFlag = false;

  uint32_t lastActMs = 0;
};
