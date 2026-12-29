// Focus screens (Figma To-do redesign, Version A): 02f Focus (Pomodoro, Timer, Countdown), 02g Break, 02f4 Countdown done,
// 02t Workday, 04p Focus settings (Pomodoro | Countdown), the Focus block on 02e and the tick dial.
// Drawing and hit areas only; screens.h navigates.
#pragma once
#include <math.h>
#include "todo_ui.h"
#include "focus.h"

inline FocusCfg g_fcfg;   // 04p
inline FocusRun g_run;    // the Focus running now (one at a time); kept in RAM, light sleep keeps it
inline bool focus_live() { return fr_on(g_run); }  // the list's Focus tab

inline void focus_cfg_load() {
  FocusCfg c;
  c.focus = cfg_get("fo_len", "25").toInt();
  c.shortBreak = cfg_get("fo_sb", "5").toInt();
  c.longBreak = cfg_get("fo_lb", "15").toInt();
  c.rounds = cfg_get("fo_rn", "4").toInt();
  c.countdown = cfg_get("fo_cd", "2700").toInt();
  c.autoStart = cfg_get("fo_auto") == "1";
  c.buzzer = cfg_get("fo_buzz", "1") == "1";
  g_fcfg = c;
}
inline void focus_cfg_save() {
  cfg_set("fo_len", String(g_fcfg.focus));
  cfg_set("fo_sb", String(g_fcfg.shortBreak));
  cfg_set("fo_lb", String(g_fcfg.longBreak));
  cfg_set("fo_rn", String(g_fcfg.rounds));
  cfg_set("fo_cd", String(g_fcfg.countdown));
  cfg_set("fo_auto", g_fcfg.autoStart ? "1" : "0");
  cfg_set("fo_buzz", g_fcfg.buzzer ? "1" : "0");
}

inline long epoch_now() { return long(time(nullptr)); }
inline bool clock_set() { tm t; return local_now(t); }
inline int min_of_day(long t) { const time_t tt = t; tm m; localtime_r(&tt, &m); return m.tm_hour * 60 + m.tm_min; }

// ---------- drawing pieces ----------
inline void ui_thick(float x0, float y0, float x1, float y1, float w, uint16_t c = INK) {  // a line w px wide
  const float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
  if (l < 0.1f) return;
  const float nx = -dy / l * w / 2, ny = dx / l * w / 2;
  display.fillTriangle(lroundf(x0 + nx), lroundf(y0 + ny), lroundf(x0 - nx), lroundf(y0 - ny), lroundf(x1 + nx), lroundf(y1 + ny), c);
  display.fillTriangle(lroundf(x0 - nx), lroundf(y0 - ny), lroundf(x1 - nx), lroundf(y1 - ny), lroundf(x1 + nx), lroundf(y1 + ny), c);
}
inline float dial_x(int cx, float r, float deg) { return cx + r * sinf(deg * float(M_PI) / 180); }  // 0 deg = 12 o'clock, clockwise
inline float dial_y(int cy, float r, float deg) { return cy - r * cosf(deg * float(M_PI) / 180); }

inline void ui_wedge(int cx, int cy, int r, float deg, uint16_t c = INK) {
  for (float a = 0; a < deg; a += 2) {
    const float b = min(a + 2, deg);
    display.fillTriangle(cx, cy, lroundf(dial_x(cx, r, a)), lroundf(dial_y(cy, r, a)), lroundf(dial_x(cx, r, b)), lroundf(dial_y(cy, r, b)), c);
  }
}

// Break: the wedge's outline in dashes (Figma dash 10 / 8, 4 px).
inline void ui_wedge_dashed(int cx, int cy, int r, float deg) {
  std::vector<std::pair<float, float>> pts{{float(cx), float(cy)}};
  for (float a = 0; a <= deg; a += 2) pts.push_back({dial_x(cx, r, a), dial_y(cy, r, a)});
  pts.push_back({dial_x(cx, r, deg), dial_y(cy, r, deg)});
  pts.push_back({float(cx), float(cy)});
  float run = 0;  // position in the 18 px dash cycle
  for (size_t i = 1; i < pts.size(); i++) {
    const float x0 = pts[i - 1].first, y0 = pts[i - 1].second, dx = pts[i].first - x0, dy = pts[i].second - y0, l = sqrtf(dx * dx + dy * dy);
    for (float s = 0; s < l;) {
      const float in = fmodf(run, 18), step = min(l - s, in < 10 ? 10 - in : 18 - in);
      if (in < 10) ui_thick(x0 + dx * s / l, y0 + dy * s / l, x0 + dx * (s + step) / l, y0 + dy * (s + step) / l, 4);
      s += step;
      run += step;
    }
  }
}

