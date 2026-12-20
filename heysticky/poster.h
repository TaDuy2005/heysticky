// Poster wallpapers (Figma 11*, 03w): the table make_posters.py writes into src/poster_art.h, and the PackBits
// unpacking. No Arduino here, so tools/poster_test.cpp checks it on the Mac.
#pragma once
#include <stdint.h>
#include <stddef.h>
#ifndef PROGMEM
#define PROGMEM
#endif

struct WpBox { int16_t x, y, w, h; };  // where the note's text goes
struct Wallpaper {
  const char *id, *name, *vi;                     // id: what a note's "wallpaper:" line holds
  uint8_t group;                                  // WP_GROUP index
  const uint8_t *tall, *wide, *half, *quarter;    // 480x800, 800x480, 240x400, 120x200; 1-bit rows, PackBits
  WpBox boxTall, boxWide;
};

// PackBits into out (size bytes): n 0..127 = n+1 literal bytes, n 129..255 = the next byte 257-n times.
// False when in runs past what out holds (a broken table): the rest of out is left as it was.
inline bool wp_unpack(const uint8_t *in, uint8_t *out, size_t size) {
  size_t o = 0;
  while (o < size) {
    const uint8_t n = *in++;
    if (n < 128) {
      if (o + n + 1 > size) return false;
      for (int k = 0; k <= n; k++) out[o++] = *in++;
    } else {
      const size_t run = 257 - n;
      if (o + run > size) return false;
      for (size_t k = 0; k < run; k++) out[o++] = *in;
      in++;
    }
  }
  return true;
}

// Index in WALLPAPERS of a note's "wallpaper:" value; -1 = none or unknown (a plain note).
template <size_t N>
inline int wp_find(const Wallpaper (&all)[N], const char *id) {
  for (size_t i = 0; i < N; i++) {
    const char *a = all[i].id, *b = id;
    while (*a && *a == *b) a++, b++;
    if (!*a && !*b) return int(i);
  }
  return -1;
}

inline size_t wp_bytes(int w, int h) { return size_t((w + 7) / 8) * h; }
