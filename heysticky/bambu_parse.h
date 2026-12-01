// Bambu Lab Monitor (09*): Bambu cloud MQTT reports -> what the screen shows, plus the sign-in reply.
// No I/O here, so tools/bambu_test.cpp checks it on the Mac. Field names follow ha-bambulab (pybambu models.py).
// Reports are partial: a key that is missing keeps its last value, so merge every message into one state.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <ArduinoJson.h>
#include "lang.h"

constexpr int BAMBU_NONE = -999;  // a temperature not reported yet

struct BambuTray {
  int remain = -1;     // percent left, -1 = unknown (no Bambu RFID, or "Update remaining filament" off)
  char type[10] = "";  // "PLA", "PETG"…; "" = empty slot
};

struct BambuState {
  char state[10] = "";  // print.gcode_state: IDLE PREPARE SLICING RUNNING PAUSE FINISH FAILED (INIT, OFFLINE)
  int stage = -1;       // print.stg_cur, the step while preparing or paused
  int percent = -1, minutes = -1, layer = -1, layers = -1;
  int nozzle = BAMBU_NONE, nozzleT = 0, bed = BAMBU_NONE, bedT = 0, chamber = BAMBU_NONE;
  char job[64] = "";    // subtask_name
  char task[24] = "";   // task_id: a new one means a new picture
  int amsTemp = BAMBU_NONE, amsHum = -1;  // °C; percent (-1 = this AMS only reports a 1-5 level)
  bool ams = false;     // an AMS reported
  int slot = -1;        // AMS 0 slot feeding the nozzle, -1 none / external spool / another AMS
  BambuTray tray[4];
  int air = -1;         // print.device.airduct.modeCur: 0 cooling, 1 heating (P2S, H2 series)
};

// Numbers come as numbers or strings ("humidity": "4", "temp": "26.3").
inline bool bambu_num(JsonVariantConst v, double &out) {
  if (v.is<double>() || v.is<long>()) { out = v.as<double>(); return true; }
  if (v.is<const char *>()) {
    const char *s = v.as<const char *>();
    char *end = nullptr;
    out = strtod(s, &end);
    return end && end != s;
  }
  return false;
}
inline void bambu_int(JsonVariantConst v, int &out) { double d; if (bambu_num(v, d)) out = int(lround(d)); }
inline void bambu_str(JsonVariantConst v, char *out, size_t n) {
  if (!v.is<const char *>()) return;
  snprintf(out, n, "%s", v.as<const char *>());
}
// New firmware packs current | target << 16 into one number.
inline void bambu_packed(JsonVariantConst v, int &cur, int &target) {
  double d;
  if (!bambu_num(v, d)) return;
  const long p = long(d);
  cur = int(p & 0xFFFF);
  target = int((p >> 16) & 0xFFFF);
}

