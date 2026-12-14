#pragma once
#include <Arduino.h>
#include <ir_Panasonic.h>

constexpr char BMKG_ADM4[] = "32.73.01.1001"; // kelurahan/desa code

constexpr int PIN_IR_TX = 47;
constexpr int PIN_IR_RX = 41;
constexpr int PIN_BLOWER = 42;
constexpr int PIN_SDA = 2;
constexpr int PIN_SCL = 1;

enum Actuator { ACTUATOR_AC, ACTUATOR_DEMO_BLOWER, ACTUATOR_BOTH };
constexpr Actuator ACTUATOR = ACTUATOR_BOTH;
constexpr bool USE_AC = ACTUATOR != ACTUATOR_DEMO_BLOWER;
constexpr bool USE_BLOWER = ACTUATOR != ACTUATOR_AC;

// Panasonic CS-YN5WKJ; protocol and model are re-learned from its remote and kept in NVS
constexpr decode_type_t AC_DEFAULT_PROTOCOL = PANASONIC_AC;
constexpr int16_t AC_DEFAULT_MODEL = kPanasonicRkr;
constexpr uint32_t MANUAL_OVERRIDE_MS = 60 * 60000;
constexpr uint32_t IR_ECHO_MS = 3000; // our own frame bounces back into the receiver
constexpr uint32_t AC_GAP_MS = 5 * 60000; // the AC beeps on every setpoint change
constexpr float AC_SPAN_C = 3.0; // 100 % demand = AC setpoint 3 C below target
constexpr int AC_MIN_C = 16, AC_MAX_C = 30;
constexpr float SWING_MIX_DEMAND = 70.0; // smart swing sweeps the room above this cooling demand

// brushless 2-wire blower: its driver chip only follows low-frequency PWM and stalls above ~50 % duty
constexpr int BLOWER_HZ = 50, BLOWER_BITS = 14;
constexpr float BLOWER_MIN_DUTY = 10, BLOWER_MAX_DUTY = 50;
constexpr int BLOWER_MIN_HZ = 10, BLOWER_MAX_HZ = 1000; // HA demo range; at 14 bits LEDC reaches ~4.8 kHz

constexpr float KP = 25.0, KI = 0.1, KD = 0.0; // PID output = cooling demand in %
constexpr float KFF = 5.0, FF_BASE_C = 26.0; // BMKG feed-forward: +5 % per C outside above 26 C
// setpoint moves from the sleep setpoint to the wake temperature through the wake window
// and stays there until dismissed
constexpr float WAKE_TEMP_C = 27.0; // default, set from HA
constexpr int WAKE_WINDOW_MIN = 30; // default, set from HA
constexpr int WAKE_OVERCAST_MIN = 15; // extra wake window when BMKG says it isn't clear
constexpr int WAKE_REARM_H = 12; // after a dismiss, no new wake for this long

// AC told to cool hard but the room keeps warming = it missed a frame or switched itself off
constexpr uint32_t COOL_CHECK_MS = 10 * 60000;
constexpr float COOL_CHECK_RISE_C = 1.0, COOL_CHECK_DEMAND = 90;

constexpr int TUNE_WINDOW_EPOCHS = 20; // 30 s epochs: 10 min windows
constexpr float TUNE_CALM_PCT = 10.0;
constexpr float TUNE_STEP_C = 0.5, TUNE_MAX_C = 2.0;

constexpr uint32_t STATE_PERIOD_MS = 2000;
constexpr uint32_t BMKG_PERIOD_MS = 30 * 60000, BMKG_RETRY_MS = 60000;
