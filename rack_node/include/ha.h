#pragma once
#include <PubSubClient.h>

// Home Assistant MQTT discovery for every rack entity
void discoverAll(PubSubClient &mqtt);