// One "print" object from device/<serial>/report.
inline void bambu_merge(BambuState &s, JsonObjectConst p) {
  bambu_str(p["gcode_state"], s.state, sizeof s.state);
  bambu_int(p["stg_cur"], s.stage);
  bambu_int(p["mc_percent"], s.percent);
  bambu_int(p["mc_remaining_time"], s.minutes);
  bambu_int(p["layer_num"], s.layer);
  bambu_int(p["total_layer_num"], s.layers);
  bambu_str(p["subtask_name"], s.job, sizeof s.job);
  bambu_str(p["task_id"], s.task, sizeof s.task);

  JsonObjectConst dev = p["device"];
  int unused;
  // Nozzle: device.extruder.info[id 0].temp (packed), else nozzle_temper / nozzle_target_temper.
  bool nozzle = false;
  for (JsonObjectConst e : dev["extruder"]["info"].as<JsonArrayConst>())
    if (e["id"].as<int>() == 0 && !e["temp"].isNull()) { bambu_packed(e["temp"], s.nozzle, s.nozzleT); nozzle = true; }
  if (!nozzle) { bambu_int(p["nozzle_temper"], s.nozzle); bambu_int(p["nozzle_target_temper"], s.nozzleT); }
  if (!dev["bed"]["info"]["temp"].isNull()) bambu_packed(dev["bed"]["info"]["temp"], s.bed, s.bedT);
  else { bambu_int(p["bed_temper"], s.bed); bambu_int(p["bed_target_temper"], s.bedT); }
  if (!dev["ctc"]["info"]["temp"].isNull()) bambu_packed(dev["ctc"]["info"]["temp"], s.chamber, unused);
  else bambu_int(p["chamber_temper"], s.chamber);
  bambu_int(dev["airduct"]["modeCur"], s.air);

  JsonObjectConst ams = p["ams"];
  JsonObjectConst a0 = ams["ams"][0];
  if (!a0.isNull()) {
    s.ams = true;
    double t;
    if (bambu_num(a0["temp"], t) && t > 0) s.amsTemp = int(lround(t));
    bambu_int(a0["humidity_raw"], s.amsHum);
    for (JsonObjectConst tr : a0["tray"].as<JsonArrayConst>()) {
      int id = -1;
      bambu_int(tr["id"], id);
      if (id < 0 || id > 3) continue;
      BambuTray &b = s.tray[id];
      if (tr.size() <= 1) { b = BambuTray(); continue; }  // {"id":"2"} alone = nothing loaded
      bambu_int(tr["remain"], b.remain);
      bambu_str(tr["tray_type"], b.type, sizeof b.type);
    }
  }
  if (!ams["tray_now"].isNull()) {
    int n = 255;
    bambu_int(ams["tray_now"], n);
    s.slot = n < 4 ? n : -1;  // 0-3 AMS 0; 4-15 other AMS units; 254 external spool; 255 none
  }
}

// ---------- what the screen says ----------
inline bool bambu_is(const BambuState &s, const char *st) { return strcmp(s.state, st) == 0; }

// The pill (top right). "" before the first report.
inline const char *bambu_label(const BambuState &s) {
  if (bambu_is(s, "IDLE")) return TR("Idle", "Đang chờ");
  if (bambu_is(s, "PREPARE")) return TR("Preparing", "Chuẩn bị");
  if (bambu_is(s, "SLICING")) return TR("Slicing", "Cắt lớp");
  if (bambu_is(s, "RUNNING")) return TR("Printing", "Đang in");
  if (bambu_is(s, "PAUSE")) return TR("Paused", "Tạm dừng");
  if (bambu_is(s, "FINISH")) return TR("Finished", "Đã xong");
  if (bambu_is(s, "FAILED")) return TR("Failed", "Lỗi");
  if (bambu_is(s, "OFFLINE")) return TR("Offline", "Ngoại tuyến");
  return TR("Connecting", "Đang kết nối");
}

// The print layout (picture, percent, bar) or the "Not printing" layout.
inline bool bambu_printing(const BambuState &s) {
  return bambu_is(s, "RUNNING") || bambu_is(s, "PREPARE") || bambu_is(s, "PAUSE") || bambu_is(s, "SLICING") ||
         bambu_is(s, "FINISH") || bambu_is(s, "FAILED");
}

