#include "state.h"
#include "config.h"

QueueHandle_t cmdQueue;

volatile float pos = 0, stallAmps = DEFAULT_STALL_A, runAmps = 0, amps = 0, volts = 0;
volatile float woundMs = 0;
volatile float closeRatio = CLOSE_TIME_RATIO;
volatile bool taught = false;
volatile uint32_t travelMs = DEFAULT_TRAVEL_MS;
volatile bool stopFlag = false, otaPending = false;
String otaUrl;
const char *volatile motorState = "idle", *volatile fault = "none";

Preferences prefs;
