#include "motor.h"
#include <esp_task_wdt.h>
#include "ble_link.h"
#include "config.h"
#include "hardware.h"
#include "state.h"

enum Result { REACHED, END_STOP, STOPPED, STALL, TIMEOUT, LOW_SUPPLY, NO_CURRENT, LIMIT };

static bool persists(bool cond, uint32_t &since, uint32_t now, uint32_t ms) {
  if (!cond) {
    since = 0;
    return false;
  }
  if (!since) since = now;
  return now - since > ms;
}

// relays drop at PWM 0, then the brake: with both relays released both leads sit on the MOSFET, so PWM on shorts them
static void stopMotor() {
  setDuty(0);
  vTaskDelay(5);
  relaysOff();
  if (BRAKE_MS) {
    vTaskDelay(SETTLE_MS);
    setDuty(1);
    vTaskDelay(BRAKE_MS);
    setDuty(0);
  }
}

static bool jogging = false; // a supervised jog may unwind below the counted zero

static Result runMotor(int dir, int target, bool toEnd, uint32_t maxMs, uint32_t *elapsedOut = nullptr) {
  if (readVolts() < V_START) {
    fault = "low_supply";
    return LOW_SUPPLY;
  }
  setDuty(0);
  relaysOff();
  vTaskDelay(SETTLE_MS);
  digitalWrite(dir > 0 ? PIN_OPEN : PIN_CLOSE, RELAY_ON); // relays only switch at PWM 0
  vTaskDelay(SETTLE_MS);
  motorState = dir > 0 ? "right" : "left";
  fault = "none";

  int limitPin = dir > 0 ? PIN_LIMIT_OPEN : PIN_LIMIT_CLOSED;
  float startPos = pos, startWound = woundMs, runMs = 0;
  uint32_t t0 = millis(), last = t0, stallSince = 0, lowSince = 0, idleSince = 0, lastNotify = 0;
  float baseline = runAmps > 0 ? runAmps : NAN; // starts from earlier moves, so a stall from the first moment still shows as a jump
  Result r;
  while (true) {
    esp_task_wdt_reset();
    uint32_t now = millis(), elapsed = now - t0;
    float duty = elapsed < RAMP_MS ? MIN_DUTY + (RUN_DUTY - MIN_DUTY) * elapsed / RAMP_MS : RUN_DUTY;
    setDuty(duty);
    float stepMs = (now - last) * duty / RUN_DUTY; // counted at the speed it runs: the slow soft start winds less
    last = now;
    runMs += stepMs;
    if (PULL_CORD) {
      woundMs = max(0.0f, woundMs + (dir > 0 ? stepMs : -stepMs / closeRatio));
      pos = constrain(woundMs * 100.0f / travelMs, 0.0f, 100.0f);
      if (dir < 0 && woundMs <= 0 && !jogging) { // all the cord that went on is off again: never past the knot
        r = REACHED;
        break;
      }
    } else {
      pos = constrain(pos + dir * stepMs * 100.0f / travelMs, 0.0f, 100.0f);
    }

    if (limitHit(limitPin)) { // exact mark: beats any counting
      r = LIMIT;
      break;
    }
    if (stopFlag || uxQueueMessagesWaiting(cmdQueue)) {
      r = STOPPED;
      break;
    }
    if (!toEnd && (dir > 0 ? pos >= target : pos <= target)) {
      r = REACHED;
      break;
    }
    bool settled = elapsed > INRUSH_MS;
    if (persists(settled && readVolts() < V_MIN, lowSince, now, LOW_MS)) {
      fault = "low_supply";
      r = LOW_SUPPLY;
      break;
    }
    bool overload = false;
    if (settled) {
      float a = readAmps();
      if (isnan(baseline)) baseline = a;
      bool jump = a > baseline * STALL_RATIO && a > baseline + STALL_RISE_A;
      if (!jump) baseline += (a - baseline) * BASELINE_ALPHA; // frozen while the current climbs
      overload = jump || a > stallAmps;
    }
    if (persists(overload, stallSince, now, STALL_MS)) {
      r = toEnd ? END_STOP : STALL;
      break;
    }
    bool expectLoad = !(PULL_CORD && dir < 0); // letting a pull cord out is almost free-running
    if (persists(settled && expectLoad && amps < NO_LOAD_A, idleSince, now, NO_LOAD_MS)) {
      r = NO_CURRENT;
      break;
    }
    if (elapsed > maxMs) {
      r = TIMEOUT;
      break;
    }

    if (now - lastNotify > NOTIFY_MOVING_MS) {
      notifyStatus();
      lastNotify = now;
    }
    vTaskDelay(10);
  }
  stopMotor();
  if (elapsedOut) *elapsedOut = runMs; // full-speed equivalent, the same units as woundMs

  if (r == LIMIT) {
    if (PULL_CORD && dir > 0 && startWound <= 0 && woundMs > 500) { // a full open from closed: learn its length
      travelMs = woundMs;
      prefs.putUInt("travel", travelMs);
      taught = true;
      prefs.putBool("taught", true);
    }
    woundMs = dir > 0 ? travelMs : 0;
    pos = dir > 0 ? 100 : 0;
  }

  bool cleanRun = r == REACHED || r == END_STOP || r == LIMIT;
  if (cleanRun && !isnan(baseline) && fabsf(baseline - runAmps) > 0.05) {
    runAmps = baseline;
    prefs.putFloat("runA", baseline);
  }

  // a pull cord's position is the cord count alone; forcing 100/0 here would split pos from woundMs
  if (!PULL_CORD && (r == END_STOP || (r == TIMEOUT && toEnd))) pos = dir > 0 ? 100 : 0;
  if (r == STALL) fault = "obstruction";
  if (r == NO_CURRENT) {
    pos = startPos; // it never moved
    woundMs = startWound;
    fault = "no_current";
  }
  if (r == TIMEOUT) fault = toEnd ? "end_not_detected" : "timeout";
  motorState = "idle";
  prefs.putFloat("pos", pos);
  if (PULL_CORD) prefs.putFloat("wound", woundMs);
  notifyStatus();
  return r;
}