// The 60-minute tick dial (Figma "dial", 400 px): ring, the wedge for `mins`, 60 ticks, the white middle.
inline void draw_dial(int x, int y, int size, float mins, bool dashed) {
  const int c = size / 2, cx = x + c, cy = y + c, ro = c - 4;
  display.fillCircle(cx, cy, c - 2, INK);
  display.fillCircle(cx, cy, c - 6, PAPER);
  const float deg = constrain(mins, 0.f, 60.f) * 6;
  if (deg > 0) dashed ? ui_wedge_dashed(cx, cy, ro - 20, deg) : ui_wedge(cx, cy, ro - 20, deg);
  for (int i = 0; i < 60; i++) {
    const bool maj = i % 5 == 0;
    const float a = i * 6, r1 = ro - 4, r2 = r1 - (maj ? 16 : 8);
    ui_thick(dial_x(cx, r1, a), dial_y(cy, r1, a), dial_x(cx, r2, a), dial_y(cy, r2, a), maj ? 4 : 2);
  }
  const int ri = lroundf(size * 0.24f);
  display.fillCircle(cx, cy, ri + 1, INK);
  display.fillCircle(cx, cy, ri - 2, PAPER);
}

// Figma "mini dial" on 02e: 12 ticks, the wedge for the focus length, the minutes in the middle.
inline void draw_mini_dial(int x, int y, int size, float mins, const String &label) {
  const int c = size / 2, cx = x + c, cy = y + c, ro = c - 3;
  display.fillCircle(cx, cy, ro + 1, INK);
  display.fillCircle(cx, cy, ro - 2, PAPER);
  ui_wedge(cx, cy, ro - 6, constrain(mins, 0.f, 60.f) * 6);
  for (int i = 0; i < 12; i++) ui_thick(dial_x(cx, ro, i * 30), dial_y(cy, ro, i * 30), dial_x(cx, ro - 6, i * 30), dial_y(cy, ro - 6, i * 30), 3);
  const int ri = lroundf(size * 0.27f);
  display.fillCircle(cx, cy, ri + 1, INK);
  display.fillCircle(cx, cy, ri - 2, PAPER);
  ui_text(F_B20, label, cx, cy - 13, 26, AL_CENTER);
}

// Outlined box with a label, the shape of the Workday button (r10, 3 px).
// Bold 25, or Bold 20 when the label is too wide for the button (the narrower turned ones).
inline void ui_button_label(int x, int y, int w, int h, const String &label, uint16_t fg, uint16_t bg) {
  const bool fits = ui_width(F_B25, label) <= w - 8;
  ui_text(fits ? F_B25 : F_B20, label, x + w / 2, y + (h - (fits ? 33 : 26)) / 2, fits ? 33 : 26, AL_CENTER, fg, bg);
}
inline void ui_outline_button(int x, int y, int w, int h, const String &label) {
  ui_card(x, y, w, h, 10, 3);
  ui_button_label(x, y, w, h, label, INK, PAPER);
}
inline void ui_fill_button(int x, int y, int w, int h, const String &label) {
  display.fillRoundRect(x, y, w, h, 10, INK);
  ui_button_label(x, y, w, h, label, PAPER, INK);
}

// Title, underlined: one line at 32 px, or two at 28 px, then "…" (long titles, Figma "A long" row). Centred on x,
// or from x (turned: the right column).
inline int ui_title_link(const String &s, int y, bool underline = true, int x = W / 2, int w = 400, Align al = AL_CENTER) {
  std::vector<String> ls = ui_lines(F_X32, s, w, 1);
  const bool two = ui_width(F_X32, s) > w;
  const Font &f = two ? F_X28 : F_X32;
  const int lh = two ? (al == AL_LEFT ? 37 : 34) : 42;
  if (two) ls = ui_lines(F_X28, s, w, 2);
  for (int i = 0; i < int(ls.size()); i++) {
    ui_text(f, ls[i], x, y + lh * i, lh, al);
    if (underline) { const int tw = ui_width(f, ls[i]); display.fillRect(al == AL_LEFT ? x : x - tw / 2, y + lh * i + lh - 5, tw, 2, INK); }
  }
  return lh * max<int>(ls.size(), 1);
}

