// HeySticky drawing helpers: JetBrains Mono text placed like Figma text boxes, icons,
// cards, status bar, page counter, partial-refresh bookkeeping.
#pragma once
#include <Seeed_GFX.h>
#include <WiFi.h>
#include "src/fonts/fonts.h"
#include "src/icons.h"
#include "hw.h"
#include "lang.h"
#include "wrap.h"

extern Seeed_GFX display;
constexpr int W = 480, H = 800;
constexpr uint16_t INK = TFT_BLACK, PAPER = TFT_WHITE;

enum Align : uint8_t { AL_LEFT, AL_CENTER, AL_RIGHT };

// Text in a Figma text box: x = left / centre / right edge, y + h = the box.
// The glyphs' line box (ascent + descent) is centred in the Figma box, like Figma does.
inline const uint8_t *g_fontLoaded = nullptr;  // by data, so a swapped-in user font reloads (userfont.h)
inline void ui_use(const Font &f) {
  if (g_fontLoaded != f.data) { display.loadFont(f.data); g_fontLoaded = f.data; }
}

inline int ui_width(const Font &f, String s) {
  ui_use(f);
  s.replace(" ", " ");
  return display.textWidth(s.c_str());
}

inline int ui_text(const Font &f, String s, int x, int y, int h, Align a = AL_LEFT, uint16_t fg = INK, uint16_t bg = PAPER) {
  ui_use(f);
  s.replace(" ", " ");  // the font ships U+00A0 with the real monospace advance
  display.setTextColor(fg, bg);
  display.setTextDatum(a == AL_LEFT ? TL_DATUM : a == AL_CENTER ? TC_DATUM : TR_DATUM);
  return display.drawString(s, x, y + (h - (f.asc + f.desc)) / 2);
}

// s without the characters font f has no glyph for (other scripts, emoji); spaces and line breaks stay.
inline String ui_drawable(const Font &f, const String &s) {
  ui_use(f);
  String out;
  uint8_t *b = (uint8_t *)s.c_str();
  const uint16_t n = s.length();
  for (uint16_t i = 0, a = 0; i < n; a = i) {
    uint16_t cp = display.decodeUTF8(b, &i, n - i), g;
    if (cp == ' ' || cp == '\n' || cp == '\r' || cp == '\t' || (cp != 0xFFFD && display.smoothFont().getUnicodeIndex(cp, &g)))
      out += s.substring(a, i);
  }
  return out;
}

// Local time; false until NTP has set the clock. Not getLocalTime(&t, 0): it skips the read when the
// millisecond ticks between its two millis() calls, so the clock flickered to "--:--".
inline bool local_now(tm &t) {
  const time_t now = time(nullptr);
  localtime_r(&now, &t);
  return t.tm_year > 2016 - 1900;
}

inline void ui_icon(const Icon &i, int x, int y, uint16_t c = INK) { display.drawBitmap(x, y, i.bits, i.w, i.h, c); }

// Figma frame with an inside stroke.
inline void ui_card(int x, int y, int w, int h, int r, int stroke) {
  display.fillRoundRect(x, y, w, h, r, INK);
  display.fillRoundRect(x + stroke, y + stroke, w - 2 * stroke, h - 2 * stroke, max(r - stroke, 0), PAPER);
}

// Dashed version (Figma dash 8/6): solid outline, then paper gaps along the straight edges.
inline void ui_card_dashed(int x, int y, int w, int h, int r, int stroke) {
  ui_card(x, y, w, h, r, stroke);
  for (int p = x + r + 8; p + 6 <= x + w - r; p += 14) {
    display.fillRect(p, y, 6, stroke, PAPER);
    display.fillRect(p, y + h - stroke, 6, stroke, PAPER);
  }
  for (int p = y + r + 8; p + 6 <= y + h - r; p += 14) {
    display.fillRect(x, p, stroke, 6, PAPER);
    display.fillRect(x + w - stroke, p, stroke, 6, PAPER);
  }
}

// ---------- status bar (Figma StatusBar, 40 px) ----------
inline bool g_plugged = false;  // external power present: the status bar shows the bolt (set by ui_battery_pct)
inline bool g_asleep = false;  // Auto-sleep (power.h): status bar shows the moon
inline bool ui_online() { return WiFi.status() == WL_CONNECTED; }  // live: asleep the radio is off, so crossed
inline bool g_webOn = false;  // 04j toggle: hotspot + phone setup page (status bar shows the hotspot icon)
inline int ui_battery_pct() {
  Battery b;
  const bool ok = hw_battery_read(b);
  g_plugged = b.usb;
  return ok ? constrain(b.percent, 0, 100) : -1;
}

