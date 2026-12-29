// To-do screens, Figma 02-02g and the To-do redesign (Version A): Day / Week / All lists (02d, 02w, 02a), task screen (02e), deadline picker (02c), time (02h),
// delete confirm (02f), plus the no-card screen. Drawing and hit areas only; screens.h navigates.
#pragma once
#include "ui.h"
#include "card.h"

constexpr int KB_TOP = 510, KB_H = H - KB_TOP;  // 02h number pad area
constexpr int KBD_FULL_EVERY = 20;           // 02h: a full refresh after this many digit refreshes

inline String now_key() {  // "YYYY-MM-DD HH:MM", "" before NTP
  tm t;
  if (!local_now(t)) return "";
  char b[17];
  strftime(b, sizeof b, "%Y-%m-%d %H:%M", &t);
  return b;
}

inline String hhmm(int mins) {
  char b[6];
  snprintf(b, sizeof b, "%02d:%02d", mins / 60, mins % 60);
  return b;
}

// ---------- 02d Day / 02w Week / 02a All (Figma To-do redesign, Version A) ----------
struct RowHit { int16_t y, h, cx, x0, x1; int idx; };  // a tap left of cx ticks the box, right of it (to x1) opens the task
inline std::vector<RowHit> g_rows;  // rows on the panel now: taps are matched to what the user saw
inline int g_todoPage = 0, g_todoPages = 1;  // All
enum TodoView : uint8_t { TV_DAY, TV_WEEK, TV_ALL };
inline TodoView g_view = TV_DAY;
inline long g_day = -1;          // the day Day shows (and whose week Week shows); -1 = today
inline int g_daySec = -1;       // 02d: which 8 hours show (0 night, 1 day, 2 evening); -1 = the ones with now in them
inline bool g_dayList = false;  // 02d2: flat list of the day's tasks (swipe right-to-left from 02d)
inline int g_dayPage = 0, g_dayPages = 1;  // 02d2 pages (10 tasks each)
inline bool g_fold[6] = {false, false, false, false, false, true};  // 02a: folded groups (Done starts folded)
struct HeadHit { int16_t y, x; int8_t g; };
inline std::vector<HeadHit> g_heads;  // 02a group headers on the panel now
inline int g_overdue = -1;       // 02d: the task on the Overdue bar
inline int g_todayX = 360;       // ...and its Today box (moves it to today)
inline int g_tabX[5], g_tabN = 3;  // tab edges, for taps; a 4th tab (Focus) while one runs
inline int g_jump = -1;          // 02a: open on this group's page, unfolded (Day's Overdue bar); -1 = none
constexpr int TAB_Y = 50, TAB_H = 44;
constexpr int OVD_Y = 156, RULER_Y = 222, RULER_TOP = 166, RULER_END = 654, OTHER_Y = 678,  // ruler from RULER_Y under the Overdue bar, else RULER_TOP
              WEEK_Y = 198, WEEK_PITCH = 76, ALL_TOP = 190, ALL_BOTTOM = 746,
              WEEK_CARD_Y = 186, WEEK_CARD_H = 270,  // landscape 02w day cards
              ALL_COL_W = 340;                       // ...and 02a's two columns (x 40, 420)

inline int focus_week_mins(long mon);  // focus_ui.h
inline bool focus_live();              // focus_ui.h

inline long today_num() { const String n = now_key(); return n.length() ? ymd_num(n) : -1; }
inline long view_day() { return g_day >= 0 ? g_day : today_num(); }
inline String hm_short(int mins) { return g_h24 ? hm_text(mins) : String((mins / 60 % 24 + 11) % 12 + 1) + ":" + (mins % 60 < 10 ? "0" : "") + String(mins % 60); }  // "9:05"; 24-hour "09:05"
inline int due_min(const Task &t) { return t.due.length() == 16 ? t.due.substring(11, 13).toInt() * 60 + t.due.substring(14).toInt() : -1; }
inline long due_day(const Task &t) { return t.due.length() ? ymd_num(t.due) : -1; }
inline String d_mon(long n) {  // "16 Dec" / "16/12"
  int y, m, d;
  civil(n, y, m, d);
  return g_vi ? String(d) + "/" + m : String(d) + " " + MON3[m - 1];
}

inline void row_hit(int y, int h, int idx, int cx, int x0 = 40, int x1 = 440) {
  g_rows.push_back({int16_t(y), int16_t(h), int16_t(cx), int16_t(x0), int16_t(x1), idx});
}
inline const RowHit *todo_row_at(int x, int y) {  // landscape has rows side by side: the column counts too
  for (const RowHit &r : g_rows) if (y >= r.y && y < r.y + r.h && x >= r.x0 && x < r.x1) return &r;
  return nullptr;
}

inline void checkbox(int x, int y, int s, bool done, bool inv = false) {  // 3 px, r4; ticked: filled with a check
  const uint16_t fg = inv ? PAPER : INK, bg = inv ? INK : PAPER;
  display.fillRoundRect(x, y, s, s, 4, fg);
  if (done) ui_icon(ICON_CHECK20, x + (s - 20) / 2, y + (s - 20) / 2, bg);
  else display.fillRoundRect(x + 3, y + 3, s - 6, s - 6, 2, bg);
}

inline void task_title(const Task &t, const Font &open, int x, int y, int w) {  // done: regular, struck through
  const Font &f = t.done ? F_R25 : open;
  const int tw = ui_text(f, ui_fit(f, t.text, w), x, y, 33);
  if (t.done) display.fillRect(x, y + 16, tw, 2, INK);
}

inline void todo_tabs(TodoView v) {  // tabs across the width: Day, Week, All, and Focus while one runs
  static const char *const EN[] = {"Day", "Week", "All", "Focus"}, *const VI[] = {"Ngày", "Tuần", "Tất cả", "Tập trung"};
  g_tabN = focus_live() ? 4 : 3;
  for (int i = 0; i <= g_tabN; i++) g_tabX[i] = 40 + i * (display.width() - 80) / g_tabN;  // 720 wide on its long edge
  bool fits = true;  // F_B25 unless a label overflows its tab
  for (int i = 0; i < g_tabN; i++) fits &= ui_width(F_B25, TR(EN[i], VI[i])) <= g_tabX[1] - g_tabX[0] - 12;
  const Font &f = fits ? F_B25 : F_B20;
  for (int i = 0; i < g_tabN; i++) {
    const int x = g_tabX[i], w = g_tabX[i + 1] - x;
    if (i == v) display.fillRoundRect(x, TAB_Y, w, TAB_H, 8, INK);
    ui_text(f, TR(EN[i], VI[i]), x + w / 2, TAB_Y + (fits ? 5 : 9), fits ? 33 : 26, AL_CENTER, i == v ? PAPER : INK, i == v ? INK : PAPER);
  }
}
inline int todo_tab_at(int x, int y) {
  if (y < TAB_Y - 6 || y >= TAB_Y + TAB_H + 6) return -1;
  for (int i = 0; i < g_tabN; i++) if (x >= g_tabX[i] && x < g_tabX[i + 1]) return i;
  return -1;
}

