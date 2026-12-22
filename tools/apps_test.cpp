// Host check for heysticky/apps.h. Run from the repo root:
//   c++ -std=c++17 -I heysticky tools/apps_test.cpp -o /tmp/apps_test && /tmp/apps_test
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <string>

struct String : std::string {
  String() {}
  String(const char *s) : std::string(s) {}
  String(const std::string &s) : std::string(s) {}
  unsigned length() const { return unsigned(size()); }
  String substring(size_t a, size_t b) const { return String(substr(a, b - a)); }
};
inline String operator+(const char *a, const String &b) { return String(a + static_cast<const std::string &>(b)); }

#include "apps.h"

int main() {
  // Nothing saved (a new Sticky, or one updated from 1.8.1): every app, two pages
  assert(app_choices_on("") == APP_CHOICES && app_pages("") == 2);
  for (int i = 0; i < APP_COUNT; i++) assert(app_at("", i) == i);
  assert(app_at("", APP_COUNT) == -1);

  // The four fixed apps come first, in this order
  assert(APP_TODO == 0 && APP_NOTES == 1 && APP_HOMEPAGE == 2 && APP_SETTINGS == 3 && APP_FIXED == 4);

  // Two off: no gaps, one page (Figma 01a "AI Usage and Bambu Lab off")
  String off = app_flip(app_flip("", APP_USAGE), APP_BAMBU);
  assert(off == "usage,bambu" && app_choices_on(off) == 2 && app_pages(off) == 1);
  assert(!app_on(off, APP_USAGE) && !app_on(off, APP_BAMBU) && app_on(off, APP_READER));
  assert(app_at(off, 4) == APP_READER && app_at(off, 5) == APP_POSTER && app_at(off, 6) == -1);

  // One off: 7 apps still need the second page
  assert(app_pages("reader") == 2 && app_at("reader", 6) == APP_POSTER);

  // Back on, from either end of the list
  assert(app_flip(off, APP_USAGE) == "bambu" && app_flip(off, APP_BAMBU) == "usage" && app_flip("bambu", APP_BAMBU) == "");

  // All off: To-do, Notes, Homepage and Settings stay, whatever the list says
  String all;
  for (int a = APP_FIXED; a < APP_COUNT; a++) all = app_flip(all, a);
  assert(app_choices_on(all) == 0 && app_pages(all) == 1 && app_at(all, 3) == APP_SETTINGS && app_at(all, 4) == -1);
  assert(app_on("homepage", APP_HOMEPAGE) && app_choices_on("homepage") == APP_CHOICES);  // turned off before it became fixed
  assert(app_on("todo,notes,settings", APP_TODO) && app_on("settings", APP_SETTINGS) && app_flip("", APP_SETTINGS) == "");

  // A newer version's app keeps its place; part of a name or stray commas are not a match
  assert(app_flip("calendar,reader", APP_READER) == "calendar" && app_flip("calendar", APP_POSTER) == "calendar,poster");
  assert(app_on("read,readers,xposter", APP_READER) && app_on("xposter", APP_POSTER));
  assert(!app_on(",,reader,", APP_READER) && app_flip(",,reader,", APP_READER) == "");
  puts("apps ok");
}
