#pragma once
#include <Arduino.h>

class PID {
 public:
  PID(float kp, float ki, float kd, float outMin, float outMax)
      : kp(kp), ki(ki), kd(kd), outMin(outMin), outMax(outMax) {}

  void reset() {
    integral = prevError = 0;
    first = true;
  }

  // error = measurement - setpoint, dt in seconds
  float update(float error, float feedForward, float dt) {
    float derivative = first ? 0 : (error - prevError) / dt;
    first = false;
    prevError = error;
    float nextIntegral = integral + ki * error * dt;
    float out = kp * error + nextIntegral + kd * derivative + feedForward;
    bool windingUp = (out > outMax && error > 0) || (out < outMin && error < 0);
    if (!windingUp) integral = constrain(nextIntegral, outMin, outMax);
    return constrain(kp * error + integral + kd * derivative + feedForward, outMin, outMax);
  }

 private:
  float kp, ki, kd, outMin, outMax, integral = 0, prevError = 0;
  bool first = true;
};

// Perturb and observe on restlessness: each window's average is compared with the last one;
// better = keep stepping the same way, worse = turn around, calm = hold. Starts by trying cooler.
class SetpointTuner {
 public:
  float offset = 0, lastAvg = NAN; // read-only outside addEpoch()
  int count = 0;

  SetpointTuner(int windowEpochs, float calmPct, float stepC, float maxC)
      : windowEpochs(windowEpochs), calmPct(calmPct), stepC(stepC), maxC(maxC) {}

  // returns true when the offset changed
  bool addEpoch(float activity) {
    sum += activity;
    if (++count < windowEpochs) return false;
    lastAvg = sum / count;
    sum = 0;
    count = 0;
    if (lastAvg <= calmPct) {
      prevAvg = NAN;
      return false;
    }
    if (!isnan(prevAvg) && lastAvg > prevAvg) direction = -direction;
    prevAvg = lastAvg;
    if (fabsf(offset + direction * stepC) > maxC) direction = -direction;
    offset += direction * stepC;
    return true;
  }

 private:
  int windowEpochs, direction = -1;
  float calmPct, stepC, maxC, sum = 0, prevAvg = NAN;
};
