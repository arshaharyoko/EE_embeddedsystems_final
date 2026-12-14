#include "schedule.h"
#include <Arduino.h>
#include "config.h"
#include "net.h"

// unknown time counts as night
bool nightTime() {
  if (DEMO_MODE) return true;
  struct tm t;
  if (!getLocalTime(&t, 10)) return true;
  return t.tm_hour >= NIGHT_START_H || t.tm_hour < NIGHT_END_H;
}

void sleepUntilNight() {
  struct tm t;
  if (!getLocalTime(&t, 10)) return;
  int nowSec = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec;
  int waitSec = (NIGHT_START_H * 3600 - nowSec + 86400) % 86400;

  publish(TOPIC_STATE, "off", true);
  networkDisconnect();
  Serial.printf("Deep sleep for %d s\n", waitSec);
  esp_sleep_enable_timer_wakeup((uint64_t)waitSec * 1000000ULL);
  esp_deep_sleep_start();
}
