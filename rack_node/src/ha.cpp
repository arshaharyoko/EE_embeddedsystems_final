#include "ha.h"
#include <ArduinoJson.h>
#include "config.h"
#include "state.h"

static const char *UNIT_C = "\xC2\xB0" "C"; // UTF-8 degree sign

struct SensorEntity {
  const char *id, *name, *jsonKey, *unit, *deviceClass;
  bool diagnostic; // grouped under Diagnostic and left off auto-generated dashboards
};

static const SensorEntity SENSORS[] = {
    {"room_t", "Room temperature", "t", UNIT_C, "temperature", false},
    {"room_hu", "Room humidity", "hu", "%", "humidity", false},
    {"target", "Setpoint", "target", UNIT_C, "temperature", false},
    {"out_t", "Outdoor temperature", "out_t", UNIT_C, "temperature", false},
    {"ac_set", "AC command", "ac_set", UNIT_C, "temperature", false},
    {"weather", "Weather", "weather", nullptr, nullptr, false},
    {"sleep", "Sleep state", "sleep", nullptr, nullptr, false},
    {"rest_avg", "Restlessness", "rest_avg", "%", nullptr, false},
    {"wake", "Smart wake state", "wake", nullptr, nullptr, false},
    {"demand", "Cooling demand", "demand", "%", nullptr, true},
    {"activity", "Restlessness (epoch)", "activity", "%", nullptr, true},
    {"rest_off", "Setpoint offset (tuner)", "rest_off", UNIT_C, nullptr, true},
    {"louver", "AC louver", "louver", nullptr, nullptr, true},
    {"manual", "AC manual override", "manual", nullptr, nullptr, true},
    {"bmkg", "BMKG status", "bmkg", nullptr, nullptr, true},
    {"ac_resends", "AC resends (not cooling)", "ac_resends", nullptr, nullptr, true},
    {"blower", "Blower PWM duty", "blower", "%", nullptr, false},
};

static void publishConfig(PubSubClient &mqtt, const char *component, const char *id, JsonDocument &doc) {
  JsonObject dev = doc["dev"].to<JsonObject>();
  dev["ids"].to<JsonArray>().add("sleep_rack");
  dev["name"] = "Sleep Optimizer";
  doc["uniq_id"] = String("sleep_") + id;
  char topic[80], payload[1280];
  snprintf(topic, sizeof(topic), "homeassistant/%s/sleep_%s/config", component, id);
  serializeJson(doc, payload, sizeof(payload));
  mqtt.publish(topic, payload, true);
}

// the window node's status, relayed by the rack from BLE
static const SensorEntity WINDOW_SENSORS[] = {
    {"win_state", "Curtain motor", "state", nullptr, nullptr, false},
    {"win_fault", "Curtain fault", "fault", nullptr, nullptr, true},
    {"win_i", "Curtain motor current", "i", "A", "current", true},
    {"win_v", "Curtain supply", "v", "V", "voltage", true},
};

static void discoverSensor(PubSubClient &mqtt, const SensorEntity &s, const char *stateTopic) {
  JsonDocument doc;
  doc["name"] = s.name;
  doc["stat_t"] = stateTopic;
  doc["val_tpl"] = String("{{ value_json.") + s.jsonKey + " }}";
  if (s.unit) doc["unit_of_meas"] = s.unit;
  if (s.deviceClass) doc["dev_cla"] = s.deviceClass;
  if (s.unit) doc["stat_cla"] = "measurement"; // long-term statistics for the graphs
  if (s.diagnostic) doc["ent_cat"] = "diagnostic";
  publishConfig(mqtt, "sensor", s.id, doc);
}

// doc carries the entity's own fields; stateTopic / stateTpl may be nullptr
static void discoverControl(PubSubClient &mqtt, const char *component, const char *id, const char *name,
                            const char *cmdTopic, const char *stateTopic, const char *stateTpl, JsonDocument &doc) {
  doc["name"] = name;
  doc["cmd_t"] = cmdTopic;
  if (stateTopic) doc["stat_t"] = stateTopic;
  if (stateTpl) doc["val_tpl"] = stateTpl;
  publishConfig(mqtt, component, id, doc);
}

