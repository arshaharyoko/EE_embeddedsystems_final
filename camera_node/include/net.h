#pragma once

// Wi-Fi, MQTT and OTA (camera/ota); MQTT runs in its own task, publish() is safe from anywhere
void networkSetup();
void networkDisconnect();
bool publish(const char *topic, const char *payload, bool retain = false);