// ---------- 02f Focus / 02g Break / Timer / Countdown ----------
inline String focus_big(long secs, bool up, int &digits) {  // minutes, or h:mm past 99
  const long m = up ? secs / 60 : (secs + 59) / 60;
  digits = m < 100 ? 0 : 1;
  if (m < 100) return String(m);
  return String(m / 60) + ":" + (m % 60 < 10 ? "0" : "") + String(m % 60);
}

inline String focus_mode_name(FocusMode m) {
  return m == FM_POMODORO ? TR("Focus", "Tập trung") : m == FM_TIMER ? TR("Timer", "Bấm giờ") : TR("Countdown", "Đếm ngược");
}

inline String dur_label(long secs) {  // "45 min", "1 h 30", "45 min 30 s"
  const long s = secs % 60;
  return dur_hm(secs / 60) + (s ? " " + String(s) + TR(" s", " giây") : String(""));
}

constexpr int FB_Y = 630, FB_H = 60;  // the button row (portrait)
inline int g_fbY = FB_Y, g_fbX[4] = {40, 240, 240, 440};  // the buttons drawn now: top, left, the splits between them, right (focus_tap)

// The dial with the big number and what it counts (portrait across the top, turned on the left).
inline void focus_dial(float mins, bool dashed, const String &n, bool big, const String &label) {
  const bool L = landscape();
  const int dx = 40, dy = L ? 70 : 100, ds = L ? 380 : 400, cx = dx + ds / 2;
  draw_dial(dx, dy, ds, mins, dashed);
  if (big) ui_text(F_X64, n, cx, L ? 212 : 252, 84, AL_CENTER);
  else ui_text(F_X120, n, cx, L ? 178 : 212, 126, AL_CENTER);
  ui_text(F_R20, label, cx, L ? 302 : 338, 26, AL_CENTER);
}
// Two buttons (filled left) or three (-5 | Pause | +5) across the row at y; remembered for taps.
inline void focus_buttons2(int y, const String &a, const String &b) {
  const bool L = landscape();
  const int x = L ? 460 : 40, w = L ? 146 : 194, gap = L ? 8 : 12;
  ui_fill_button(x, y, w, FB_H, a);
  ui_outline_button(x + w + gap, y, w, FB_H, b);
  g_fbY = y; g_fbX[0] = x; g_fbX[1] = g_fbX[2] = x + w + gap / 2; g_fbX[3] = x + 2 * w + gap;
}
inline void focus_buttons3(int y, const String &a, const String &b, const String &c) {
  const bool L = landscape();
  const int x = L ? 460 : 40, sw = L ? 84 : 100, mw = L ? 116 : 180, gap = L ? 8 : 10;
  ui_outline_button(x, y, sw, FB_H, a);
  ui_fill_button(x + sw + gap, y, mw, FB_H, b);
  ui_outline_button(x + sw + mw + 2 * gap, y, sw, FB_H, c);
  g_fbY = y; g_fbX[0] = x; g_fbX[1] = x + sw + gap / 2; g_fbX[2] = x + sw + mw + gap * 3 / 2; g_fbX[3] = x + 2 * sw + mw + 2 * gap;
}

// Turned, the right column is centred on the dial (y 260): its top for a column h tall.
constexpr int FOCUS_MID = 260;
inline int focus_col_top(int h) { return FOCUS_MID - h / 2; }
inline int title_h(const String &s) { return ui_width(F_X32, s) > 300 ? 74 : 42; }  // ui_title_link in the 300 px column