// thermostat card: mode, swing, setpoint <-> base target, current temperature and humidity
static void discoverThermostat(PubSubClient &mqtt) {
  JsonDocument climate;
  climate["name"] = "Bedroom";
  JsonArray modes = climate["modes"].to<JsonArray>();
  for (const char *m : MODE_NAMES) modes.add(m);
  climate["mode_cmd_t"] = "rack/set/mode";
  climate["mode_stat_t"] = "rack/state";
  climate["mode_stat_tpl"] = "{{ value_json.mode }}";
  JsonArray swings = climate["swing_modes"].to<JsonArray>();
  for (const char *sw : SWING_NAMES) swings.add(sw);
  climate["swing_mode_cmd_t"] = "rack/set/swing";
  climate["swing_mode_stat_t"] = "rack/state";
  climate["swing_mode_stat_tpl"] = "{{ value_json.swing }}";
  climate["temp_cmd_t"] = "rack/set/target";
  climate["temp_stat_t"] = "rack/state";
  climate["temp_stat_tpl"] = "{{ value_json.base }}";
  climate["curr_temp_t"] = "rack/state";
  climate["curr_temp_tpl"] = "{{ value_json.t }}";
  climate["curr_hum_t"] = "rack/state";
  climate["curr_hum_tpl"] = "{{ value_json.hu }}";
  climate["act_t"] = "rack/state";
  climate["act_tpl"] = "{{ {'off': 'off', 'dry': 'drying', 'fan_only': 'fan', 'auto': 'idle'}"
                      ".get(value_json.mode, 'cooling' if value_json.demand > 0 else 'idle') }}";
  climate["min_temp"] = 18;
  climate["max_temp"] = 30;
  climate["temp_step"] = 0.5;
  climate["precision"] = 0.1;
  publishConfig(mqtt, "climate", "thermostat", climate);
}