inline void ui_status_bar(int pct) {
  const int sw = display.width();  // 480, or 800 on the horizontal Bambu Lab screen
  display.fillRect(0, 0, sw, 40, PAPER);
  ui_text(F_B20, "HeySticky", 16, 7, 26);
  // Right group flows from the right edge like Figma's auto layout: "%", 8 px, battery (30), 8 px, Wi-Fi (28).
  const int tw = ui_text(F_B20, pct >= 0 ? String(pct) + "%" : "--", sw - 16, 7, 26, AL_RIGHT);
  const int bx = sw - 16 - tw - 8 - 30;  // battery frame left (390 for "82%")
  // battery: body 21x13 (stroke 3), nub, fill up to 13 px wide
  display.fillRoundRect(bx + 2, 13, 23, 15, 3, INK);
  display.fillRect(bx + 5, 16, 17, 9, PAPER);
  display.fillRect(bx + 25, 18, 3, 5, INK);
  if (pct > 0) display.fillRect(bx + 7, 18, max(1, 13 * pct / 100), 5, INK);
  const int lx = g_plugged ? bx - 8 - 16 : bx;  // Figma StatusBar Mode=Charging: bolt between Wi-Fi and battery
  if (g_plugged) ui_icon(ICON_BOLT, lx, 5);
  const int wx = lx - 8 - 28;
  ui_icon(ui_online() ? ICON_WIFI : ICON_WIFI_OFF, wx, 6);  // Figma StatusBar Mode=No Wi-Fi
  int ix = wx - 8 - 28;
  if (g_asleep) { ui_icon(ICON_MOON, ix, 6); ix -= 8 + 28; }  // Mode=Asleep: moon left of Wi-Fi
  if (g_webOn) ui_icon(ICON_HOTSPOT, ix, 6);  // Figma StatusBar Hotspot=true
}

inline bool landscape() { return display.width() > display.height(); }  // turned on its long edge (800 x 480)

inline void ui_page_counter(const String &s) { ui_text(F_R20, s, display.width() / 2, landscape() ? 442 : 758, 26, AL_CENTER); }

// Figma TopBar: title left, small action right (Cancel, Clear, "4 left"), 3 px rule under it.
inline void ui_topbar(const String &title, const String &right) {
  ui_text(F_X32, title, 40, 54, 42);
  ui_text(F_R25, right, 440, 58, 33, AL_RIGHT);
  display.fillRect(40, 109, 400, 3, INK);
}

inline void utf8_pop(String &s) {  // drop the last character, not just its last byte
  int n = s.length() - 1;
  while (n > 0 && (uint8_t(s[n]) & 0xC0) == 0x80) n--;
  s.remove(max(n, 0));
}

inline String ui_fit(const Font &f, String s, int maxW) {  // cut with "…" to fit
  if (ui_width(f, s) <= maxW) return s;
  while (s.length() && ui_width(f, s + "…") > maxW) utf8_pop(s);
  return s + "…";
}

inline String ui_fit_tail(const Font &f, String s, int maxW) {  // cut the start with "…" to fit
  if (ui_width(f, s) <= maxW) return s;
  while (s.length() && ui_width(f, "…" + s) > maxW) {
    int n = 1;
    while (n < int(s.length()) && (uint8_t(s[n]) & 0xC0) == 0x80) n++;
    s.remove(0, n);
  }
  return "…" + s;
}

// Word-wrapped text, one line per lineH; x is the left edge (or the box's left edge when centred).
// Word-wraps s into lines of width w; returns how many lines it takes (draw = false only counts them).
inline std::vector<String> ui_lines(const Font &f, const String &s, int w, int maxLines) {
  return wrap_lines(s, w, maxLines, [&](const String &t) { return ui_width(f, t); });
}
inline int ui_wrap(const Font &f, const String &s, int x, int y, int w, int lineH, int maxLines, Align a = AL_LEFT, bool draw = true) {
  const std::vector<String> ls = ui_lines(f, s, w, maxLines);
  for (int i = 0; draw && i < int(ls.size()); i++) ui_text(f, ls[i], a == AL_CENTER ? x + w / 2 : x, y + lineH * i, lineH, a);
  return ls.size();
}

