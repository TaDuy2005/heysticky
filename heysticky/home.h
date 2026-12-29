// Home layout & art model helpers (no Arduino/display I/O; host-checked by tools/home_test.cpp).
#pragma once
#include <math.h>
#include <stdint.h>
#include "lang.h"
#include "todo.h"

enum HomeLayout : uint8_t { HL_ORIGINAL = 0, HL_ALMANAC = 1, HL_STICKY = 2, HL_FLAP = 3, HL_COUNT = 4 };
enum HomeArt : uint8_t { HA_CHIBI_CAT = 0, HA_SKETCH_CAT = 1, HA_CHIBI_XMAS = 2, HA_SKETCH_XMAS = 3, HA_TOAST = 4, HA_SNAIL = 5, HA_COUNT = 6 };
enum CelestialPhase : uint8_t { CP_DAY = 0, CP_TWILIGHT = 1, CP_NIGHT = 2 };

inline HomeLayout home_layout_clamp(int v) { return v >= 0 && v < HL_COUNT ? HomeLayout(v) : HL_ORIGINAL; }
inline HomeArt home_art_clamp(int v) { return v >= 0 && v < HA_COUNT ? HomeArt(v) : HA_CHIBI_CAT; }

inline const char *home_layout_name(HomeLayout l) {
  static const char *const EN[] = {"Original", "Desk Almanac", "Paper Sticky", "Split-Flap & Stamp"};
  static const char *const VI[] = {"Mặc định", "Lịch bàn", "Giấy nhớ", "Đồng hồ lật"};
  return TR(EN[home_layout_clamp(l)], VI[home_layout_clamp(l)]);
}

inline const char *home_layout_desc(HomeLayout l) {
  static const char *const EN[] = {
    "Classic centered clock & cards",
    "Sun-to-Moon arc & sticky pocket",
    "Compact bar & illustrated sticky",
    "Bold split-flap clock & ticket",
  };
  static const char *const VI[] = {
    "Đồng hồ giữa & thẻ cổ điển",
    "Vòng cung Nhật Nguyệt & giấy nhớ",
    "Thanh gọn & giấy nhớ minh hoạ",
    "Đồng hồ lật lớn & vé thời tiết",
  };
  return TR(EN[home_layout_clamp(l)], VI[home_layout_clamp(l)]);
}

inline const char *home_art_name(HomeArt a) {
  static const char *const EN[] = {"Chibi Cat", "Sketch Cat", "Chibi Xmas", "Sketch Xmas", "Toast", "Snail"};
  static const char *const VI[] = {"Mèo Chibi", "Mèo phác thảo", "Giáng sinh Chibi", "Giáng sinh nét mực", "Bánh mì nướng", "Ốc sên"};
  return TR(EN[home_art_clamp(a)], VI[home_art_clamp(a)]);
}

inline const char *home_art_caption(HomeArt a) {
  static const char *const EN[] = {
    "held down by cat", "held down by cat", "decorating (helping)",
    "decorating (helping)", "fresh thought", "urgent-ish~",
  };
  static const char *const VI[] = {
    "mèo đang giữ giấy", "mèo đang giữ giấy", "đang phụ trang trí",
    "đang phụ trang trí", "ý tưởng mới ra lò", "gấp vừa vừa thôi~",
  };
  return TR(EN[home_art_clamp(a)], VI[home_art_clamp(a)]);
}

// Time-of-day greeting for Desk Almanac / Paper Sticky; falls back to Hello when clock isn't set (hour < 0).
inline String home_greeting(int hour, const String &name) {
  const char *g = hour < 0 ? TR("Hello", "Xin chào")
    : hour >= 5 && hour < 12 ? TR("Good morning", "Chào buổi sáng")
    : hour >= 12 && hour < 18 ? TR("Good afternoon", "Chào buổi chiều")
    : hour >= 18 && hour < 22 ? TR("Good evening", "Chào buổi tối")
    : TR("Good night", "Ngủ ngon nhé");
  return name.length() ? String(g) + ", " + name : String(g);
}

// 24h celestial cycle starting at 06:00 sunrise (0..24h): 0..12 = daylight above horizon, 12..24 = night below horizon.
inline float celestial_cycle(float hour24) {
  float h = fmodf(hour24, 24.0f);
  if (h < 0) h += 24.0f;
  float c = h - 6.0f;
  return c < 0 ? c + 24.0f : c;
}

inline CelestialPhase celestial_phase(float hour24) {
  float h = fmodf(hour24, 24.0f);
  if (h < 0) h += 24.0f;
  if ((h >= 17.25f && h <= 18.75f) || (h >= 5.25f && h <= 6.5f)) return CP_TWILIGHT;
  if (h > 6.5f && h < 17.25f) return CP_DAY;
  return CP_NIGHT;
}

inline void celestial_point(float cycleH, float xStart, float xEnd, float yHor, float ampDay, float ampNight, float &x, float &y) {
  x = xStart + (cycleH / 24.0f) * (xEnd - xStart);
  if (cycleH <= 12.0f) y = yHor - sinf((cycleH / 12.0f) * float(M_PI)) * ampDay;
  else y = yHor + sinf(((cycleH - 12.0f) / 12.0f) * float(M_PI)) * ampNight;
}

// Split "9:41 AM" -> hPad="09", mPad="41", ap="AM"; 24-hour "09:41" -> ap=""; "--:--" -> "--", "--", "".
inline void home_split_clock(const String &clock, String &hm, String &hPad, String &mPad, String &ap) {
  const int sp = clock.indexOf(' ');
  hm = sp < 0 ? clock : clock.substring(0, sp);
  ap = sp < 0 ? String("") : clock.substring(sp + 1);
  const int co = hm.indexOf(':');
  if (co < 0) { hPad = "--"; mPad = "--"; return; }
  hPad = hm.substring(0, co);
  if (hPad.length() == 1) hPad = "0" + hPad;
  mPad = hm.substring(co + 1);
}

// Open tasks due today (timed first by time, then all-day), matching todo_due_today().
inline std::vector<int> home_today_tasks(const std::vector<Task> &ts, const String &now) {
  std::vector<int> timed, allday;
  if (now.length() < 10) return timed;
  const String day = now.substring(0, 10);
  for (int i = 0; i < int(ts.size()); i++) {
    if (!ts[i].task || ts[i].done || !ts[i].due.startsWith(day)) continue;
    (ts[i].due.length() == 16 ? timed : allday).push_back(i);
  }
  std::stable_sort(timed.begin(), timed.end(), [&](int a, int b) { return ts[a].due < ts[b].due; });
  timed.insert(timed.end(), allday.begin(), allday.end());
  return timed;
}
