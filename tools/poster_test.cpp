// Host check for heysticky/poster.h and the generated src/poster_art.h. Run from the repo root:
//   c++ -std=c++17 -I heysticky tools/poster_test.cpp -o /tmp/poster_test && /tmp/poster_test
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "src/poster_art.h"

int main() {
  // PackBits: a literal run, a repeat run, and a table that would run past the buffer
  const uint8_t lit[] = {2, 0x11, 0x22, 0x33, 0xFE, 0xAB};  // 3 literals, then 0xAB three times
  uint8_t out[6] = {};
  assert(wp_unpack(lit, out, 6));
  const uint8_t want[] = {0x11, 0x22, 0x33, 0xAB, 0xAB, 0xAB};
  assert(!memcmp(out, want, 6));
  uint8_t small[4] = {};
  assert(!wp_unpack(lit, small, 4));

  // every wallpaper unpacks at all four sizes; its note boxes sit on the screen; ids are unique and found
  const int n = sizeof WALLPAPERS / sizeof WALLPAPERS[0];
  assert(n == 24);
  std::vector<uint8_t> buf(wp_bytes(480, 800));
  for (int i = 0; i < n; i++) {
    const Wallpaper &w = WALLPAPERS[i];
    assert(wp_unpack(w.tall, buf.data(), wp_bytes(480, 800)));
    assert(wp_unpack(w.wide, buf.data(), wp_bytes(800, 480)));
    assert(wp_unpack(w.half, buf.data(), wp_bytes(240, 400)));
    assert(wp_unpack(w.quarter, buf.data(), wp_bytes(120, 200)));
    const WpBox t = w.boxTall, h = w.boxWide;
    assert(t.x >= 0 && t.y >= 0 && t.x + t.w <= 480 && t.y + t.h <= 800 && t.w >= 150 && t.h >= 150);
    assert(h.x >= 0 && h.y >= 0 && h.x + h.w <= 800 && h.y + h.h <= 480 && h.w >= 150 && h.h >= 96);
    assert(w.group < WP_GROUPS && wp_find(WALLPAPERS, w.id) == i);
  }
  assert(wp_find(WALLPAPERS, "") == -1 && wp_find(WALLPAPERS, "everyday-1") == -1 && wp_find(WALLPAPERS, "everyday-011") == -1);
  puts("poster_test OK");
}
