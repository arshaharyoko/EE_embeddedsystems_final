#include "sleep_logic.h"
#include <ArduinoJson.h>
#include "config.h"
#include "controllers.h"
#include "state.h"

static SetpointTuner tuner(TUNE_WINDOW_EPOCHS, TUNE_CALM_PCT, TUNE_STEP_C, TUNE_MAX_C);

// {"state":"still|light|restless|absent","activity":..}
void onCameraEpoch(const char *json) {
  JsonDocument doc;
  if (deserializeJson(doc, json)) return;
  const char *state = doc["state"] | "unknown";
  float activity = doc["activity"] | 0.0f;
  LOCK();
  strlcpy(st.sleep, state, sizeof(st.sleep));
  st.activity = activity;
  bool measured = !strcmp(state, "still") || !strcmp(state, "light") || !strcmp(state, "restless"); // not absent, cam_error..
  if (measured && tuner.addEpoch(activity)) st.restOffset = tuner.offset;
  st.restAvg = tuner.lastAvg;
  UNLOCK();
}

// the helpers below: call while holding the lock
static int wakeWindowSec() {
  bool overcast = st.weather[0] && strncmp(st.weather, "Cerah", 5) != 0;
  return (st.wakeWindowMin + (overcast ? WAKE_OVERCAST_MIN : 0)) * 60;
}

static int secondsToAlarm(const struct tm &t) { // 0..86399, wraps past midnight
  int nowSec = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
  return (st.alarmMin * 60 - nowSec + 86400) % 86400;
}

static void setWakeState(uint8_t s) {
  if (s == WAKE_RAMPING) st.wakeAcOff = false;
  st.wakeState = s;
  prefs.putUChar("wakeSt", s); // a reboot mid-wake keeps the warm setpoint
}

// offset from the sleep setpoint: 0 at the window start, the full step to the wake temperature at the alarm
float wakeRampC(const struct tm &now, bool haveTime) {
  float fullStep = st.wakeTempC - (st.baseTarget + st.restOffset);
  if (st.wakeState == WAKE_AWAKE) return fullStep;
  if (st.wakeState != WAKE_RAMPING || !haveTime) return 0;
  float left = (float)secondsToAlarm(now) / wakeWindowSec();
  return fullStep * constrain(1.0f - left, 0.0f, 1.0f);
}

void restartWake() {
  if (st.wakeState == WAKE_RAMPING) setWakeState(WAKE_IDLE);
  st.wakeDoneAt = 0;
}

void dismissWake() {
  setWakeState(WAKE_IDLE);
  st.wakeDoneAt = time(nullptr);
  prefs.putULong("wakeDone", st.wakeDoneAt);
}

// "turn off" option: once the room reaches the wake temperature, climate goes to off (once per wake cycle)
static void checkWakeAcOff() {
  if (st.wakeState == WAKE_IDLE || st.afterWake != AFTER_OFF || st.wakeAcOff || isnan(st.roomT)) return;
  bool warming = st.wakeTempC >= st.baseTarget + st.restOffset;
  bool reached = warming ? st.roomT >= st.wakeTempC : st.roomT <= st.wakeTempC;
  if (!reached) return;
  st.wakeAcOff = true;
  st.mode = MODE_OFF;
  prefs.putUChar("mode", MODE_OFF);
}

// idle -> ramping when the window opens -> awake at the alarm (early on light sleep) -> held until dismissed
void checkSmartWake() {
  struct tm t;
  if (!getLocalTime(&t, 10)) return;
  time_t now = time(nullptr);
  bool rearmed = now - (time_t)st.wakeDoneAt > WAKE_REARM_H * 3600;
  bool openCurtain = false, early = false;
  LOCK();
  if (!st.smartWake) {
    if (st.wakeState != WAKE_IDLE) setWakeState(WAKE_IDLE);
    UNLOCK();
    return;
  }
  int toAlarm = secondsToAlarm(t);
  bool inWindow = toAlarm > 0 && toAlarm <= wakeWindowSec();
  bool lightSleep = strcmp(st.sleep, "light") == 0 || strcmp(st.sleep, "restless") == 0;
  bool staleWake = st.wakeState == WAKE_AWAKE && now - (time_t)st.wakeAt > WAKE_REARM_H * 3600; // never dismissed
  bool startCycle = (st.wakeState == WAKE_IDLE && rearmed) || staleWake;
  if (startCycle && (inWindow || toAlarm == 0)) setWakeState(WAKE_RAMPING);
  if (st.wakeState == WAKE_RAMPING && (lightSleep || !inWindow)) { // light sleep, or the alarm time has come
    setWakeState(WAKE_AWAKE);
    st.wakeAt = now;
    prefs.putULong("wakeAt", st.wakeAt);
    openCurtain = true;
    early = inWindow;
  }
  checkWakeAcOff();
  UNLOCK();
  if (openCurtain) {
    sendToWindow("OPEN");
    publish("sleep/wake", early ? "light_sleep" : "alarm");
  }
}
