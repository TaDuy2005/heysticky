// Focus (Figma To-do redesign, Version A: 02e Focus block, 02f-02f4, 02t Workday, 04p): the three modes, the running
// session, the /focus.csv log and the sums drawn from it, and the hh:mm:ss entry of 04p2.
// No Arduino I/O here, so tools/todo_test.cpp checks it on the Mac (with a String shim).
// Times are epoch seconds; the log keeps local "YYYY-MM-DD HH:MM" like /todo.md.
#pragma once
#include <time.h>
#include <vector>
#include "todo.h"

enum FocusMode : uint8_t { FM_POMODORO, FM_TIMER, FM_COUNTDOWN };
enum FocusPhase : uint8_t { FP_OFF, FP_FOCUS, FP_BREAK, FP_RING };  // RING: a Countdown reached 0 and buzzes (02f4)

struct FocusCfg {  // 04p, kept in NVS (focus_cfg_load)
  int focus = 25, shortBreak = 5, longBreak = 15, rounds = 4;  // minutes; rounds until the long break
  long countdown = 45 * 60;                                    // seconds
  bool autoStart = false, buzzer = true;                       // next round by itself; buzzer when a round or break ends
};

struct FocusRun {
  FocusPhase phase = FP_OFF;
  FocusMode mode = FM_POMODORO;
  String task, created;  // the to-do's text, and its created stamp ("" for older tasks)
  long start = 0;        // moved forward by pauses, so elapsed = (paused or now) - start
  long len = 0;          // phase length in s; 0 = no end (Timer)
  long paused = 0;       // when it was paused, 0 = running
  int round = 1;         // Pomodoro: 1..rounds
  bool longBreak = false;
};

struct FocusLog {      // one /focus.csv line: "2026-12-18 10:00,25,f,2026-12-10 09:00,Draft README"
  String at;           // local start, "YYYY-MM-DD HH:MM"
  int mins = 0;
  char kind = 'f';     // f Pomodoro round, t Timer, c Countdown, b break
  String created, task;
};

inline bool fr_on(const FocusRun &r) { return r.phase != FP_OFF; }
inline long fr_elapsed(const FocusRun &r, long now) { return r.phase == FP_OFF ? 0 : std::max(0L, (r.paused ? r.paused : now) - r.start); }
inline long fr_left(const FocusRun &r, long now) { return r.len ? std::max(0L, r.len - fr_elapsed(r, now)) : 0; }
inline long fr_end(const FocusRun &r) { return r.len && !r.paused && r.phase != FP_RING ? r.start + r.len : 0; }  // 0: no end coming
inline bool fr_due(const FocusRun &r, long now) { const long e = fr_end(r); return e && now >= e; }

inline long fr_len(FocusMode m, const FocusCfg &c) { return m == FM_POMODORO ? c.focus * 60L : m == FM_COUNTDOWN ? c.countdown : 0; }

inline void fr_begin(FocusRun &r, FocusMode m, const FocusCfg &c, const String &task, const String &created, long now) {
  r = FocusRun();
  r.phase = FP_FOCUS;
  r.mode = m;
  r.task = task;
  r.created = created;
  r.start = now;
  r.len = fr_len(m, c);
}

inline void fr_pause(FocusRun &r, long now) { if (fr_on(r) && !r.paused) r.paused = now; }
inline void fr_resume(FocusRun &r, long now) { if (r.paused) { r.start += now - r.paused; r.paused = 0; } }

// -5 / +5 (and the Up / Down buttons): never below a minute left.
inline void fr_add(FocusRun &r, int mins, long now) {
  if (!r.len || r.phase == FP_RING) return;
  r.len = std::max(r.len + mins * 60L, fr_elapsed(r, now) + 60);
}

inline String local_key(long t) {  // epoch -> local "YYYY-MM-DD HH:MM"
  const time_t tt = t;
  tm m;
  localtime_r(&tt, &m);
  char b[17];
  strftime(b, sizeof b, "%Y-%m-%d %H:%M", &m);
  return b;
}

inline FocusLog fr_log(const FocusRun &r, long now) {  // the phase so far, as a log line
  FocusLog l;
  l.at = local_key(r.start);
  l.mins = int((fr_elapsed(r, now) + 30) / 60);
  l.kind = r.phase == FP_BREAK ? 'b' : r.mode == FM_TIMER ? 't' : r.mode == FM_COUNTDOWN ? 'c' : 'f';
  l.created = r.created;
  l.task = r.task;
  return l;
}

// The phase that ran out (or Skip break): returns its log line and moves on. A focus round goes to a break by itself;
// after a break the next round waits paused unless Auto-start; after the long break the set starts again at round 1.
// A Countdown starts ringing. Each next phase starts at the old one's end, so a late wake-up loses no time.
inline FocusLog fr_next(FocusRun &r, const FocusCfg &c, long now) {
  const long end = r.len && !r.paused && now > r.start + r.len ? r.start + r.len : now;
  FocusLog l = fr_log(r, end);
  r.paused = 0;
  r.start = end;
  if (r.mode == FM_COUNTDOWN) { r.phase = FP_RING; r.len = 60; return l; }  // rings for a minute at most
  if (r.phase == FP_FOCUS) {
    r.phase = FP_BREAK;
    r.longBreak = r.round >= c.rounds;
    r.len = (r.longBreak ? c.longBreak : c.shortBreak) * 60L;
  } else {
    r.round = r.longBreak ? 1 : r.round + 1;
    r.longBreak = false;
    r.phase = FP_FOCUS;
    r.len = c.focus * 60L;
    if (!c.autoStart) r.paused = end;
  }
  return l;
}

