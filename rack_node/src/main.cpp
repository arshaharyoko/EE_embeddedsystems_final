// =====================================================================================
// Rack / master node (ESP32-S3-DevKitC-1 N16R8)
// =====================================================================================
// Links: camera -MQTT-> rack -BLE-> window node, rack -IR-> AC, BMKG -HTTPS-> rack, rack <-MQTT-> Home Assistant
//
// Files:
// - config.h / secrets.h: pins, tuning constants, Wi-Fi and MQTT credentials
// - state: shared state, mutex, MQTT and BLE queues, NVS handle
// - controllers.h: PID (anti-windup), SetpointTuner (moves the target toward lower restlessness)
// - ac: IR to the AC (mode, setpoint, smart swing), remote learning and manual override
// - blower: demo blower PWM
// - sleep_logic: camera epochs, smart wake
// - climate: SHT31, PID with BMKG feed-forward and rain drive, climateTask
// - window_link: BLE central to the window node, bleTask
// - weather: BMKG fetch
// - net: MQTT topics, rack/state, window/state relay, OTA, netTask, weatherTask
// - ha: Home Assistant discovery
// - settings: rack/set/* commands, shared by MQTT and HTTP
// - web: the Nyenyak app from FFat and its JSON API
// =====================================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include "ac.h"
#include "blower.h"
#include "climate.h"
#include "config.h"
#include "net.h"
#include "secrets.h"
#include "state.h"
#include "web.h"
#include "window_link.h"

void loadSettings() {
  prefs.begin("rack");
  st.baseTarget = prefs.getFloat("target", 25.0);
  st.mode = min(prefs.getUChar("mode", MODE_COOL), (uint8_t)(MODE_COUNT - 1));
  st.swing = min(prefs.getUChar("swing", SWING_SMART), (uint8_t)(SWING_COUNT - 1));
  st.alarmMin = prefs.getInt("alarm", 6 * 60 + 30);
  st.smartWake = prefs.getBool("wakeOn", true);
  st.wakeWindowMin = prefs.getInt("wakeWin", WAKE_WINDOW_MIN);
  st.wakeTempC = prefs.getFloat("wakeT", WAKE_TEMP_C);
  st.afterWake = min(prefs.getUChar("afterW", AFTER_HOLD), (uint8_t)(AFTER_COUNT - 1));
  st.blowerHz = prefs.getUShort("blowHz", BLOWER_HZ);
  st.blowerTimeoutMin = prefs.getUShort("blowTo", 10);
  st.wakeState = min(prefs.getUChar("wakeSt", WAKE_IDLE), (uint8_t)WAKE_AWAKE);
  st.wakeDoneAt = prefs.getULong("wakeDone", 0);
  st.wakeAt = prefs.getULong("wakeAt", 0);
}

void initWatchdog() {
  esp_task_wdt_config_t cfg = {.timeout_ms = 10000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) esp_task_wdt_init(&cfg);
}

void setup() {
  stateSetup();
  loadSettings();
  climateSetup();
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  webSetup();
  configTzTime("WIB-7", "pool.ntp.org");
  if (USE_AC) irSetup();
  if (USE_BLOWER) blowerSetup();
  initWatchdog();
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore(bleTask, "ble", 8192, nullptr, 2, nullptr, 0);
  xTaskCreatePinnedToCore(weatherTask, "weather", 10240, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(climateTask, "climate", 6144, nullptr, 3, nullptr, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
