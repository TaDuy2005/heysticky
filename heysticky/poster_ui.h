// Poster, Figma 11-11c: a to-do you picked, on its wallpaper, left of Home (11); the wallpapers (11b) and one full
// screen (11c). From 02e's Wallpaper button, 11b and 11c pick that to-do's wallpaper (Show on Poster / Remove from Poster).
// The poster is three NVS keys: pst_text + pst_made (the task's text and created time) and pst_wp (a wallpaper id).
// Drawing and hit areas only; screens.h navigates.
#pragma once
#include "ui.h"
#include "card.h"
#include "notes_ui.h"  // wrap(), g_ed, Box
#include "src/poster_art.h"

constexpr int WP_COUNT = sizeof WALLPAPERS / sizeof WALLPAPERS[0];
constexpr WpBox WP_PLAIN_TALL = {40, 40, 400, 720}, WP_PLAIN_WIDE = {40, 40, 720, 400};  // the id no longer exists

inline bool poster_is(const Task &t) { return t.text.length() && cfg_get("pst_text") == t.text && cfg_get("pst_made") == t.created; }
inline int poster_wp() { return wp_find(WALLPAPERS, cfg_get("pst_wp").c_str()); }
inline void poster_set(const Task &t, int wp) { cfg_set("pst_text", t.text); cfg_set("pst_made", t.created); cfg_set("pst_wp", WALLPAPERS[wp].id); }
inline void poster_clear() { cfg_del("pst_text"); cfg_del("pst_made"); cfg_del("pst_wp"); }

// Unpacks one image into PSRAM (one buffer, the size of the largest) and draws its ink at x, y.
inline void wp_draw(const uint8_t *art, int x, int y, int w, int h) {
  static uint8_t *buf = static_cast<uint8_t *>(ps_malloc(wp_bytes(480, 800)));
  if (buf && wp_unpack(art, buf, wp_bytes(w, h))) display.drawBitmap(x, y, buf, w, h, INK);
}

// The task and its deadline inside box b, at the first size that fits; the last size stops at the box.
struct PosterType { const Font *title; int tlh; const Font *body; int blh; };
inline const PosterType POSTER_FULL[] = {{&F_X48, 63, &F_R30, 40}, {&F_X32, 42, &F_R25, 33}, {&F_X25, 33, &F_R20, 26}};

inline void poster_text(const Task &t, WpBox b) {
  const String due = poster_due(t.due);
  for (size_t k = 0; k < std::size(POSTER_FULL); k++) {
    const PosterType &p = POSTER_FULL[k];
    const std::vector<String> title = wrap(*p.title, t.text, b.w), body = due.length() ? wrap(*p.body, due, b.w) : std::vector<String>();
    const int gap = body.empty() ? 0 : 16;
    const int tall = int(title.size()) * p.tlh + gap + int(body.size()) * p.blh;
    if (tall > b.h && k + 1 < std::size(POSTER_FULL)) continue;
    int y = b.y + std::max(0, (b.h - tall) / 2);  // the block sits in the middle of the box
    const int bottom = b.y + b.h;
    for (const String &l : title) { if (y + p.tlh > bottom) return; ui_text(*p.title, l, b.x, y, p.tlh); y += p.tlh; }
    y += gap;
    for (const String &l : body) { if (y + p.blh > bottom) return; ui_text(*p.body, l, b.x, y, p.blh); y += p.blh; }
    return;
  }
}

// The task on wallpaper i, full screen, the way it turns.
inline void poster_page(const Task &t, int i) {
  const bool wide = landscape();
  if (i >= 0) wp_draw(wide ? WALLPAPERS[i].wide : WALLPAPERS[i].tall, 0, 0, display.width(), display.height());
  poster_text(t, i < 0 ? (wide ? WP_PLAIN_WIDE : WP_PLAIN_TALL) : wide ? WALLPAPERS[i].boxWide : WALLPAPERS[i].boxTall);
}

// ---------- 11 Poster: no status bar, turns with the Sticky ----------
inline Task g_poster;  // found when 11 opens
inline bool g_hasPoster = false;

inline void draw_poster() {
  display.fillScreen(PAPER);
  if (g_hasPoster) { poster_page(g_poster, poster_wp()); return; }
  const int cx = display.width() / 2, cy = display.height() / 2;
  ui_icon(ICON_APP_POSTER, cx - 30, cy - 130);
  ui_text(F_X30, TR("No poster yet", "Chưa có poster"), cx, cy - 50, 40, AL_CENTER);
  ui_wrap(F_R25, TR("Open a to-do and tap Wallpaper to show it here.", "Mở một việc và chạm Hình nền để hiện ở đây."),
          cx - 200, cy + 6, 400, 33, 3, AL_CENTER);
}

// ---------- 11b Wallpapers: rows of up to 3 within a group; a group's title once a page, over its first row there ----------
constexpr int WROW_TOP = 128, WROW_H = 310, WROW_BOTTOM = 748, WTHUMB_Y = 54;  // a row without the title is WROW_H - WTHUMB_Y
inline int g_wallsPage = 0;
inline bool g_wallPick = false;  // opened from 02e: picks g_ed's task's wallpaper
struct WallRow { int group, first, n; };