inline String day_title(long n) {  // "Thursday, 18 Dec" / "Thứ Năm, 18/12"
  static const char *const EN[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
                    *const VI[] = {"Chủ Nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy"};
  const int w = weekday(n);
  return String(TR(EN[w], VI[w])) + ", " + d_mon(n);
}

// The day's tasks: timed ones by time; date-only ones (All day), then, today, the undated ones still open (Other).
inline void day_tasks(long day, std::vector<int> &timed, std::vector<int> &any) {
  for (int i = 0; i < int(g_tasks.size()); i++)
    if (g_tasks[i].task && due_day(g_tasks[i]) == day) (due_min(g_tasks[i]) >= 0 ? timed : any).push_back(i);
  if (day == today_num())
    for (int i = 0; i < int(g_tasks.size()); i++) if (g_tasks[i].task && !g_tasks[i].done && !g_tasks[i].due.length()) any.push_back(i);
  std::stable_sort(timed.begin(), timed.end(), [](int a, int b) { return due_min(g_tasks[a]) < due_min(g_tasks[b]); });
}
inline String day_count(long day) {  // "2/10": done / all that day
  std::vector<int> timed, any;
  day_tasks(day, timed, any);
  int done = 0;
  for (int i : timed) done += g_tasks[i].done;
  for (int i : any) done += g_tasks[i].done;
  return String(done) + "/" + int(timed.size() + any.size());
}
inline int now_min() { const String n = now_key(); return n.length() ? n.substring(11, 13).toInt() * 60 + n.substring(14).toInt() : 0; }
inline int day_sec() { return g_daySec >= 0 ? g_daySec : view_day() == today_num() ? now_min() / 480 : 1; }
inline String hour_label(int h, bool ampm) {  // the ruler: "8 AM", "9"; 24-hour "08", "09"
  if (g_h24) return hhmm(h * 60).substring(0, 2);
  return String((h + 11) % 12 + 1) + (!ampm ? "" : h < 12 ? " AM" : " PM");
}

// The Overdue bar (one line across in portrait or wide landscape, two lines in the landscape left column): the first overdue task and its Today box.
inline int g_ovd[4] = {40, OVD_Y, 400, 44};  // the bar now, for taps
inline void day_overdue(int n, bool wide = false) {
  const bool two = landscape() && !wide;
  const int x = 40, y = two ? 164 : wide ? 152 : OVD_Y, w = two ? 290 : display.width() - 80, h = two ? 64 : 44;
  g_ovd[0] = x; g_ovd[1] = y; g_ovd[2] = w; g_ovd[3] = h;
  display.fillRoundRect(x, y, w, h, 8, INK);
  const String more = n > 1 ? " +" + String(n - 1) : String("");
  const String td = TR("Today", "Hôm nay");
  const int bw = max(72, ui_width(F_B20, td) + 16);
  g_todayX = x + w - 8 - bw;
  const int by = y + (h - 32) / 2;
  if (two) {
    ui_text(F_B20, TR("Overdue", "Quá hạn"), 56, y + 6, 26, AL_LEFT, PAPER, INK);
    ui_text(F_B20, ui_fit(F_B20, g_tasks[g_overdue].text, g_todayX - 64 - ui_width(F_B20, more)) + more, 56, y + 32, 26, AL_LEFT, PAPER, INK);
  } else {
    ui_text(F_B20, ui_fit(F_B20, TR("Overdue: ", "Quá hạn: ") + g_tasks[g_overdue].text, g_todayX - 72 - ui_width(F_B20, more)) + more, 56, y + 9, 26, AL_LEFT, PAPER, INK);
  }
  display.fillRoundRect(g_todayX, by, bw, 32, 6, PAPER);
  ui_text(F_B20, td, g_todayX + bw / 2, by + 3, 26, AL_CENTER);
}

// Landscape 02d, left column under the Overdue bar (or in its place): All day, then Other while there is room
// (none left for it: Other hides); a group that runs out of room ends with +N more, as do timed rows below the ruler.
inline void day_groups_land(const std::vector<int> &any, int nd, int more) {
  constexpr int BOT = 466, X = 40, TW = 250;
  int y = g_overdue >= 0 ? 244 : 164, moreY = -1;
  auto group = [&](int from, int to, const String &name) {
    const int n = to - from;
    if (!n || y + 32 + 33 > BOT) return false;  // no room for its header and a row: hidden
    int fit = n;
    if (y + 32 + 38 * (n - 1) + 33 > BOT || (more && y + 32 + 38 * (n - 1) + 68 > BOT))
      fit = constrain((BOT - 68 - y - 32) / 38 + 1, 1, n);  // the +N more line takes the last row's place
    ui_text(F_B20, name, X, y, 26);
    for (int k = 0; k < fit; k++) {
      const int ty = y + 32 + 38 * k;
      checkbox(X, ty + 2, 28, g_tasks[any[from + k]].done);
      task_title(g_tasks[any[from + k]], F_B25, X + 40, ty, TW);
      row_hit(ty - 3, 38, any[from + k], X + 34, X, X + 40 + TW);
    }
    const int last = y + 32 + 38 * (fit - 1);
    if (fit < n) { more += n - fit; moreY = last + 42; return false; }
    y = last + 38 + 12;
    moreY = last + 42;
    return true;
  };
  if (group(0, nd, TR("All day", "Cả ngày"))) group(nd, any.size(), TR("Other", "Khác"));
  if (!more) return;
  if (moreY < 0) moreY = y;  // no group shown: the line alone
  ui_text(F_R20, "+" + String(more) + TR(" more", " việc nữa"), X + 40, moreY, 26);
}

// 02d: 8 hours of the day on a ruler (12 AM-8 AM, 8 AM-4 PM, 4 PM-12 AM; swipe up / down goes on into the next or last
// day), stretched up when there is no Overdue bar; All day below, or Other when there is no All day. Done / all that day sits right of the date.
// On its long edge: the ruler on the right, the date, Overdue, All day and Other on the left.
inline void draw_day() {
  const bool L = landscape();
  const long today = today_num(), day = view_day();
  const int nowMin = now_min(), sec = day_sec(), s0 = sec * 480;
  std::vector<int> timed, any;
  day_tasks(day, timed, any);
  const bool noAny = any.empty(), wide = L && noAny;  // no All day or Other: stretch the timeline to fill the space
  if (L && !wide) {
    ui_text(F_X32, String(day3(weekday(day))) + ", " + d_mon(day), 40, 108, 42);
    ui_text(F_R25, day_count(day), 330, 112, 33, AL_RIGHT);
  } else {
    ui_text(F_X32, ui_fit(F_X32, day_title(day), display.width() - 80), 40, 100, 42);
    ui_text(F_R25, day_count(day), display.width() - 40, 104, 33, AL_RIGHT);
  }
  g_overdue = -1;
  if (day == today) {
    int n = 0;
    for (int i : todo_order(g_tasks))
      if (!g_tasks[i].done && g_tasks[i].due.length() && due_day(g_tasks[i]) < today) { if (g_overdue < 0) g_overdue = i; n++; }
    if (g_overdue >= 0) day_overdue(n, wide);
  }
  // The ruler: a label each hour, AM / PM on the first and last (12-hour); a tick each half hour.
  const int top = wide ? (g_overdue >= 0 ? 212 : 160) : L ? 120 : (g_overdue >= 0 ? RULER_Y : RULER_TOP);
  const int end = L ? 456 : noAny ? 758 : RULER_END, span = end - top;
  const int rx = L && !wide ? 412 : 100, rowX = L && !wide ? 446 : 134, right = L ? 760 : 440;  // ruler, rows, right edge
  auto at_y = [&](int m) { return top + (m - s0) * span / 480; };
  display.fillRect(rx, top, 3, span + 1, INK);
  for (int h = 0; h <= 8; h++) {
    const int y = at_y(s0 + 60 * h), hr = (s0 / 60 + h) % 24;
    display.fillRect(rx + 3, y - 1, 12, 3, INK);
    if (h < 8) display.fillRect(rx + 3, at_y(s0 + 60 * h + 30) - 1, 6, 2, INK);
    ui_text(F_R20, hour_label(hr, h == 0 || h == 8), rx - 12, y - 13, 26, AL_RIGHT);
  }
  ui_scrollbar(top, span, sec, 1, 3, L ? 775 : 455);
  const bool live = day == today && nowMin >= s0 && nowMin < s0 + 480;
  const int ny = at_y(nowMin);
  if (live) for (int x = rx + 6; x < right; x += 10) display.fillRect(x, ny - 1, 6, 2, INK);  // rows below cover it
  int more = 0, prev = -99;
  std::vector<std::pair<int, int>> placed;  // task, row centre
  for (int i : timed) {
    const int m = due_min(g_tasks[i]);
    if (m < s0 || m >= s0 + 480) continue;
    const int ry = max(at_y(m), prev + 36);  // too close to the one above: moved down, linked to its time
    if (ry > end + 8) { more++; continue; }
    prev = ry;
    placed.push_back({i, ry});
  }
  int moreY = -1;  // turned and wide: no room under the ruler, so +N more takes the last row's place
  if (wide && more) { moreY = placed.back().second; placed.pop_back(); more++; }
  for (const auto &p : placed) {
    const int i = p.first, ry = p.second, m = due_min(g_tasks[i]), y = at_y(m);
    display.fillRect(rx + 3, y - 1, 24, 3, INK);
    if (ry != y) { display.fillRect(rx + 25, y - 1, 3, ry - y + 2, INK); display.fillRect(rx + 25, ry - 1, 9, 3, INK); }
    display.fillRect(rowX, ry - 18, right - rowX, 36, PAPER);
    checkbox(rowX + 2, ry - 14, 28, g_tasks[i].done);
    const String at = hm_short(m);
    task_title(g_tasks[i], F_B25, rowX + 42, ry - 17, right - rowX - 52 - ui_width(F_R20, at));
    ui_text(F_R20, at, right, ry - 13, 26, AL_RIGHT);
    row_hit(ry - 18, 36, i, rowX + 38, rowX, right);
  }
  if (live) {  // now: a tag over the hour labels
    display.fillRoundRect(rx - 70, ny - 13, 68, 26, 4, INK);
    ui_text(F_B20, hm_short(nowMin), rx - 36, ny - 13, 26, AL_CENTER, PAPER, INK);
  }
  if (noAny) {
    if (more) ui_text(F_R20, "+" + String(more) + TR(" more", " việc nữa"), L ? rowX + 2 : 136, L ? moreY - 13 : end + 10, 26);
    return;
  }
  int nd = 0;  // any lists the date-only ones (All day) first, then the undated (Other)
  while (nd < int(any.size()) && g_tasks[any[nd]].due.length()) nd++;
  if (L) { day_groups_land(any, nd, more); return; }
  if (nd) any.resize(nd);  // one group only: All day, or Other when there is none
  const int rows = min(2, int(any.size()));
  more += int(any.size()) - rows;
  if (rows) ui_text(F_B20, nd ? TR("All day", "Cả ngày") : TR("Other", "Khác"), 40, OTHER_Y + 4, 26);
  for (int k = 0; k < rows; k++) {
    const int y = OTHER_Y + 38 * k;
    checkbox(136, y + 2, 28, g_tasks[any[k]].done);
    task_title(g_tasks[any[k]], F_B25, 176, y, 264);
    row_hit(y - 3, 38, any[k], 172);
  }
  if (more) ui_text(F_R20, "+" + String(more) + TR(" more", " việc nữa"), 136, OTHER_Y + 38 * rows + 4, 26);
}

// 02d2: the day's tasks as a list (untimed first, then timed); progress bar + done / all that day. Today, with
// anything overdue: an Overdue group on top (due date on the right), then a Today header (Figma A 02d2).
inline void draw_day_list() {
  const bool L = landscape();
  const long day = view_day(), today = today_num();
  std::vector<int> timed, any, rows;
  day_tasks(day, timed, any);
  if (day == today)
    for (int i : todo_order(g_tasks))
      if (!g_tasks[i].done && g_tasks[i].due.length() && due_day(g_tasks[i]) < today) rows.push_back(i);
  const int nOver = int(rows.size());
  rows.insert(rows.end(), any.begin(), any.end());
  rows.insert(rows.end(), timed.begin(), timed.end());
  int done = 0;
  for (int k = nOver; k < int(rows.size()); k++) done += g_tasks[rows[k]].done;
  const int total = int(rows.size()) - nOver, rw = display.width() - 80;
  ui_text(F_X32, ui_fit(F_X32, day_title(day), rw), 40, 100, 42);
  const int py = L ? 146 : 148;
  const int cw = ui_text(F_R25, String(done) + "/" + total, 40 + rw, py, 33, AL_RIGHT);
  const int barW = rw - cw - 16, barY = py + (33 - 16) / 2;
  ui_card(40, barY, barW, 16, 8, 2);
  if (total > 0 && done > 0) display.fillRoundRect(40, barY, max(16, barW * done / total), 16, 8, INK);
  if (rows.empty()) {
    g_dayPages = 1;
    g_dayPage = 0;
    ui_text(F_R25, TR("Nothing planned", "Chưa có việc"), display.width() / 2, L ? 290 : 420, 33, AL_CENTER);
    return;
  }
  const std::vector<ListSlot> lay = day_list_layout(nOver, total, L);
  g_dayPages = lay.back().page + 1;
  g_dayPage = constrain(g_dayPage, 0, g_dayPages - 1);
  const int colW = L ? ALL_COL_W : 400, pitch = L ? 46 : 52;
  for (const ListSlot &s : lay) {
    if (s.page != g_dayPage) continue;
    const int x = 40 + s.col * 380, y = s.y;
    if (s.item < 0) {  // group header, like 02a's
      ui_text(F_B25, s.item == -1 ? TR("Overdue", "Quá hạn") : TR("Today", "Hôm nay"), x, y, 33);
      ui_text(F_B25, String(s.item == -1 ? nOver : total), x + colW, y, 33, AL_RIGHT);
      display.fillRect(x, y + 38, colW, 3, INK);
      continue;
    }
    const Task &t = g_tasks[rows[s.item]];
    const int m = due_min(t);
    const String at = s.item < nOver ? d_mon(due_day(t)) : m >= 0 ? hm_text(m) : String("");
    checkbox(x, y + 2, 28, t.done);
    const int tw = at.length() ? ui_text(F_R20, at, x + colW, y + 4, 26, AL_RIGHT) + 10 : 0;
    task_title(t, F_B25, x + 40, y, colW - 40 - tw);
    row_hit(y - 6, pitch, rows[s.item], x + 36, x, x + colW);
  }
  if (g_dayPages > 1) ui_page_counter(String(g_dayPage + 1) + "/" + g_dayPages);
}

// 02w: Monday to Sunday, a box per task (filled = done); today's row black. A tap opens that day.
// On its long edge: seven day cards side by side, today's black.
inline void draw_week() {
  const bool L = landscape();
  const long today = today_num(), mon = monday_of(view_day());
  int y0, m0, d0, y1, m1, d1;
  civil(mon, y0, m0, d0);
  civil(mon + 6, y1, m1, d1);
  const String range = m0 == m1 ? (g_vi ? String(d0) + " đến " + d1 + " tháng " + m1 : String(d0) + " to " + d1 + " " + MONTHS[m1 - 1])
                                : d_mon(mon) + TR(" to ", " đến ") + d_mon(mon + 6);
  ui_text(F_X32, ui_fit(F_X32, range, display.width() - 80), 40, L ? 104 : 108, 42);
  int open = 0, done = 0;
  for (const Task &t : g_tasks) if (t.task && due_day(t) >= mon && due_day(t) < mon + 7) (t.done ? done : open)++;
  const int fm = focus_week_mins(mon);
  ui_text(F_R20, String(open) + TR(" to do, ", " việc, ") + done + TR(" done", " xong") + (fm ? ", " + dur_hm(fm) + TR(" focus", " tập trung") : String("")), 40, L ? 148 : 152, 26);
  for (int i = 0; i < 7; i++) {
    const long d = mon + i;
    const bool inv = d == today;
    const uint16_t fg = inv ? PAPER : INK, bg = inv ? INK : PAPER;
    int y_, m_, dd;
    civil(d, y_, m_, dd);
    int n = 0, nd = 0;
    String first;
    if (L) {  // a card: day, date, boxes three across, done / all
      const int x = 40 + 104 * i, cx = x + 48;
      if (inv) display.fillRoundRect(x, WEEK_CARD_Y, 96, WEEK_CARD_H, 10, INK);
      else ui_card(x, WEEK_CARD_Y, 96, WEEK_CARD_H, 10, 3);
      ui_text(F_R20, day3(weekday(d)), cx, 198, 26, AL_CENTER, fg, bg);
      ui_text(F_X32, String(dd), cx, 224, 42, AL_CENTER, fg, bg);
      for (const Task &t : g_tasks) {
        if (!t.task || due_day(t) != d) continue;
        if (n < 12) {
          const int bx = x + 10 + 28 * (n % 3), by = 282 + 28 * (n / 3);
          display.fillRoundRect(bx, by, 20, 20, 3, fg);
          if (!t.done) display.fillRoundRect(bx + 3, by + 3, 14, 14, 1, bg);
        }
        n++;
        nd += t.done;
      }
      ui_text(F_R25, n ? String(nd) + "/" + n : String("0"), cx, 408, 33, AL_CENTER, fg, bg);
      continue;
    }
    const int y = WEEK_Y + WEEK_PITCH * i;
    if (inv) display.fillRoundRect(28, y - 6, 424, 72, 10, INK);
    ui_text(F_B25, String(day3(weekday(d))) + " " + dd, 40, y, 33, AL_LEFT, fg, bg);
    for (const Task &t : g_tasks) {
      if (!t.task || due_day(t) != d) continue;
      if (n < 7) {
        const int bx = 150 + 28 * n;
        display.fillRoundRect(bx, y + 6, 20, 20, 3, fg);
        if (!t.done) display.fillRoundRect(bx + 3, y + 9, 14, 14, 1, bg);
      }
      n++;
      nd += t.done;
      if (!t.done && !first.length()) first = t.text;
    }
    ui_text(F_R25, n ? String(nd) + "/" + n : String("0"), 440, y, 33, AL_RIGHT, fg, bg);
    const String sub = !n ? TR("Nothing planned", "Chưa có việc") : !first.length() ? TR("All done", "Xong hết")
                     : inv ? TR("Next: ", "Tiếp: ") + first : first;
    ui_text(F_R20, ui_fit(F_R20, sub, 400), 40, y + 34, 26, AL_LEFT, fg, bg);
    if (!inv && d + 1 != today && i < 6) display.fillRect(40, y + 68, 400, 2, INK);
  }
}
inline int week_row_at(int x, int y) {  // the day tapped: a row, or a card on its long edge
  if (landscape()) { const int i = (x - 40) / 104; return y >= WEEK_CARD_Y && y < WEEK_CARD_Y + WEEK_CARD_H && x >= 40 && i < 7 ? i : -1; }
  const int i = (y - WEEK_Y + 6) / WEEK_PITCH;
  return y >= WEEK_Y - 6 && i < 7 ? i : -1;
}

inline void stats_icon(int x, int y) {  // 26 x 26 bar chart
  display.fillRect(x, y + 23, 26, 3, INK);
  display.fillRect(x + 2, y + 12, 6, 11, INK);
  display.fillRect(x + 10, y + 2, 6, 21, INK);
  display.fillRect(x + 18, y + 8, 6, 15, INK);
}
inline bool stats_hit(int x, int y) { return y >= 90 && y < 160 && x >= (landscape() ? 690 : 370); }  // 02a: the Stats icon opens 02t

// 02a: Overdue, Today, This week, Later, Other (no date), Done, each folded by a tap on its header (Done starts folded); pages of rows.
// On its long edge: two columns a page.
inline void draw_todo();
inline void draw_all() {
  const long today = today_num(), sun = today >= 0 ? monday_of(today) + 6 : -1;
  auto group = [&](const Task &t) {
    if (t.done) return 5;
    const long d = due_day(t);
    if (d < 0) return 4;
    if (today < 0) return 3;
    return d < today ? 0 : d == today ? 1 : d <= sun ? 2 : 3;
  };
  std::vector<int> grp[6];
  int open = 0, n = 0;
  for (int i : todo_order(g_tasks)) { grp[group(g_tasks[i])].push_back(i); open += !g_tasks[i].done; n++; }
  static const char *const EN[] = {"Overdue", "Today", "This week", "Later", "Other", "Done"},
                    *const VI[] = {"Quá hạn", "Hôm nay", "Tuần này", "Sau này", "Khác", "Đã xong"};
  const bool L = landscape();
  const int bottom = L ? 436 : ALL_BOTTOM, cw = L ? ALL_COL_W : 400;  // column width
  ui_text(F_X32, TR("All to-dos", "Tất cả việc"), 40, 100, 42);
  ui_text(F_R20, String(open) + TR(" to do, ", " việc, ") + (n - open) + TR(" done", " xong"), 40, 146, 26);
  stats_icon(L ? 734 : 414, 123 - 13);  // right, centred on the two lines; opens 02t
  const int jump = g_jump;
  g_jump = -1;
  if (jump >= 0) g_fold[jump] = false;
  // Lay out every page, draw the one shown; a header never ends a page.
  int page = 0, col = 0, y = ALL_TOP;
  auto room = [&](int need) {
    if (y + need <= bottom) return;
    if (L && !col) col = 1;  // the right column, then the next page
    else { page++; col = 0; }
    y = ALL_TOP;
  };
  g_heads.clear();
  for (int g = 0; g < 6; g++) {
    if (grp[g].empty()) continue;
    const bool fold = g_fold[g];
    room((y > ALL_TOP ? 12 : 0) + (fold ? 46 : 100));
    if (y > ALL_TOP) y += 12;
    if (g == jump && page != g_todoPage) { g_todoPage = page; draw_todo(); return; }  // drawn again, on its page
    if (page == g_todoPage) {
      const int x = 40 + col * 380;
      ui_text(F_B25, TR(EN[g], VI[g]), x, y, 33);
      ui_text(F_B25, String(grp[g].size()), x + cw - 36, y, 33, AL_RIGHT);
      if (fold) ui_icon(ICON_CHEV, x + cw - 26, y + 3);
      else ui_icon(ICON_CHEVDOWN22, x + cw - 24, y + 5);
      display.fillRect(x, y + 38, cw, 3, INK);
      g_heads.push_back({int16_t(y), int16_t(x), int8_t(g)});
    }
    y += fold ? 46 : 54;
    if (fold) continue;
    for (int i : grp[g]) {
      room(46);
      if (page == g_todoPage) {
        const Task &t = g_tasks[i];
        const long d = due_day(t);
        const String when = d < 0 ? String("") : d == today ? (due_min(t) >= 0 ? hm_short(due_min(t)) : String(""))
                          : g == 2 ? String(day3(weekday(d))) : d_mon(d);
        const int x = 40 + col * 380;
        checkbox(x, y + 3, 26, t.done);
        task_title(t, F_R25, x + 40, y, cw - 50 - ui_width(F_R20, when));
        ui_text(F_R20, when, x + cw, y + 4, 26, AL_RIGHT);
        row_hit(y - 6, 46, i, x + 34, x, x + cw);
      }
      y += 46;
    }
  }
  g_todoPages = page + 1;
  if (g_todoPage >= g_todoPages) { g_todoPage = g_todoPages - 1; draw_todo(); return; }  // rows deleted or folded since
  if (g_todoPages <= 1) return;
  ui_page_counter(String(g_todoPage + 1) + "/" + g_todoPages);
}
inline int todo_head_at(int x, int y) {
  const int cw = landscape() ? ALL_COL_W : 400;
  for (const HeadHit &h : g_heads) if (y >= h.y - 6 && y < h.y + 44 && x >= h.x && x < h.x + cw) return h.g;
  return -1;
}

inline void draw_todo() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  g_rows.clear();
  g_heads.clear();
  g_overdue = -1;
  const TodoView v = today_num() < 0 ? TV_ALL : g_view;  // no clock yet: no today to show
  todo_tabs(v);
  bool any = false;
  for (const Task &t : g_tasks) any |= t.task;
  if (!any) {
    const int cx = display.width() / 2, y = landscape() ? 130 : 318;  // centred under the tabs
    ui_icon(ICON_CHECK_CIRCLE64, cx - 32, y);
    ui_text(F_X30, TR("No tasks yet", "Chưa có việc nào"), cx, y + 80, 40, AL_CENTER);
    ui_wrap(F_R25, TR("Hold ● to add by voice, or add one on the phone page.", "Giữ ● để thêm bằng giọng nói, hoặc thêm trên trang điện thoại."), cx - 200, y + 136, 400, 33, 3, AL_CENTER);
    g_todoPages = 1;
    return;
  }
  if (v == TV_DAY) g_dayList ? draw_day_list() : draw_day();
  else if (v == TV_WEEK) draw_week();
  else draw_all();
}

