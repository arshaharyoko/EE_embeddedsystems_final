// =====================================================================================
// Camera node: Grove Vision AI V2 (YOLOv8n-pose) + XIAO ESP32S3
// =====================================================================================
// Pose keypoints -> restlessness epoch every 30 s over MQTT. Awake at night, deep sleep during the day.
//
// Files:
// - config.h / secrets.h: topics, night window, motion thresholds, Wi-Fi and MQTT credentials
// - pose: Vision AI V2 keypoints, motion between frames
// - epoch: 30 s epochs, classification, publishing
// - schedule: night check, deep sleep until night
// - net: Wi-Fi, MQTT, OTA
// =====================================================================================
#include <Arduino.h>
#include "epoch.h"
#include "net.h"
#include "pose.h"
#include "schedule.h"

void setup() {
  Serial.begin(115200);
  networkSetup();
  if (!nightTime()) sleepUntilNight();
  poseSetup();
  epochStart();
}

void loop() {
  processFrame();
  if (epochDue()) {
    publishEpoch();
    epochStart();
    if (!nightTime()) sleepUntilNight();
  }
}
