#include "web.h"
#include <ArduinoJson.h>
#include <FFat.h>
#include <esp_http_server.h>
#include "net.h"
#include "settings.h"
#include "state.h"

constexpr char NOT_UPLOADED_HTML[] = "<!DOCTYPE html><html><body><h1>Nyenyak</h1><p>Web app not uploaded yet.</p></body></html>";
constexpr char CACHE_FOREVER[] = "public, max-age=31536000, immutable";

struct MimeType {
  const char *ext;
  const char *type;
};

static const MimeType MIME_TYPES[] = {
  {".html", "text/html"},
  {".js", "text/javascript"},
  {".wasm", "application/wasm"},
  {".css", "text/css"},
  {".json", "application/json"},
  {".webmanifest", "application/manifest+json"},
  {".svg", "image/svg+xml"},
  {".png", "image/png"},
  {".ico", "image/x-icon"},
};

static char chunk[4096]; // httpd handles one request at a time

static const char *contentType(const char *path) {
  const char *ext = strrchr(path, '.');
  for (const MimeType &m : MIME_TYPES) {
    if (ext && strcmp(ext, m.ext) == 0) return m.type;
  }
  return "application/octet-stream";
}

static bool isHashed(const char *path) {
  return strncmp(path, "/assets/", 8) == 0;
}

static void setApiHeaders(httpd_req_t *req) {
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "Content-Type");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
}

static esp_err_t sendNoContent(httpd_req_t *req) {
  httpd_resp_set_status(req, "204 No Content");
  return httpd_resp_send(req, nullptr, 0);
}

static esp_err_t getState(httpd_req_t *req) {
  JsonDocument d;
  buildStateJson(d);
  char windowJson[sizeof(st.windowJson)];
  LOCK();
  strlcpy(windowJson, st.windowJson, sizeof(windowJson));
  UNLOCK();
  JsonDocument window;
  if (deserializeJson(window, windowJson)) {
    d["window"] = nullptr;
  } else {
    d["window"] = window;
  }
  char buf[1200];
  size_t len = serializeJson(d, buf, sizeof(buf));
  setApiHeaders(req);
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_send(req, buf, len);
}

static esp_err_t postSetting(httpd_req_t *req) {
  char key[16];
  char value[32];
  strlcpy(key, req->uri + strlen("/api/set/"), sizeof(key));
  key[strcspn(key, "?")] = 0;
  int len = httpd_req_recv(req, value, min(req->content_len, sizeof(value) - 1));
  value[max(len, 0)] = 0;
  setApiHeaders(req);
  if (!applySetting(key, value)) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "unknown key");
  publishState();
  return sendNoContent(req);
}

static esp_err_t optionsApi(httpd_req_t *req) {
  setApiHeaders(req);
  return sendNoContent(req);
}

// the app is stored as <name>.gz only; plain files still work for quick tests
static bool sendFile(httpd_req_t *req, const char *path) {
  char file[160];
  snprintf(file, sizeof(file), "%s.gz", path);
  bool gzipped = FFat.exists(file);
  if (!gzipped) strlcpy(file, path, sizeof(file));
  if (!gzipped && !FFat.exists(file)) return false;
  File f = FFat.open(file);
  if (!f || f.isDirectory()) return false;
  httpd_resp_set_type(req, contentType(path));
  httpd_resp_set_hdr(req, "Cache-Control", isHashed(path) ? CACHE_FOREVER : "no-cache");
  if (gzipped) httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
  if (req->method == HTTP_HEAD) {
    httpd_resp_send(req, nullptr, 0);
    return true;
  }
  size_t n;
  while ((n = f.read((uint8_t *)chunk, sizeof(chunk))) > 0) {
    if (httpd_resp_send_chunk(req, chunk, n) != ESP_OK) return true;
  }
  httpd_resp_send_chunk(req, nullptr, 0);
  return true;
}

static esp_err_t getFile(httpd_req_t *req) {
  char path[128];
  strlcpy(path, req->uri, sizeof(path));
  path[strcspn(path, "?#")] = 0;
  if (strncmp(path, "/api/", 5) == 0) return httpd_resp_send_404(req);
  if (strcmp(path, "/") == 0) strlcpy(path, "/index.html", sizeof(path));
  if (sendFile(req, path) || sendFile(req, "/index.html")) return ESP_OK;
  httpd_resp_set_type(req, "text/html");
  return httpd_resp_sendstr(req, NOT_UPLOADED_HTML);
}

static const httpd_uri_t ROUTES[] = {
  {.uri = "/api/state", .method = HTTP_GET, .handler = getState},
  {.uri = "/api/set/*", .method = HTTP_POST, .handler = postSetting},
  {.uri = "/api/*", .method = HTTP_OPTIONS, .handler = optionsApi},
  {.uri = "/*", .method = HTTP_GET, .handler = getFile},
  {.uri = "/*", .method = HTTP_HEAD, .handler = getFile},
};

void webSetup() {
  FFat.begin(true, "/ffat", 4);
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.stack_size = 8192;
  config.max_uri_handlers = 12;
  config.uri_match_fn = httpd_uri_match_wildcard;
  httpd_handle_t server = nullptr;
  if (httpd_start(&server, &config) != ESP_OK) return;
  for (const httpd_uri_t &route : ROUTES) httpd_register_uri_handler(server, &route);
}
