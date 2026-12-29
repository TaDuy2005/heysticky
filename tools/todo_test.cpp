// Host check for heysticky/todo.h. Run from the repo root:
//   c++ -std=c++17 -I heysticky tools/todo_test.cpp -o /tmp/todo_test && /tmp/todo_test
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>

// Just enough of Arduino's String for todo.h.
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

#include "todo.h"
#include "focus.h"
#include "wrap.h"

int main() {
  // round trip, Vietnamese included; non-task lines survive untouched
  const char *lines[] = {"- [ ] Call the dentist @due(2026-11-17 09:00)", "- [x] Flash HelloWorld",
                         "- [ ] Mua sữa cho mẹ @due(2026-11-20)", "# Groceries", ""};
  for (const char *l : lines) assert(todo_format(todo_parse(l)) == l);
  Task t = todo_parse("  - [X] Ship it  @due(2026-11-17 09:00)\r");
  assert(t.task && t.done && t.text == "Ship it" && t.due == "2026-11-17 09:00");
  assert(todo_parse("- [ ] bad date @due(2026-1-7)").text == "bad date @due(2026-1-7)");
  assert(http_date("Thu, 20 Nov 2026 09:05:07 GMT") == 1795165507LL);
  assert(http_date("Thu, 01 Jan 1970 00:00:00 GMT") == 0 && http_date("garbage") == 0 && http_date("Thu, 20 Foo 2026 09:05:07 GMT") == 0);
  // created date: either order with @due, round trip writes due first
  t = todo_parse("- [ ] Pay rent @due(2026-12-01) @created(2026-11-20 09:05)");
  assert(t.text == "Pay rent" && t.due == "2026-12-01" && t.created == "2026-11-20 09:05");
  assert(todo_format(t) == "- [ ] Pay rent @due(2026-12-01) @created(2026-11-20 09:05)");
  t = todo_parse("- [x] Call @created(2026-11-20 09:05) @due(2026-11-21 10:00)");
  assert(t.text == "Call" && t.due == "2026-11-21 10:00" && t.created == "2026-11-20 09:05");
  t = todo_parse("- [ ] Only made @created(2026-11-20 09:05)");
  assert(t.text == "Only made" && t.due == "" && todo_format(t) == "- [ ] Only made @created(2026-11-20 09:05)");
  assert(todo_parse("- [ ] mail me@due.vn").text == "mail me@due.vn");
  assert(!todo_parse("- [ ]").task);

  // dates
  assert(ymd(ymd_num("2026-11-17")) == "2026-11-17" && ymd(ymd_num("2024-02-28") + 1) == "2024-02-29");
  assert(weekday(ymd_num("2026-11-17")) == 2);  // Tuesday
  assert(ymd(ymd_num("2026-12-31") + 1) == "2027-01-01");

  // 12-hour times; hour entry takes 1-12
  assert(hm_text(0) == "12:00 AM" && hm_text(9 * 60 + 5) == "9:05 AM" && hm_text(12 * 60) == "12:00 PM" && hm_text(23 * 60 + 59) == "11:59 PM");
  {
    TimeEntry te;
    assert(time_digit(te, '1') && time_digit(te, '2') && te.f[0] == "12" && te.active == 1);  // 12 fills the hour
    te = TimeEntry();
    assert(time_digit(te, '7') && te.f[0] == "07" && te.active == 1);                        // 7 -> 07
    te = TimeEntry();
    assert(time_digit(te, '1') && !time_digit(te, '3') && te.f[0] == "1");                   // 13 refused
    te = TimeEntry();
    assert(time_digit(te, '0') && !time_digit(te, '0') && te.f[0] == "0");                   // 00 refused
  }

  // 24-hour times (Settings > Configuration > Time format); hour entry takes 00-23
  g_h24 = true;
  assert(hm_text(0) == "00:00" && hm_text(9 * 60 + 5) == "09:05" && hm_text(12 * 60) == "12:00" && hm_text(23 * 60 + 59) == "23:59");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-17 19:00)"), "2026-11-17 10:30") == "Today 19:00");
  assert(poster_due("2026-12-19 18:00") == "Due Sat 19 Dec, 18:00");
  {
    TimeEntry te;
    assert(time_digit(te, '0') && time_digit(te, '0') && te.f[0] == "00" && te.active == 1);  // 00 is midnight
    te = TimeEntry();
    assert(time_digit(te, '2') && !time_digit(te, '4') && time_digit(te, '3') && te.f[0] == "23" && te.active == 1);  // 24 refused
    te = TimeEntry();
    assert(time_digit(te, '3') && te.f[0] == "03" && te.active == 1);                        // 3 -> 03
    assert(time_digit(te, '5') && time_digit(te, '9') && te.f[1] == "59");
  }
  g_h24 = false;

  // labels at Tue 2026-11-17 10:30
  const String now = "2026-11-17 10:30";
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-16)"), now) == "Overdue · 16/11");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-17 09:00)"), now) == "Overdue · 17/11 9:00 AM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-17 19:00)"), now) == "Today 7:00 PM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-17)"), now) == "Today");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-18 09:00)"), now) == "Tomorrow 9:00 AM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-20 09:00)"), now) == "Fri 20/11 9:00 AM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-12-24 09:00)"), now) == "Thu 24/12 9:00 AM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-12-24 09:00)"), "") == "24/12 9:00 AM");  // no clock yet
  g_vi = true;
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-16)"), now) == "Quá hạn · 16/11");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-17 19:00)"), now) == "Hôm nay 7:00 PM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-18 09:00)"), now) == "Ngày mai 9:00 AM");
  assert(todo_label(todo_parse("- [ ] a @due(2026-11-20 09:00)"), now) == "T6 20/11 9:00 AM");
  assert(poster_due("2026-12-19 18:00") == "Hạn T7 19/12, 6:00 PM");
  g_vi = false;

  // 11 Poster: found by text + created; a done task or another created time is not it
  assert(poster_due("2026-12-19 18:00") == "Due Sat 19 Dec, 6:00 PM" && poster_due("2026-12-21") == "Due Mon 21 Dec" && poster_due("") == "");
  std::vector<Task> ps = {todo_parse("# Shop"), todo_parse("- [x] Buy filament"), todo_parse("- [ ] Buy filament"), todo_parse("- [ ] Buy filament")};
  ps[2].created = "2026-12-01 09:00";
  ps[3].created = "2026-12-02 09:00";
  assert(poster_find(ps, "Buy filament", "2026-12-02 09:00") == 3 && poster_find(ps, "Buy filament", "2026-12-01 09:00") == 2);
  assert(poster_find(ps, "Buy filament", "") == -1 && poster_find(ps, "", "") == -1 && poster_find(ps, "Shop", "") == -1);

  // wrap: 1 px a byte; spaces break, a too-long word breaks anywhere, "…" when out of lines
  auto px = [](const String &s) { return int(s.length()); };
  auto wrap = [&](const char *s, int w, int n) { std::string r; for (const String &l : wrap_lines(String(s), w, n, px)) r += l + "|"; return r; };
  assert(wrap("Email Sarah about the meeting", 12, 5) == "Email Sarah|about the|meeting|");
  assert(wrap("ejakfrkwejrhkqwe", 6, 5) == "ejakfr|kwejrh|kqwe|");
  assert(wrap("Email Sarah about the meeting", 11, 2) == "Email Sarah|about th…|" && wrap("Email Sarah about the meeting", 12, 2) == "Email Sarah|about the…|");  // "…" is 3 bytes here
  assert(wrap("  Buy milk  ", 20, 2) == "Buy milk|" && wrap("", 10, 2) == "");
  assert(wrap("Gửi email", 6, 3) == "Gửi|email|");  // never splits a character

  // order: overdue, today, tomorrow, undated (file order), done last
  std::vector<Task> ts;
  for (const char *l : {"- [x] done", "- [ ] buy milk", "- [ ] tomorrow @due(2026-11-18 09:00)", "# note",
                        "- [ ] overdue @due(2026-11-16 09:00)", "- [ ] today @due(2026-11-17 19:00)", "- [ ] second undated"})
    ts.push_back(todo_parse(l));
  std::string got;
  for (int i : todo_order(ts)) got += ts[i].text + "|";
  assert(got == "overdue|today|tomorrow|buy milk|second undated|done|");
  assert(todo_left(ts) == 5 && todo_due_today(ts, now) == 1);

  // 02h time entry ('<' = backspace); returns "hh:MM" (12-hour) plus any refused keys
  auto type = [](const char *keys) {
    TimeEntry te; te.f[0] = "09"; te.f[1] = "00";
    std::string bad;
    for (const char *k = keys; *k; k++) { if (*k == '<') time_back(te); else if (!time_digit(te, *k)) bad += *k; }
    return std::string(te.f[0]) + ":" + std::string(te.f[1]) + (bad.size() ? " !" + bad : "");
  };
  assert(type("1030") == "10:30");
  assert(type("930") == "09:30");       // 9 can only start 09
  assert(type("107") == "10:07");       // so can a minute of 7
  assert(type("132") == "12:00 !3");    // 13 refused (hour is 1-12)
  assert(type("00") == "0:00 !0");      // 00 refused
  assert(type("10<1") == "11:00");      // backspace from a fresh minute goes back into the hour
  assert(type("1030<5") == "10:35");
  // Focus (focus.h), in UTC: 2026-12-18 10:00 = T
  setenv("TZ", "UTC", 1);
  tzset();
  const long T = day_num(2026, 12, 18) * 86400L + 10 * 3600;
  FocusCfg cfg;
  FocusRun r;
  fr_begin(r, FM_POMODORO, cfg, "Draft README", "2026-12-10 09:00", T);
  assert(r.phase == FP_FOCUS && r.len == 25 * 60 && fr_end(r) == T + 1500 && !fr_due(r, T + 1499) && fr_due(r, T + 1500));
  fr_pause(r, T + 600);
  assert(fr_left(r, T + 9999) == 900 && fr_end(r) == 0);  // paused: time stands still
  fr_resume(r, T + 700);
  assert(fr_left(r, T + 700) == 900 && fr_end(r) == T + 1600);
  fr_add(r, -5, T + 700); assert(fr_left(r, T + 700) == 600);
  fr_add(r, -60, T + 700); assert(fr_left(r, T + 700) == 60);  // never below a minute
  fr_add(r, 5, T + 700); assert(fr_left(r, T + 700) == 360);
  // a late wake-up: the round ended at T+1060, the break starts there
  FocusLog l = fr_next(r, cfg, T + 1200);
  assert(l.kind == 'f' && l.at == "2026-12-18 10:01" && l.mins == 16 && r.phase == FP_BREAK && !r.longBreak && r.start == T + 1060 && r.len == 300);
  assert(fl_format(l) == "2026-12-18 10:01,16,f,2026-12-10 09:00,Draft README");
  l = fr_next(r, cfg, T + 1360);  // break over: round 2 waits paused (no Auto-start)
  assert(l.kind == 'b' && l.mins == 5 && r.phase == FP_FOCUS && r.round == 2 && r.paused == T + 1360 && fr_left(r, T + 5000) == 1500);
  r.round = 4;
  fr_resume(r, T + 2000);
  fr_next(r, cfg, T + 3500);
  assert(r.phase == FP_BREAK && r.longBreak && r.len == 15 * 60);
  cfg.autoStart = true;
  fr_next(r, cfg, T + 4400);
  assert(r.phase == FP_FOCUS && r.round == 1 && !r.paused);  // after the long break the set starts again
  fr_begin(r, FM_COUNTDOWN, cfg, "Tea", "", T);
  l = fr_next(r, cfg, T + 2700);
  assert(l.kind == 'c' && l.mins == 45 && r.phase == FP_RING && fr_end(r) == 0);
  fr_begin(r, FM_TIMER, cfg, "Tea", "", T);
  assert(r.len == 0 && fr_end(r) == 0 && fr_elapsed(r, T + 600) == 600 && fr_log(r, T + 610).mins == 10 && fr_log(r, T + 610).kind == 't');
  // the log: commas stay in the task's text; bad lines are refused
  FocusLog p;
  assert(fl_parse("2026-12-18 08:15,25,f,,Email Sarah, then call\r", p) && p.task == "Email Sarah, then call" && p.created == "" && p.mins == 25);
  assert(!fl_parse("2026-12-18,25,f,,x", p) && !fl_parse("2026-12-18 08:15,25,z,,x", p) && !fl_parse("garbage", p));
  std::vector<FocusLog> ls;
  for (const char *x : {"2026-12-14 09:00,150,t,,a", "2026-12-17 09:00,25,f,c1,a", "2026-12-18 08:15,25,f,c1,a", "2026-12-18 08:40,5,b,c1,a",
                        "2026-12-18 08:45,25,f,,b", "2026-12-18 09:40,20,b,,b", "2026-12-21 09:00,30,c,,b"}) {
    assert(fl_parse(x, p));
    ls.push_back(p);
  }
  int wk[7];
  fl_week(ls, monday_of(ymd_num("2026-12-18")), wk);
  assert(monday_of(ymd_num("2026-12-18")) == ymd_num("2026-12-14") && wk[0] == 150 && wk[3] == 25 && wk[4] == 50 && wk[6] == 0);
  const FocusDay d = fl_day(ls, "2026-12-18");
  assert(d.since == 8 * 60 + 15 && d.focus == 50 && d.breaks == 25 && d.rounds == 2 && d.longest == 25 && d.last == 10 * 60);
  FocusSum sum;
  for (const FocusLog &x : ls) if (fl_is(x, "c1", "a")) fl_add(sum, x);
  assert(sum.rounds == 2 && sum.mins == 50 && sum.last == 'f' && fl_mode(sum.last, FM_TIMER) == FM_POMODORO);
  assert(fl_is(ls[4], "", "b") && !fl_is(ls[4], "", "a"));  // no created stamp: matched by text
  assert(dur_hm(45) == "45 min" && dur_hm(112) == "1 h 52" && dur_hm(65) == "1 h 05");
  // 04p2 hh:mm:ss
  auto dur = [](long secs, const char *keys) {
    DurEntry e = dur_entry(secs);
    std::string bad;
    for (const char *k = keys; *k; k++) { if (*k == '<') dur_back(e); else if (!dur_digit(e, *k)) bad += *k; }
    return std::string(e.f[0]) + ":" + std::string(e.f[1]) + ":" + std::string(e.f[2]) + (bad.size() ? " !" + bad : "");
  };
  assert(dur(45 * 60, "") == "00:45:00" && dur_secs(dur_entry(5400 + 7)) == 5407);
  assert(dur(45 * 60, "30") == "00:30:00");   // starts on the minutes
  assert(dur(45 * 60, "9") == "00:09:00");    // 9 can only start 09
  assert(dur(45 * 60, "307") == "00:30:07" && dur(45 * 60, "3075") == "00:30:5");  // a full field starts over
  assert(dur(45 * 60, "<<1") == "1:45:00");  // backspace from the fresh minutes goes into the hours
  assert(dur(0, "6") == "00:06:00" && dur(0, "16") == "00:16:00");
  // 02d2 layout (Figma A 02d2): flat = 10 a page; Overdue 2 + Today 11 = Overdue, gap, Today, 6 rows on page 1
  {
    auto L = day_list_layout(0, 11, false);
    assert(L.size() == 11 && L[9].page == 0 && L[9].y == 198 + 9 * 52 && L[10].page == 1 && L[10].y == 198);
    L = day_list_layout(2, 11, false);
    assert(L[0].item == -1 && L[0].y == 198 && L[1].item == 0 && L[1].y == 252 && L[2].y == 304);
    assert(L[3].item == -2 && L[3].y == 368 && L[4].item == 2 && L[4].y == 422);
    assert(L[9].item == 7 && L[9].y == 682 && L[9].page == 0 && L[10].page == 1 && L[10].y == 198);
    // turned: Today can't fit under Overdue on the left, so it starts the right column; 4 rows there
    L = day_list_layout(2, 11, true);
    assert(L[3].item == -2 && L[3].col == 1 && L[3].y == 196 && L[7].y == 388 && L[7].page == 0 && L[8].page == 1);
    L = day_list_layout(0, 10, true);  // flat turned: 5 + 5
    assert(L[4].col == 0 && L[5].col == 1 && L[5].y == 196 && L[9].page == 0);
    L = day_list_layout(3, 0, false);  // overdue only: no Today header
    assert(L.size() == 4 && L[0].item == -1 && L[3].item == 2);
    // a header never ends a column: 9 overdue fill to y 666; Today header + a row don't fit, so page 2
    L = day_list_layout(9, 1, false);
    assert(L[10].item == -2 && L[10].page == 1 && L[10].y == 198);
  }
  puts("todo_test OK");
}