void discoverAll(PubSubClient &mqtt) {
  for (const SensorEntity &s : SENSORS) discoverSensor(mqtt, s, "rack/state");
  for (const SensorEntity &s : WINDOW_SENSORS) discoverSensor(mqtt, s, "window/state");
  discoverThermostat(mqtt);

  // curtain card: open/close/position go to the taught points, live position and motion from the window node
  // ("right" = winding toward open, "left" = toward closed; swap PIN_OPEN/PIN_CLOSE if reversed)
  JsonDocument curtain;
  curtain["dev_cla"] = "curtain";
  curtain["pl_open"] = "OPEN";
  curtain["pl_cls"] = "CLOSE";
  curtain["pl_stop"] = "STOP";
  curtain["set_pos_t"] = "window/cmd";
  curtain["set_pos_tpl"] = "POS:{{ position }}";
  curtain["pos_t"] = "window/state";
  curtain["pos_tpl"] = "{{ value_json.pos | int }}";
  discoverControl(mqtt, "cover", "curtain", "Curtain", "window/cmd", "window/state",
                  "{% set s = value_json.state %}{% set p = value_json.pos | int %}"
                  "{% if s == 'right' %}opening{% elif s == 'left' %}closing"
                  "{% elif p <= 0 %}closed{% elif p >= 100 %}open{% else %}stopped{% endif %}",
                  curtain);

  // teaching, under Configuration on the device page
  const char *teachButtons[][3] = {{"curtain_jog_open", "Curtain jog open", "RIGHT"},
                                   {"curtain_jog_close", "Curtain jog close", "LEFT"},
                                   {"curtain_stop", "Curtain stop", "STOP"},
                                   {"curtain_set_closed", "Curtain set closed here", "SETCLOSED"},
                                   {"curtain_set_open", "Curtain set open here", "SETOPEN"}};
  for (auto &b : teachButtons) {
    JsonDocument button;
    button["pl_prs"] = b[2];
    button["ent_cat"] = "config";
    discoverControl(mqtt, "button", b[0], b[1], "window/cmd", nullptr, nullptr, button);
  }

  JsonDocument smartWake, wakeWindow, wakeTemp, afterWake, dismiss;
  discoverControl(mqtt, "switch", "smart_wake", "Smart wake", "rack/set/smartwake", "rack/state", "{{ value_json.smart_wake }}", smartWake);
  wakeWindow["min"] = 10;
  wakeWindow["max"] = 90;
  wakeWindow["step"] = 5;
  wakeWindow["unit_of_meas"] = "min";
  discoverControl(mqtt, "number", "wake_window", "Wake window", "rack/set/wakewin", "rack/state", "{{ value_json.wake_win }}", wakeWindow);
  wakeTemp["min"] = 18;
  wakeTemp["max"] = 30;
  wakeTemp["step"] = 0.5;
  wakeTemp["unit_of_meas"] = UNIT_C;
  discoverControl(mqtt, "number", "wake_temp", "Wake temperature", "rack/set/waketemp", "rack/state", "{{ value_json.wake_t }}", wakeTemp);
  JsonArray afterOptions = afterWake["options"].to<JsonArray>();
  for (const char *a : AFTER_WAKE_NAMES) afterOptions.add(a);
  discoverControl(mqtt, "select", "after_wake", "When wake temperature is reached", "rack/set/afterwake", "rack/state",
                  "{{ value_json.after_wake }}", afterWake);
  dismiss["pl_prs"] = "DISMISS";
  discoverControl(mqtt, "button", "wake_dismiss", "Dismiss wake", "rack/set/wake", nullptr, nullptr, dismiss);

  // PWM demo: take the blower off the PID and drive its duty and frequency by hand
  JsonDocument blowerManual, blowerDuty, blowerHz;
  discoverControl(mqtt, "switch", "blower_manual", "Blower manual (demo)", "rack/set/blowman", "rack/state",
                  "{{ value_json.blower_man }}", blowerManual);
  blowerDuty["min"] = 0;
  blowerDuty["max"] = BLOWER_MAX_DUTY;
  blowerDuty["step"] = 1;
  blowerDuty["unit_of_meas"] = "%";
  discoverControl(mqtt, "number", "blower_duty", "Blower manual duty", "rack/set/blowduty", "rack/state",
                  "{{ value_json.blower_md }}", blowerDuty);
  blowerHz["min"] = BLOWER_MIN_HZ;
  blowerHz["max"] = BLOWER_MAX_HZ;
  blowerHz["step"] = 10;
  blowerHz["unit_of_meas"] = "Hz";
  discoverControl(mqtt, "number", "blower_hz", "Blower PWM frequency", "rack/set/blowhz", "rack/state",
                  "{{ value_json.blower_hz }}", blowerHz);
  JsonDocument blowerTimeout;
  blowerTimeout["min"] = 0;
  blowerTimeout["max"] = 120;
  blowerTimeout["step"] = 5;
  blowerTimeout["unit_of_meas"] = "min";
  blowerTimeout["mode"] = "box";
  blowerTimeout["ent_cat"] = "config"; // under Configuration on the device page, not on dashboards
  discoverControl(mqtt, "number", "blower_timeout", "Blower manual timeout (0 = never)", "rack/set/blowto", "rack/state",
                  "{{ value_json.blower_to }}", blowerTimeout);

  JsonDocument alarm;
  alarm["pattern"] = "^([01][0-9]|2[0-3]):[0-5][0-9]$";
  discoverControl(mqtt, "text", "alarm", "Alarm time", "rack/set/alarm", "rack/state", "{{ value_json.alarm }}", alarm);


  // removed entities: base target and climate switch (now the thermostat), IR illuminator (switches itself),
  // early curtain buttons
  mqtt.publish("homeassistant/number/sleep_base_target/config", "", true);
  mqtt.publish("homeassistant/switch/sleep_climate/config", "", true);
  mqtt.publish("homeassistant/switch/sleep_ir_illuminator/config", "", true);
  mqtt.publish("homeassistant/button/sleep_curtain_open/config", "", true); // replaced by the curtain card
  mqtt.publish("homeassistant/button/sleep_curtain_close/config", "", true);
  mqtt.publish("homeassistant/button/sleep_curtain_left/config", "", true);
  mqtt.publish("homeassistant/button/sleep_curtain_right/config", "", true);
}