// Portrait: dial on top, the task and buttons under it. Turned (Figma 02f horizontal): dial left, the rest in a column right of it, centred on it.
inline void draw_focus() {
  const FocusRun &r = g_run;
  const bool L = landscape();
  const long now = epoch_now();
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  const bool brk = r.phase == FP_BREAK, up = r.mode == FM_TIMER;
  const String rest = TR("Stand up, drink water", "Đứng dậy, uống nước");
  const String back = TR("Back to ", "Quay lại ") + r.task + TR(" at ", " lúc ") + hm_short(min_of_day(r.start + r.len));
  int t = 52;  // turned: the column's top, so mode, round, task, time and buttons sit centred on the dial
  if (L) {
    const int body = brk ? ui_wrap(F_X28, rest, 0, 0, 300, 37, 2, AL_LEFT, false) * 37 + 10 + ui_wrap(F_R20, back, 0, 0, 300, 26, 2, AL_LEFT, false) * 26
                         : title_h(r.task) + 4 + 33;
    t = focus_col_top(90 + body + (g_asleep ? 0 : (brk ? 24 : 23) + FB_H));
  }
  const int tx = L ? 460 : 40;  // text column
  ui_text(F_B25, brk ? TR("Break", "Nghỉ") : focus_mode_name(r.mode), tx, t, 33);
  String right;
  if (brk) right = TR("Round ", "Vòng ") + String(r.round) + TR(" of ", "/") + String(g_fcfg.rounds) + TR(" done", " xong");
  else if (r.mode == FM_POMODORO) right = TR("Round ", "Vòng ") + String(r.round) + TR(" of ", "/") + String(g_fcfg.rounds);
  else if (up) right = TR("Counting up", "Đang đếm lên");
  else right = dur_label(r.len);
  if (L) ui_text(F_R25, right, 460, t + 36, 33);
  else ui_text(F_R25, right, 440, 52, 33, AL_RIGHT);
  const long el = fr_elapsed(r, now), left = fr_left(r, now);
  int big;
  const String n = focus_big(up ? el : left, up, big);
  focus_dial(up ? el / 60.f : (left + 59) / 60, brk, n, big,
             r.paused ? TR("paused", "tạm dừng") : brk ? TR("min break", "phút nghỉ") : up ? TR("min so far", "phút") : TR("min left", "phút còn"));
  int by = FB_Y;
  if (brk) {
    if (L) {
      const int h = ui_wrap(F_X28, rest, 460, t + 90, 300, 37, 2) * 37;
      by = t + 90 + h + 10 + ui_wrap(F_R20, back, 460, t + 90 + h + 10, 300, 26, 2) * 26 + 24;
    } else {
      ui_text(F_X28, rest, W / 2, 522, 37, AL_CENTER);
      ui_text(F_R20, ui_fit(F_R20, back, 400), W / 2, 568, 26, AL_CENTER);
    }
  } else {
    const int ty = L ? t + 90 : 520;
    const int th = L ? ui_title_link(r.task, ty, true, 460, 300, AL_LEFT) : ui_title_link(r.task, ty);
    const String sub = r.paused && el ? TR("Paused", "Tạm dừng") : up ? TR("since ", "từ ") + hm_short(min_of_day(r.start))
                     : TR("until ", "đến ") + hm_short(min_of_day((r.paused ? now : r.start) + r.len - (r.paused ? el : 0)));
    if (L) { ui_text(F_R25, sub, 460, ty + th + 4, 33); by = ty + th + 4 + 33 + 23; }
    else ui_text(F_R25, sub, W / 2, ty + th + 4, 33, AL_CENTER);
  }
  if (g_asleep) return;  // the buttons don't work asleep
  if (brk) focus_buttons2(by, TR("Skip break", "Bỏ nghỉ"), TR("+5 min", "+5 phút"));
  else if (up) focus_buttons2(by, r.paused ? TR("Resume", "Tiếp tục") : TR("Pause", "Tạm dừng"), TR("Stop", "Dừng"));
  else focus_buttons3(by, r.paused ? TR("Stop", "Dừng") : "-5",  // paused: -5 turns into Stop
                      !r.paused ? TR("Pause", "Tạm dừng") : el ? TR("Resume", "Tiếp tục") : TR("Start", "Bắt đầu"), "+5");
}

// What the Focus screen shows that changes with time: a redraw when it does.
inline String focus_face() {
  const long now = epoch_now();
  return String(int(g_run.phase)) + (g_run.mode == FM_TIMER ? fr_elapsed(g_run, now) / 60 : (fr_left(g_run, now) + 59) / 60) + (g_run.paused ? "p" : "") + g_run.round;
}

// ---------- 02f4 Countdown done ----------
inline void draw_focus_ring() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  const bool L = landscape();
  const int t = L ? focus_col_top(90 + title_h(g_run.task) + 4 + 33 + 23 + FB_H) : 52;  // turned: centred on the dial
  ui_text(F_B25, TR("Countdown", "Đếm ngược"), L ? 460 : 40, t, 33);
  if (L) ui_text(F_R25, TR("Buzzing", "Đang kêu"), 460, t + 36, 33);
  else ui_text(F_R25, TR("Buzzing", "Đang kêu"), 440, 52, 33, AL_RIGHT);
  focus_dial(0, false, "0", false, TR("time's up", "hết giờ"));
  const String ended = TR("ended at ", "xong lúc ") + hm_short(min_of_day(g_run.start));
  if (L) {
    const int th = ui_title_link(g_run.task, t + 90, true, 460, 300, AL_LEFT);
    ui_text(F_R25, ended, 460, t + 94 + th, 33);
    ui_fill_button(460, t + 94 + th + 56, 300, FB_H, TR("Stop buzzer", "Tắt chuông"));
    return;
  }
  const int th = ui_title_link(g_run.task, 520);
  ui_text(F_R25, ended, W / 2, 520 + th + 4, 33, AL_CENTER);
  ui_fill_button(40, FB_Y, 400, FB_H, TR("Stop buzzer", "Tắt chuông"));
}

