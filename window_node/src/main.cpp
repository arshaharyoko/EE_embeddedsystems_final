// =====================================================================================
// Window node: curtain motor (ESP32-WROOM-32 DevKit)
// =====================================================================================
// Links: rack node -BLE-> window node; a phone can connect to the same BLE service
//
// Files:
// - config.h / secrets.h: pins, relay polarity, motor limits, Wi-Fi for OTA
// - state: command queue, position and motor status, NVS handle
// - hardware: relays, PWM, voltage and current sensing
// - motor: moves, stall detection, calibration, motorTask
// - ble_link: BLE server, command parsing, status notifications
// - ota: Wi-Fi OTA on request
// =====================================================================================
#include <Arduino.h>
#include <esp_task_wdt.h>
#include "ble_link.h"
#include "config.h"
#include "hardware.h"
#include "motor.h"
#include "ota.h"
#include "state.h"

void loadSettings() {
  prefs.begin("window");
  pos = prefs.getFloat("pos", 0);
  travelMs = prefs.getUInt("travel", DEFAULT_TRAVEL_MS);
  stallAmps = prefs.getFloat("stallA", DEFAULT_STALL_A);
  runAmps = prefs.getFloat("runA", 0);
  woundMs = prefs.getFloat("wound", 0);
  closeRatio = prefs.getFloat("closeR", CLOSE_TIME_RATIO);
  taught = prefs.getBool("taught", prefs.isKey("travel")); // older firmware saved travel only when taught
}

void initWatchdog() {
  esp_task_wdt_config_t cfg = {.timeout_ms = 10000, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&cfg) != ESP_OK) esp_task_wdt_init(&cfg);
}

void setup() {
  hardwareSetup();
  loadSettings();
  initWatchdog();
  cmdQueue = xQueueCreate(4, sizeof(Cmd));
  bleInit();
  xTaskCreatePinnedToCore(motorTask, "motor", 4096, nullptr, 3, nullptr, 1);
}

void loop() {
  if (otaPending) doOta();
  static uint32_t last = 0;
  if (!strcmp(motorState, "idle") && millis() - last > NOTIFY_IDLE_MS) {
    readVolts();
    notifyStatus();
    last = millis();
  }
  delay(20);
}