// ---------- 02e Task: read-only text, DEADLINE drop-down (Date / Time), Created, Delete | Done ----------
// Deadline = Date and Time, each on/off. Both off = none; Time only = today at that time;
// Date only = a date-only @due.
struct Deadline {
  bool dateOn = false, timeOn = false;
  long sel = 0;     // chosen day (day_num)
  int mins = 9 * 60;
  int y = 2026, m = 1;  // month shown in 02c
};
struct TaskEdit {
  int idx = -1;
  String text, created;
  Deadline dl, dl0;     // dl0: as opened, to tell an edit from no change
  bool dlOpen = false;  // DEADLINE drop-down shows Date and Time
};
inline TaskEdit g_ed;
inline Deadline g_dlUndo;  // restored by Cancel in 02c / 02h
constexpr int FIELD_X = 40, FIELD_Y = 120, FIELD_W = 400, FIELD_H = 76, ROW_H = 48;

inline Deadline dl_from(const String &due) {
  Deadline d;
  const String now = now_key();
  d.dateOn = due.length() > 0;
  d.timeOn = due.length() == 16;
  d.sel = ymd_num(due.length() ? due : now.length() ? now : String("2026-01-01"));
  if (d.timeOn) d.mins = due.substring(11, 13).toInt() * 60 + due.substring(14).toInt();
  int day;
  civil(d.sel, d.y, d.m, day);
  return d;
}

