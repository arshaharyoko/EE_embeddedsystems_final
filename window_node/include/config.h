#pragma once
#include <Arduino.h>

constexpr int PIN_PWM = 17, PIN_I = 34, PIN_V = 35;
constexpr int PIN_OPEN = 19, PIN_CLOSE = 18; // swap these if open and close run the wrong way
constexpr int RELAYS[8] = {18, 13, 19, 27, 26, 25, 33, 32};
// optional end switches: lever microswitch, COM to GND, NO to the pin (closes at the mark); -1 = not fitted
constexpr int PIN_LIMIT_OPEN = -1, PIN_LIMIT_CLOSED = -1; // e.g. 23 and 22

// true: tie-back curtain on one pull cord; open winds until the curtain is gathered (stall), close lets out
// exactly what was wound and gravity closes it. false: sliding curtain with an end stop on both sides.
constexpr bool PULL_CORD = true;
constexpr float CLOSE_TIME_RATIO = 0.6; // close time / open time until taught (set open -> jog close -> set closed)

// true: Hi/Lo relay board with jumpers on H; false: active-LOW board
constexpr bool RELAY_ACTIVE_HIGH = true;
constexpr int RELAY_ON = RELAY_ACTIVE_HIGH ? HIGH : LOW;
constexpr int RELAY_OFF = RELAY_ACTIVE_HIGH ? LOW : HIGH;

constexpr int PWM_HZ = 20000, PWM_BITS = 10;
constexpr float RUN_DUTY = 0.85, MIN_DUTY = 0.35;
constexpr uint32_t RAMP_MS = 300, SETTLE_MS = 60;
// after a move both motor leads are shorted through the MOSFET so it stops dead instead of coasting; 0 = off
constexpr uint32_t BRAKE_MS = 150;

constexpr float DIVIDER = 120.0 / 20.0, SHUNT = 0.1;
constexpr float V_START = 10.5, V_MIN = 9.5;
constexpr uint32_t INRUSH_MS = 600, STALL_MS = 150, LOW_MS = 100;
// end stop = current jumps above the running current learned during the move
constexpr float STALL_RATIO = 1.5, STALL_RISE_A = 0.3; // both must be exceeded
constexpr float BASELINE_ALPHA = 0.02; // per 10 ms loop: ~0.5 s to learn the running current
constexpr float NO_LOAD_A = 0.05; // below this the motor isn't connected or its relay didn't switch
constexpr uint32_t NO_LOAD_MS = 500;
constexpr float TIMEOUT_FACTOR = 1.25; // x full travel time; short so a slack string can't unwind and flip
constexpr uint32_t CAL_TIMEOUT_MS = 60000;
constexpr uint32_t JOG_MAX_MS = 30000; // a jog runs until STOP, an end stop or this

constexpr uint32_t DEFAULT_TRAVEL_MS = 15000;
constexpr float DEFAULT_STALL_A = 3.0; // hard ceiling (STALL:x), stops even without a jump

constexpr uint32_t NOTIFY_MOVING_MS = 250, NOTIFY_IDLE_MS = 2000;
