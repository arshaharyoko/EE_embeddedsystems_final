#include "net.h"
#include <HTTPUpdate.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include "config.h"
#include "secrets.h"

static WiFiClient mqttSocket;
static PubSubClient mqtt(mqttSocket);
static String otaUrl;
static bool otaPending = false;
static uint32_t connects = 0;
static SemaphoreHandle_t mqttLock; // PubSubClient isn't thread-safe: the net task and publish() share it

static const char *resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power_on";
    case ESP_RST_BROWNOUT: return "brownout"; // supply sagged: check the MP1584 and its cable
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_TASK_WDT:
    case ESP_RST_INT_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_SW: return "restart";
    default: return "other";
  }
}

// retained, so the last connection's details stay readable: sleep/camera/info
static void publishInfo() {
  char json[128];
  snprintf(json, sizeof(json), "{\"rssi\":%d,\"reset\":\"%s\",\"connects\":%lu,\"up_s\":%lu}", WiFi.RSSI(),
           resetReason(), (unsigned long)connects, (unsigned long)(millis() / 1000));
  mqtt.publish(TOPIC_INFO, json, true);
}

static void onMqtt(char *topic, byte *payload, unsigned int len) {
  if (strcmp(topic, "camera/ota") != 0 || len == 0) return; // empty = clearing a retained message
  otaUrl = "";
  for (unsigned int i = 0; i < len; i++) otaUrl += (char)payload[i];
  otaPending = true;
}

static void connectMqtt() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  // the broker posts "offline" itself if the camera drops off without saying goodbye
  if (!mqtt.connect("camera-node", MQTT_USER, MQTT_PASS, TOPIC_STATE, 0, true, "offline")) {
    Serial.printf("MQTT connect failed, state %d\n", mqtt.state());
    return;
  }
  mqtt.subscribe("camera/ota");
  connects++;
  publishInfo();
}

static void runOta();

// separate from the camera loop, so keepalives go out however long a pose reading takes
static void netTask(void *) {
  while (true) {
    xSemaphoreTake(mqttLock, portMAX_DELAY);
    connectMqtt();
    mqtt.loop();
    xSemaphoreGive(mqttLock);
    if (otaPending) runOta();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

static void runOta() {
  otaPending = false;
  WiFiClient download;
  httpUpdate.update(download, otaUrl);
  publish("camera/ota/status", "failed");
}

void networkSetup() {
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false); // modem sleep makes the camera miss MQTT keepalives
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (uint32_t t = millis(); WiFi.status() != WL_CONNECTED && millis() - t < 15000;) delay(250);
  Serial.println(WiFi.status() == WL_CONNECTED ? "Wi-Fi connected" : "Wi-Fi failed, check secrets.h");
  configTzTime("WIB-7", "pool.ntp.org");
  mqtt.setServer(MQTT_HOST, 1883);
  mqtt.setCallback(onMqtt);
  mqttLock = xSemaphoreCreateMutex();
  connectMqtt();
  publish(TOPIC_STATE, "starting", true);
  xTaskCreatePinnedToCore(netTask, "net", 8192, nullptr, 1, nullptr, 1);
  delay(2000); // NTP before the schedule check
}

void networkDisconnect() {
  xSemaphoreTake(mqttLock, portMAX_DELAY);
  mqtt.disconnect();
  xSemaphoreGive(mqttLock);
}

bool publish(const char *topic, const char *payload, bool retain) {
  xSemaphoreTake(mqttLock, portMAX_DELAY);
  bool ok = mqtt.publish(topic, payload, retain);
  xSemaphoreGive(mqttLock);
  return ok;
}
