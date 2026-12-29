// To-do model: /todo.md lines <-> tasks, display order, due labels, date maths.
// No Arduino I/O here, so tools/todo_test.cpp can check it on the Mac (with a String shim).
// Dates are local-time strings "YYYY-MM-DD HH:MM" (or "YYYY-MM-DD"): they sort as text.
#pragma once
#include <stdio.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include "lang.h"

struct Task {
  bool task = true;   // false: a line that is not a task (heading, blank, ...), written back unchanged
  bool done = false;
  String text, due, created, raw;  // created: "YYYY-MM-DD HH:MM" stamped when the task is made ("" = older task)
};

// ---------- dates (Howard Hinnant's civil-from-days, no time zones involved) ----------
inline long day_num(int y, int m, int d) {  // days since 1970-01-01
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = unsigned(y - era * 400), doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + long(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
inline void civil(long z, int &y, int &m, int &d) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = unsigned(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  d = int(doy - (153 * mp + 2) / 5 + 1);
  m = int(mp < 10 ? mp + 3 : mp - 9);
  y = int(yoe + era * 400 + (m <= 2));
}
inline long ymd_num(const String &s) { return day_num(s.substring(0, 4).toInt(), s.substring(5, 7).toInt(), s.substring(8, 10).toInt()); }
inline String ymd(long n) {
  int y, m, d;
  civil(n, y, m, d);
  char b[11];
  snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d);
  return b;
}
inline int weekday(long n) { return int(((n % 7) + 11) % 7); }  // 0 = Sunday (1970-01-01 was a Thursday)

inline const char *const DAY3[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
inline const char *const MONTHS[] = {"January", "February", "March", "April", "May", "June", "July",
                                     "August", "September", "October", "November", "December"};
inline const char *const DAY3_VI[] = {"CN", "T2", "T3", "T4", "T5", "T6", "T7"};
inline const char *day3(int w) { return TR(DAY3[w], DAY3_VI[w]); }
inline const char *const MON3[] ={"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

// HTTP Date header, "Thu, 20 Nov 2026 09:05:07 GMT" -> seconds since 1970 UTC; 0 if it doesn't parse.
inline long long http_date(const char *s) {
  char mon[4] = "";
  int d, y, h, mi, se;
  if (sscanf(s, "%*3s, %d %3s %d %d:%d:%d", &d, mon, &y, &h, &mi, &se) != 6) return 0;
  for (int m = 0; m < 12; m++)
    if (!strcmp(mon, MON3[m])) return day_num(y, m + 1, d) * 86400LL + h * 3600 + mi * 60 + se;
  return 0;
}

// ---------- /todo.md lines ----------
inline bool valid_due(const String &d) {  // "YYYY-MM-DD" or "YYYY-MM-DD HH:MM"
  if (d.length() != 10 && d.length() != 16) return false;
  for (unsigned i = 0; i < d.length(); i++) {
    const char c = d[i], want = i == 4 || i == 7 ? '-' : i == 10 ? ' ' : i == 13 ? ':' : 0;
    if (want ? c != want : c < '0' || c > '9') return false;
  }
  return true;
}

inline Task todo_parse(const String &line) {
  Task t;
  String s = line;
  s.trim();
  if (!(s.startsWith("- [ ] ") || s.startsWith("- [x] ") || s.startsWith("- [X] "))) {
    t.task = false;
    t.raw = line;
    return t;
  }
  t.done = s[3] != ' ';
  s = s.substring(6);
  for (int k = 0; k < 2; k++) {  // trailing @created(...) and @due(...), either order
    s.trim();
    if (!s.endsWith(")")) break;
    const int c = s.lastIndexOf("@created("), d = s.lastIndexOf("@due(");
    const bool isC = c > d;
    const int at = isC ? c : d;
    if (at < 0) break;
    const String v = s.substring(at + (isC ? 9 : 5), s.length() - 1);
    if (!valid_due(v) || (isC ? t.created : t.due).length()) break;
    (isC ? t.created : t.due) = v;
    s = s.substring(0, at);
  }
  s.trim();
  t.text = s;
  return t;
}

inline String todo_format(const Task &t) {
  if (!t.task) return t.raw;
  String s = t.done ? "- [x] " : "- [ ] ";
  s += t.text;
  if (t.due.length()) s += " @due(" + t.due + ")";
  if (t.created.length()) s += " @created(" + t.created + ")";
  return s;
}

// ---------- order + labels ----------
// Open tasks first: dated by due (so overdue comes first), then undated; done tasks last. File order breaks ties.
inline std::vector<int> todo_order(const std::vector<Task> &ts) {
  std::vector<int> o;
  for (int i = 0; i < int(ts.size()); i++) if (ts[i].task) o.push_back(i);
  std::stable_sort(o.begin(), o.end(), [&](int a, int b) {
    const Task &x = ts[a], &y = ts[b];
    if (x.done != y.done) return !x.done;
    if (x.done) return false;
    if (!x.due.length() || !y.due.length()) return x.due.length() > y.due.length();
    return x.due < y.due;
  });
  return o;
}

inline int todo_left(const std::vector<Task> &ts) {
  int n = 0;
  for (const Task &t : ts) n += t.task && !t.done;
  return n;
}

inline int todo_due_today(const std::vector<Task> &ts, const String &now) {  // now = "YYYY-MM-DD HH:MM"
  int n = 0;
  for (const Task &t : ts) n += t.task && !t.done && now.length() && t.due.startsWith(now.substring(0, 10));
  return n;
}

// Every time shown is 12-hour with AM/PM, or 24-hour if chosen (g_h24), in both languages. Files keep 24-hour.
inline String hm_text(int mins) {  // 0..1439 -> "9:05 AM", "12:00 PM"; 24-hour "09:05", "12:00"
  const int h = mins / 60 % 24;
  char b[9];
  if (g_h24) snprintf(b, sizeof b, "%02d:%02d", h, mins % 60);
  else snprintf(b, sizeof b, "%d:%02d %s", (h + 11) % 12 + 1, mins % 60, h < 12 ? "AM" : "PM");
  return b;
}

inline String short_hm(const String &due) {  // "2026-11-17 19:00" -> "7:00 PM" / "19:00"; "" for a date-only due
  if (due.length() != 16) return "";
  return hm_text(due.substring(11, 13).toInt() * 60 + due.substring(14).toInt());
}

inline String day_month(long n) {  // "24/11", both languages
  int y, m, d;
  civil(n, y, m, d);
  return String(d) + "/" + m;
}

// Figma 02: "Overdue · 16/11", "Today 19:00", "Tomorrow 9:00", "Mon 23/11 9:00" (day and month except today / tomorrow)
inline String todo_label(const Task &t, const String &now) {
  if (!t.due.length()) return "";
  const String hm = short_hm(t.due), sp = hm.length() ? " " : "";
  const long day = ymd_num(t.due);
  if (!now.length()) return day_month(day) + sp + hm;
  const long today = ymd_num(now);
  const bool overdue = t.due.length() == 16 ? t.due < now : day < today;
  if (overdue) return String(TR("Overdue · ", "Quá hạn · ")) + day_month(day) + sp + hm;
  if (day == today || day == today + 1) return String(day == today ? TR("Today", "Hôm nay") : TR("Tomorrow", "Ngày mai")) + sp + hm;
  return String(day3(weekday(day))) + " " + day_month(day) + sp + hm;
}

// ---------- 11 Poster: the open task it shows, found by text + created (ticked done or deleted: none) ----------
inline int poster_find(const std::vector<Task> &ts, const String &text, const String &created) {
  if (!text.length()) return -1;
  for (int i = 0; i < int(ts.size()); i++)
    if (ts[i].task && !ts[i].done && ts[i].text == text && ts[i].created == created) return i;
  return -1;
}
inline String poster_due(const String &due) {  // "Due Sat 20 Dec, 6:00 PM" / "Hạn T7 20/12, 6:00 PM"; "" = no deadline
  if (!due.length()) return "";
  const long n = ymd_num(due);
  int y, m, d;
  civil(n, y, m, d);
  const String hm = short_hm(due);
  return String(TR("Due ", "Hạn ")) + day3(weekday(n)) + " " + (g_vi ? day_month(n) : String(d) + " " + MON3[m - 1]) +
         (hm.length() ? ", " + hm : String(""));
}

// ---------- 02h Time entry: hour (1-12, or 0-23 in 24-hour) and minute fields typed on a number pad, plus AM | PM in 12-hour ----------
struct TimeEntry { String f[2]; int active = 0; bool fresh = true; bool pm = false; };  // f[0] = the hour; fresh: next digit replaces the field

// Typing fills the hour, then the minute. A first digit that cannot start a valid value is
// taken as "0d" (9 -> 09). Returns false when the digit would make an invalid time.
inline bool time_digit(TimeEntry &te, char c) {
  String &f = te.f[te.active];
  if (te.fresh || f.length() >= 2) { f = ""; te.fresh = false; }
  if (!f.length() && c - '0' > (te.active ? 5 : g_h24 ? 2 : 1)) f = "0";
  f += c;
  if (f.toInt() > (te.active ? 59 : g_h24 ? 23 : 12) || (!te.active && !g_h24 && f == "00")) { f = f.substring(0, f.length() - 1); return false; }
  if (f.length() == 2 && te.active == 0) { te.active = 1; te.fresh = true; }
  return true;
}

inline void time_back(TimeEntry &te) {
  String &f = te.f[te.active];
  if (f.length() && !te.fresh) f = f.substring(0, f.length() - 1);
  else if (te.active == 1) { te.active = 0; String &h = te.f[0]; h = h.substring(0, h.length() ? h.length() - 1 : 0); }  // back into the hour
  else f = "";
  te.fresh = false;
}

// 02d2 layout: with anything overdue, an Overdue header and its rows, then a Today header and the day's rows;
// else the day's rows alone. Rows are numbered overdue first. A header never ends a column (it needs room for a row);
// turned, the left column fills, then the right one, then the next page. Same pitch and rule as 02a's groups.
struct ListSlot { int16_t item, y; uint8_t page, col; };  // item: -1 Overdue header, -2 Today header, else row
inline std::vector<ListSlot> day_list_layout(int nOver, int nDay, bool land) {
  const int top = land ? 196 : 198, bottom = land ? 436 : 746, pitch = land ? 46 : 52;
  std::vector<ListSlot> out;
  int page = 0, col = 0, y = top, item = 0;
  auto room = [&](int need) {
    if (y + need <= bottom) return;
    if (land && !col) col = 1;
    else { page++; col = 0; }
    y = top;
  };
  auto add = [&](int it) { out.push_back({int16_t(it), int16_t(y), uint8_t(page), uint8_t(col)}); };
  auto rows = [&](int n) { for (int k = 0; k < n; k++) { room(pitch); add(item++); y += pitch; } };
  auto header = [&](int it) {
    room((y > top ? 12 : 0) + 54 + pitch);
    if (y > top) y += 12;
    add(it);
    y += 54;
  };
  if (!nOver) { rows(nDay); return out; }
  header(-1);
  rows(nOver);
  if (!nDay) return out;
  header(-2);
  rows(nDay);
  return out;
}
