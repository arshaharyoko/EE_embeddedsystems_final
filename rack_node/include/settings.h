#pragma once

// rack/set/<key> handlers shared by MQTT and the web API; false = unknown key
bool applySetting(const char *key, const char *value);