inline bool dl_same(const Deadline &a, const Deadline &b) {  // same deadline (the month shown doesn't count)
  return a.dateOn == b.dateOn && a.timeOn == b.timeOn && (!a.dateOn || a.sel == b.sel) && (!a.timeOn || a.mins == b.mins);
}

inline bool dl_due(const Deadline &d, String &due) {  // false: Time only, but no clock for "today" yet
  if (!d.dateOn && !d.timeOn) { due = ""; return true; }
  const String now = now_key();
  if (!d.dateOn && !now.length()) return false;
  due = (d.dateOn ? ymd(d.sel) : now.substring(0, 10)) + (d.timeOn ? " " + hhmm(d.mins) : String(""));
  return true;
}

inline String dmy(long n) {  // "17/11/26"
  int y, m, d;
  civil(n, y, m, d);
  char b[9];
  snprintf(b, sizeof b, "%02d/%02d/%02d", d, m, y % 100);
  return b;
}

inline String stamp(const String &at) {  // Created: "2026-11-20 09:05" -> "20/11/26 9:05 AM" / "20/11/26 09:05"
  const String hm = short_hm(at);
  return dmy(ymd_num(at)) + (hm.length() ? " " + hm : String(""));
}

// Settings-style row (Figma Row/...): Bold 28 label, a toggle.
inline void toggle_row(int y, const String &label, bool on) {
  ui_text(F_B28, label, 40, y + 18, 37);
  ui_toggle(372, y + 17, on);
}