inline std::vector<WallRow> wall_rows() {
  std::vector<WallRow> rows;
  for (int i = 0; i < WP_COUNT; i++) {
    if (rows.empty() || rows.back().group != WALLPAPERS[i].group || rows.back().n == 3) rows.push_back({WALLPAPERS[i].group, i, 0});
    rows.back().n++;
  }
  return rows;
}
struct WallSlot { int row, y; bool head; };  // a row placed on a page
inline std::vector<std::vector<WallSlot>> wall_pages() {
  const std::vector<WallRow> rows = wall_rows();
  std::vector<std::vector<WallSlot>> pages;
  int y = WROW_BOTTOM;
  for (int r = 0; r < int(rows.size()); r++) {
    bool head = r == 0 || rows[r].group != rows[r - 1].group;
    if (y + (head ? WROW_H : WROW_H - WTHUMB_Y) > WROW_BOTTOM) { pages.emplace_back(); y = WROW_TOP; head = true; }
    pages.back().push_back({r, y, head});
    y += head ? WROW_H : WROW_H - WTHUMB_Y;
  }
  return pages;
}
inline int walls_pages() { return wall_pages().size(); }
inline int wp_group_size(int g) {
  int n = 0;
  for (const Wallpaper &w : WALLPAPERS) n += w.group == g;
  return n;
}
inline int walls_page_of(int i) {  // the 11b page wallpaper i is on
  const std::vector<WallRow> rows = wall_rows();
  const std::vector<std::vector<WallSlot>> pages = wall_pages();
  for (int p = 0; p < int(pages.size()); p++)
    for (const WallSlot &s : pages[p])
      if (i >= rows[s.row].first && i < rows[s.row].first + rows[s.row].n) return p;
  return 0;
}
inline int wall_in_use() { return g_wallPick && poster_is(g_tasks[g_ed.idx]) ? poster_wp() : -1; }  // picking: the task's wallpaper

inline void draw_walls() {
  display.fillScreen(PAPER);
  ui_status_bar(ui_battery_pct());
  if (g_wallPick) ui_topbar(TR("Wallpaper", "Hình nền"), TR("Back", "Quay lại"));
  else ui_topbar(TR("Poster", "Poster"), String(WP_COUNT));
  const std::vector<WallRow> rows = wall_rows();
  const std::vector<std::vector<WallSlot>> pages = wall_pages();
  const int used = wall_in_use();
  g_wallsPage = constrain(g_wallsPage, 0, int(pages.size()) - 1);
  for (const WallSlot &s : pages[g_wallsPage]) {
    const WallRow &row = rows[s.row];
    if (s.head) {
      ui_text(F_B25, TR(WP_GROUP[row.group][0], WP_GROUP[row.group][1]), 40, s.y, 33);
      ui_text(F_R25, String(wp_group_size(row.group)), 440, s.y, 33, AL_RIGHT);
      display.fillRect(40, s.y + 38, 400, 3, INK);
    }
    for (int c = 0; c < row.n; c++) {
      const int i = row.first + c, x = 40 + c * 140, ty = s.y + (s.head ? WTHUMB_Y : 0);
      const Wallpaper &w = WALLPAPERS[i];
      wp_draw(w.quarter, x, ty, 120, 200);
      for (int b = 1; b <= (i == used ? 5 : 2); b++) display.drawRect(x - b, ty - b, 120 + 2 * b, 200 + 2 * b, INK);
      if (i == used) {  // Figma: a check badge and "✓ in use" (the fonts have no ✓: the check icon)
        display.fillCircle(x + 98, ty + 22, 16, INK);
        ui_icon(ICON_CHECK24, x + 86, ty + 10, PAPER);
        const String in = TR("in use", "đang dùng");
        const int gx = x + 60 - (28 + ui_width(F_B20, in)) / 2;
        ui_icon(ICON_CHECK24, gx, ty + 207);
        ui_text(F_B20, in, gx + 28, ty + 206, 26);
      } else {
        ui_text(F_R20, ui_fit(F_R20, TR(w.name, w.vi), 136), x + 60, ty + 206, 26, AL_CENTER);
      }
    }
  }
  if (walls_pages() > 1) ui_page_counter(String(g_wallsPage + 1) + "/" + walls_pages());
}

inline int walls_hit(int x, int y) {  // wallpaper index under x, y, or -1
  const std::vector<WallRow> rows = wall_rows();
  const std::vector<std::vector<WallSlot>> pages = wall_pages();
  if (g_wallsPage < 0 || g_wallsPage >= int(pages.size())) return -1;
  for (const WallSlot &s : pages[g_wallsPage]) {
    const int ty = s.y + (s.head ? WTHUMB_Y : 0), c = (x - 30) / 140;
    if (y >= ty && y < ty + 232 && x >= 30 && c < rows[s.row].n) return rows[s.row].first + c;
  }
  return -1;
}

// ---------- 11c one wallpaper, full screen (turns); picking: the task on it, Back | Show on Poster below ----------
inline int g_wallView = 0;
inline Box wall_btn(int b) {  // 0 Back, 1 Show on Poster / Remove from Poster
  if (landscape()) return b ? Box{460, 398, 300, 64} : Box{40, 398, 160, 64};
  return b ? Box{152, 718, 288, 64} : Box{40, 718, 100, 64};
}
inline void draw_wall() {
  display.fillScreen(PAPER);
  const Wallpaper &w = WALLPAPERS[g_wallView];
  if (!g_wallPick) { wp_draw(landscape() ? w.wide : w.tall, 0, 0, display.width(), display.height()); return; }
  poster_page(g_tasks[g_ed.idx], g_wallView);
  const int top = display.height() - 100;  // the bar covers the art's bottom (its caption on some wallpapers)
  display.fillRect(0, top, display.width(), 100, PAPER);
  display.fillRect(0, top, display.width(), 3, INK);
  const bool used = wall_in_use() == g_wallView;
  const Box back = wall_btn(0), use = wall_btn(1);
  ui_button(back.x, back.y, back.w, back.h, false, nullptr, TR("Back", "Về"));  // 100 wide: "Quay lại" doesn't fit
  ui_button(use.x, use.y, use.w, use.h, !used, nullptr, used ? TR("Remove from Poster", "Bỏ khỏi Poster") : TR("Show on Poster", "Hiện lên Poster"));
}
