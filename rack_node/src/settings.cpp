#include "settings.h"
#include <Arduino.h>
#include "config.h"
#include "sleep_logic.h"
#include "state.h"

// call while holding the lock; a command from HA ends any manual override and resends the full AC state
static void takeControl() {
  st.manualUntil = millis();
  st.acNudge = true;
}

static void handleSetTarget(const char *msg) { // "24.5"
  float v = atof(msg);
  if (v < 18 || v > 30) return;
  LOCK();
  st.baseTarget = v;
  takeControl();
  UNLOCK();
  prefs.putFloat("target", v);
}

static void handleSetAlarm(const char *msg) { // "HH:MM"
  int hh, mm;
  if (sscanf(msg, "%d:%d", &hh, &mm) != 2 || hh < 0 || hh > 23 || mm < 0 || mm > 59) return;
  LOCK();
  st.alarmMin = hh * 60 + mm;
  restartWake();
  UNLOCK();
  prefs.putInt("alarm", hh * 60 + mm);
}

static void handleSetMode(const char *msg) { // one of MODE_NAMES
  for (uint8_t m = 0; m < MODE_COUNT; m++) {
    if (strcmp(msg, MODE_NAMES[m]) != 0) continue;
    LOCK();
    st.mode = m;
    takeControl();
    UNLOCK();
    prefs.putUChar("mode", m);
  }
}

static void handleSetSwing(const char *msg) { // one of SWING_NAMES
  for (uint8_t sw = 0; sw < SWING_COUNT; sw++) {
    if (strcmp(msg, SWING_NAMES[sw]) != 0) continue;
    LOCK();
    st.swing = sw;
    takeControl();
    UNLOCK();
    prefs.putUChar("swing", sw);
  }
}

static void handleSetSmartWake(const char *msg) { // "ON" / "OFF"
  bool on = strcmp(msg, "ON") == 0;
  if (!on && strcmp(msg, "OFF") != 0) return;
  LOCK();
  st.smartWake = on;
  UNLOCK();
  prefs.putBool("wakeOn", on);
}

static void handleSetWakeWindow(const char *msg) { // minutes
  int v = atoi(msg);
  if (v < 10 || v > 90) return;
  LOCK();
  st.wakeWindowMin = v;
  UNLOCK();
  prefs.putInt("wakeWin", v);
}

static void handleSetWakeTemp(const char *msg) { // "28.0"
  float v = atof(msg);
  if (v < 18 || v > 30) return;
  LOCK();
  st.wakeTempC = v;
  UNLOCK();
  prefs.putFloat("wakeT", v);
}

static void handleSetAfterWake(const char *msg) { // one of AFTER_WAKE_NAMES
  for (uint8_t a = 0; a < AFTER_COUNT; a++) {
    if (strcmp(msg, AFTER_WAKE_NAMES[a]) != 0) continue;
    LOCK();
    st.afterWake = a;
    UNLOCK();
    prefs.putUChar("afterW", a);
  }
}

static void handleSetBlowerManual(const char *msg) { // "ON" / "OFF"
  bool on = strcmp(msg, "ON") == 0;
  if (!on && strcmp(msg, "OFF") != 0) return;
  LOCK();
  if (on && !st.blowerManual) st.blowerManualSince = millis();
  st.blowerManual = on;
  UNLOCK();
}

static void handleSetBlowerDuty(const char *msg) { // % while manual; above the max the blower stalls
  float v = atof(msg);
  if (v < 0 || v > BLOWER_MAX_DUTY) return;
  LOCK();
  st.blowerManualDuty = v;
  UNLOCK();
}

static void handleSetBlowerHz(const char *msg) {
  int v = atoi(msg);
  if (v < BLOWER_MIN_HZ || v > BLOWER_MAX_HZ) return;
  LOCK();
  st.blowerHz = v;
  UNLOCK();
  prefs.putUShort("blowHz", v);
}

static void handleSetBlowerTimeout(const char *msg) { // minutes, 0 = manual never times out
  int v = atoi(msg);
  if (v < 0 || v > 120) return;
  LOCK();
  st.blowerTimeoutMin = v;
  UNLOCK();
  prefs.putUShort("blowTo", v);
}

static void handleWake(const char *msg) { // "DISMISS"
  if (strcmp(msg, "DISMISS") != 0) return;
  LOCK();
  dismissWake();
  UNLOCK();
}

struct Setting {
  const char *key;
  void (*apply)(const char *value);
};

// keys are the MQTT topic suffix after rack/set/; the web API uses the same ones
static const Setting SETTINGS[] = {
    {"target", handleSetTarget},
    {"alarm", handleSetAlarm},
    {"mode", handleSetMode},
    {"swing", handleSetSwing},
    {"smartwake", handleSetSmartWake},
    {"wakewin", handleSetWakeWindow},
    {"waketemp", handleSetWakeTemp},
    {"afterwake", handleSetAfterWake},
    {"wake", handleWake},
    {"blowman", handleSetBlowerManual},
    {"blowduty", handleSetBlowerDuty},
    {"blowhz", handleSetBlowerHz},
    {"blowto", handleSetBlowerTimeout},
};

bool applySetting(const char *key, const char *value) {
  for (const Setting &s : SETTINGS) {
    if (strcmp(key, s.key) == 0) {
      s.apply(value);
      return true;
    }
  }
  return false;
}