// The task, wrapped (3 lines, then "…"), in its box; the rows below follow its height, 48 px apart.
// The Focus block sits at 428, or right under the rows (compact) when a long title or an open Deadline pushes them down.
inline int g_fieldH = FIELD_H;
constexpr int FIELD_LINES = 3;
// On its long edge (Figma 02e horizontal): the task, Deadline and Created on the left (340 wide), Focus and Delete | Done on the right.
constexpr int ED_LAND_W = 340, ED_LAND_FY = 114;
inline int row0() { return landscape() ? ED_LAND_FY + g_fieldH + 9 : FIELD_Y + g_fieldH + 12; }  // Deadline row; Date, Time, Created follow
inline int date_y() { return row0() + ROW_H; }
inline int time_y() { return row0() + 2 * ROW_H; }
inline int created_y() { return row0() + (g_ed.dlOpen ? 3 : 1) * ROW_H; }
inline int rows_end() { return created_y() + (g_ed.created.length() ? ROW_H : 0); }
inline int focus_top() { return max(428, rows_end() + 8); }
inline bool ed_compact() { return !landscape() && focus_top() > 450; }  // the full block no longer fits above Delete / Done
inline int ed_btn_y() { return ed_compact() ? 714 : 717; }
inline int ed_btn_h() { return ed_compact() ? 60 : 67; }
inline void draw_focus_block();  // focus_ui.h

