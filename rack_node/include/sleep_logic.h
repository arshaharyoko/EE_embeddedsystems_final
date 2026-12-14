#pragma once

// AI camera restlessness logic
void onCameraEpoch(const char *json);
void checkSmartWake();
// call these while holding the lock
float wakeRampC(const struct tm &now, bool haveTime);
void restartWake(); // alarm moved: allow a wake for the new time
void dismissWake();