// ---------- /focus.csv ----------
inline String fl_format(const FocusLog &l) {
  String s = l.at + "," + String(l.mins) + ",";
  s += l.kind;
  return s + "," + l.created + "," + l.task;
}

inline bool fl_parse(String line, FocusLog &l) {
  line.trim();
  int c[4], from = 0;
  for (int i = 0; i < 4; i++) {
    c[i] = line.indexOf(',', from);
    if (c[i] < 0) return false;
    from = c[i] + 1;
  }
  l.at = line.substring(0, c[0]);
  l.mins = line.substring(c[0] + 1, c[1]).toInt();
  const String k = line.substring(c[1] + 1, c[2]);
  l.created = line.substring(c[2] + 1, c[3]);
  l.task = line.substring(c[3] + 1);
  if (!valid_due(l.at) || l.at.length() != 16 || k.length() != 1 || !strchr("ftcb", k[0])) return false;
  l.kind = k[0];
  return true;
}

inline bool fl_focus(const FocusLog &l) { return l.kind != 'b'; }
// A log line is about this to-do: by its created stamp, or by its text for older tasks without one.
inline bool fl_is(const FocusLog &l, const String &created, const String &task) { return created.length() ? l.created == created : l.task == task; }
inline int fl_min(const String &at) { return at.substring(11, 13).toInt() * 60 + at.substring(14).toInt(); }  // minute of the day

struct FocusSum { int rounds = 0, mins = 0; char last = 0; };  // last: the kind used last, so the Task screen opens on it
inline void fl_add(FocusSum &s, const FocusLog &l) {
  if (!fl_focus(l)) return;
  s.rounds += l.kind == 'f';
  s.mins += l.mins;
  s.last = l.kind;
}

inline FocusMode fl_mode(char k, FocusMode dflt) { return k == 'f' ? FM_POMODORO : k == 't' ? FM_TIMER : k == 'c' ? FM_COUNTDOWN : dflt; }

// Focus minutes per day, Monday first, for the week starting on day number mon.
inline void fl_week(const std::vector<FocusLog> &ls, long mon, int out[7]) {
  for (int i = 0; i < 7; i++) out[i] = 0;
  for (const FocusLog &l : ls) {
    const long d = ymd_num(l.at) - mon;
    if (fl_focus(l) && d >= 0 && d < 7) out[d] += l.mins;
  }
}

inline long monday_of(long day) { return day - (weekday(day) + 6) % 7; }

// Today, for 02t Workday: the first start, the minutes of focus and of breaks, rounds, the longest one.
struct FocusDay { int since = -1, focus = 0, breaks = 0, rounds = 0, longest = 0, last = -1; };  // since / last: minute of the day, -1 = none
inline FocusDay fl_day(const std::vector<FocusLog> &ls, const String &day) {
  FocusDay d;
  for (const FocusLog &l : ls) {
    if (!l.at.startsWith(day)) continue;
    const int m = fl_min(l.at);
    if (d.since < 0 || m < d.since) d.since = m;
    d.last = std::max(d.last, m + l.mins);
    if (l.kind == 'b') { d.breaks += l.mins; continue; }
    d.focus += l.mins;
    d.rounds += l.kind == 'f';
    d.longest = std::max(d.longest, l.mins);
  }
  return d;
}

// "1 h 52", "45 min" (VI "1 g 52", "45 phút")
inline String dur_hm(int mins) {
  if (mins < 60) return String(mins) + TR(" min", " phút");
  const int m = mins % 60;
  return String(mins / 60) + TR(" h ", " g ") + (m < 10 ? "0" : "") + String(m);
}

// ---------- 04p2 Countdown length: hh : mm : ss on the number pad ----------
struct DurEntry { String f[3]; int active = 1; bool fresh = true; };

inline DurEntry dur_entry(long secs) {
  DurEntry e;
  const long v[3] = {secs / 3600, secs / 60 % 60, secs % 60};
  for (int i = 0; i < 3; i++) e.f[i] = (v[i] < 10 ? "0" : "") + String(int(v[i]));
  return e;
}
inline long dur_secs(const DurEntry &e) { return e.f[0].toInt() * 3600L + e.f[1].toInt() * 60L + e.f[2].toInt(); }

// Digits fill the field in use, then move to the next; minutes and seconds stop at 59 (a first digit over 5 is "0d").
// Returns false when the digit would make an invalid value.
inline bool dur_digit(DurEntry &e, char c) {
  String &f = e.f[e.active];
  if (e.fresh || f.length() >= 2) { f = ""; e.fresh = false; }
  if (!f.length() && e.active && c - '0' > 5) f = "0";
  f += c;
  if (e.active && f.toInt() > 59) { f = f.substring(0, f.length() - 1); return false; }
  if (f.length() == 2 && e.active < 2) { e.active++; e.fresh = true; }
  return true;
}

inline void dur_back(DurEntry &e) {
  String &f = e.f[e.active];
  if (f.length() && !e.fresh) f = f.substring(0, f.length() - 1);
  else if (e.active > 0) { e.active--; e.fresh = false; String &p = e.f[e.active]; p = p.substring(0, p.length() ? p.length() - 1 : 0); }
  else f = "";
  e.fresh = false;
}