// print.stg_cur names for the steps worth showing (ha-bambulab CURRENT_STAGE_IDS); "" = show the file name.
inline const char *bambu_stage(int id) {
  switch (id) {
    case 1: return TR("Auto bed leveling", "Tự cân bàn");
    case 2: return TR("Preheating bed", "Làm nóng bàn in");
    case 3: return TR("Vibration compensation", "Bù rung");
    case 4: return TR("Changing filament", "Đổi sợi nhựa");
    case 6: return TR("Paused: filament ran out", "Dừng: hết sợi");
    case 7: return TR("Heating nozzle", "Làm nóng đầu phun");
    case 8: return TR("Calibrating extrusion", "Hiệu chỉnh đùn");
    case 9: return TR("Scanning bed", "Quét mặt bàn");
    case 10: return TR("Checking first layer", "Kiểm tra lớp đầu");
    case 11: return TR("Identifying plate", "Nhận diện bàn in");
    case 13: return TR("Homing", "Về gốc");
    case 14: return TR("Cleaning nozzle", "Làm sạch đầu phun");
    case 16: return TR("Paused by you", "Bạn đã tạm dừng");
    case 17: return TR("Paused: front cover", "Dừng: nắp trước");
    case 20: return TR("Paused: nozzle temperature", "Dừng: nhiệt đầu phun");
    case 21: return TR("Paused: bed temperature", "Dừng: nhiệt bàn in");
    case 22: return TR("Unloading filament", "Rút sợi nhựa");
    case 24: return TR("Loading filament", "Nạp sợi nhựa");
    case 26: return TR("Paused: AMS lost", "Dừng: mất AMS");
    case 29: return TR("Cooling chamber", "Làm mát buồng in");
    case 34: return TR("Paused: first layer error", "Dừng: lỗi lớp đầu");
    case 35: return TR("Paused: nozzle clog", "Dừng: tắc đầu phun");
    case 49: return TR("Heating chamber", "Làm nóng buồng in");
    case 54: return TR("Waiting for bed temperature", "Chờ nhiệt bàn in");
    case 77: return TR("Preparing AMS", "Chuẩn bị AMS");
    default: return "";
  }
}

// The line under the percent: the step while preparing or paused, otherwise the file name.
inline std::string bambu_detail(const BambuState &s) {
  if (bambu_is(s, "PREPARE") || bambu_is(s, "PAUSE")) {
    const char *st = bambu_stage(s.stage);
    if (*st) return st;
  }
  return s.job;
}

// "1h 52m" / "1g 52p"; under an hour "52m".
inline std::string bambu_duration(int minutes) {
  if (minutes < 0) return "--";
  char b[24];
  if (minutes < 60) snprintf(b, sizeof b, "%d%s", minutes, TR("m", "p"));
  else snprintf(b, sizeof b, "%d%s %d%s", minutes / 60, TR("h", "g"), minutes % 60, TR("m", "p"));
  return b;
}

inline std::string bambu_deg(int c) { return c == BAMBU_NONE ? std::string("--") : std::to_string(c) + "°C"; }

// ---------- Bambu cloud sign-in (api.bambulab.com/v1/user-service/user/login) ----------
enum BambuLogin : uint8_t { BL_TOKEN, BL_CODE, BL_TFA, BL_WRONG, BL_ERROR };

// The login reply: a token, or which code Bambu wants next.
inline BambuLogin bambu_login_reply(int http, const char *body, std::string &token, std::string &tfaKey) {
  JsonDocument d;
  if (deserializeJson(d, body)) return http == 400 && strstr(body, "ncorrect") ? BL_WRONG : BL_ERROR;
  const char *t = d["accessToken"] | "";
  if (*t) { token = t; return BL_TOKEN; }
  const char *type = d["loginType"] | "";
  if (!strcmp(type, "verifyCode")) return BL_CODE;
  if (!strcmp(type, "tfa")) { tfaKey = d["tfaKey"] | ""; return BL_TFA; }
  if (http == 400) return BL_WRONG;  // wrong password, or a wrong / expired code ({"code": 1 or 2})
  return BL_ERROR;
}

// MQTT user name "u_<uid>": the "username" claim in the token's JWT payload. "" if the token is not a JWT.
inline std::string bambu_jwt_user(const std::string &token) {
  const size_t a = token.find('.'), b = token.find('.', a + 1);
  if (a == std::string::npos || b == std::string::npos) return "";
  std::string in = token.substr(a + 1, b - a - 1), out;
  int val = 0, bits = -8;
  for (char c : in) {
    int v;
    if (c >= 'A' && c <= 'Z') v = c - 'A';
    else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
    else if (c >= '0' && c <= '9') v = c - '0' + 52;
    else if (c == '-' || c == '+') v = 62;
    else if (c == '_' || c == '/') v = 63;
    else break;  // padding
    val = (val << 6) | v;
    bits += 6;
    if (bits >= 0) { out += char((val >> bits) & 0xFF); bits -= 8; }
  }
  JsonDocument d;
  if (deserializeJson(d, out)) return "";
  return d["username"] | "";
}