// Numbered steps on a rail (Figma 10d/10g, 00b): number, 2 px rule, wrapped text; returns the y under the last one.
inline int ui_step(int n, const String &s, int x, int y, int w, const Font &f, int lh) {
  ui_text(F_X32, String(n), x, y, 42);
  const int rail = x + 30, h = ui_wrap(f, s, rail + 14, y + 4, w - 44, lh, 4) * lh + 8;
  display.fillRect(rail, y, 2, h, INK);
  return y + max(42, h) + 12;
}

// Scrollbar on the right edge (Figma 03c / 04k): 1 px track, 5 px thumb sized and placed by the part in view.
inline void ui_scrollbar(int y, int h, int top, int shown, int n, int x = 455) {
  const int bh = max(24, h * shown / n);
  display.fillRect(x, y, 1, h, INK);
  display.fillRect(x - 2, y + (h - bh) * top / max(1, n - shown), 5, bh, INK);
}

// Figma Toggle (68x38): On = black pill, white knob right; Off = outline, black knob left.
inline void ui_toggle(int x, int y, bool on) {
  display.fillRoundRect(x, y, 68, 38, 19, INK);
  if (!on) display.fillRoundRect(x + 3, y + 3, 62, 32, 16, PAPER);
  display.fillCircle(x + (on ? 48 : 20), y + 19, 12, on ? PAPER : INK);
}

// Figma Button/PrimaryButton: optional icon + ExtraBold label, centred as one group.
inline void ui_button(int x, int y, int w, int h, bool filled, const Icon *icon, const String &label, int gap = 8) {
  if (filled) display.fillRoundRect(x, y, w, h, 12, INK);
  else ui_card(x, y, w, h, 12, 3);
  const uint16_t fg = filled ? PAPER : INK, bg = filled ? INK : PAPER;
  const int iw = icon ? icon->w + gap : 0, gx = x + (w - iw - ui_width(F_X25, label)) / 2;
  if (icon) ui_icon(*icon, gx, y + (h - icon->h + 1) / 2, fg);
  ui_text(F_X25, label, gx + iw, y + (h - 33 + 1) / 2, 33, AL_LEFT, fg, bg);
}

// Figma "Popup": heading, optional bold line, body and optional button, centred in an outlined box (3 px inside
// stroke, 20 px padding; 28 px under the last line when there is no button), the box centred between top and bottom.
// Returns the button's y.
inline int ui_popup(int top, int bottom, int x, int w, const String &head, const String &sub, const String &body,
                    const String &btn) {
  const int ix = x + 23, iw = w - 46;
  const int sl = sub.length() ? ui_wrap(F_B25, sub, ix, 0, iw, 33, 2, AL_CENTER, false) : 0;
  const int bl = ui_wrap(F_R25, body, ix, 0, iw, 33, 4, AL_CENTER, false);
  const int h = 31 + 50 + (sl ? 33 * sl + 8 : 0) + 33 * bl + (btn.length() ? 24 + 72 + 23 : 31);
  const int y = top + (bottom - top - h + 1) / 2;
  ui_card(x, y, w, h, 16, 3);
  ui_text(F_X32, head, x + w / 2, y + 31, 42, AL_CENTER);
  int ty = y + 81;
  if (sl) { ui_wrap(F_B25, sub, ix, ty, iw, 33, 2, AL_CENTER); ty += 33 * sl + 8; }
  ui_wrap(F_R25, body, ix, ty, iw, 33, 4, AL_CENTER);
  const int by = ty + 33 * bl + 24;
  if (btn.length()) ui_button(ix, by, iw, 72, true, nullptr, btn);
  return by;
}

// ---------- refresh ----------
constexpr int FULL_EVERY = 30;  // calibration knob: partial refreshes between ghost-clearing full refreshes
inline int g_partials = 0;

inline void ui_full() { display.update(); g_partials = 0; }
// The panel diffs its whole "previous image" RAM against the new one, but a partial refresh only rewrites
// its own window there; after a full refresh the rest still holds the screen before it, so every small
// partial re-drove that old change (ghosts of 05 on 05a, of Home on 05). The first partial after a full
// refresh therefore covers the whole screen: only changed pixels move, and the RAM is in step again.
inline void ui_partial(int x, int y, int w, int h, int fullEvery = FULL_EVERY) {
  if (g_partials == 0) x = y = 0, w = display.width(), h = display.height();  // 800x480 when turned
  if (++g_partials >= fullEvery) { ui_full(); return; }
  const uint32_t t = millis();
  display.updatePartial(x, y, w, h);
  Serial.printf("[refresh] partial %dx%d %lu ms\n", w, h, millis() - t);
}
