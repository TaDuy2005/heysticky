// AI Usage (Figma 10*): HeySticky Helper's JSON -> what the ring screens show, and the words for windows and times.
// No I/O here, so tools/usage_test.cpp checks it on the Mac.
// JSON (helper/heysticky_helper.py): {"v":1,"at":epoch,"mac":"…","claude":{"state":"ok","plan":"Pro","w":[[mins,pct,reset]…]},"codex":{…}}
#pragma once
#include <cstdio>
#include <cstring>
#include <ctime>
#include <ArduinoJson.h>

enum UsState : uint8_t { US_NONE, US_OK, US_SIGNIN, US_MISSING, US_ERROR };

struct UsWindow { int mins = 0, pct = 0; long reset = 0; };  // reset 0 = the window hasn't started
struct UsProvider { UsState state = US_NONE; char plan[16] = ""; UsWindow w[2]; int n = 0; };
struct UsReading { long at = 0; char mac[48] = ""; UsProvider claude, codex; };

inline UsState us_state(const char *s) {
  if (!s) return US_NONE;
  if (!strcmp(s, "ok")) return US_OK;
  if (!strcmp(s, "signin")) return US_SIGNIN;
  if (!strcmp(s, "missing")) return US_MISSING;
  return US_ERROR;
}

inline void us_provider(JsonObjectConst o, UsProvider &p) {
  p = UsProvider();
  p.state = us_state(o["state"] | (const char *)nullptr);
  snprintf(p.plan, sizeof p.plan, "%s", o["plan"] | "");
  for (JsonArrayConst w : o["w"].as<JsonArrayConst>()) {
    if (p.n == 2 || w.size() < 3) break;
    const int pct = w[1] | 0;
    p.w[p.n++] = {w[0] | 0, pct < 0 ? 0 : pct > 100 ? 100 : pct, w[2] | 0L};
  }
  if (p.state == US_OK && !p.n) p.state = US_SIGNIN;  // no figures to show
}

inline bool us_parse(const char *json, UsReading &r) {
  JsonDocument d;
  if (deserializeJson(d, json) || (d["v"] | 0) != 1) return false;
  r = UsReading();
  r.at = d["at"] | 0L;
  snprintf(r.mac, sizeof r.mac, "%s", d["mac"] | "");
  us_provider(d["claude"], r.claude);
  us_provider(d["codex"], r.codex);
  return true;
}

// "5-hour", "Weekly", "30-day" (Figma 10, 10a).
inline const char *us_window_name(int mins, bool vi, char *buf, size_t n) {
  if (mins == 10080) return vi ? "Hằng tuần" : "Weekly";
  if (mins >= 1440 && mins % 1440 == 0) snprintf(buf, n, vi ? "%d ngày" : "%d-day", mins / 1440);
  else if (mins >= 60 && mins % 60 == 0) snprintf(buf, n, vi ? "%d giờ" : "%d-hour", mins / 60);
  else snprintf(buf, n, vi ? "%d phút" : "%d-min", mins);
  return buf;
}

// Time to the reset: "38m", "2h 14m", "2d 17h" (VI "38p", "2g 14p", "2n 17g"). Rounded up to the minute.
inline const char *us_left(long secs, bool vi, char *buf, size_t n) {
  const long m = secs <= 0 ? 0 : (secs + 59) / 60;
  if (m < 60) snprintf(buf, n, vi ? "%ldp" : "%ldm", m);
  else if (m < 24 * 60) snprintf(buf, n, vi ? "%ldg %ldp" : "%ldh %ldm", m / 60, m % 60);
  else snprintf(buf, n, vi ? "%ldn %ldg" : "%ldd %ldh", m / 1440, m % 1440 / 60);
  return buf;
}

// The reset as a clock time: "at 4:10 PM" within the next 24 h, else "Sat 7:00 AM" (VI "lúc 4:10 PM", "T7 7:00 AM").
inline const char *us_when(const tm &reset, long secsLeft, bool vi, char *buf, size_t n) {
  static const char *EN[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  static const char *VI[] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};
  const int h = reset.tm_hour % 12 ? reset.tm_hour % 12 : 12;
  const char *ap = reset.tm_hour < 12 ? "AM" : "PM";
  if (secsLeft < 24 * 3600) snprintf(buf, n, vi ? "lúc %d:%02d %s" : "at %d:%02d %s", h, reset.tm_min, ap);
  else snprintf(buf, n, "%s %d:%02d %s", (vi ? VI : EN)[reset.tm_wday], h, reset.tm_min, ap);
  return buf;
}

// "Updated 1 min ago" (VI "Cập nhật 1 phút trước").
inline const char *us_ago(long secs, bool vi, char *buf, size_t n) {
  if (secs < 60) snprintf(buf, n, vi ? "Cập nhật vừa xong" : "Updated just now");
  else if (secs < 3600) snprintf(buf, n, vi ? "Cập nhật %ld phút trước" : "Updated %ld min ago", secs / 60);
  else if (secs < 86400) snprintf(buf, n, vi ? "Cập nhật %ld giờ trước" : "Updated %ld h ago", secs / 3600);
  else snprintf(buf, n, vi ? "Cập nhật %ld ngày trước" : "Updated %ld d ago", secs / 86400);
  return buf;
}

// Pairing line from the helper over USB: "HEYSTICKY PAIR <key hex64> <cert sha256 hex64> <port> <host> <ip> <name b64>".
struct UsPairReq { char key[65] = "", fp[65] = "", host[64] = "", ip[16] = "", name64[96] = ""; int port = 0; };

inline bool us_hex64(const char *s) {
  if (strlen(s) != 64) return false;
  for (const char *c = s; *c; c++)
    if (!((*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'f'))) return false;
  return true;
}

inline bool us_pair_parse(const char *line, UsPairReq &p) {
  p = UsPairReq();
  const int got = sscanf(line, "HEYSTICKY PAIR %64s %64s %d %63s %15s %95s", p.key, p.fp, &p.port, p.host, p.ip, p.name64);
  return got == 6 && us_hex64(p.key) && us_hex64(p.fp) && p.port > 0 && p.port < 65536;
}
