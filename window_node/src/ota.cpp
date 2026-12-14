#include "ota.h"
#include <HTTPUpdate.h>
#include <WiFi.h>
#include "ble_link.h"
#include "secrets.h"
#include "state.h"

void doOta() {
  otaPending = false;
  if (otaUrl.isEmpty()) return; // an empty retained message clears the topic, it isn't an update
  stopFlag = true;
  delay(500);
  fault = "ota_running";
  notifyStatus();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (uint32_t t = millis(); WiFi.status() != WL_CONNECTED && millis() - t < 30000;) delay(250); // BLE shares the radio
  WiFiClient client;
  if (WiFi.status() != WL_CONNECTED) {
    fault = "ota_no_wifi";
  } else if (httpUpdate.update(client, otaUrl) != HTTP_UPDATE_OK) {
    fault = "ota_failed";
  }
  notifyStatus();
  WiFi.mode(WIFI_OFF);
}
