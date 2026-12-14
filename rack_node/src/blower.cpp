#include "blower.h"
#include <Arduino.h>
#include "config.h"
#include "state.h"

static uint16_t appliedHz;

void blowerSetup() {
  appliedHz = st.blowerHz;
  ledcAttach(PIN_BLOWER, appliedHz, BLOWER_BITS);
  ledcWrite(PIN_BLOWER, 0);
}

// demand 0..100 % maps onto the duty range the blower can follow; manual mode (demo) sets the duty directly
void blowerSet(float demand) {
  LOCK();
  uint32_t timeoutMs = st.blowerTimeoutMin * 60000UL;
  if (st.blowerManual && timeoutMs && millis() - st.blowerManualSince > timeoutMs) st.blowerManual = false;
  bool manual = st.blowerManual;
  float manualDuty = st.blowerManualDuty;
  uint16_t hz = st.blowerHz;
  UNLOCK();
  if (hz != appliedHz && ledcChangeFrequency(PIN_BLOWER, hz, BLOWER_BITS)) appliedHz = hz;

  float duty = 0;
  if (manual) duty = manualDuty;
  else if (demand >= 1) duty = BLOWER_MIN_DUTY + (BLOWER_MAX_DUTY - BLOWER_MIN_DUTY) * min(demand, 100.0f) / 100;
  ledcWrite(PIN_BLOWER, (uint32_t)(duty * ((1 << BLOWER_BITS) - 1) / 100));
  LOCK();
  st.blowerDuty = duty;
  UNLOCK();
}