// ---------- 02t Workday ----------
struct Workday { int since = -1, end = -1, focus = 0, breaks = 0, rounds = 0, longest = 0; };
inline Workday workday_now() {  // today's log, plus the Focus running now
  Workday w;
  tm t;
  if (!local_now(t)) return w;
  const String day = now_key().substring(0, 10);
  focus_week(monday_of(ymd_num(day)));
  const FocusDay d = fl_day(g_flWeek, day);
  w.since = d.since; w.end = d.last; w.focus = d.focus; w.breaks = d.breaks; w.rounds = d.rounds; w.longest = d.longest;
  if (fr_on(g_run) && g_run.phase != FP_RING && local_key(g_run.start).startsWith(day)) {  // the Focus running now counts too
    const int s = min_of_day(g_run.start), m = fr_elapsed(g_run, epoch_now()) / 60;
    if (w.since < 0 || s < w.since) w.since = s;
    w.end = t.tm_hour * 60 + t.tm_min;
    (g_run.phase == FP_BREAK ? w.breaks : w.focus) += m;
    if (g_run.phase == FP_FOCUS) w.longest = max(w.longest, m);
  }
  return w;
}

inline int focus_week_mins(long mon) {
  focus_week(mon);
  int wk[7], n = 0;
  fl_week(g_flWeek, mon, wk);
  for (int v : wk) n += v;
  if (g_run.phase == FP_FOCUS && ymd_num(local_key(g_run.start)) - mon >= 0 && ymd_num(local_key(g_run.start)) - mon < 7) n += fr_elapsed(g_run, epoch_now()) / 60;
  return n;
}

// The Focus running now, in a line: Home's to-do card. "" when none.
inline String focus_home() {
  const FocusRun &r = g_run;
  if (!fr_on(r)) return "";
  if (r.phase == FP_RING) return TR("Countdown done", "Hết giờ đếm ngược");
  const long now = epoch_now();
  if (r.phase == FP_BREAK) return TR("Break ", "Nghỉ ") + dur_hm((fr_left(r, now) + 59) / 60);
  if (r.paused) return focus_mode_name(r.mode) + TR(" paused", " tạm dừng");
  if (r.mode == FM_TIMER) return TR("Timer ", "Bấm giờ ") + dur_hm(fr_elapsed(r, now) / 60);
  return focus_mode_name(r.mode) + " " + dur_hm((fr_left(r, now) + 59) / 60);  // minutes left
}
// ---------- 02e Focus block: the mode switch, Start, Focus settings ----------
inline FocusMode g_edMode = FM_POMODORO;  // the task's last mode (from the log), or what was tapped
inline FocusSum g_edSum;                  // the task's rounds and minutes so far

// Where the block sits: under the rows (portrait; compact when pushed low), or the right column on its long edge.
struct FbGeo { int x, w, f, sy, sh, dy, rule; bool c; };  // left, width, top, switch, its height, dial / Start, rule over Focus settings
inline FbGeo fb_geo() {
  if (landscape()) return {420, 340, 96, 150, 48, 212, 300, false};
  const int f = focus_top();
  const bool c = ed_compact();
  return {40, 400, f, f + (c ? 48 : 56), c ? 48 : 52, f + (c ? 108 : 124), f + 212, c};
}

