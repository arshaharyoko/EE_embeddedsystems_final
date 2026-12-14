#pragma once
#include <Arduino.h>
#include <Preferences.h>

// position: 0 = closed, 100 = open
// CMD_JOG target: -1 left, +1 right; CMD_SET_CLOSED / CMD_SET_OPEN teach the current spot
enum CmdType : uint8_t { CMD_POS, CMD_HOME, CMD_CAL, CMD_JOG, CMD_SET_CLOSED, CMD_SET_OPEN };
struct Cmd {
  CmdType type;
  int target;
};
extern QueueHandle_t cmdQueue;

extern volatile float pos, stallAmps, runAmps, amps, volts; // runAmps: learned running current, 0 = unknown
extern volatile float woundMs; // pull cord: winding time currently on the shaft; closing never goes below 0
extern volatile float closeRatio; // pull cord: full close time / full open time, taught
extern volatile bool taught; // pull cord: open point taught (or found by the open switch)
extern volatile uint32_t travelMs;
extern volatile bool stopFlag, otaPending;
extern String otaUrl;
extern const char *volatile motorState, *volatile fault;

extern Preferences prefs;
