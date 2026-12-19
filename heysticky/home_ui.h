// Home screen (4 selectable layouts) + Homepage swipe picker (SCR_HOMEPAGE) + Paper Sticky art picker (SCR_HOMEART).
// Layouts: 0 Original, 1 Desk Almanac, 2 Paper Sticky, 3 Split-Flap & Stamp.
#pragma once
#include "ui.h"
#include "net.h"
#include "card.h"
#include "todo_ui.h"
#include "focus_ui.h"
#include "home.h"
#include "src/home_art.h"

// ---------- persisted preferences + picker state ----------
inline HomeLayout g_homeLayout = HL_ORIGINAL;
inline HomeArt g_homeArt = HA_CHIBI_CAT;
inline int g_hpPage = 0;   // SCR_HOMEPAGE: 0..HL_COUNT-1
inline int g_artPage = 0;  // SCR_HOMEART:  0..HA_COUNT-1

inline void home_cfg_load() {
  g_homeLayout = home_layout_clamp(cfg_get("home_layout", "0").toInt());
  g_homeArt = home_art_clamp(cfg_get("home_art", "0").toInt());
}
inline void home_cfg_save() {
  cfg_set("home_layout", String(int(g_homeLayout)));
  cfg_set("home_art", String(int(g_homeArt)));
}

// ---------- shared Home state ----------
struct HomeState {
  String date, clock, indoor, humidity, focus, greet;
  int battery = -2, today = -2;
  bool wifi = false, plugged = false;
  uint32_t wxAt = 1;
};
inline HomeState g_shown;  // what is currently on the panel

inline String fmt_date(const tm &t) {
  static const char *DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  static const char *VI[] = {"Chủ Nhật", "Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy"};
  if (g_vi) return String(VI[t.tm_wday]) + ", " + t.tm_mday + " tháng " + (t.tm_mon + 1);
  return String(DAYS[t.tm_wday]) + ", " + t.tm_mday + " " + MONTHS[t.tm_mon];
}

inline String fmt_date_short(const tm &t) {
  if (g_vi) return String(DAY3_VI[t.tm_wday]) + ", " + t.tm_mday + "/" + (t.tm_mon + 1);
  return String(DAY3[t.tm_wday]) + ", " + t.tm_mday + " " + MON3[t.tm_mon];
}

