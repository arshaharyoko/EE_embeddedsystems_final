#include "ac.h"
#include <IRac.h>
#include <IRrecv.h>
#include <IRutils.h>
#include "config.h"
#include "state.h"

// indexed by ClimateMode / SwingMode; off and smart are resolved before sending
static const stdAc::opmode_t AC_MODES[] = {stdAc::opmode_t::kCool, stdAc::opmode_t::kCool, stdAc::opmode_t::kDry,
                                           stdAc::opmode_t::kFan, stdAc::opmode_t::kAuto};
static const stdAc::swingv_t AC_SWINGS[] = {stdAc::swingv_t::kAuto, stdAc::swingv_t::kAuto, stdAc::swingv_t::kHighest,
                                            stdAc::swingv_t::kHigh, stdAc::swingv_t::kMiddle, stdAc::swingv_t::kLow,
                                            stdAc::swingv_t::kLowest};

static IRac irTx(PIN_IR_TX, false);
static IRPanasonicAc panasonicTx(PIN_IR_TX, false);
static IRrecv irRx(PIN_IR_RX, 1024, 50, true); // AC frames are long
static decode_type_t acProtocol = AC_DEFAULT_PROTOCOL;
static int16_t acModel = AC_DEFAULT_MODEL;
static uint32_t lastIrSendMs = 0;
static uint8_t acTemplate[kPanasonicAcStateLength]; // last frame from the real remote
static bool haveTemplate = false;

static String toHex(const uint8_t *bytes, size_t len) {
  String out;
  char pair[3];
  for (size_t i = 0; i < len; i++) {
    snprintf(pair, sizeof(pair), "%02X", bytes[i]);
    out += pair;
  }
  return out;
}

void irSetup() {
  acProtocol = (decode_type_t)prefs.getInt("acProto", AC_DEFAULT_PROTOCOL);
  acModel = prefs.getShort("acModel", AC_DEFAULT_MODEL);
  haveTemplate = prefs.getBytes("acTpl", acTemplate, sizeof(acTemplate)) == sizeof(acTemplate);
  irRx.setTolerance(40); // HX1838 at 38 kHz stretches Panasonic's 36.7 kHz pulses
  irRx.enableIRIn();
}

// Starts from the real remote's last frame so every byte the AC checks matches it; only power, mode,
// temperature and swing are changed. Without a learned frame: RKR units have no horizontal swing, so
// their remote sends 0x00 in byte 17, and IRac's "swing auto" (0x0D) there makes the AC ignore the frame.
static void sendPanasonic(bool on, stdAc::opmode_t mode, int degrees, stdAc::swingv_t swing, int16_t model) {
  panasonicTx.begin();
  if (haveTemplate) {
    panasonicTx.setRaw(acTemplate);
    panasonicTx.cancelOnTimer(); // a timer left on the remote would switch the AC off by itself
    panasonicTx.cancelOffTimer();
  } else {
    if (model >= 0) panasonicTx.setModel((panasonic_ac_remote_model_t)model);
    panasonicTx.setFan(kPanasonicAcFanAuto);
  }
  panasonicTx.setPower(on);
  panasonicTx.setTemp(degrees);
  panasonicTx.setMode(IRPanasonicAc::convertMode(mode)); // after setTemp: fan mode forces 27 C
  panasonicTx.setSwingVertical(IRPanasonicAc::convertSwingV(swing));
  if (!haveTemplate && model == kPanasonicRkr) panasonicTx.getRaw()[17] = 0x00;
  panasonicTx.send();
  String sent = panasonicTx.toString() + " | " + toHex(panasonicTx.getRaw(), kPanasonicAcStateLength);
  publish("rack/ac/sent", sent.c_str());
}

static void irSendAc(bool on, stdAc::opmode_t mode, int degrees, stdAc::swingv_t swing) {
  lastIrSendMs = millis();
  if (acProtocol == PANASONIC_AC) {
    sendPanasonic(on, mode, degrees, swing, acModel);
    return;
  }
  stdAc::state_t s;
  IRac::initState(&s);
  s.protocol = acProtocol;
  s.model = acModel;
  s.power = on;
  s.mode = mode;
  s.celsius = true;
  s.degrees = degrees;
  s.fanspeed = stdAc::fanspeed_t::kAuto;
  s.swingv = swing;
  irTx.sendAc(s, nullptr);
}

