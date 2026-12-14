#include "state.h"

SharedState st;
SemaphoreHandle_t stateLock;
QueueHandle_t mqttQueue, bleQueue;
Preferences prefs;

void stateSetup() {
  stateLock = xSemaphoreCreateMutex();
  mqttQueue = xQueueCreate(16, sizeof(MqttMsg));
  bleQueue = xQueueCreate(8, sizeof(BleMsg));
}

void publish(const char *topic, const char *payload, bool retain) {
  MqttMsg m;
  strlcpy(m.topic, topic, sizeof(m.topic));
  strlcpy(m.payload, payload, sizeof(m.payload));
  m.retain = retain;
  xQueueSend(mqttQueue, &m, 0);
}

void sendToWindow(const char *text) {
  BleMsg m;
  strlcpy(m.text, text, sizeof(m.text));
  xQueueSend(bleQueue, &m, 0);
}
