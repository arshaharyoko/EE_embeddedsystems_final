#include "epoch.h"
#include <Arduino.h>
#include "config.h"
#include "net.h"
#include "pose.h"

struct Epoch {
  uint32_t start = 0, count = 0;
  uint32_t frames = 0, presentFrames = 0, movedFrames = 0, bigMoves = 0, errors = 0;
  uint32_t lastBigMove = 0;
  float motionSum = 0;
};

static Epoch epoch;
static Pose prevPose;

void epochStart() {
  uint32_t count = epoch.count + 1;
  epoch = Epoch();
  epoch.count = count;
  epoch.start = millis();
}

void processFrame() {
  Pose cur;
  epoch.frames++;
  PoseResult res = readPose(cur);
  if (res != POSE_OK) {
    if (res == POSE_ERROR) epoch.errors++;
    prevPose.ok = false;
    return;
  }
  epoch.presentFrames++;
  if (prevPose.ok) {
    float m = poseMotion(cur, prevPose);
    if (m >= SMALL_MOVE) {
      epoch.movedFrames++;
      epoch.motionSum += m;
    }
    if (m >= BIG_MOVE && millis() - epoch.lastBigMove > BIG_MOVE_GAP_MS) {
      epoch.bigMoves++;
      epoch.lastBigMove = millis();
    }
  }
  prevPose = cur;
}

bool epochDue() {
  return millis() - epoch.start >= EPOCH_MS;
}

static const char *classifyEpoch(float present, float activity) {
  if (epoch.errors * 2 > epoch.frames) return "cam_error"; // the Grove isn't answering: no model, or a loose board
  if (present < 50) return "absent";
  if (activity >= RESTLESS_ACTIVITY || epoch.bigMoves >= RESTLESS_BIG_MOVES) return "restless";
  if (activity <= STILL_ACTIVITY && epoch.bigMoves == 0) return "still";
  return "light";
}

void publishEpoch() {
  float present = epoch.frames ? 100.0 * epoch.presentFrames / epoch.frames : 0;
  float activity = epoch.presentFrames ? 100.0 * epoch.movedFrames / epoch.presentFrames : 0;
  float meanMove = epoch.movedFrames ? epoch.motionSum / epoch.movedFrames : 0;
  const char *state = classifyEpoch(present, activity);

  // frame_ms and errors are diagnostics: a healthy Grove gives a few frames a second and no errors
  uint32_t frameMs = epoch.frames ? (millis() - epoch.start) / epoch.frames : 0;
  char json[240];
  snprintf(json, sizeof(json),
           "{\"epoch\":%lu,\"frames\":%lu,\"frame_ms\":%lu,\"errors\":%lu,\"present\":%.0f,\"activity\":%.1f,"
           "\"big_moves\":%lu,\"mean_move\":%.3f,\"state\":\"%s\"}",
           (unsigned long)epoch.count, (unsigned long)epoch.frames, (unsigned long)frameMs, (unsigned long)epoch.errors,
           present, activity, (unsigned long)epoch.bigMoves, meanMove, state);
  publish(TOPIC_EPOCH, json);
  publish(TOPIC_STATE, state, true);
  Serial.println(json);
}
