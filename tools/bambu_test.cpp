// Host check for heysticky/bambu_parse.h. Run from the repo root (ArduinoJson comes from the pinned Arduino profile):
//   c++ -std=c++17 -I heysticky -I "$(ls -d ~/Library/Arduino15/internal/ArduinoJson_7.4.3_*/ArduinoJson/src)" \
//       tools/bambu_test.cpp -o /tmp/bambu_test && /tmp/bambu_test
#include <cassert>
#include <cstdio>
#include "bambu_parse.h"

static void merge(BambuState &s, const char *json) {
  JsonDocument d;
  assert(!deserializeJson(d, json));
  bambu_merge(s, d["print"].as<JsonObjectConst>());
}

int main() {
  BambuState s;
  assert(!strcmp(bambu_label(s), "Connecting"));
  assert(!bambu_printing(s));

  // pushall from new firmware: packed temps under "device", AMS 2 Pro with humidity_raw
  merge(s, R"({"print":{"gcode_state":"RUNNING","stg_cur":0,"mc_percent":64,"mc_remaining_time":112,
    "layer_num":142,"total_layer_num":386,"subtask_name":"fox_lowpoly","task_id":"123456",
    "device":{"extruder":{"info":[{"id":0,"temp":14418139}]},"bed":{"info":{"temp":4259905}},
              "ctc":{"info":{"temp":38}},"airduct":{"modeCur":0}},
    "ams":{"tray_now":"1","ams":[{"id":"0","humidity":"4","humidity_raw":"21","temp":"26.3",
      "tray":[{"id":"0","remain":82,"tray_type":"PLA"},{"id":"1","remain":47,"tray_type":"PETG"},
              {"id":"2","remain":12,"tray_type":"PLA"},{"id":"3","remain":-1,"tray_type":"TPU"}]}]}}})");
  assert(!strcmp(bambu_label(s), "Printing") && bambu_printing(s));
  assert(s.percent == 64 && s.minutes == 112 && s.layer == 142 && s.layers == 386);
  assert(s.nozzle == 219 && s.nozzleT == 220);  // 14418139 = 220 << 16 | 219
  assert(s.bed == 65 && s.bedT == 65 && s.chamber == 38 && s.air == 0);
  assert(s.ams && s.amsTemp == 26 && s.amsHum == 21 && s.slot == 1);
  assert(s.tray[0].remain == 82 && !strcmp(s.tray[1].type, "PETG") && s.tray[3].remain == -1);
  assert(bambu_detail(s) == "fox_lowpoly");
  assert(bambu_duration(s.minutes) == "1h 52m" && bambu_duration(52) == "52m" && bambu_duration(-1) == "--");
  assert(bambu_deg(s.nozzle) == "219°C" && bambu_deg(BAMBU_NONE) == "--");

  // a partial update keeps everything it doesn't mention
  merge(s, R"({"print":{"mc_percent":65,"layer_num":143}})");
  assert(s.percent == 65 && s.layer == 143 && s.nozzle == 219 && s.tray[1].remain == 47 && !strcmp(s.job, "fox_lowpoly"));

  // old firmware: plain temperature keys
  BambuState old;
  merge(old, R"({"print":{"gcode_state":"PREPARE","stg_cur":7,"nozzle_temper":180.4,"nozzle_target_temper":220,
    "bed_temper":59.6,"bed_target_temper":60,"chamber_temper":31,"subtask_name":"cube"}})");
  assert(old.nozzle == 180 && old.nozzleT == 220 && old.bed == 60 && old.bedT == 60 && old.chamber == 31);
  assert(bambu_detail(old) == "Heating nozzle");  // the step, not the file, while preparing
  assert(!strcmp(bambu_label(old), "Preparing"));
  merge(old, R"({"print":{"gcode_state":"PAUSE","stg_cur":999}})");
  assert(bambu_detail(old) == "cube");  // unknown step: the file name

  // empty slot, external spool, the 1-5 humidity level only
  merge(s, R"({"print":{"ams":{"tray_now":"254","ams":[{"id":"0","humidity":"3","temp":"0.0","tray":[{"id":"2"}]}]}}})");
  assert(s.slot == -1 && s.tray[2].type[0] == 0 && s.tray[2].remain == -1 && s.amsTemp == 26);

  merge(s, R"({"print":{"gcode_state":"IDLE"}})");
  assert(!bambu_printing(s) && !strcmp(bambu_label(s), "Idle"));

  // Vietnamese
  g_vi = true;
  assert(!strcmp(bambu_label(s), "Đang chờ") && bambu_duration(112) == "1g 52p");
  g_vi = false;

  // sign-in replies
  std::string tok, tfa;
  assert(bambu_login_reply(200, R"({"accessToken":"abc","refreshToken":"r"})", tok, tfa) == BL_TOKEN && tok == "abc");
  assert(bambu_login_reply(200, R"({"accessToken":"","loginType":"verifyCode"})", tok, tfa) == BL_CODE);
  assert(bambu_login_reply(200, R"({"accessToken":"","loginType":"tfa","tfaKey":"k1"})", tok, tfa) == BL_TFA && tfa == "k1");
  assert(bambu_login_reply(400, R"({"code":2,"error":"Incorrect code"})", tok, tfa) == BL_WRONG);
  assert(bambu_login_reply(400, "Incorrect password", tok, tfa) == BL_WRONG);
  assert(bambu_login_reply(500, "oops", tok, tfa) == BL_ERROR);

  // {"username":"u_1234567890"} base64url, no padding
  assert(bambu_jwt_user("eyJhbGciOiJIUzI1NiJ9.eyJ1c2VybmFtZSI6InVfMTIzNDU2Nzg5MCJ9.sig") == "u_1234567890");
  assert(bambu_jwt_user("not-a-jwt") == "");

  puts("bambu_test: all passed");
}
