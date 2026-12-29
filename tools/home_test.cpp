// Host check for heysticky/home.h. Run from the repo root:
//   c++ -std=c++17 -I heysticky tools/home_test.cpp -o /tmp/home_test && /tmp/home_test
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

struct String : std::string {
  String() {}
  String(const char *s) : std::string(s) {}
  String(const std::string &s) : std::string(s) {}
  String(int n) : std::string(std::to_string(n)) {}
  unsigned length() const { return unsigned(size()); }
  String substring(size_t a, size_t b = npos) const { return a >= size() ? "" : String(substr(a, b == npos ? npos : b - a)); }
  int lastIndexOf(const char *s) const { auto p = rfind(s); return p == npos ? -1 : int(p); }
  int indexOf(char c, size_t from = 0) const { auto p = find(c, from); return p == npos ? -1 : int(p); }
  bool startsWith(const String &s) const { return rfind(s, 0) == 0; }
  bool endsWith(const char *s) const { std::string t(s); return size() >= t.size() && compare(size() - t.size(), t.size(), t) == 0; }
  long toInt() const { return atol(c_str()); }
  void trim() {
    const auto a = find_first_not_of(" \t\r\n"), b = find_last_not_of(" \t\r\n");
    *this = a == npos ? String("") : String(substr(a, b - a + 1));
  }
};
inline String operator+(const String &a, const String &b) { return String(static_cast<const std::string &>(a) + static_cast<const std::string &>(b)); }
inline String operator+(const String &a, const char *b) { return String(static_cast<const std::string &>(a) + static_cast<const std::string &>(b)); }
inline String operator+(const char *a, const String &b) { return String(a + static_cast<const std::string &>(b)); }

#include "home.h"

int main() {
  // Clamping out-of-range NVS values falls back to defaults
  assert(home_layout_clamp(-1) == HL_ORIGINAL && home_layout_clamp(99) == HL_ORIGINAL);
  assert(home_layout_clamp(2) == HL_STICKY && home_layout_clamp(3) == HL_FLAP);
  assert(home_art_clamp(-1) == HA_CHIBI_CAT && home_art_clamp(6) == HA_CHIBI_CAT);
  assert(home_art_clamp(5) == HA_SNAIL);

  // EN & VI greetings across 24h
  g_vi = false;
  assert(home_greeting(-1, "") == "Hello");
  assert(home_greeting(9, "Duy") == "Good morning, Duy");
  assert(home_greeting(14, "Duy") == "Good afternoon, Duy");
  assert(home_greeting(19, "Duy") == "Good evening, Duy");
  assert(home_greeting(23, "Duy") == "Good night, Duy");
  g_vi = true;
  assert(home_greeting(9, "Duy") == "Chào buổi sáng, Duy");
  assert(home_greeting(23, "") == "Ngủ ngon nhé");
  g_vi = false;

  // Celestial cycle & phase transitions
  assert(fabsf(celestial_cycle(6.0f) - 0.0f) < 1e-4f);
  assert(fabsf(celestial_cycle(18.0f) - 12.0f) < 1e-4f);
  assert(fabsf(celestial_cycle(0.0f) - 18.0f) < 1e-4f);
  assert(celestial_phase(9.68f) == CP_DAY);
  assert(celestial_phase(18.0f) == CP_TWILIGHT);
  assert(celestial_phase(6.0f) == CP_TWILIGHT);
  assert(celestial_phase(22.5f) == CP_NIGHT);
  assert(celestial_phase(2.0f) == CP_NIGHT);

  // Noon peaks above horizon; midnight dips below horizon
  float x, y;
  celestial_point(6.0f, 28, 384, 34, 21, 16, x, y);
  assert(fabsf(y - 13.0f) < 1e-3f);
  celestial_point(18.0f, 28, 384, 34, 21, 16, x, y);
  assert(fabsf(y - 50.0f) < 1e-3f);

  // Split-flap clock splitting
  String hm, hp, mp, ap;
  home_split_clock("9:41 AM", hm, hp, mp, ap);
  assert(hm == "9:41" && hp == "09" && mp == "41" && ap == "AM");
  home_split_clock("12:05 PM", hm, hp, mp, ap);
  assert(hm == "12:05" && hp == "12" && mp == "05" && ap == "PM");
  home_split_clock("09:41", hm, hp, mp, ap);  // 24-hour
  assert(hm == "09:41" && hp == "09" && mp == "41" && ap == "");
  home_split_clock("--:--", hm, hp, mp, ap);
  assert(hm == "--:--" && hp == "--" && mp == "--" && ap == "");

  // Today's open tasks: timed first sorted ascending, then all-day, ignoring done & other days
  std::vector<Task> ts = {
    todo_parse("- [ ] All day @due(2026-12-19)"),
    todo_parse("- [ ] Late @due(2026-12-19 15:00)"),
    todo_parse("- [x] Done @due(2026-12-19 08:00)"),
    todo_parse("- [ ] Early @due(2026-12-19 11:00)"),
    todo_parse("- [ ] Tomorrow @due(2026-12-20 09:00)"),
  };
  auto order = home_today_tasks(ts, "2026-12-19 09:41");
  assert(order.size() == 3 && order[0] == 3 && order[1] == 1 && order[2] == 0);

  puts("home_test: OK");
  return 0;
}