// Pull cord: every position is reached by the wound-cord count between the taught closed (0) and open
// (travelMs) points; a stall only stops it as a fault. Closing never lets out more cord than was wound.
static void moveToPullCord(int target) {
  if (!taught && PIN_LIMIT_OPEN < 0) { // the default open time would wind far past the real mark
    fault = "not_taught";
    notifyStatus();
    return;
  }
  if (fabsf(target - pos) < 1 || (target < pos && woundMs <= 0)) return;
  runMotor(target > pos ? 1 : -1, target, false, travelMs * TIMEOUT_FACTOR);
}

static void moveTo(int target) {
  target = constrain(target, 0, 100);
  if (PULL_CORD) {
    moveToPullCord(target);
    return;
  }
  bool toEnd = target == 0 || target == 100; // drive into the end stop to re-zero
  if (toEnd ? pos == target : fabsf(target - pos) < 1) return;
  int dir = toEnd ? (target ? 1 : -1) : (target > pos ? 1 : -1);
  runMotor(dir, target, toEnd, travelMs * TIMEOUT_FACTOR);
}

// sliding: close into the stop, then time a full open
// pull cord: start from the closed curtain set by hand (cord just taut, a few wraps left), then time a full open
static void calibrate() {
  uint32_t t = 0;
  if (PULL_CORD) pos = woundMs = 0; // the hand-set closed curtain is zero
  bool closed = PULL_CORD || runMotor(-1, 0, true, CAL_TIMEOUT_MS) == END_STOP;
  if (closed && runMotor(1, 100, true, CAL_TIMEOUT_MS, &t) == END_STOP) {
    travelMs = t;
    prefs.putUInt("travel", t);
    taught = true;
    prefs.putBool("taught", true);
  } else {
    fault = "cal_failed";
  }
  notifyStatus();
}

// teaching the close speed: set open here -> jog close (any number of jogs) -> set closed here
static bool openTaught = false;
static uint32_t closeJogMs = 0;

static void jog(int dir) {
  uint32_t ms = 0;
  jogging = true;
  runMotor(dir, 0, true, JOG_MAX_MS, &ms);
  jogging = false;
  if (dir < 0) closeJogMs += ms;
  else openTaught = false; // an open jog after "set open" spoils the close timing
}

static void teachClosed() {
  if (PULL_CORD && openTaught && closeJogMs > 500) {
    closeRatio = constrain((float)closeJogMs / travelMs, 0.2f, 2.0f);
    prefs.putFloat("closeR", closeRatio);
  }
  openTaught = false;
  pos = woundMs = 0;
  prefs.putFloat("pos", pos);
  prefs.putFloat("wound", woundMs);
  notifyStatus();
}

// pull cord: the cord wound since "closed" becomes fully open
static void teachOpen() {
  if (PULL_CORD && woundMs > 500) {
    travelMs = woundMs;
    prefs.putUInt("travel", travelMs);
    taught = true;
    prefs.putBool("taught", true);
    openTaught = true;
    closeJogMs = 0;
    fault = "none";
  } else if (PULL_CORD) {
    fault = "teach_open_ignored"; // nothing wound since "set closed here"
    notifyStatus();
    return;
  }
  pos = 100;
  prefs.putFloat("pos", pos);
  notifyStatus();
}

void motorTask(void *) {
  esp_task_wdt_add(NULL);
  Cmd c;
  while (true) {
    esp_task_wdt_reset();
    if (!xQueueReceive(cmdQueue, &c, pdMS_TO_TICKS(1000))) continue;
    stopFlag = false; // only a STOP sent after this command counts
    if (c.type == CMD_POS) moveTo(c.target);
    if (c.type == CMD_HOME) PULL_CORD ? moveTo(0) : (void)runMotor(-1, 0, true, travelMs * TIMEOUT_FACTOR);
    if (c.type == CMD_CAL) calibrate();
    if (c.type == CMD_JOG) jog(c.target);
    if (c.type == CMD_SET_CLOSED) teachClosed();
    if (c.type == CMD_SET_OPEN) teachOpen();
  }
}