// To learn remote protocol and current state, then stores it
void irCheckRemote() {
  decode_results raw;
  if (!irRx.decode(&raw)) return;
  stdAc::state_t remote;
  bool isAc = IRAcUtils::decodeToState(&raw, &remote);
  bool ownEcho = millis() - lastIrSendMs < IR_ECHO_MS;
  irRx.resume();
  if (!isAc || ownEcho) return;
  String desc = IRAcUtils::resultAcToString(&raw) + " | " + toHex(raw.state, raw.bits / 8);
  publish("rack/ac/remote", desc.c_str()); // compare with rack/ac/sent when the AC ignores a frame

  bool fullPanasonic = raw.decode_type == PANASONIC_AC && raw.bits == kPanasonicAcBits;
  if (fullPanasonic && (!haveTemplate || memcmp(acTemplate, raw.state, sizeof(acTemplate)) != 0)) {
    memcpy(acTemplate, raw.state, sizeof(acTemplate));
    haveTemplate = true;
    prefs.putBytes("acTpl", acTemplate, sizeof(acTemplate));
  }

  if (remote.protocol != acProtocol || remote.model != acModel) {
    acProtocol = remote.protocol;
    acModel = remote.model;
    prefs.putInt("acProto", acProtocol);
    prefs.putShort("acModel", acModel);
  }
  LOCK();
  st.acOn = remote.power;
  st.acSet = (int)remote.degrees;
  for (uint8_t m = MODE_COOL; m < MODE_COUNT; m++)
    if (AC_MODES[m] == remote.mode) st.acMode = m;
  for (uint8_t sw = SWING_AUTO; sw < SWING_COUNT; sw++)
    if (AC_SWINGS[sw] == remote.swingv) st.acSwing = sw;
  st.manualUntil = millis() + MANUAL_OVERRIDE_MS;
  UNLOCK();
}

// call while holding the lock; louver up while asleep so cold air misses the bed, sweep otherwise
static uint8_t smartSwing(float demand) {
  bool asleep = strcmp(st.sleep, "still") == 0 || strcmp(st.sleep, "light") == 0;
  bool mix = !asleep || demand > SWING_MIX_DEMAND || st.wakeState == WAKE_AWAKE;
  return mix ? SWING_AUTO : SWING_HIGHEST;
}

void updateAirConditioner(float demand) {
  static uint32_t lastSend = 0;
  uint32_t now = millis();
  LOCK();
  if (manualOverride(now)) {
    UNLOCK();
    return;
  }
  bool wantOn = st.mode != MODE_OFF;
  float acTarget = st.mode == MODE_COOL ? st.target - demand / 100 * AC_SPAN_C : st.target;
  int setpoint = constrain((int)lroundf(acTarget), AC_MIN_C, AC_MAX_C);
  uint8_t swing = st.swing == SWING_SMART ? smartSwing(demand) : st.swing;
  bool gapOver = lastSend == 0 || now - lastSend > AC_GAP_MS || st.acNudge;
  bool modeChange = wantOn != st.acOn || (wantOn && st.mode != st.acMode);
  bool setpointChange = wantOn && setpoint != st.acSet && gapOver;
  bool swingChange = wantOn && swing != st.acSwing && (st.swing != SWING_SMART || gapOver);
  bool send = modeChange || setpointChange || swingChange || st.acNudge; // a nudge resends even if unchanged
  st.acNudge = false;
  if (send) {
    st.acOn = wantOn;
    if (wantOn) st.acMode = st.mode;
    st.acSet = setpoint;
    st.acSwing = swing;
    lastSend = now;
  }
  stdAc::opmode_t mode = AC_MODES[st.acMode];
  UNLOCK();
  if (send) irSendAc(wantOn, mode, setpoint, AC_SWINGS[swing]); // ~100 ms, outside the lock
}
