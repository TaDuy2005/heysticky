// AI Usage (ROADMAP "AI Usage", Figma 10*, 06x): Claude Code and Codex plan limits read by HeySticky Helper on a Mac.
// Pairing runs once over the USB cable (helper/heysticky_helper.py pair): the helper sends a 256-bit key, the SHA-256
// of its TLS certificate and the Mac's name; the Sticky keeps them only after a tap on Pair (10e).
// On Wi-Fi the Sticky connects over TLS, checks the helper's certificate against that fingerprint before it sends
// anything, then sends the key. The Mac is found by its own .local name (mDNS query only: the Sticky announces nothing),
// falling back to the last address. Flash: us_key, us_fp, us_port, us_host, us_ip, us_mac.
// Only while 10 is open: a worker task fetches every minute.
#pragma once
#include <NetworkClientSecure.h>
#include <mbedtls/base64.h>
#include <mdns.h>
#include "net.h"
#include "settings.h"
#include "usage_parse.h"

constexpr uint32_t US_EVERY_MS = 60000;      // calibration knob: how often the open screen asks the Mac
constexpr uint32_t US_RETRY_MS = 5000;       // calibration knob: a failed fetch tries again this soon
constexpr uint8_t US_FAILS_SHOWN = 3;        // failures in a row before 10b (Computer not found) shows
constexpr uint32_t US_PAIR_WAIT_MS = 85000;  // the helper waits 90 s for the tap
constexpr uint16_t US_CONNECT_MS = 6000;
constexpr uint32_t US_READ_MS = 35000;       // the helper may take ~30 s for its first reading

inline bool us_paired() { return cfg_get("us_key").length() == 64 && cfg_get("us_fp").length() == 64; }

// ---------- pairing over USB serial ----------
inline UsPairReq g_usReq;            // the helper's offer, waiting for Pair / Cancel on 10e
inline String g_usAskName;           // the Mac's name in that offer
inline volatile bool g_usAsk = false;
inline uint32_t g_usAskAt = 0;
inline bool g_usPairOpen = false;    // 10d is on screen: only then is an offer taken

inline void us_serial_line(const char *line) {
  if (!strcmp(line, "HEYSTICKY?")) { Serial.printf("HEYSTICKY HELLO %s\n", FW_VERSION); return; }
  if (strncmp(line, "HEYSTICKY PAIR ", 15)) return;
  UsPairReq r;
  if (!g_usPairOpen || g_usAsk) { Serial.println("HEYSTICKY NOTOPEN"); return; }
  if (!us_pair_parse(line, r)) { Serial.println("HEYSTICKY BAD"); return; }
  unsigned char name[72];
  size_t n = 0;
  if (mbedtls_base64_decode(name, sizeof name - 1, &n, (const unsigned char *)r.name64, strlen(r.name64))) n = 0;
  name[n] = 0;
  g_usReq = r;
  g_usAskName = n ? String((const char *)name) : String("Mac");
  g_usAskAt = millis();
  g_usAsk = true;
}

inline void us_serial_loop() {  // the helper's lines among anything else typed at the port
  static char buf[320];
  static size_t len = 0;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (len) { buf[len] = 0; us_serial_line(buf); len = 0; }
    } else if (len < sizeof buf - 1) buf[len++] = char(c);
    else len = 0;  // longer than any helper line: drop it
  }
}

// ---------- readings ----------
enum UsNet : uint8_t { USN_NONE, USN_OK, USN_NOTFOUND, USN_CERT, USN_FORGOT };
inline UsReading g_us;               // guarded by g_usLock (the worker writes it)
inline bool g_usHave = false;        // g_us holds a reading
inline UsNet g_usNet = USN_NONE;     // how the last fetch went
inline SemaphoreHandle_t g_usLock = nullptr;
inline volatile bool g_usRun = false, g_usDirty = false, g_usNow = false;
inline TaskHandle_t g_usTask = nullptr;

inline void us_forget() {
  for (const char *k : {"us_key", "us_fp", "us_port", "us_host", "us_ip", "us_mac"}) cfg_del(k);
  g_usRun = false;
  if (g_usLock) xSemaphoreTake(g_usLock, portMAX_DELAY);
  g_us = UsReading();
  g_usHave = false;
  g_usNet = USN_NONE;
  if (g_usLock) xSemaphoreGive(g_usLock);
}

inline void us_pair_answer(bool yes) {
  if (yes) {
    us_forget();
    cfg_set("us_key", g_usReq.key);
    cfg_set("us_fp", g_usReq.fp);
    cfg_set("us_port", String(g_usReq.port));
    cfg_set("us_host", g_usReq.host);
    cfg_set("us_ip", g_usReq.ip);
    cfg_set("us_mac", g_usAskName);
  }
  Serial.println(yes ? "HEYSTICKY PAIRED" : "HEYSTICKY CANCELLED");
  g_usAsk = false;
}

inline IPAddress us_resolve() {
  static bool mdnsUp = false;
  if (!mdnsUp) { const esp_err_t e = mdns_init(); mdnsUp = e == ESP_OK || e == ESP_ERR_INVALID_STATE; }
  String host = cfg_get("us_host");
  if (host.endsWith(".local")) host.remove(host.length() - 6);
  esp_ip4_addr_t a = {};
  if (mdnsUp && host.length() && mdns_query_a(host.c_str(), 2000, &a) == ESP_OK && a.addr) {
    const IPAddress ip(a.addr);
    if (ip.toString() != cfg_get("us_ip")) cfg_set("us_ip", ip.toString());
    return ip;
  }
  IPAddress ip;
  ip.fromString(cfg_get("us_ip"));
  Serial.printf("[usage] %s.local not answered (mdns %d), saved ip %s\n", host.c_str(), mdnsUp, ip.toString().c_str());
  return ip;
}

