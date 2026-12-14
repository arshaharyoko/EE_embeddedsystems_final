#pragma once
#include <ArduinoJson.h>

// Wi-Fi side: MQTT in/out, rack/state, BMKG polling, OTA
void netTask(void *);
void weatherTask(void *); // BMKG is slow (TLS + download), so it never blocks MQTT
void buildStateJson(JsonDocument &d); // the rack/state fields; takes the lock itself
void publishState();
