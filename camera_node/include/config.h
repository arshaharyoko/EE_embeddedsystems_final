#pragma once
#include <Arduino.h>

constexpr char TOPIC_EPOCH[] = "sleep/camera/epoch";
constexpr char TOPIC_STATE[] = "sleep/camera/state";
constexpr char TOPIC_INFO[] = "sleep/camera/info";

// disable deep sleep for demo and 10 s epochs
constexpr bool DEMO_MODE = true;

constexpr int NIGHT_START_H = 20;
constexpr int NIGHT_END_H = 9;

constexpr uint8_t KP_MIN_SCORE = 50;
constexpr int MIN_SHARED_KP = 4;
constexpr float SMALL_MOVE = 0.03; // mean keypoint shift as a fraction of body size
constexpr float BIG_MOVE = 0.15; // posture change
constexpr uint32_t BIG_MOVE_GAP_MS = 5000;
constexpr uint32_t EPOCH_MS = DEMO_MODE ? 10000 : 30000; // actigraphy-style epochs

// tune after a night of logging
constexpr float RESTLESS_ACTIVITY = 20.0; // % of present frames with movement
constexpr float STILL_ACTIVITY = 5.0;
constexpr int RESTLESS_BIG_MOVES = 2;
