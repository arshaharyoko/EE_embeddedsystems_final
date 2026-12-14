#include "weather.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "config.h"
#if CONFIG_MBEDTLS_SSL_PROTO_TLS1_3
#include <psa/crypto.h>
#endif
#include "state.h"

static void setStatus(const String &text) {
  LOCK();
  strlcpy(st.bmkgStatus, text.c_str(), sizeof(st.bmkgStatus));
  UNLOCK();
}

// data[0].cuaca = [ [ {local_datetime, t, weather_desc, ...}, ... ] per day ]
bool fetchBmkg() {
  #if CONFIG_MBEDTLS_SSL_PROTO_TLS1_3
    psa_crypto_init(); // TLS 1.3 in mbedTLS needs PSA started
  #else
    setStatus("firmware built without TLS 1.3"); // BMKG is behind Cloudflare, TLS 1.3 only
    return false;
  #endif
  WiFiClientSecure tls;
  tls.setInsecure();
  HTTPClient http;
  http.setTimeout(15000);
  http.setUserAgent("Mozilla/5.0 (SleepOptimizer ESP32)"); // some API front ends turn away non-browser clients
  if (!http.begin(tls, String("https://www.bmkg.go.id/publik/cuaca/") + BMKG_ADM4)) {
    setStatus("connect failed");
    return false;
  }
  
  int code = http.GET();
  if (code != 200) {
    http.end();
    if (code > 0) {
      setStatus("http " + String(code));
    } else { // no HTTP answer: say why, and whether TLS had room to run
      char tlsErr[64] = "";
      int tlsCode = tls.lastError(tlsErr, sizeof(tlsErr));
      setStatus("tls " + String(tlsCode) + " heap " + String(ESP.getMaxAllocHeap() / 1024) + "k " + tlsErr);
    }
    return false;
  }

  JsonDocument filter;
  JsonObject slotFilter = filter["data"][0]["cuaca"][0][0].to<JsonObject>();
  slotFilter["t"] = true;
  slotFilter["weather_desc"] = true;
  slotFilter["local_datetime"] = true;
  JsonDocument doc;
  // the whole body first: getString() undoes chunked transfer and waits out slow TLS reads, a raw stream does neither
  String body = http.getString(); // tens of kB, lands in PSRAM
  http.end();
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) {
    setStatus(String("json ") + err.c_str() + " after " + String(body.length()) + " bytes");
    return false;
  }

  // current slot = latest one not after now; the timestamp format sorts with strcmp
  char now[20] = "";
  struct tm t;
  if (getLocalTime(&t, 10)) strftime(now, sizeof(now), "%Y-%m-%d %H:%M:%S", &t);
  JsonObject current;
  for (JsonArray day : doc["data"][0]["cuaca"].as<JsonArray>()) {
    for (JsonObject slot : day) {
      if (current.isNull() || strcmp(slot["local_datetime"] | "", now) <= 0) current = slot;
    }
  }

  if (current.isNull()) {
    setStatus("no forecast slots");
    return false;
  }
  LOCK();
  st.outT = current["t"] | NAN; // Get temp to forward drive the PID
  strlcpy(st.weather, current["weather_desc"] | "", sizeof(st.weather));
  UNLOCK();
  setStatus("ok");
  return true;
}
