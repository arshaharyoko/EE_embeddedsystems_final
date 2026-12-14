#pragma once
#include <Arduino.h>
#include <Preferences.h>

// HA climate modes; only cool runs the PID, the others hand the AC the target as is
enum ClimateMode : uint8_t { MODE_OFF, MODE_COOL, MODE_DRY, MODE_FAN, MODE_AUTO, MODE_COUNT };
constexpr const char *MODE_NAMES[] = {"off", "cool", "dry", "fan_only", "auto"};

enum WakeState : uint8_t { WAKE_IDLE, WAKE_RAMPING, WAKE_AWAKE };
constexpr const char *WAKE_NAMES[] = {"idle", "ramping", "awake"};

// what the AC does once the room reaches the wake temperature
enum AfterWake : uint8_t { AFTER_HOLD, AFTER_OFF, AFTER_COUNT };
constexpr const char *AFTER_WAKE_NAMES[] = {"hold", "turn off"};

// HA swing modes; smart lets the rack aim the louver, the rest are fixed positions
enum SwingMode : uint8_t { SWING_SMART, SWING_AUTO, SWING_HIGHEST, SWING_HIGH, SWING_MIDDLE, SWING_LOW, SWING_LOWEST, SWING_COUNT };
constexpr const char *SWING_NAMES[] = {"smart", "auto", "highest", "high", "middle", "low", "lowest"};

struct SharedState {
  float roomT = NAN, roomHu = NAN, outT = NAN;
  float wakeTempC = 27.0;
  float baseTarget = 25.0, target = 25.0, restOffset = 0, restAvg = NAN, demand = 0, activity = 0;
  bool blowerManual = false; // demo: HA sets the blower duty directly instead of the PID
  float blowerManualDuty = 30, blowerDuty = 0;
  uint16_t blowerHz = 50, blowerTimeoutMin = 10; // manual hands back to the PID after this; 0 = never
  uint32_t blowerManualSince = 0;
  int acSet = 0, alarmMin = 6 * 60 + 30, wakeWindowMin = 30;
  uint8_t mode = MODE_COOL, acMode = MODE_COOL, swing = SWING_SMART, acSwing = SWING_AUTO;
  uint8_t wakeState = WAKE_IDLE, afterWake = AFTER_HOLD;
  bool wakeAcOff = false; // this wake cycle already switched the AC off
  bool smartWake = true, acOn = false, acNudge = false, windowLinked = false; // acNudge: resend the AC state now
  char sleep[12] = "unknown", weather[32] = "", bmkgStatus[96] = "not fetched";
  char windowJson[200] = ""; // latest window node status; netTask publishes it, newest wins
  bool windowDirty = false;
  uint32_t wakeAt = 0, wakeDoneAt = 0, manualUntil = 0, acResends = 0; // unix times of the last wake and dismiss
};
extern SharedState st;

// For mutex
extern SemaphoreHandle_t stateLock;
#define LOCK() xSemaphoreTake(stateLock, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(stateLock)

// the MQTT and BLE clients each belong to one task; other tasks reach them through queues
struct MqttMsg {
  char topic[48];
  char payload[768];
  bool retain;
};
struct BleMsg {
  char text[160];
};
extern QueueHandle_t mqttQueue, bleQueue;

extern Preferences prefs;

void stateSetup();
void publish(const char *topic, const char *payload, bool retain = false);
void sendToWindow(const char *text);

// call these only while holding the lock
inline bool manualOverride(uint32_t now) {
  return (int32_t)(st.manualUntil - now) > 0;
}