inline void draw_focus_block() {
  const FbGeo g = fb_geo();
  const int f = g.f, x = g.x, w = g.w, r = x + w;
  const bool c = g.c;
  const FocusCfg &k = g_fcfg;
  if (!landscape()) display.fillRect(x, f, w, 3, INK);  // turned, the block has its own column
  ui_text(F_B25, TR("Focus", "Tập trung"), x, f + (c ? 10 : 14), 33);
  const String sum = g_edSum.rounds ? String(g_edSum.rounds) + TR(" rounds, ", " vòng, ") + dur_hm(g_edSum.mins) : g_edSum.mins ? dur_hm(g_edSum.mins) : String("");
  if (c) {  // Focus settings moves up to the heading
    ui_text(F_R20, TR("Settings", "Cài đặt"), r - 34, f + 14, 26, AL_RIGHT);
    ui_icon(ICON_CHEV, r - 26, f + 12);
  } else ui_text(F_R20, sum, r, f + 18, 26, AL_RIGHT);
  const int sy = g.sy, sh = g.sh;
  ui_card(x, sy, w, sh, 10, 3);
  static const char *const EN[] = {"Pomodoro", "Timer", "Countdown"}, *const VI[] = {"Pomodoro", "Bấm giờ", "Đếm ngược"};
  for (int i = 0; i < 3; i++) {
    const int x0 = x + 4 + i * (w - 8) / 3, x1 = x + 4 + (i + 1) * (w - 8) / 3;
    if (i == g_edMode) display.fillRoundRect(x0, sy + 4, x1 - x0, sh - 8, 7, INK);
    ui_text(F_B20, TR(EN[i], VI[i]), (x0 + x1) / 2, sy + (sh - 26) / 2, 26, AL_CENTER, i == g_edMode ? PAPER : INK, i == g_edMode ? INK : PAPER);
  }
  const int mins = g_edMode == FM_POMODORO ? k.focus : g_edMode == FM_COUNTDOWN ? int((k.countdown + 59) / 60) : 0;
  const String go = g_edMode == FM_POMODORO ? TR("Start pomodoro", "Bắt đầu pomodoro") : g_edMode == FM_TIMER ? TR("Start timer", "Bắt đầu bấm giờ") : TR("Start countdown", "Bắt đầu đếm ngược");
  const String how = g_edMode == FM_POMODORO ? String(k.focus) + TR(" min, break ", " phút, nghỉ ") + k.shortBreak
                   : g_edMode == FM_TIMER ? TR("Counts up", "Đếm lên") : dur_label(k.countdown);
  const int ds = c ? 60 : 72, bx = x + ds + (c ? 12 : 16), bw = r - bx, cx = bx + bw / 2;  // mini dial, then Start
  draw_mini_dial(x, g.dy, ds, mins, String(mins));
  display.fillRoundRect(bx, g.dy, bw, ds, 10, INK);
  ui_text(F_X25, ui_fit(F_X25, go, bw - 8), cx, g.dy + (c ? 2 : 6), 33, AL_CENTER, PAPER, INK);
  ui_text(F_R20, how, cx, g.dy + (c ? 31 : 41), 26, AL_CENTER, PAPER, INK);
  if (c) return;
  display.fillRect(x, g.rule, w, 2, INK);
  ui_text(F_R25, TR("Focus settings", "Cài đặt tập trung"), x, g.rule + 14, 33);
  ui_icon(ICON_CHEV, r - 26, g.rule + 17);
}

// 0 mode switch (mode in m), 1 Start, 2 Focus settings, -1 none.
inline int focus_block_hit(int x, int y, FocusMode &m) {
  const FbGeo g = fb_geo();
  if (x < g.x || x >= g.x + g.w) return -1;
  if (y >= g.sy && y < g.sy + g.sh) { m = FocusMode(min((x - g.x) * 3 / g.w, 2)); return 0; }
  if (y >= g.dy && y < g.dy + (g.c ? 60 : 72)) return 1;
  if (g.c ? (y >= g.f && y < g.f + 44 && x >= g.x + 240) : (y >= g.rule + 2 && y < g.rule + 58)) return 2;
  return -1;
}