// One request to the paired helper. The key goes out only after the certificate matched the pinned fingerprint.
inline UsNet us_request(const char *method, const char *path, String *body) {
  const IPAddress ip = us_resolve();
  if (ip == IPAddress()) return USN_NOTFOUND;
  NetworkClientSecure c;
  c.setInsecure();  // no CA for a self-signed certificate: the fingerprint below is the check
  c.setTimeout(US_READ_MS);
  if (!c.connect(ip, cfg_get("us_port").toInt(), US_CONNECT_MS)) {
    Serial.printf("[usage] connect %s:%s failed\n", ip.toString().c_str(), cfg_get("us_port").c_str());
    return USN_NOTFOUND;
  }
  uint8_t fp[32];
  char hex[65];
  if (!c.getFingerprintSHA256(fp)) { c.stop(); return USN_CERT; }
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", fp[i]);
  if (cfg_get("us_fp") != hex) { c.stop(); Serial.println("[usage] certificate doesn't match: key not sent"); return USN_CERT; }
  c.printf("%s %s HTTP/1.0\r\nHost: heysticky-helper\r\nAuthorization: Bearer %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
           method, path, cfg_get("us_key").c_str());
  const String status = c.readStringUntil('\n');
  while (c.connected() || c.available()) {
    const String h = c.readStringUntil('\n');
    if (h.length() <= 1) break;  // blank line: headers done
  }
  if (body) *body = c.readString();
  c.stop();
  const int code = status.substring(9, 12).toInt();
  if (code != 200) Serial.printf("[usage] reply \"%s\"\n", status.c_str());
  return code == 200 ? USN_OK : code == 404 ? USN_FORGOT : USN_NOTFOUND;
}

inline void us_task(void *) {
  uint32_t last = 0;
  bool first = true;
  uint8_t fails = 0;
  while (g_usRun) {
    if (first || g_usNow || millis() - last >= (fails && fails < US_FAILS_SHOWN ? US_RETRY_MS : US_EVERY_MS)) {
      first = false;
      g_usNow = false;
      last = millis();
      String body;
      UsReading u;
      UsNet r = us_request("GET", "/usage", &body);
      if (r == USN_OK && !us_parse(body.c_str(), u)) { r = USN_NOTFOUND; Serial.printf("[usage] unreadable reply (%u bytes)\n", body.length()); }
      fails = r == USN_NOTFOUND ? min<uint8_t>(fails + 1, US_FAILS_SHOWN) : 0;  // a slip right after Wi-Fi joins: retry soon, keep "Connecting…"
      xSemaphoreTake(g_usLock, portMAX_DELAY);
      if (r != USN_NOTFOUND || fails == US_FAILS_SHOWN) g_usNet = r;
      if (r == USN_OK) { g_us = u; g_usHave = true; }
      xSemaphoreGive(g_usLock);
      g_usDirty = true;
      Serial.printf("[usage] fetch %d, claude %d, codex %d\n", r, u.claude.state, u.codex.state);
    }
    vTaskDelay(pdMS_TO_TICKS(250));
  }
  Serial.println("[usage] stopped");
  g_usTask = nullptr;
  vTaskDelete(nullptr);
}

// Runs while 10 is open (and paired, with Wi-Fi); stops when it closes.
inline void usage_run(bool want) {
  if (!g_usLock) g_usLock = xSemaphoreCreateMutex();
  want = want && us_paired() && WiFi.status() == WL_CONNECTED;
  if (want && !g_usTask) {
    g_usRun = true;
    xTaskCreatePinnedToCore(us_task, "usage", 8192, nullptr, 1, &g_usTask, 0);
  } else if (!want) g_usRun = false;
}

inline void usage_now(UsReading &u, bool &have, UsNet &net) {  // a copy for drawing
  if (!g_usLock) { have = false; net = USN_NONE; return; }
  xSemaphoreTake(g_usLock, portMAX_DELAY);
  u = g_us;
  have = g_usHave;
  net = g_usNet;
  xSemaphoreGive(g_usLock);
}

// ---------- phone page (06x, 06x1) ----------
inline const char *us_state_word(UsState s) {
  return s == US_OK ? "ok" : s == US_SIGNIN ? "signin" : s == US_MISSING ? "missing" : s == US_ERROR ? "error" : "";
}

inline void api_usage() {
  JsonDocument d;
  d["paired"] = us_paired();
  d["mac"] = cfg_get("us_mac");
  UsReading u;
  bool have;
  UsNet net;
  usage_now(u, have, net);
  d["at"] = have ? u.at : 0;
  d["claude"] = us_state_word(u.claude.state);
  d["codex"] = us_state_word(u.codex.state);
  d["reached"] = net == USN_OK;
  String out;
  serializeJson(d, out);
  g_web.send(200, "application/json", out);
}

inline void api_usage_unpair() {  // the bin on 06x1: tell the helper, then forget it here either way
  if (us_paired() && WiFi.status() == WL_CONNECTED) us_request("POST", "/unpair", nullptr);
  us_forget();
  api_reply(200, "OK");
}

inline void usage_routes() {
  g_web.on("/api/usage", HTTP_GET, api_usage);
  g_web.on("/api/usage/unpair", HTTP_POST, api_usage_unpair);
}
