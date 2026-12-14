#include "climate.h"
#include <Adafruit_SHT31.h>
#include <Wire.h>
#include <esp_task_wdt.h>
#include "ac.h"
#include "blower.h"
#include "config.h"
#include "controllers.h"
#include "sleep_logic.h"
#include "state.h"

static Adafruit_SHT31 sht;

void climateSetup() {
  Wire.begin(PIN_SDA, PIN_SCL);
  sht.begin(0x44);
  sht.heater(false);
}

static void readRoomSensor() {
  float t = sht.readTemperature();
  float h = sht.readHumidity();
  if (isnan(t)) return;
  LOCK();
  st.roomT = t;
  st.roomHu = h;
  UNLOCK();
}

// returns cooling demand 0..100 %
static float updateClimateControl() {
  static PID pid(KP, KI, KD, 0, 100);
  struct tm now;
  bool haveTime = getLocalTime(&now, 10);
  LOCK();
  st.target = st.baseTarget + st.restOffset + wakeRampC(now, haveTime);
  float demand = 0;
  if (st.mode == MODE_COOL && !isnan(st.roomT)) {
    float feedForward = isnan(st.outT) ? 0 : KFF * max(0.0f, st.outT - FF_BASE_C);
    // Rain drive
    if (strstr(st.weather, "Hujan")) feedForward = 0;
    demand = pid.update(st.roomT - st.target, feedForward, 1.0);
  } else {
    pid.reset();
  }
  st.demand = demand;
  UNLOCK();
  return demand;
}

static void checkCooling(float demand) {
  static uint32_t since = 0;
  static float startT = NAN;
  uint32_t now = millis();
  LOCK();
  bool watch = st.mode == MODE_COOL && st.acOn && !manualOverride(now) && demand >= COOL_CHECK_DEMAND && !isnan(st.roomT);
  if (!watch) {
    since = 0;
  } else if (!since) {
    since = now;
    startT = st.roomT;
  } else if (now - since > COOL_CHECK_MS) {
    if (st.roomT - startT >= COOL_CHECK_RISE_C) {
      st.acNudge = true;
      st.acResends++;
    }
    since = now;
    startT = st.roomT;
  }
  UNLOCK();
}

static void applyCooling(float demand) {
  if (USE_AC) {
    irCheckRemote();
    updateAirConditioner(demand);
  }
  if (USE_BLOWER) blowerSet(demand);
}

void climateTask(void *) {
  esp_task_wdt_add(NULL);
  while (true) {
    esp_task_wdt_reset();
    readRoomSensor();
    float demand = updateClimateControl();
    if (USE_AC) checkCooling(demand);
    applyCooling(demand);
    checkSmartWake();
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