struct Box { int x, y, w, h; };
inline Box ed_btn(int i) {  // 0 Wallpaper (Delete while the Poster app is off), 1 Done
  if (landscape()) return i ? Box{632, 396, 128, 60} : Box{420, 396, 200, 60};
  return Box{40 + 206 * i, ed_btn_y(), 194, ed_btn_h()};
}
// The top bar's boxed Cancel and Delete icon (Figma 02e): 0 Cancel, 1 Delete, right-aligned on the top bar.
// With the Poster app off, Cancel is alone there: Delete is ed_btn(0).
inline Box ed_top(int i) {
  const int r = landscape() ? 760 : 440, y = landscape() ? 49 : 55;
  if (i) return {r - 44, y, 44, 44};
  const int w = ui_width(F_R25, TR("Cancel", "Huỷ")) + 28;
  return {r - (app_shown(APP_POSTER) ? 54 : 0) - w, y, w, 44};
}
inline void ed_topbar() {
  const Box c = ed_top(0), d = ed_top(1);
  ui_card(c.x, c.y, c.w, c.h, 10, 3);
  ui_text(F_R25, TR("Cancel", "Huỷ"), c.x + c.w / 2, c.y + 6, 33, AL_CENTER);
  if (!app_shown(APP_POSTER)) return;
  ui_card(d.x, d.y, d.w, d.h, 10, 3);
  ui_icon(ICON_TRASH24, d.x + 10, d.y + 10);
}
inline int ed_right() { return landscape() ? 40 + ED_LAND_W : 440; }  // the left column's right edge

