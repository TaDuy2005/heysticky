// Language (TASK-14, PLAN §13): every text on the Sticky is written TR("English", "Tiếng Việt") where it is used.
// No hardware here, so the host tests can include it.
#pragma once
inline bool g_vi = false;  // Settings › Language & Font › System Language (flash "lang" = "vi")
inline bool g_h24 = false;  // Settings › Configuration › Time format (flash "h24" = "1"): 19:05 instead of 7:05 PM
#define TR(en, vi) (g_vi ? (vi) : (en))