inline String fmt_day_stamp(const tm &t) {
  static const char *UP[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  return g_vi ? String(DAY3_VI[t.tm_wday]) : String(UP[t.tm_wday]);
}

inline String fmt_date_badge(const tm &t) {
  if (g_vi) return String(t.tm_mday) + "/" + (t.tm_mon + 1);
  String m = MON3[t.tm_mon];
  m.toUpperCase();
  return String(t.tm_mday) + " " + m;
}

inline String now_clock(String *date = nullptr) {
  tm t;
  if (!local_now(t)) { if (date) *date = ""; return "--:--"; }
  if (date) *date = fmt_date(t);
  return hm12(t.tm_hour * 60 + t.tm_min);
}

inline const Icon &wx_icon(WxIcon i) {
  switch (i) {
    case WX_SUN: return ICON_WX_SUN;
    case WX_PARTLY: return ICON_WX_PARTLY;
    case WX_FOG: return ICON_WX_FOG;
    case WX_RAIN: return ICON_WX_RAIN;
    case WX_SNOW: return ICON_WX_SNOW;
    case WX_STORM: return ICON_WX_STORM;
    default: return ICON_WX_CLOUD;
  }
}

inline void read_indoor(String &temp, String &hum) {
  float c, rh;
  if (!hw_sht40_read(c, rh)) { temp = "--"; hum = "--"; return; }
  const bool f = cfg_get("units", "C") == "F";
  temp = String(f ? c * 9 / 5 + 32 : c, 1) + (f ? "°F" : "°C");
  hum = String(lroundf(rh)) + "%";
}

inline int today_count() { return tn_up() ? todo_due_today(g_tasks, now_key()) : -1; }

inline String today_text(int n) {
  return n < 0 ? TR("No microSD card", "Không có thẻ SD")
    : n == 0 ? TR("No tasks today", "Không có việc")
    : String(n) + TR(n == 1 ? " task today" : " tasks today", " việc hôm nay");
}

inline String home_hl_text() {
  return TR("H ", "C ") + String(lroundf(g_wx.hi)) + TR("°  L ", "°  T ") + String(lroundf(g_wx.lo)) + "°";
}

inline void ui_hdashed(int x, int y, int w, int h, int dash, int gap, uint16_t c = INK) {
  for (int p = x; p < x + w; p += dash + gap) display.fillRect(p, y, min(dash, x + w - p), h, c);
}

inline void ui_pill(int x, int y, int w, int h, int r, const Font &f, const String &s) {
  display.fillRoundRect(x, y, w, h, r, INK);
  ui_text(f, s, x + w / 2, y, h, AL_CENTER, PAPER, INK);
}

// ============================================================================
// LAYOUT 0 — ORIGINAL (v1.7.0 classic)
// ============================================================================
inline void home0_clock(const String &date, const String &clock) {
  display.fillRect(0, 104, W, 176, PAPER);
  ui_text(F_R30, date, W / 2, 104, 40, AL_CENTER);
  const int sp = clock.indexOf(' ');
  if (sp < 0) { ui_text(F_X120, clock, W / 2, 144, 126, AL_CENTER); return; }
  const String hm = clock.substring(0, sp), ap = clock.substring(sp + 1);
  const int wd = ui_width(F_X120, hm), x = W / 2 - (wd + 10 + ui_width(F_B35, ap)) / 2;
  ui_text(F_X120, hm, x, 144, 126);
  ui_text(F_B35, ap, x + wd + 10, 210, 46);
}

inline void home0_weather() {
  ui_card(40, 288, 400, 143, 16, 3);
  if (g_wx.ok) {
    const WxInfo wi = wx_info(g_wx.code);
    ui_icon(wx_icon(wi.icon), 61, 336);
    ui_text(F_B25, wi.label, 121, 309, 33);
    ui_text(F_R25, home_hl_text(), 121, 344, 33);
    ui_text(F_X48, String(lroundf(g_wx.temp)) + "°", 419, 328, 63, AL_RIGHT);
  } else {
    ui_icon(ICON_WX_CLOUD, 61, 336);
    ui_text(F_B25, TR("Offline", "Ngoại tuyến"), 121, 309, 33);
    ui_text(F_R25, TR("No weather yet", "Chưa có thời tiết"), 121, 344, 33);
  }
  ui_text(F_R25, cfg_get("city"), 121, 377, 33);
}

inline void home0_indoor(const String &temp, const String &hum) {
  ui_card(40, 445, 193, 102, 12, 2);
  ui_icon(ICON_THERMO, 58, 479);
  ui_text(F_X28, temp, 104, 461, 37);
  ui_text(F_R25, TR("Indoor", "Phòng"), 104, 498, 33);
  ui_card(247, 445, 193, 102, 12, 2);
  ui_icon(ICON_DROP, 265, 479);
  ui_text(F_X28, hum, 311, 461, 37);
  ui_text(F_R25, TR("Humidity", "Độ ẩm"), 311, 498, 33);
}

inline void home0_today(int n) {
  g_shown.focus = focus_home();
  ui_card(40, 561, 400, 72, 12, 2);
  ui_icon(n > 0 || g_shown.focus.length() ? ICON_CHECKLIST : ICON_CHECK_CIRCLE, 58, 584);
  const String &f = g_shown.focus;
  if (f.length() && ui_width(F_X30, f) > 296) ui_text(F_X25, ui_fit(F_X25, f, 296), 96, 580, 33);
  else ui_text(F_X30, f.length() ? f : today_text(n), 96, 577, 40);
  ui_icon(ICON_CHEV, 402, 584);
}

// ============================================================================
// LAYOUT 1 — DESK ALMANAC (Sun <-> Moon Celestial Horizon Arc)
// ============================================================================
inline void draw_celestial_arc(int x0, int y0, int w, float hour24, bool mini = false) {
  const float cyc = celestial_cycle(hour24);
  const CelestialPhase ph = celestial_phase(hour24);
  const float pad = mini ? 18.0f : 28.0f;
  const float xS = x0 + pad, xE = x0 + w - pad, xM = (xS + xE) * 0.5f;
  const float yH = y0 + (mini ? 22.0f : 34.0f);
  const float aD = mini ? 13.0f : 21.0f, aN = mini ? 10.0f : 16.0f;

  // Dotted horizon + sunrise/sunset/dawn notches
  ui_hdashed(int(xS) - 4, int(yH), int(xE - xS) + 8, mini ? 1 : 2, 2, 4);
  for (float nx : {xS, xM, xE}) display.fillRect(int(nx) - 1, int(yH) - (mini ? 3 : 4), 2, mini ? 7 : 9, INK);

  // Night-side stars (right half, above horizon)
  if (!mini) {
    auto star = [](int sx, int sy, int r) {
      display.fillRect(sx - r, sy, 2 * r + 1, 2, INK);
      display.fillRect(sx, sy - r, 2, 2 * r + 1, INK);
    };
    star(x0 + 256, y0 + 20, 3);
    display.fillCircle(x0 + 304, y0 + 14, 2, INK);
    star(x0 + 342, y0 + 22, 2);
    display.fillCircle(x0 + 278, y0 + 25, 1, INK);
  }

  // Full 24h dotted wave
  const int steps = mini ? 36 : 72;
  for (int i = 0; i <= steps; i++) {
    if (i % 2) continue;
    float px, py;
    celestial_point(24.0f * i / steps, xS, xE, yH, aD, aN, px, py);
    display.fillCircle(lroundf(px), lroundf(py), 1, INK);
  }

  // Solid elapsed trail
  if (cyc > 0.1f) {
    const int es = max(6, int(cyc * (mini ? 2 : 3)));
    float lx, ly;
    celestial_point(0, xS, xE, yH, aD, aN, lx, ly);
    for (int i = 1; i <= es; i++) {
      float px, py;
      celestial_point(cyc * i / es, xS, xE, yH, aD, aN, px, py);
      ui_thick(lx, ly, px, py, mini ? 2.0f : 3.0f);
      lx = px; ly = py;
    }
  }

  // Quiet Sun (left) & Moon (right) polarity bookends
  if (!mini) {
    const int lx = x0 + 10, rx = x0 + w - 10, yi = int(yH);
    display.drawCircle(lx, yi, 4, INK);
    display.fillRect(lx - 1, yi - 8, 2, 3, INK);
    display.fillRect(lx - 1, yi + 6, 2, 3, INK);
    display.fillRect(lx - 8, yi - 1, 3, 2, INK);
    display.fillRect(lx + 6, yi - 1, 3, 2, INK);
    display.fillCircle(rx, yi, 6, INK);
    display.fillCircle(rx + 3, yi - 2, 5, PAPER);
  }

  // Active Sun / Dusk / Crescent Moon orb
  float cx, cy;
  celestial_point(cyc, xS, xE, yH, aD, aN, cx, cy);
  const int ix = lroundf(cx), iy = lroundf(cy);
  const int halo = mini ? 8 : 13;
  if (ph == CP_DAY) {
    display.fillCircle(ix, iy, halo, PAPER);
    display.fillCircle(ix, iy, mini ? 3 : 6, INK);
    const int r1 = mini ? 5 : 8, r2 = mini ? 7 : 12;
    for (int a = 0; a < 360; a += 45) {
      const float rad = a * float(M_PI) / 180.0f;
      ui_thick(ix + cosf(rad) * r1, iy + sinf(rad) * r1, ix + cosf(rad) * r2, iy + sinf(rad) * r2, mini ? 1.5f : 2.3f);
    }
  } else if (ph == CP_TWILIGHT) {
    const int yh = int(yH);
    display.fillRect(ix - 15, yh - 14, 30, 24, PAPER);
    display.fillCircle(ix, yh, mini ? 5 : 8, INK);
    display.fillRect(ix - 12, yh, 24, 10, PAPER);  // half-sun dome above horizon
    display.fillRect(ix - 13, yh, 26, 2, INK);
    display.fillRect(ix - 8, yh + 4, 16, 2, INK);
    display.fillRect(ix - 4, yh + 8, 8, 2, INK);
    if (!mini) {
      ui_thick(ix, yh - 13, ix, yh - 10, 2.2f);
      ui_thick(ix - 10, yh - 8, ix - 8, yh - 6, 2.2f);
      ui_thick(ix + 10, yh - 8, ix + 8, yh - 6, 2.2f);
    }
  } else {
    display.fillCircle(ix, iy, halo, PAPER);
    display.fillCircle(ix, iy, mini ? 5 : 9, INK);
    display.fillCircle(ix + (mini ? 3 : 4), iy - (mini ? 2 : 3), mini ? 4 : 7, PAPER);
    if (!mini) {
      display.fillRect(ix + 6, iy - 8, 2, 5, INK);
      display.fillRect(ix + 4, iy - 6, 6, 2, INK);
    }
  }
}

inline void home1_header() {
  display.fillRect(0, 46, W, 48, PAPER);
  tm t;
  const bool ok = local_now(t);
  const String dateS = ok ? fmt_date_short(t) : String("");
  const int dw = dateS.length() ? ui_width(F_R20, dateS) + 12 : 0;
  g_shown.greet = home_greeting(ok ? t.tm_hour : -1, cfg_get("name"));
  ui_text(F_B22, ui_fit(F_B22, g_shown.greet, 412 - dw), 34, 54, 30);
  if (dateS.length()) ui_text(F_R20, dateS, 446, 56, 26, AL_RIGHT);
}

inline void home1_clock(const String &clock) {
  display.fillRect(0, 96, W, 200, PAPER);
  String hm, hPad, mPad, ap;
  home_split_clock(clock, hm, hPad, mPad, ap);
  const int pw = ap.length() ? ui_width(F_X25, ap) + 20 : 0;
  const bool big = ui_width(F_X120, hm) + (pw ? pw + 12 : 0) <= 412;
  const Font &cf = big ? F_X120 : F_X64;
  const int ch = big ? 122 : 84, cy = big ? 98 : 122;
  const int wd = ui_width(cf, hm);
  ui_text(cf, hm, 34, cy, ch);
  if (ap.length()) ui_pill(34 + wd + 12, cy + ch - 44, pw, 36, 6, F_X25, ap);
  tm t;
  const float hr = local_now(t) ? t.tm_hour + t.tm_min / 60.0f : 9.68f;
  draw_celestial_arc(34, 228, 412, hr);
}

inline void draw_temp64(int temp, int rightX, int y) {
  const String s = String(temp);  // F_X64 lacks '°', so draw a crisp 1-bit degree ring beside the digits
  display.fillCircle(rightX - 7, y + 18, 7, INK);
  display.fillCircle(rightX - 7, y + 18, 4, PAPER);
  ui_text(F_X64, s, rightX - 18, y, 76, AL_RIGHT);
}

inline void home1_weather() {
  display.fillRect(34, 314, 412, 130, PAPER);
  if (g_wx.ok) {
    const WxInfo wi = wx_info(g_wx.code);
    ui_icon(wx_icon(wi.icon), 34, 354);
    ui_text(F_B25, ui_fit(F_B25, wi.label, 215), 96, 326, 33);
    ui_text(F_R20, home_hl_text(), 96, 366, 26);
    ui_text(F_R20, ui_fit(F_R20, cfg_get("city"), 215), 96, 398, 26);
    draw_temp64(lroundf(g_wx.temp), 446, 342);
  } else {
    ui_icon(ICON_WX_CLOUD, 34, 354);
    ui_text(F_B25, TR("Offline", "Ngoại tuyến"), 96, 326, 33);
    ui_text(F_R20, TR("No weather yet", "Chưa có thời tiết"), 96, 366, 26);
    ui_text(F_R20, ui_fit(F_R20, cfg_get("city"), 260), 96, 398, 26);
  }
}

inline void home1_indoor(const String &temp, const String &hum) {
  display.fillRect(34, 460, 412, 84, PAPER);
  ui_icon(ICON_THERMO, 34, 484);
  ui_text(F_X28, temp, 78, 466, 37);
  ui_text(F_R20, TR("Indoor", "Phòng"), 78, 506, 26);
  display.fillRect(240, 468, 2, 66, INK);
  ui_icon(ICON_DROP, 258, 484);
  ui_text(F_X28, hum, 302, 466, 37);
  ui_text(F_R20, TR("Humidity", "Độ ẩm"), 302, 506, 26);
}

inline void home1_today(int n) {
  display.fillRect(34, 556, 412, 178, PAPER);
  g_shown.focus = focus_home();
  const String &f = g_shown.focus;
  if (f.length()) {
    // Inverted solid-black Focus pocket
    display.fillRoundRect(34, 558, 412, 172, 14, INK);
    ui_text(F_X25, ui_fit(F_X25, f, 340), 56, 578, 33, AL_LEFT, PAPER, INK);
    ui_icon(ICON_CHEV, 404, 581, PAPER);
    display.fillRect(56, 622, 368, 2, PAPER);
    ui_text(F_R25, ui_fit(F_R25, g_run.task.length() ? g_run.task : TR("Focus session", "Phiên tập trung"), 368),
            56, 636, 33, AL_LEFT, PAPER, INK);
    // Crisp progress bar
    display.fillRoundRect(56, 686, 368, 12, 6, PAPER);
    display.fillRoundRect(58, 688, 364, 8, 4, INK);
    int pct = 100;
    if (g_run.len > 0) pct = constrain(int(fr_elapsed(g_run, epoch_now()) * 100L / g_run.len), 4, 100);
    display.fillRoundRect(58, 688, max(8, 364 * pct / 100), 8, 4, PAPER);
    return;
  }
  if (n <= 0) {
    ui_card_dashed(34, 558, 412, 140, 14, 3);
    ui_icon(ICON_CHECK_CIRCLE, 56, 584);
    ui_text(F_X25, n < 0 ? TR("No microSD card", "Không có thẻ SD") : TR("Clear desk today", "Hôm nay thật thong thả"), 94, 581, 33);
    ui_icon(ICON_CHEV, 404, 584);
    ui_text(F_R20, ui_fit(F_R20, TR("Hold ● to drop a voice note", "Giữ ● để ghi chú bằng giọng nói"), 368), 56, 634, 26);
    return;
  }
  // Folded-corner sticky pocket showing next timed task + remaining count
  ui_card(34, 558, 412, 172, 14, 3);
  const std::vector<int> list = home_today_tasks(g_tasks, now_key());
  const Task *next = list.empty() ? nullptr : &g_tasks[list[0]];
  const String at = next ? short_hm(next->due) : String("");
  const String badge = at.length() ? String(TR("Up next · ", "Tiếp theo · ")) + at : String(TR("Today", "Hôm nay"));
  const int bw = min(230, ui_width(F_B20, badge) + 20);
  ui_pill(54, 576, bw, 32, 6, F_B20, ui_fit(F_B20, badge, bw - 12));
  const String cnt = String(n) + TR(n == 1 ? " task" : " tasks", " việc");
  ui_text(F_B20, cnt, 404, 579, 26, AL_RIGHT);
  ui_icon(ICON_CHEV, 406, 579);
  ui_text(F_X25, ui_fit(F_X25, next ? next->text : today_text(n), 368), 54, 624, 33);
  const String more = n > 1 ? "+" + String(n - 1) + TR(" more today", " việc khác hôm nay") : TR("Tap to open To-do", "Chạm để mở Việc cần làm");
  ui_text(F_R20, ui_fit(F_R20, more, 340), 54, 672, 26);
  // Bottom-right dog-ear fold (28x28)
  const int fx = 446 - 28, fy = 730 - 28;
  display.fillTriangle(fx, fy + 28, fx + 28, fy, fx + 28, fy + 28, PAPER);
  display.fillRect(fx, fy, 3, 28, INK);
  display.fillRect(fx, fy, 28, 3, INK);
  ui_thick(fx, fy + 27, fx + 27, fy, 3.0f);
}

// ============================================================================
// LAYOUT 2 — PAPER STICKY (Compact Top Desk Bar + Framed Illustrated Sticky)
// ============================================================================
inline void draw_snail_art(int x, int y, int w, int h) {
  const int base = y + h - 8;
  ui_text(F_R20, home_art_caption(HA_SNAIL), x + 16, base - 42, 26);
  ui_hdashed(x + 16, base - 10, min(176, w - 150), 3, 3, 5);
  // Procedural 1-bit snail anchored bottom-right
  const int sx = x + w - 124, sy = base - 58;
  ui_thick(sx + 10, sy + 52, sx + 92, sy + 50, 3.0f);
  ui_thick(sx + 92, sy + 50, sx + 102, sy + 42, 3.0f);
  ui_thick(sx + 102, sy + 42, sx + 96, sy + 35, 3.0f);
  ui_thick(sx + 96, sy + 35, sx + 78, sy + 42, 3.0f);
  // Antennae
  ui_thick(sx + 98, sy + 36, sx + 106, sy + 22, 2.5f);
  display.fillCircle(sx + 107, sy + 20, 3, INK);
  ui_thick(sx + 92, sy + 36, sx + 96, sy + 23, 2.5f);
  display.fillCircle(sx + 96, sy + 21, 3, INK);
  // Spiral shell
  display.fillCircle(sx + 52, sy + 36, 19, INK);
  display.fillCircle(sx + 52, sy + 36, 16, PAPER);
  display.drawCircle(sx + 52, sy + 36, 10, INK);
  display.drawCircle(sx + 52, sy + 36, 9, INK);
  display.fillCircle(sx + 52, sy + 36, 3, INK);
  display.fillRect(sx + 40, sy + 26, 7, 10, PAPER);  // open spiral start
  // Tiny envelope on top
  display.fillRect(sx + 38, sy + 4, 28, 17, INK);
  display.fillRect(sx + 41, sy + 7, 22, 11, PAPER);
  ui_thick(sx + 40, sy + 6, sx + 52, sy + 14, 2.2f);
  ui_thick(sx + 52, sy + 14, sx + 64, sy + 6, 2.2f);
}

inline void draw_sticky_art(HomeArt art, int x, int y, int w, int h) {
  if (art == HA_TOAST) {
    const int ry = y + h - 54;
    display.fillRect(x + 16, ry, w - 32, 3, INK);
    display.drawCircle(x + 28, ry + 26, 9, INK);
    display.drawCircle(x + 28, ry + 26, 8, INK);
    ui_text(F_B20, home_art_caption(HA_TOAST), x + 46, ry + 13, 26);
    display.fillCircle(x + w - 72, ry + 26, 3, INK);
    display.fillCircle(x + w - 58, ry + 26, 3, INK);
    ui_card(x + w - 46, ry + 18, 30, 16, 8, 3);
    return;
  }
  if (art == HA_SNAIL) { draw_snail_art(x, y, w, h); return; }
  const Icon &sp = art == HA_CHIBI_CAT ? ART_CHIBI_CAT : art == HA_SKETCH_CAT ? ART_SKETCH_CAT
                 : art == HA_CHIBI_XMAS ? ART_CHIBI_XMAS : ART_SKETCH_XMAS;
  const int sx = x + w - sp.w - 10, sy = y + h - sp.h - 6;
  ui_icon(sp, sx, sy);
  const int capW = max(80, sx - (x + 16) - 6);
  const String cap = home_art_caption(art);
  if (ui_width(F_R20, cap) <= capW) ui_text(F_R20, cap, x + 16, y + h - 38, 26);
  else ui_wrap(F_R20, cap, x + 16, y + h - 62, capW, 26, 2);
}

inline bool home2_has_note() {
  static bool scanned = false;
  if (!scanned && g_notes.empty() && !g_asleep && tn_up()) { scanned = true; notes_scan(); }
  return !g_notes.empty();
}

inline void home2_clock(const String &clock) {
  display.fillRect(28, 48, 268, 138, PAPER);
  tm t;
  const String ds = local_now(t) ? fmt_date_short(t) : String("");
  ui_text(F_B20, ds, 32, 52, 26);
  String hm, hPad, mPad, ap;
  home_split_clock(clock, hm, hPad, mPad, ap);
  const int wd = ui_width(F_X64, hm);
  ui_text(F_X64, hm, 32, 88, 86);
  if (ap.length()) ui_text(F_B22, ap, 32 + wd + 6, 138, 28);
}

inline void home2_weather() {
  display.fillRect(298, 48, 154, 138, PAPER);
  if (g_wx.ok) {
    const WxInfo wi = wx_info(g_wx.code);
    const String ts = String(lroundf(g_wx.temp)) + "°";
    const int tw = ui_width(F_X40, ts);
    ui_icon(wx_icon(wi.icon), max(298, 448 - tw - 54), 56);
    ui_text(F_X40, ts, 448, 56, 52, AL_RIGHT);
    ui_text(F_B20, ui_fit(F_B20, wi.label, 150), 448, 118, 26, AL_RIGHT);
    ui_text(F_R20, home_hl_text(), 448, 148, 26, AL_RIGHT);
  } else {
    ui_icon(ICON_WX_CLOUD, 400, 56);
    ui_text(F_B20, TR("Offline", "Ngoại tuyến"), 448, 118, 26, AL_RIGHT);
  }
}

inline void home2_strip(const String &temp, const String &hum, int n) {
  display.fillRect(32, 194, 416, 54, PAPER);
  display.fillRect(32, 194, 416, 2, INK);
  display.fillRect(32, 246, 416, 2, INK);
  ui_icon(ICON_THERMO24, 32, 209);
  const int tw = ui_text(F_B20, temp, 60, 208, 26);
  const int dx = 60 + tw + 14;
  ui_icon(ICON_DROP24, dx, 209);
  ui_text(F_B20, hum, dx + 28, 208, 26);
  g_shown.focus = focus_home();
  const String right = g_shown.focus.length() ? g_shown.focus
                     : n < 0 ? TR("No SD", "Không SD") : String(n) + TR(n == 1 ? " task" : " tasks", " việc");
  ui_text(F_B20, ui_fit(F_B20, right, 165), 420, 208, 26, AL_RIGHT);
  ui_icon(ICON_CHEV, 422, 208);
}

inline void home2_sticky(int n) {
  display.fillRect(32, 266, 416, 466, PAPER);
  const int r = g_homeArt == HA_TOAST ? 40 : 18;
  ui_card(32, 266, 416, 466, r, 3);
  if (g_homeArt == HA_TOAST) {
    // Keep bottom corners tighter (r=16) like a slice of toast
    display.fillRect(32, 700, 40, 32, PAPER);
    display.fillRect(408, 700, 40, 32, PAPER);
    ui_card(32, 680, 416, 52, 16, 3);
    display.fillRect(35, 676, 410, 24, PAPER);
  }
  tm t;
  g_shown.greet = home_greeting(local_now(t) ? t.tm_hour : -1, cfg_get("name"));
  g_shown.focus = focus_home();
  const int ix = 52, iw = 376;
  if (g_shown.focus.length()) {
    display.fillRoundRect(ix, 286, iw, 48, 10, INK);
    ui_text(F_B22, ui_fit(F_B22, g_shown.focus, iw - 48), ix + 16, 295, 30, AL_LEFT, PAPER, INK);
    ui_icon(ICON_CHEV, ix + iw - 34, 297, PAPER);
    ui_wrap(F_B28, g_run.task.length() ? g_run.task : TR("Focus session", "Phiên tập trung"), ix, 356, iw, 38, 3);
    ui_text(F_R20, ui_fit(F_R20, g_shown.greet, iw), ix, 484, 26);
  } else if (n > 0) {
    const String cnt = today_text(n);
    const int cw = ui_width(F_B20, cnt) + 12;
    ui_text(F_B20, ui_fit(F_B20, g_shown.greet, iw - cw), ix, 286, 26);
    ui_text(F_B20, cnt, ix + iw, 286, 26, AL_RIGHT);
    ui_hdashed(ix, 322, iw, 2, 6, 4);
    const std::vector<int> list = home_today_tasks(g_tasks, now_key());
    int y = 340;
    for (int i = 0; i < min(3, int(list.size())); i++) {
      const Task &tk = g_tasks[list[i]];
      checkbox(ix, y + 4, 22, false);
      const String at = short_hm(tk.due);
      if (i == 0) {
        ui_text(F_X25, ui_fit(F_X25, tk.text, iw - 34), ix + 34, y, 33);
        if (at.length()) { ui_text(F_R20, at, ix + 34, y + 34, 26); y += 68; }
        else y += 46;
      } else {
        const String line = at.length() ? tk.text + " · " + at : tk.text;
        ui_text(F_B22, ui_fit(F_B22, line, iw - 34), ix + 34, y + 1, 30);
        y += 44;
      }
      if (y > 540) break;
    }
  } else if (n == 0 && home2_has_note()) {
    const NoteHead &nh = g_notes.front();
    const String head = String(TR("Note ", "Ghi chú ")) + note_tag(nh.num);
    ui_text(F_B20, head, ix, 286, 26);
    ui_text(F_R20, ui_fit(F_R20, cfg_get("city"), 180), ix + iw, 286, 26, AL_RIGHT);
    ui_hdashed(ix, 322, iw, 2, 6, 4);
    int y = 342;
    if (nh.title.length()) { y += ui_wrap(F_X25, nh.title, ix, y, iw, 34, 2) * 34 + 8; }
    if (nh.preview.length()) ui_wrap(F_R25, nh.preview, ix, y, iw, 34, 4);
  } else {
    ui_text(F_B20, ui_fit(F_B20, g_shown.greet, iw), ix, 286, 26);
    ui_hdashed(ix, 322, iw, 2, 6, 4);
    ui_text(F_B28, n < 0 ? TR("No microSD card", "Không có thẻ SD") : TR("Clear desk today", "Hôm nay thật thong thả"), ix, 356, 37);
    ui_wrap(F_R25, TR("Hold ● to add a voice note or task.", "Giữ ● để thêm ghi chú hoặc việc bằng giọng nói."), ix, 408, iw, 34, 3);
  }
  draw_sticky_art(g_homeArt, 35, 574, 410, 154);
}

// ============================================================================
// LAYOUT 3 — SPLIT-FLAP & STAMP (Across-the-Room High Contrast)
// ============================================================================
inline void home3_header() {
  display.fillRect(0, 48, W, 52, PAPER);
  tm t;
  const bool ok = local_now(t);
  int x = 34;
  if (ok) {
    const String ds = fmt_day_stamp(t);
    const int sw = ui_width(F_X25, ds) + 18;
    ui_pill(x, 56, sw, 36, 6, F_X25, ds);
    x += sw + 12;
    ui_text(F_B25, fmt_date_badge(t), x, 57, 33);
  }
  const String name = cfg_get("name");
  const String hi = name.length() ? TR("Hello, ", "Xin chào, ") + name : TR("Hello", "Xin chào");
  ui_text(F_R20, ui_fit(F_R20, hi, 195), 446, 60, 26, AL_RIGHT);
}

inline void home3_clock(const String &clock) {
  display.fillRect(34, 112, 412, 228, PAPER);
  String hm, hPad, mPad, ap;
  home_split_clock(clock, hm, hPad, mPad, ap);
  const String tiles[2] = {hPad, mPad};
  for (int i = 0; i < 2; i++) {
    const int tx = i == 0 ? 34 : 248;
    display.fillRoundRect(tx, 112, 198, 228, 18, INK);
    ui_text(F_X120, tiles[i], tx + 99, 152, 140, AL_CENTER, PAPER, INK);
    // Mechanical split-flap horizontal seam + hinge notches
    display.fillRect(tx, 224, 198, 5, PAPER);
    display.fillRoundRect(tx - 4, 217, 14, 18, 4, PAPER);
    display.fillRoundRect(tx + 188, 217, 14, 18, 4, PAPER);
    if (i == 1 && ap.length()) ui_text(F_B20, ap, tx + 184, 304, 26, AL_RIGHT, PAPER, INK);
  }
}

inline void home3_ticket_frame() {
  ui_card(34, 364, 412, 214, 14, 3);
  ui_hdashed(50, 504, 380, 3, 8, 6);
  // Ticket punch notches on left & right edges
  display.fillCircle(34, 505, 11, PAPER);
  display.drawCircle(34, 505, 11, INK);
  display.drawCircle(34, 505, 10, INK);
  display.fillRect(20, 490, 14, 32, PAPER);
  display.fillCircle(446, 505, 11, PAPER);
  display.drawCircle(446, 505, 11, INK);
  display.drawCircle(446, 505, 10, INK);
  display.fillRect(447, 490, 14, 32, PAPER);
}

inline void home3_weather() {
  display.fillRect(44, 374, 392, 122, PAPER);
  if (g_wx.ok) {
    const WxInfo wi = wx_info(g_wx.code);
    ui_icon(wx_icon(wi.icon), 54, 412);
    ui_text(F_B25, ui_fit(F_B25, wi.label, 200), 114, 384, 33);
    ui_text(F_R20, home_hl_text(), 114, 422, 26);
    ui_text(F_R20, ui_fit(F_R20, cfg_get("city"), 200), 114, 454, 26);
    draw_temp64(lroundf(g_wx.temp), 428, 398);
  } else {
    ui_icon(ICON_WX_CLOUD, 54, 412);
    ui_text(F_B25, TR("Offline", "Ngoại tuyến"), 114, 384, 33);
    ui_text(F_R20, TR("No weather yet", "Chưa có thời tiết"), 114, 422, 26);
    ui_text(F_R20, ui_fit(F_R20, cfg_get("city"), 260), 114, 454, 26);
  }
}

inline void home3_indoor(const String &temp, const String &hum) {
  display.fillRect(48, 514, 384, 56, PAPER);
  ui_icon(ICON_THERMO24, 54, 530);
  const int tw = ui_text(F_B25, temp, 84, 526, 33);
  if (84 + tw + 6 + ui_width(F_R20, TR("Indoor", "Phòng")) < 252)
    ui_text(F_R20, TR("Indoor", "Phòng"), 84 + tw + 6, 531, 26);
  ui_icon(ICON_DROP24, 262, 530);
  const int hw = ui_text(F_B25, hum, 292, 526, 33);
  if (292 + hw + 6 + ui_width(F_R20, TR("Humidity", "Độ ẩm")) <= 428)
    ui_text(F_R20, TR("Humidity", "Độ ẩm"), 292 + hw + 6, 531, 26);
}

inline void home3_today(int n) {
  display.fillRect(34, 600, 412, 84, PAPER);
  g_shown.focus = focus_home();
  const String &f = g_shown.focus;
  if (f.length()) {
    display.fillRoundRect(34, 600, 412, 84, 14, INK);
    ui_icon(ICON_CHECKLIST, 56, 629, PAPER);
    ui_text(F_X25, ui_fit(F_X25, f, 300), 94, 625, 33, AL_LEFT, PAPER, INK);
    ui_icon(ICON_CHEV, 404, 629, PAPER);
  } else {
    ui_card(34, 600, 412, 84, 14, 3);
    ui_icon(n > 0 ? ICON_CHECKLIST : ICON_CHECK_CIRCLE, 56, 629);
    ui_text(F_X25, ui_fit(F_X25, today_text(n), 300), 94, 625, 33);
    ui_icon(ICON_CHEV, 404, 629);
  }
}

// ============================================================================
// UNIFIED draw_home() / home_tick() / home_tap()
// ============================================================================
inline void draw_home() {
  display.fillScreen(PAPER);
  g_shown.battery = ui_battery_pct();
  g_shown.wifi = ui_online();
  g_shown.plugged = g_plugged;
  ui_status_bar(g_shown.battery);
  g_shown.clock = now_clock(&g_shown.date);
  g_shown.wxAt = g_wx.at;
  read_indoor(g_shown.indoor, g_shown.humidity);
  g_shown.today = today_count();

  switch (g_homeLayout) {
    case HL_ORIGINAL: {
      const String name = cfg_get("name");
      ui_text(F_B35, name.length() ? TR("Hello, ", "Xin chào, ") + name : TR("Hello", "Xin chào"), W / 2, 58, 46, AL_CENTER);
      home0_clock(g_shown.date, g_shown.clock);
      home0_weather();
      home0_indoor(g_shown.indoor, g_shown.humidity);
      home0_today(g_shown.today);
      break;
    }
    case HL_ALMANAC:
      home1_header();
      home1_clock(g_shown.clock);
      display.fillRect(34, 304, 412, 3, INK);
      home1_weather();
      display.fillRect(34, 450, 412, 2, INK);
      home1_indoor(g_shown.indoor, g_shown.humidity);
      home1_today(g_shown.today);
      break;
    case HL_STICKY:
      home2_clock(g_shown.clock);
      home2_weather();
      home2_strip(g_shown.indoor, g_shown.humidity, g_shown.today);
      home2_sticky(g_shown.today);
      break;
    case HL_FLAP:
      home3_header();
      home3_clock(g_shown.clock);
      home3_ticket_frame();
      home3_weather();
      home3_indoor(g_shown.indoor, g_shown.humidity);
      home3_today(g_shown.today);
      break;
    default: break;
  }
  ui_page_counter("1/3");
}

inline void home_tick() {
  String date;
  const String clock = now_clock(&date);
  if (clock == g_shown.clock && date == g_shown.date && g_wx.at == g_shown.wxAt &&
      bool(digitalRead(PIN_USB_PRESENT)) == g_shown.plugged && ui_online() == g_shown.wifi)
    return;

  const int sp = clock.indexOf(' ');
  const bool hourly = g_asleep && clock != g_shown.clock && sp > 0 && clock.substring(sp - 3, sp) == ":00";
  const int every = g_asleep ? INT_MAX : FULL_EVERY;
  auto part = [&](int x, int y, int w, int h) { if (!hourly) ui_partial(x, y, w, h, every); };

  if (clock != g_shown.clock || date != g_shown.date) {
    const bool dayChanged = date != g_shown.date;
    g_shown.clock = clock; g_shown.date = date;
    const int n = today_count();
    const bool tfChanged = n != g_shown.today || focus_home() != g_shown.focus;
    if (g_homeLayout == HL_ORIGINAL) {
      home0_clock(date, clock); part(0, 104, W, 176);
      if (tfChanged) { home0_today(g_shown.today = n); part(40, 561, 400, 72); }
    } else if (g_homeLayout == HL_ALMANAC) {
      tm t;
      const String g = home_greeting(local_now(t) ? t.tm_hour : -1, cfg_get("name"));
      if (dayChanged || g != g_shown.greet) { home1_header(); part(0, 46, W, 48); }
      home1_clock(clock); part(0, 96, W, 200);
      if (tfChanged) { home1_today(g_shown.today = n); part(34, 556, 412, 178); }
    } else if (g_homeLayout == HL_STICKY) {
      home2_clock(clock); part(28, 48, 268, 138);
      tm t;
      const String g = home_greeting(local_now(t) ? t.tm_hour : -1, cfg_get("name"));
      if (tfChanged || g != g_shown.greet) {
        g_shown.today = n;
        home2_strip(g_shown.indoor, g_shown.humidity, n); part(32, 194, 416, 54);
        home2_sticky(n); part(32, 266, 416, 466);
      }
    } else if (g_homeLayout == HL_FLAP) {
      if (dayChanged) { home3_header(); part(0, 48, W, 52); }
      home3_clock(clock); part(34, 112, 412, 228);
      if (tfChanged) { home3_today(g_shown.today = n); part(34, 600, 412, 84); }
    }
  }
  if (g_wx.at != g_shown.wxAt) {
    g_shown.wxAt = g_wx.at;
    if (g_homeLayout == HL_ORIGINAL) { home0_weather(); part(40, 288, 400, 143); }
    else if (g_homeLayout == HL_ALMANAC) { home1_weather(); part(34, 314, 412, 130); }
    else if (g_homeLayout == HL_STICKY) { home2_weather(); part(298, 48, 154, 138); }
    else if (g_homeLayout == HL_FLAP) { home3_weather(); part(44, 374, 392, 122); }
  }
  String temp, hum;
  if (g_asleep && !(sp > 0 && clock[sp - 1] == '0')) temp = g_shown.indoor, hum = g_shown.humidity;
  else read_indoor(temp, hum);
  if (temp != g_shown.indoor || hum != g_shown.humidity) {
    g_shown.indoor = temp; g_shown.humidity = hum;
    if (g_homeLayout == HL_ORIGINAL) { home0_indoor(temp, hum); part(40, 445, 400, 102); }
    else if (g_homeLayout == HL_ALMANAC) { home1_indoor(temp, hum); part(34, 460, 412, 84); }
    else if (g_homeLayout == HL_STICKY) { home2_strip(temp, hum, g_shown.today); part(32, 194, 416, 54); }
    else if (g_homeLayout == HL_FLAP) { home3_indoor(temp, hum); part(48, 514, 384, 56); }
  }
  const int pct = ui_battery_pct();
  const bool wifi = ui_online();
  if (pct != g_shown.battery || wifi != g_shown.wifi || g_plugged != g_shown.plugged) {
    g_shown.battery = pct; g_shown.wifi = wifi; g_shown.plugged = g_plugged;
    ui_status_bar(pct);
    part(0, 0, W, 40);
  }
  if (hourly) ui_full();
}

enum HomeTap : uint8_t { HT_NONE, HT_TODO, HT_NOTES };
inline HomeTap home_hit(int x, int y) {
  if (g_homeLayout == HL_ORIGINAL) return x >= 40 && x < 440 && y >= 561 && y < 633 ? HT_TODO : HT_NONE;
  if (g_homeLayout == HL_ALMANAC) return x >= 34 && x < 446 && y >= 556 && y < 732 ? HT_TODO : HT_NONE;
  if (g_homeLayout == HL_FLAP) return x >= 34 && x < 446 && y >= 600 && y < 684 ? HT_TODO : HT_NONE;
  if (x >= 32 && x < 448 && y >= 194 && y < 248) return HT_TODO;
  if (x >= 32 && x < 448 && y >= 266 && y < 732)
    return !fr_on(g_run) && g_shown.today == 0 && !g_notes.empty() ? HT_NOTES : HT_TODO;
  return HT_NONE;
}

// ============================================================================
// HOMEPAGE APP: SWIPE LAYOUT PICKER (SCR_HOMEPAGE) + PAPER STICKY ART (SCR_HOMEART)
// ============================================================================
inline void draw_layout_preview(HomeLayout l, int x, int y, int w, int h) {
  ui_card(x, y, w, h, 16, 3);
  // Tiny status bar inside preview
  display.fillRect(x + 14, y + 12, 46, 4, INK);
  display.fillRect(x + w - 40, y + 12, 26, 4, INK);
  const int px = x + 18, pw = w - 36;
  if (l == HL_ORIGINAL) {
    display.fillRect(x + w / 2 - 42, y + 34, 84, 5, INK);
    display.fillRect(x + w / 2 - 54, y + 48, 108, 4, INK);
    ui_text(F_X40, "9:41", x + w / 2, y + 66, 52, AL_CENTER);
    ui_card(px, y + 142, pw, 72, 10, 2);
    display.fillCircle(px + 26, y + 178, 12, INK);
    display.fillRect(px + 50, y + 162, 76, 6, INK);
    display.fillRect(px + 50, y + 178, 56, 4, INK);
    ui_text(F_X28, "29°", px + pw - 14, y + 162, 34, AL_RIGHT);
    ui_card(px, y + 226, (pw - 10) / 2, 54, 8, 2);
    ui_card(px + (pw + 10) / 2, y + 226, (pw - 10) / 2, 54, 8, 2);
    ui_card(px, y + 292, pw, 42, 8, 2);
    display.fillRect(px + 18, y + 310, 110, 6, INK);
  } else if (l == HL_ALMANAC) {
    display.fillRect(px, y + 32, 92, 5, INK);
    display.fillRect(px + pw - 52, y + 32, 52, 4, INK);
    const int cw = ui_text(F_X40, "9:41", px, y + 52, 52);
    ui_pill(px + cw + 6, y + 72, 34, 22, 4, F_B20, "AM");
    draw_celestial_arc(px, y + 114, pw, 9.68f, true);
    display.fillRect(px, y + 158, pw, 3, INK);
    display.fillCircle(px + 18, y + 188, 11, INK);
    display.fillRect(px + 40, y + 174, 72, 6, INK);
    display.fillRect(px + 40, y + 190, 52, 4, INK);
    ui_text(F_X32, "29°", px + pw, y + 172, 38, AL_RIGHT);
    display.fillRect(px, y + 220, pw, 2, INK);
    display.fillRect(px + pw / 2, y + 230, 2, 36, INK);
    display.fillRect(px + 10, y + 240, 64, 6, INK);
    display.fillRect(px + pw / 2 + 14, y + 240, 56, 6, INK);
    // Dog-ear sticky pocket
    ui_card(px, y + 280, pw, 92, 10, 2);
    display.fillRoundRect(px + 12, y + 292, 74, 14, 3, INK);
    display.fillRect(px + 12, y + 318, pw - 42, 7, INK);
    display.fillRect(px + 12, y + 336, 94, 4, INK);
    const int fx = px + pw - 18, fy = y + 372 - 18;
    display.fillTriangle(fx, fy + 18, fx + 18, fy, fx + 18, fy + 18, PAPER);
    display.fillRect(fx, fy, 2, 18, INK);
    display.fillRect(fx, fy, 18, 2, INK);
    ui_thick(fx, fy + 17, fx + 17, fy, 2.0f);
  } else if (l == HL_STICKY) {
    display.fillRect(px, y + 32, 62, 4, INK);
    ui_text(F_X40, "9:41", px, y + 42, 48);
    ui_text(F_X28, "29°", px + pw, y + 48, 34, AL_RIGHT);
    display.fillRect(px, y + 102, pw, 2, INK);
    display.fillRect(px, y + 126, pw, 2, INK);
    display.fillRect(px + 4, y + 111, 80, 5, INK);
    display.fillRect(px + pw - 58, y + 111, 54, 5, INK);
    // Large framed sticky note with mini art cue
    ui_card(px, y + 142, pw, 232, g_homeArt == HA_TOAST ? 24 : 12, 2);
    ui_hdashed(px + 12, y + 168, pw - 24, 2, 5, 3);
    for (int i = 0; i < 3; i++) {
      display.drawRect(px + 14, y + 184 + i * 26, 12, 12, INK);
      display.fillRect(px + 34, y + 187 + i * 26, pw - 58 - i * 16, 5, INK);
    }
    // Mini art cue at bottom right of sticky
    display.fillCircle(px + pw - 44, y + 332, 22, INK);
    display.fillCircle(px + pw - 44, y + 332, 19, PAPER);
    display.fillTriangle(px + pw - 60, y + 316, px + pw - 56, y + 300, px + pw - 46, y + 312, INK);
    display.fillTriangle(px + pw - 28, y + 316, px + pw - 32, y + 300, px + pw - 42, y + 312, INK);
    display.fillCircle(px + pw - 50, y + 330, 2, INK);
    display.fillCircle(px + pw - 38, y + 330, 2, INK);
    display.fillRect(px + 14, y + 344, 72, 4, INK);
  } else {
    display.fillRoundRect(px, y + 32, 40, 18, 4, INK);
    display.fillRect(px + 48, y + 37, 46, 5, INK);
    // Two split-flap tiles
    const int tw = (pw - 10) / 2;
    for (int i = 0; i < 2; i++) {
      const int tx = px + i * (tw + 10);
      display.fillRoundRect(tx, y + 64, tw, 114, 10, INK);
      ui_text(F_X48, i == 0 ? "09" : "41", tx + tw / 2, y + 94, 56, AL_CENTER, PAPER, INK);
      display.fillRect(tx, y + 120, tw, 3, PAPER);
    }
    // Perforated ticket
    ui_card(px, y + 194, pw, 112, 10, 2);
    ui_text(F_X32, "29°", px + pw - 12, y + 210, 38, AL_RIGHT);
    display.fillRect(px + 14, y + 216, 72, 6, INK);
    display.fillRect(px + 14, y + 232, 54, 4, INK);
    ui_hdashed(px + 12, y + 266, pw - 24, 2, 5, 4);
    display.fillRect(px + 14, y + 282, 64, 5, INK);
    display.fillRect(px + pw - 74, y + 282, 58, 5, INK);
    // Bottom action bar
    ui_card(px, y + 322, pw, 44, 8, 2);
    display.fillRect(px + 16, y + 341, 106, 6, INK);
  }
  if (l == g_homeLayout) {
    const String tag = TR("ACTIVE", "ĐANG DÙNG");
    const int bw = ui_width(F_B20, tag) + 20;
    ui_pill(x + w - bw - 10, y - 14, bw, 30, 8, F_B20, tag);
  }
}

inline void draw_homepage() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(TR("Homepage", "Trang chủ"), TR("Back", "Quay lại"));
  g_hpPage = constrain(g_hpPage, 0, HL_COUNT - 1);
  const HomeLayout l = HomeLayout(g_hpPage);
  draw_layout_preview(l, 108, 134, 264, 412);
  ui_icon(ICON_LEFT30, 42, 325);
  ui_icon(ICON_RIGHT30, 408, 325);
  ui_text(F_X30, home_layout_name(l), W / 2, 562, 40, AL_CENTER);
  const String sub = l == HL_STICKY ? String(TR("Art: ", "Hình: ")) + home_art_name(g_homeArt) : String(home_layout_desc(l));
  ui_text(F_R20, ui_fit(F_R20, sub, 400), W / 2, 608, 26, AL_CENTER);
  if (l == HL_STICKY) {
    ui_button(40, 660, 400, 72, true, nullptr, TR("Choose art >", "Chọn hình >"));
  } else if (l == g_homeLayout) {
    ui_button(40, 660, 400, 72, false, &ICON_CHECK24, TR("Active", "Đang dùng"));
  } else {
    ui_button(40, 660, 400, 72, true, nullptr, TR("Use this layout", "Dùng giao diện này"));
  }
  ui_page_counter(String(g_hpPage + 1) + "/" + HL_COUNT);
}