inline void ed_row(int y, const String &label, const String &value, bool chev) {
  const int r = ed_right();
  ui_text(F_B25, label, 40, y + 7, 33);
  if (!chev && landscape()) ui_text(F_R20, value, r, y + 11, 26, AL_RIGHT);  // Created: smaller, beside its label
  else ui_text(F_R25, value, chev ? r - 38 : r, y + 7, 33, AL_RIGHT);
  if (chev) ui_icon(ICON_CHEV, r - 26, y + 11);
}

inline void chevron_down(int x, int y) {  // ICON_CHEV turned down (26 x 26 box), 3 px stroke
  for (int t = 0; t < 3; t++) { display.drawLine(x + 6, y + 9 + t, x + 13, y + 16 + t, INK); display.drawLine(x + 13, y + 16 + t, x + 20, y + 9 + t, INK); }
}

inline void draw_task_editor() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  if (landscape()) {  // top bar across the width; the task in Bold 25 (Figma)
    ui_text(F_X32, TR("Task", "Việc"), 40, 50, 42);
    display.fillRect(40, 98, 720, 3, INK);
    std::vector<String> ls = ui_lines(F_B25, g_ed.text, ED_LAND_W - 32, FIELD_LINES);
    if (ls.empty()) ls.push_back("");
    g_fieldH = 26 + 33 * int(ls.size());
    ui_card(40, ED_LAND_FY, ED_LAND_W, g_fieldH, 10, 3);
    for (int i = 0; i < int(ls.size()); i++) ui_text(F_B25, ls[i], 56, ED_LAND_FY + 14 + 33 * i, 33);
  } else {
    ui_topbar(TR("Task", "Việc"), "");
    std::vector<String> ls = ui_lines(F_B26, g_ed.text, FIELD_W - 2 * 19 - 6, FIELD_LINES);
    if (ls.empty()) ls.push_back("");
    g_fieldH = FIELD_H + 34 * (int(ls.size()) - 1);
    ui_card(FIELD_X, FIELD_Y, FIELD_W, g_fieldH, 10, 3);
    for (int i = 0; i < int(ls.size()); i++) ui_text(F_B26, ls[i], 59, FIELD_Y + 21 + 34 * i, 34);
  }
  const int y = row0();
  ui_text(F_B25, TR("Deadline (Optional)", "Hạn chót (Tuỳ chọn)"), 40, y + 7, 33);
  if (g_ed.dlOpen) chevron_down(ed_right() - 26, y + 11);
  else ui_icon(ICON_CHEV, ed_right() - 26, y + 11);
  if (g_ed.dlOpen) {
    ed_row(date_y(), TR("Date", "Ngày"), g_ed.dl.dateOn ? dmy(g_ed.dl.sel) : TR("Off", "Tắt"), true);
    ed_row(time_y(), TR("Time", "Giờ"), g_ed.dl.timeOn ? hm_text(g_ed.dl.mins) : TR("Off", "Tắt"), true);
  }
  if (g_ed.created.length()) ed_row(created_y(), TR("Created", "Ngày tạo"), stamp(g_ed.created), false);
  draw_focus_block();
  ed_topbar();
  const Box wall = ed_btn(0), done = ed_btn(1);
  if (app_shown(APP_POSTER)) ui_button(wall.x, wall.y, wall.w, wall.h, false, &ICON_POSTER24, TR("Wallpaper", "Hình nền"));
  else ui_button(wall.x, wall.y, wall.w, wall.h, false, &ICON_TRASH24, TR("Delete", "Xoá"));
  ui_button(done.x, done.y, done.w, done.h, true, &ICON_CHECK24, TR("Done", "Xong"));
}

// ---------- 02c Date ----------
constexpr int CAL_TOP = 280, CELL_W = 57, CELL_H = 48;

inline int cal_x(int col) { return 40 + col * 400 / 7; }
inline long month_first() { return day_num(g_ed.dl.y, g_ed.dl.m, 1); }
inline int month_lead() { return (weekday(month_first()) + 6) % 7; }  // Monday-first column of day 1
inline int month_days() { return day_num(g_ed.dl.y + (g_ed.dl.m == 12), g_ed.dl.m % 12 + 1, 1) - month_first(); }

inline void date_month(int step) {
  Deadline &d = g_ed.dl;
  d.m += step;
  if (d.m < 1) { d.m = 12; d.y--; }
  if (d.m > 12) { d.m = 1; d.y++; }
}

inline void draw_date() {
  const Deadline &dl = g_ed.dl;
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(TR("Date", "Ngày"), TR("Cancel", "Huỷ"));
  toggle_row(112, TR("Date", "Ngày"), dl.dateOn);
  if (dl.dateOn) {
    ui_icon(ICON_LEFT30, 40, 196);
    ui_text(F_X25, (g_vi ? "Tháng " + String(dl.m) : String(MONTHS[dl.m - 1])) + " " + dl.y, W / 2, 194, 33, AL_CENTER);
    ui_icon(ICON_RIGHT30, 410, 196);
    static const char *const WD[] = {"Mo", "Tu", "We", "Th", "Fr", "Sa", "Su"}, *const WD_VI[] = {"T2", "T3", "T4", "T5", "T6", "T7", "CN"};
    for (int c = 0; c < 7; c++) ui_text(F_B25, TR(WD[c], WD_VI[c]), cal_x(c) + CELL_W / 2, 237, 33, AL_CENTER);
    const String now = now_key();
    const long first = month_first(), today = now.length() ? ymd_num(now) : -9;
    for (int d = 1, n = month_days(); d <= n; d++) {
      const int cell = month_lead() + d - 1, x = cal_x(cell % 7), y = CAL_TOP + cell / 7 * CELL_H;
      const bool sel = first + d - 1 == dl.sel, tod = first + d - 1 == today;
      if (sel) display.fillRoundRect(x, y, CELL_W, CELL_H, 8, INK);
      else if (tod) ui_card(x, y, CELL_W, CELL_H, 8, 2);
      ui_text(sel || tod ? F_X25 : F_R25, String(d), x + CELL_W / 2, y + 8, 33, AL_CENTER, sel ? PAPER : INK, sel ? INK : PAPER);
    }
  }
  ui_button(40, 711, 400, 73, true, nullptr, TR("Done", "Xong"));
}

inline bool date_day_at(int x, int y) {  // tap on a day cell -> select it
  if (x < 40 || x >= 440 || y < CAL_TOP || y >= CAL_TOP + 6 * CELL_H) return false;
  const int d = (y - CAL_TOP) / CELL_H * 7 + (x - 40) * 7 / 400 - month_lead() + 1;
  if (d < 1 || d > month_days()) return false;
  g_ed.dl.sel = month_first() + d - 1;
  return true;
}

