#pragma once

struct Pose {
  bool ok = false;
  float x[17], y[17];
  bool visible[17];
  float size; // box diagonal: motion independent of camera distance
};

enum PoseResult { POSE_OK, POSE_NOBODY, POSE_ERROR }; // error = the Grove didn't answer the inference

void poseSetup();
PoseResult readPose(Pose &p);
float poseMotion(const Pose &a, const Pose &b); // -1 if too few keypoints are visible in both
