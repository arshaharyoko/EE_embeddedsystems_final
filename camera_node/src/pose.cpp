#include "pose.h"
#include <Seeed_Arduino_SSCMA.h>
#include <Wire.h>
#include "config.h"
#include "net.h"

static SSCMA AI;

void poseSetup() {
  Wire.setBufferSize(512);
  Wire.begin();
  bool reported = false;
  while (!AI.begin(&Wire)) {
    Serial.println("Grove Vision AI V2 not found, retrying");
    if (!reported) reported = publish(TOPIC_STATE, "no_camera", true); // shows in HA as the sleep state
    delay(1000);
  }
}

PoseResult readPose(Pose &p) {
  p.ok = false;

  // Take the pose keypoints only not JPG over I2C because it's too slow
  // invoke(frames, filter, show), filter=true -> no picture + report every frame; show only checks RX memory
  int err = AI.invoke(1, true, false);
  if (err != 0) {
    Serial.printf("Pose inference failed, code %d\n", err);
    return POSE_ERROR;
  }

  std::vector<keypoints_t> &people = AI.keypoints();
  if (people.empty()) return POSE_NOBODY;

  // the sleeper = the largest person in view
  size_t best = 0;
  uint32_t bestArea = 0;
  for (size_t i = 0; i < people.size(); i++) {
    uint32_t area = (uint32_t)people[i].box.w * people[i].box.h;
    if (area > bestArea) {
      bestArea = area;
      best = i;
    }
  }
  keypoints_t &k = people[best];

  p.size = sqrtf((float)k.box.w * k.box.w + (float)k.box.h * k.box.h);
  if (p.size < 1) return POSE_NOBODY;
  for (int j = 0; j < 17; j++) {
    p.visible[j] = j < (int)k.points.size() && k.points[j].score >= KP_MIN_SCORE;
    if (p.visible[j]) {
      p.x[j] = k.points[j].x;
      p.y[j] = k.points[j].y;
    }
  }
  p.ok = true;
  return POSE_OK;
}

// under a blanket too few keypoints match, so that frame counts as present but not measured
float poseMotion(const Pose &a, const Pose &b) {
  float sum = 0;
  int n = 0;
  for (int j = 0; j < 17; j++) {
    if (!a.visible[j] || !b.visible[j]) continue;
    float dx = a.x[j] - b.x[j];
    float dy = a.y[j] - b.y[j];
    sum += sqrtf(dx * dx + dy * dy);
    n++;
  }
  if (n < MIN_SHARED_KP) return -1;
  return (sum / n) / ((a.size + b.size) / 2);
}