// ---------- 02h Time: HH:MM fields + number pad ----------
inline TimeEntry g_te;
constexpr int TF_Y = 224, TF_W = 140, TF_H = 100;
inline const int TF_X[2] = {65, 276};
constexpr int AP_Y = 356, AP_W = 194, AP_H = 67;  // AM | PM under the fields (Figma 02h), 12-hour only
inline const int AP_X[2] = {40, 246};

inline void time_begin() {
  g_te = TimeEntry();
  const int h = g_ed.dl.mins / 60;
  char b[3];
  snprintf(b, sizeof b, "%02d", g_h24 ? h : (h + 11) % 12 + 1);
  g_te.f[0] = b;
  g_te.f[1] = hhmm(g_ed.dl.mins).substring(3);
  g_te.pm = h >= 12;
}

inline void time_commit() {  // 12 AM = 0:xx; "" counts as 0, i.e. 12
  const int h = g_te.f[0].toInt();
  g_ed.dl.mins = (g_h24 ? h : h % 12 + (g_te.pm ? 12 : 0)) * 60 + g_te.f[1].toInt();
}

inline void time_fields() {
  display.fillRect(40, TF_Y, 400, TF_H, PAPER);
  for (int i = 0; i < 2; i++) {
    const bool on = i == g_te.active;
    if (on) display.fillRoundRect(TF_X[i], TF_Y, TF_W, TF_H, 12, INK);
    else ui_card(TF_X[i], TF_Y, TF_W, TF_H, 12, 3);
    ui_text(F_X64, g_te.f[i], TF_X[i] + TF_W / 2, TF_Y + 8, 84, AL_CENTER, on ? PAPER : INK, on ? INK : PAPER);
  }
  ui_text(F_X64, ":", W / 2, TF_Y + 8, 84, AL_CENTER);
  if (g_h24) return;
  display.fillRect(40, AP_Y, 400, AP_H, PAPER);
  for (int i = 0; i < 2; i++) ui_button(AP_X[i], AP_Y, AP_W, AP_H, g_te.pm == bool(i), nullptr, i ? "PM" : "AM");
}

// Keypad keys 0..11 = 1-9, backspace, 0, Done (Figma Keypad: 3 x 146 px columns, 68 px rows).
inline int pad_x(int i) { return 12 + i % 3 * 155; }
inline int pad_y(int i) { return 524 + i / 3 * 68; }

inline void draw_keypad() {
  display.fillRect(0, KB_TOP, W, KB_H, PAPER);
  display.fillRect(0, KB_TOP, W, 2, INK);
  for (int i = 0; i < 12; i++) {
    const int x = pad_x(i), y = pad_y(i);
    if (i == 11) {
      display.fillRoundRect(x, y, 146, 60, 6, INK);
      ui_icon(ICON_KB_ENTER, x + 61, y + 18, PAPER);  // ↵ only, like the letter keyboard
      continue;
    }
    ui_card(x, y, 146, 60, 6, 2);
    if (i == 9) ui_icon(ICON_KB_BACKSPACE, x + 58, y + 15);
    else ui_text(F_B25, String(i == 10 ? 0 : i + 1), x + 73, y + 14, 33, AL_CENTER);
  }
}

inline int keypad_hit(int x, int y) {
  if (y < 520 || x < 8) return -1;
  const int c = min((x - 8) / 155, 2), r = min((y - 520) / 68, 3);
  return r * 3 + c;
}

inline void draw_time() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(TR("Time", "Giờ"), TR("Cancel", "Huỷ"));
  toggle_row(112, TR("Time", "Giờ"), g_ed.dl.timeOn);
  if (g_ed.dl.timeOn) {
    time_fields();
    draw_keypad();
  } else {
    ui_button(40, 711, 400, 73, true, nullptr, TR("Done", "Xong"));
  }
}

// ---------- 02f Delete task / 03f Delete note ----------
inline void draw_delete(const char *question, const char *action = nullptr) {  // also 02j Discard changes
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  display.fillCircle(240, 337, 80, INK);  // badge 160x160, 5 px ring
  display.fillCircle(240, 337, 75, PAPER);
  ui_icon(ICON_TRASH64, 208, 305);
  ui_text(F_X40, question, W / 2, 435, 53, AL_CENTER);
  ui_button(40, 705, 193, 79, false, &ICON_TRASH24, action ? action : TR("Delete", "Xoá"));
  ui_button(247, 705, 193, 79, true, &ICON_X24, TR("Cancel", "Huỷ"));
}

// ---------- No microSD card (Figma 02k To-do / 03j Notes) ----------
inline bool g_nosdNotes = false;  // which app sent us here: Retry returns to it
inline void draw_nosd() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(g_nosdNotes ? TR("Notes", "Ghi chú") : TR("To-do", "Việc cần làm"), "");
  ui_icon(ICON_SD64, 208, 301);
  const bool bad = sd_inserted();  // a card is in but won't mount: not FAT32, or damaged (02k1 / 03j1 / 07b1)
  ui_text(F_X30, bad ? TR("Can’t read card", "Không đọc được thẻ") : TR("No microSD card", "Không có thẻ SD"), W / 2, 381, 40, AL_CENTER);
  ui_wrap(F_R25, bad ? TR("Format it as FAT32 on a computer, then tap Retry.", "Hãy định dạng thẻ thành FAT32 trên máy tính, rồi nhấn Thử lại.")
                     : TR("Insert a FAT32 card, then tap Retry.", "Lắp thẻ FAT32, rồi chạm Thử lại."), 40, 437, 400, 33, 3, AL_CENTER);
  ui_button(40, 712, 400, 72, true, &ICON_RETRY30, TR("Retry", "Thử lại"), 10);
}

// Figma 02l / 03k: shown at once while a card that is in but not mounted yet is read (the spin icon's grey track drops out on 1-bit).
inline void draw_sd_loading(bool notes) {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(notes ? TR("Notes", "Ghi chú") : TR("To-do", "Việc cần làm"), "");
  ui_icon(ICON_SPIN64, 208, 342);
  ui_text(F_X30, TR("Loading…", "Đang tải…"), W / 2, 422, 40, AL_CENTER);
  ui_partial(0, 0, W, H);
}
