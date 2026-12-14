#include "hardware.h"
#include "config.h"
#include "state.h"

void hardwareSetup() {
  // core 3.x ignores digitalWrite before pinMode; the brief LOW is too short for a relay to move
  for (int p : RELAYS) {
    pinMode(p, OUTPUT);
    digitalWrite(p, RELAY_OFF);
  }
  ledcAttach(PIN_PWM, PWM_HZ, PWM_BITS);
  setDuty(0);
  analogSetPinAttenuation(PIN_I, ADC_0db);
  analogSetPinAttenuation(PIN_V, ADC_11db);
  for (int p : {PIN_LIMIT_OPEN, PIN_LIMIT_CLOSED})
    if (p >= 0) pinMode(p, INPUT_PULLUP);
}

bool limitHit(int pin) {
  return pin >= 0 && digitalRead(pin) == LOW;
}

void relaysOff() {
  for (int p : RELAYS) digitalWrite(p, RELAY_OFF);
}

void setDuty(float f) {
  ledcWrite(PIN_PWM, (uint32_t)(constrain(f, 0.0f, 1.0f) * ((1 << PWM_BITS) - 1)));
}

static float readMv(int pin) {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(pin);
  return sum / 8.0f;
}

float readVolts() {
  volts = readMv(PIN_V) / 1000 * DIVIDER;
  return volts;
}

float readAmps() { // PWM-averaged by the RC filter
  amps = readMv(PIN_I) / 1000 / SHUNT;
  return amps;
}