inline void draw_workday(const std::vector<Task> &ts) {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  const Workday w = workday_now();
  const bool L = landscape();  // turned (Figma 02t horizontal): the day on the left, today so far and the week on the right
  const int lw = L ? 340 : 400, lr = 40 + lw, lc = 40 + lw / 2;  // left part: width, right edge, centre
  const int span = w.since < 0 ? 0 : max(1, w.end - w.since);
  ui_text(F_B25, TR("Workday", "Ngày làm"), 40, 52, 33);
  if (w.since >= 0) ui_text(F_R25, TR("since ", "từ ") + hm_text(w.since), lr, 52, 33, AL_RIGHT);
  const int h = w.since < 0 ? 0 : span;
  ui_text(F_X120, String(h / 60) + ":" + (h % 60 < 10 ? "0" : "") + String(h % 60), lc, 96, 126, AL_CENTER);
  ui_text(F_R20, TR("hours and minutes", "giờ và phút"), lc, L ? 222 : 224, 26, AL_CENTER);
  const int barY = L ? 270 : 272;
  ui_card(40, barY, lw, 44, 6, 3);
  if (w.since >= 0) {
    auto block = [&](int s, int m) { const int x = 40 + (s - w.since) * lw / span, bw = max(2, m * lw / span); display.fillRect(x, barY, min(bw, lr - x), 44, INK); };
    const String day = now_key().substring(0, 10);
    for (const FocusLog &l : g_flWeek) if (fl_focus(l) && l.at.startsWith(day)) block(fl_min(l.at), l.mins);
    if (g_run.phase == FP_FOCUS) block(min_of_day(g_run.start), fr_elapsed(g_run, epoch_now()) / 60);
    ui_text(F_R20, hm_short(w.since), 40, barY + 50, 26);
    ui_text(F_R20, hm_short(w.end), lr, barY + 50, 26, AL_RIGHT);
  }
  const int ky = L ? 363 : 366, bx = L ? 226 : 240;  // the key: Focus, Breaks
  display.fillRect(40, ky, 20, 20, INK);
  ui_text(F_R20, TR("Focus ", "Tập trung ") + dur_hm(w.focus), L ? 68 : 70, ky - 3, 26);
  ui_card(bx, ky, 20, 20, 0, 3);
  ui_text(F_R20, TR("Breaks ", "Nghỉ ") + dur_hm(w.breaks), bx + (L ? 28 : 30), ky - 3, 26);
  const int rx = L ? 440 : 40, rr = L ? 760 : 440, ry = L ? -364 : 0;  // right part: left, right, shift up
  ui_text(F_B25, TR("Today so far", "Hôm nay"), rx, 416 + ry, 33);
  display.fillRect(rx, 454 + ry, rr - rx, 3, INK);
  const String now = now_key(), today = now.substring(0, 10);
  int done = 0, all = 0;
  for (const Task &t : ts) if (t.task && t.due.startsWith(today) && today.length()) { all++; done += t.done; }
  const String rows[3][2] = {{TR("Done", "Xong"), String(done) + TR(" of ", "/") + String(all)},
                             {TR("Focus rounds", "Vòng tập trung"), String(w.rounds)},
                             {TR("Longest focus", "Lâu nhất"), dur_hm(w.longest)}};
  for (int i = 0; i < 3; i++) {
    ui_text(F_R25, rows[i][0], rx, (L ? 100 : 466) + 40 * i, 33);
    ui_text(F_B25, rows[i][1], rr, (L ? 100 : 466) + 40 * i, 33, AL_RIGHT);
  }
  ui_text(F_B25, TR("Focus this week", "Tập trung tuần này"), rx, L ? 232 : 598, 33);
  int wk[7];
  const long day = now.length() ? ymd_num(now) : 0, mon = monday_of(day);
  focus_week(mon);
  fl_week(g_flWeek, mon, wk);
  if (fr_on(g_run) && g_run.phase == FP_FOCUS) wk[day - mon] += fr_elapsed(g_run, epoch_now()) / 60;
  int top = 1;
  for (int v : wk) top = max(top, v);
  static const char *const WK[] = {"M", "T", "W", "T", "F", "S", "S"}, *const WK_VI[] = {"2", "3", "4", "5", "6", "7", "CN"};
  const int base = L ? 420 : 736, tall = L ? 120 : 100, bw = L ? 28 : 36;  // bars: bottom, tallest, width
  for (int i = 0; i < 7; i++) {
    const int cx = L ? 463 + i * 274 / 6 : 69 + 57 * i, bh = wk[i] * tall / top;
    if (wk[i]) display.fillRect(cx - bw / 2, base - max(bh, 3), bw, max(bh, 3), INK);
    else display.fillRect(cx - bw / 2, base - 3, bw, 3, INK);
    ui_text(day - mon == i ? F_B20 : F_R20, TR(WK[i], WK_VI[i]), cx, base + 8, 26, AL_CENTER);
    if (day - mon == i && wk[i]) ui_text(F_B20, String(wk[i]), cx, base - max(bh, 3) - 30, 26, AL_CENTER);
  }
}

// ---------- 04p Focus settings: Pomodoro | Countdown ----------
inline int g_fsTab = 0;       // 0 Pomodoro, 1 Countdown
inline DurEntry g_dur;        // 04p2 fields
constexpr int FS_ROW0 = 200, FS_PITCH = 70, FS_TOG0 = 492, FS_TOG_PITCH = 86;
constexpr int DF_Y = 256, DF_W = 112, DF_H = 100;
inline const int DF_X[3] = {40, 184, 328};

inline void fs_tabs() {
  ui_card(40, 124, 400, 56, 10, 3);
  const char *names[2] = {"Pomodoro", TR("Countdown", "Đếm ngược")};
  for (int i = 0; i < 2; i++) {
    const bool on = i == g_fsTab;
    if (on) display.fillRoundRect(44 + i * 200, 128, 192, 48, 7, INK);
    ui_text(F_B25, names[i], 140 + i * 200, 135, 33, AL_CENTER, on ? PAPER : INK, on ? INK : PAPER);
  }
}

