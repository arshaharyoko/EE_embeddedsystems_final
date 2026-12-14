#include "net.h"
#include <ArduinoJson.h>
#include <HTTPUpdate.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include "config.h"
#include "ha.h"
#include "secrets.h"
#include "settings.h"
#include "sleep_logic.h"
#include "state.h"
#include "weather.h"

static WiFiClient mqttSocket;
static PubSubClient mqtt(mqttSocket);
static String otaUrl;
static volatile bool otaPending = false;

static void onMqtt(char *topic, byte *payload, unsigned int len) {
  char msg[256];
  len = min(len, sizeof(msg) - 1);
  memcpy(msg, payload, len);
  msg[len] = 0;
  String t = topic;
  if (t == "sleep/camera/epoch") {
    onCameraEpoch(msg);
  } else if (t == "sleep/camera/state") {
    LOCK();
    strlcpy(st.sleep, msg, sizeof(st.sleep));
    UNLOCK();
  } else if (t == "window/cmd") { // OPEN CLOSE STOP HOME CAL POS:n STALL:x
    sendToWindow(msg);
  } else if (t == "window/ota" && msg[0]) { // empty = clearing a retained message
    sendToWindow(("OTA:" + String(msg)).c_str());
  } else if (t == "rack/ota" && msg[0]) {
    otaUrl = msg;
    otaPending = true;
  } else if (t.startsWith("rack/set/")) {
    applySetting(topic + strlen("rack/set/"), msg);
    publishState(); // HA controls only update on the state echo
  }
}

void buildStateJson(JsonDocument &d) { // NaN is written as null
  char alarm[6];
  LOCK();
  d["t"] = st.roomT;
  d["hu"] = st.roomHu;
  d["base"] = st.baseTarget;
  d["target"] = st.target;
  d["demand"] = roundf(st.demand);
  d["ac_on"] = st.acOn;
  d["ac_set"] = st.acSet;
  d["manual"] = manualOverride(millis());
  d["actuator"] = ACTUATOR == ACTUATOR_AC ? "ac" : ACTUATOR == ACTUATOR_DEMO_BLOWER ? "demo_blower" : "both";
  d["sleep"] = st.sleep;
  d["activity"] = st.activity;
  d["mode"] = MODE_NAMES[st.mode];
  d["swing"] = SWING_NAMES[st.swing];
  d["louver"] = SWING_NAMES[st.acSwing];
  d["rest_off"] = st.restOffset;
  d["rest_avg"] = st.restAvg;
  d["out_t"] = st.outT;
  d["weather"] = st.weather;
  d["bmkg"] = st.bmkgStatus;
  d["window_link"] = st.windowLinked;
  d["smart_wake"] = st.smartWake ? "ON" : "OFF";
  d["wake"] = st.smartWake ? WAKE_NAMES[st.wakeState] : "off";
  d["wake_win"] = st.wakeWindowMin;
  d["wake_t"] = st.wakeTempC;
  d["after_wake"] = AFTER_WAKE_NAMES[st.afterWake];
  d["ac_resends"] = st.acResends;
  d["blower"] = roundf(st.blowerDuty);
  d["blower_man"] = st.blowerManual ? "ON" : "OFF";
  d["blower_md"] = st.blowerManualDuty;
  d["blower_hz"] = st.blowerHz;
  d["blower_to"] = st.blowerTimeoutMin;
  snprintf(alarm, sizeof(alarm), "%02d:%02d", st.alarmMin / 60, st.alarmMin % 60);
  UNLOCK();
  d["alarm"] = alarm;
}

void publishState() {
  JsonDocument d;
  buildStateJson(d);
  char buf[768];
  serializeJson(d, buf, sizeof(buf));
  publish("rack/state", buf, true);
}

static void connectMqtt() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (!mqtt.connect("rack-node", MQTT_USER, MQTT_PASS)) return;
  for (const char *topic : {"sleep/camera/epoch", "sleep/camera/state", "window/cmd", "window/ota", "rack/ota", "rack/set/#"})
    mqtt.subscribe(topic);
  discoverAll(mqtt);
}

static void runOta() {
  otaPending = false;
  WiFiClient download;
  httpUpdate.update(download, otaUrl);
  publish("rack/ota/status", "failed");
}

void netTask(void *) {
  mqtt.setServer(MQTT_HOST, 1883);
  mqtt.setBufferSize(1536); // discovery payloads exceed 256 B
  mqtt.setCallback(onMqtt);
  uint32_t lastState = 0;
  MqttMsg m;
  char windowJson[sizeof(st.windowJson)];
  while (true) {
    connectMqtt();
    mqtt.loop();
    while (mqtt.connected() && xQueueReceive(mqttQueue, &m, 0)) mqtt.publish(m.topic, m.payload, m.retain);
    uint32_t now = millis();
    if (now - lastState > STATE_PERIOD_MS) {
      publishState();
      lastState = now;
    }
    LOCK();
    bool windowNew = st.windowDirty && mqtt.connected();
    if (windowNew) {
      strlcpy(windowJson, st.windowJson, sizeof(windowJson));
      st.windowDirty = false;
    }
    UNLOCK();
    if (windowNew) mqtt.publish("window/state", windowJson, true);
    if (otaPending) runOta();
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void weatherTask(void *) {
  bool ok = false;
  while (true) {
    if (WiFi.status() == WL_CONNECTED) ok = fetchBmkg();
    vTaskDelay(pdMS_TO_TICKS(ok ? BMKG_PERIOD_MS : BMKG_RETRY_MS));
  }
}
