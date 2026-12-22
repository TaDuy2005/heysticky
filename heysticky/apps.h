// Which apps the Apps screen shows (Settings › Apps, and 00a2 in Get started). No hardware here.
// Host check: tools/apps_test.cpp
// Flash key "apps_off" holds the names of the apps turned OFF ("reader,bambu"), so an app added by an update shows
// by itself, and a name this version doesn't know (written by a newer one) is kept.
#pragma once
#include <string.h>

enum AppId : uint8_t { APP_TODO, APP_NOTES, APP_SETTINGS, APP_READER, APP_USAGE, APP_BAMBU, APP_HOMEPAGE, APP_POSTER, APP_COUNT };
constexpr int APP_FIXED = 3;  // To-do, Notes and Settings are always on: Home, voice and Focus need them
constexpr int APP_CHOICES = APP_COUNT - APP_FIXED, APPS_PER_PAGE = 6;
inline const char *const APP_KEY[] = {"todo", "notes", "settings", "reader", "usage", "bambu", "homepage", "poster"};  // saved in flash: never rename
static_assert(sizeof APP_KEY / sizeof APP_KEY[0] == APP_COUNT, "APP_KEY must follow enum AppId");

inline bool app_on(const String &off, int a) {
  if (a < APP_FIXED) return true;
  const size_t n = strlen(APP_KEY[a]);
  for (const char *p = off.c_str(); *p;) {
    const size_t len = strcspn(p, ",");
    if (len == n && !strncmp(p, APP_KEY[a], n)) return false;
    p += len + (p[len] == ',');
  }
  return true;
}

inline String app_flip(const String &off, int a) {  // the list with app a turned the other way
  if (a < APP_FIXED) return off;
  const bool on = app_on(off, a);
  String out;
  for (const char *p = off.c_str(); *p;) {
    const size_t len = strcspn(p, ",");
    const String name = off.substring(p - off.c_str(), p - off.c_str() + len);
    if (len && name != APP_KEY[a]) out += (out.length() ? "," : "") + name;
    p += len + (p[len] == ',');
  }
  if (on) out += (out.length() ? "," : "") + String(APP_KEY[a]);
  return out;
}

inline int app_choices_on(const String &off) {  // of APP_CHOICES
  int n = 0;
  for (int a = APP_FIXED; a < APP_COUNT; a++) n += app_on(off, a);
  return n;
}
inline int app_at(const String &off, int slot) {  // the app in that place on the Apps screen, or -1
  for (int a = 0; a < APP_COUNT; a++)
    if (app_on(off, a) && slot-- == 0) return a;
  return -1;
}
inline int app_pages(const String &off) { return (APP_FIXED + app_choices_on(off) + APPS_PER_PAGE - 1) / APPS_PER_PAGE; }