inline bool homeart_dithered(int page) { return page == HA_SKETCH_CAT || page == HA_SKETCH_XMAS; }

inline void draw_homeart() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  ui_topbar(TR("Sticky art", "Chọn hình"), TR("Back", "Quay lại"));
  g_artPage = constrain(g_artPage, 0, HA_COUNT - 1);
  const HomeArt a = HomeArt(g_artPage);
  // Full-width Paper Sticky card preview with 1:1 on-screen 1-bit art
  const int r = a == HA_TOAST ? 40 : 18;
  ui_card(40, 140, 400, 392, r, 3);
  if (a == HA_TOAST) {
    display.fillRect(40, 500, 40, 32, PAPER);
    display.fillRect(400, 500, 40, 32, PAPER);
    ui_card(40, 480, 400, 52, 16, 3);
    display.fillRect(43, 476, 394, 24, PAPER);
  }
  ui_text(F_B20, TR("Paper Sticky", "Giấy nhớ"), 62, 162, 26);
  ui_hdashed(62, 198, 356, 2, 6, 4);
  ui_text(F_B22, TR("Sample note preview", "Xem trước giấy nhớ"), 62, 218, 30);
  ui_text(F_R20, TR("Swipe left or right for more art", "Vuốt trái/phải để xem thêm hình"), 62, 256, 26);
  draw_sticky_art(a, 43, 372, 394, 154);
  if (g_homeLayout == HL_STICKY && g_homeArt == a) {
    const String tag = TR("ACTIVE", "ĐANG DÙNG");
    const int bw = ui_width(F_B20, tag) + 20;
    ui_pill(440 - bw - 10, 126, bw, 30, 8, F_B20, tag);
  }
  ui_icon(ICON_LEFT30, 40, 564);
  ui_text(F_X30, home_art_name(a), W / 2, 558, 40, AL_CENTER);
  ui_icon(ICON_RIGHT30, 410, 564);
  ui_text(F_R25, home_art_caption(a), W / 2, 604, 32, AL_CENTER);
  ui_button(40, 660, 400, 72, true, nullptr, TR("Apply", "Áp dụng"));
  ui_page_counter(String(g_artPage + 1) + "/" + HA_COUNT);
}