inline void fs_step_row(int y, const String &label, const String &sub, int v) {
  ui_text(F_B25, label, 40, y, 33);
  ui_text(F_R20, sub, 40, y + 32, 26);
  ui_card(272, y + 4, 52, 52, 6, 3);
  ui_text(F_X32, "-", 298, y + 9, 42, AL_CENTER);
  ui_text(F_X32, String(v), 356, y + 9, 42, AL_CENTER);
  ui_card(388, y + 4, 52, 52, 6, 3);
  ui_text(F_X32, "+", 414, y + 9, 42, AL_CENTER);
  display.fillRect(40, y + 66, 400, 2, INK);
}

inline void fs_toggle_row(int y, const String &label, const String &sub, bool on) {
  ui_text(F_B25, label, 40, y, 33);
  ui_text(F_R20, sub, 40, y + 32, 26);
  ui_toggle(372, y + 11, on);
  display.fillRect(40, y + 70, 400, 2, INK);
}

inline void dur_fields() {
  display.fillRect(40, DF_Y, 400, DF_H + 40, PAPER);
  static const char *const U[] = {"hours", "minutes", "seconds"}, *const U_VI[] = {"giờ", "phút", "giây"};
  for (int i = 0; i < 3; i++) {
    const bool on = i == g_dur.active;
    if (on) display.fillRoundRect(DF_X[i], DF_Y, DF_W, DF_H, 12, INK);
    else ui_card(DF_X[i], DF_Y, DF_W, DF_H, 12, 3);
    ui_text(F_X48, g_dur.f[i], DF_X[i] + DF_W / 2, DF_Y + 19, 62, AL_CENTER, on ? PAPER : INK, on ? INK : PAPER);
    ui_text(F_R20, TR(U[i], U_VI[i]), DF_X[i] + DF_W / 2, DF_Y + 108, 26, AL_CENTER);
  }
  for (const int x : {168, 312}) { display.fillCircle(x, DF_Y + 35, 5, INK); display.fillCircle(x, DF_Y + 67, 5, INK); }
}

inline void draw_focus_settings() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(TR("Focus settings", "Cài đặt tập trung"), TR("Back", "Quay lại"));
  fs_tabs();
  if (g_fsTab == 0) {
    fs_step_row(FS_ROW0, TR("Focus", "Tập trung"), TR("minutes", "phút"), g_fcfg.focus);
    fs_step_row(FS_ROW0 + FS_PITCH, TR("Short break", "Nghỉ ngắn"), TR("minutes", "phút"), g_fcfg.shortBreak);
    fs_step_row(FS_ROW0 + 2 * FS_PITCH, TR("Long break", "Nghỉ dài"), TR("minutes", "phút"), g_fcfg.longBreak);
    fs_step_row(FS_ROW0 + 3 * FS_PITCH, TR("Rounds", "Số vòng"), TR("until long break", "trước nghỉ dài"), g_fcfg.rounds);
    fs_toggle_row(FS_TOG0, TR("Auto-start", "Tự bắt đầu"), TR("Next round by itself", "Vòng sau tự chạy"), g_fcfg.autoStart);
    fs_toggle_row(FS_TOG0 + FS_TOG_PITCH, TR("Buzzer when done", "Chuông khi xong"), TR("Round or break ends", "Hết vòng hoặc nghỉ"), g_fcfg.buzzer);
    return;
  }
  ui_text(F_B25, TR("Length", "Thời lượng"), 40, 204, 33);
  dur_fields();
  draw_keypad();
}

// Stepper rows: 0..3 and which side; -1 = none.
inline int fs_step_hit(int x, int y, int &dir) {
  if (g_fsTab || y < FS_ROW0 || y >= FS_ROW0 + 4 * FS_PITCH) return -1;
  const int r = (y - FS_ROW0) / FS_PITCH, top = FS_ROW0 + r * FS_PITCH;
  if (y < top || y > top + 62) return -1;
  if (x >= 262 && x < 334) dir = -1;
  else if (x >= 378) dir = 1;
  else return -1;
  return r;
}

inline void fs_step(int row, int dir) {  // ranges and steps per row
  int *v[] = {&g_fcfg.focus, &g_fcfg.shortBreak, &g_fcfg.longBreak, &g_fcfg.rounds};
  static const int lo[] = {5, 1, 5, 1}, hi[] = {120, 30, 60, 10}, st[] = {5, 1, 5, 1};
  *v[row] = constrain(*v[row] + dir * st[row], lo[row], hi[row]);
}
