// TASK-11 Power. Auto-sleep (04l): idle -> Home with the moon (01b/01d), then light sleep.
// Asleep: Wi-Fi and touch off, CPU at 80 MHz; a timer wakes it each minute for the clock and every
// hour Wi-Fi comes on for weather + NTP; each wake re-reads the RTC (light sleep's clock drifts). Only the top button wakes it fully, to Home
// (a running Focus also wakes on its round's end; a countdown that runs out wakes it to buzz).
#pragma once
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <esp_sntp.h>
#include <driver/rtc_io.h>
#include "screens.h"

constexpr uint32_t SYNC_EVERY_MS = 60UL * 60 * 1000, SYNC_TIMEOUT_MS = 40000;
inline String g_sleepReport;  // last sleep's battery use, repeated in the minute log (read it after plugging USB back in)

constexpr uint32_t WEB_IDLE_MS = 5UL * 60 * 1000;  // Web setup turns off after this long with no phone page request and no touch

inline bool may_sleep() {
  if (!g_sleepMin || g_webOn || g_ota == OTA_CHECKING || g_ota == OTA_INSTALLING) return false;
  if (g_screen == SCR_LISTEN || g_screen == SCR_WORKING) return false;  // they end by themselves
  if (g_ringAt) return false;  // 02f4 buzzes its minute out first
  if (g_screen == SCR_BAMBU || g_screen == SCR_BBWARN || g_screen == SCR_BBLIST) return false;  // Bambu Lab stays live (09a warns on battery)
  if (g_screen == SCR_USPAIR || g_screen == SCR_USCONFIRM) return false;  // asleep, the Sticky can't hear the helper on USB
  // AI Usage stays live (10f warns on battery in Wi-Fi mode); in cable mode on battery nothing can update, so it sleeps.
  if ((g_screen == SCR_USAGE && (g_plugged || us_wifi())) || g_screen == SCR_USWARN) return false;
  // Idle since the last touch or button, or the last phone page request, whichever is later: Get started is done on
  // the phone, and 00c fell asleep the moment Done turned the hotspot off.
  const uint32_t last = int32_t(g_webSeen - g_lastInput) > 0 ? g_webSeen : g_lastInput;
  return millis() - last >= g_sleepMin * 60000UL;
}

// Editors (02e, 02c, 02h, 02j) sleep on their own screen: light sleep keeps the edit, the top button comes back to it,
// and only their status bar changes (moon). A book page (07d) sleeps on the page too, with the moon in its status bar.
inline bool editor_screen() {
  return g_screen == SCR_TASK || g_screen == SCR_DATE || g_screen == SCR_TIME || g_screen == SCR_DISCARD || g_screen == SCR_BOOK || g_screen == SCR_FOCUSSET;
}
// The to-do lists, a Focus and Workday sleep on their own screen too (a Focus without its buttons, which don't work asleep); what
// changes by itself is redrawn, a partial refresh (only Home's clock gets a full one on the hour). Asleep, Day's now
// pointer stays put, so the to-do lists change only at midnight.
inline void live_sleep_draw() {
  if (!live_changed()) return;
  draw_screen();
  ui_partial(0, 0, display.width(), display.height(), INT_MAX);
}

inline void touch_power(bool on) {
  g_touchOff = !on;
  for (uint32_t t0 = millis(); g_touchParked == on && millis() - t0 < 1000;) delay(10);
  xQueueReset(g_touchQ);
}

inline void wifi_off() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  g_ns = NS_IDLE;
  g_wasOn = false;
}

inline bool top_pressed() { return digitalRead(PIN_BTN_TOP) != g_btn[0].idle; }

// Wi-Fi on long enough for weather and one NTP reply (the sleep clock drifts), then off again.
inline void sleep_sync() {
  if (!g_wifiOn || !g_wifi.count) return;
  const uint32_t t0 = millis(), wxAt = g_wx.at;
  WiFi.mode(WIFI_STA);
  g_retryAt = 0;
  g_wx_next = 0;
  bool asked = false, synced = false;
  // Done with the weather: its Date header has set the time when NTP is blocked; NTP gets 3 s more if it is slow.
  uint32_t wxDone = 0;
  while (millis() - t0 < SYNC_TIMEOUT_MS && !(wxDone && (synced || millis() - wxDone > 3000)) && !top_pressed()) {
    if (!wxDone && g_wx.at != wxAt) wxDone = millis();
    esp_task_wdt_reset();
    net_loop();
    if (!asked && WiFi.status() == WL_CONNECTED && g_utc_off != LONG_MIN) {
      sntp_get_sync_status();  // clear an old "completed"
      configTime(g_utc_off, 0, "pool.ntp.org", "time.google.com");  // restarts SNTP: asks now
      asked = true;
    }
    if (asked && !synced) synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
    delay(50);
  }
  Serial.printf("[sleep] sync %s, weather %s, ntp %s, %lu ms\n", WiFi.status() == WL_CONNECTED ? "online" : "offline",
                g_wx.at != wxAt ? "ok" : "--", synced ? "ok" : "--", millis() - t0);
  net_store_time();
  wifi_off();
}

inline uint64_t us_to_next_minute() {
  timeval tv;
  gettimeofday(&tv, nullptr);
  return (60 - tv.tv_sec % 60) * 1000000ULL - tv.tv_usec + 100000;  // just after the minute turns
}

// ---------- shutdown (01e Turned off / 01f Battery empty), like Seeed's: hold UP + DOWN, or battery empty ----------
constexpr uint32_t OFF_HOLD_MS = 3000;
constexpr int BATTERY_EMPTY_PCT = 3;  // calibration knob: gauge % at which it turns itself off (on battery only)

constexpr uint32_t ON_HOLD_MS = 2000;  // calibration knob: top-button hold (from boot) that turns it on
constexpr int OFF_LOW_PINS[] = {PIN_CHG_EN, PIN_TP_EN, PIN_TP_INT, PIN_TP_RST, PIN_TP_SDA, PIN_TP_SCL};

// Off, no screen change. On battery the power goes here. On USB it can't, so deep sleep instead: touch pins and
// CHG_EN (low = keeps charging) held low, woken by the top button, then power_on_check() wants the 2 s hold.
[[noreturn]] inline void power_cut() {
  Serial.flush();
  pinMode(PIN_POWER_HOLD, OUTPUT);
  digitalWrite(PIN_POWER_HOLD, LOW);
  delay(1000);
  Serial.println("[power] on USB: deep sleep until the top button");
  Serial.flush();
  for (const int p : OFF_LOW_PINS) { pinMode(p, OUTPUT); digitalWrite(p, LOW); gpio_hold_en(gpio_num_t(p)); }
  gpio_deep_sleep_hold_en();
  const gpio_num_t top = gpio_num_t(PIN_BTN_TOP);
  rtc_gpio_pullup_en(top);
  rtc_gpio_pulldown_dis(top);
  esp_sleep_enable_ext0_wakeup(top, 0);
  esp_deep_sleep_start();
}

// ---------- Deep sleep on the Poster (11): its art stays on the e-paper and nothing runs. A short top press wakes it
// (a restart, back to the Poster); every DEEP_CHECK_US it wakes unseen to check the battery. ----------
constexpr uint64_t DEEP_CHECK_US = 6ULL * 3600 * 1000000;  // calibration knob: battery check while in deep sleep
static RTC_DATA_ATTR bool s_deepPoster = false;  // set going down; deep sleep keeps it, any other start clears it
static RTC_DATA_ATTR int s_deepMah = 0;          // for the "[sleep] last" line after the restart
static RTC_DATA_ATTR time_t s_deepAt = 0;
static RTC_DATA_ATTR bool s_deepUsb = false;
static RTC_DATA_ATTR uint8_t s_deepRot = 1;      // the Poster's turn going down: same on waking = no refresh
enum DeepWake : uint8_t { DW_NONE, DW_BUTTON, DW_CHECK };
inline DeepWake g_deepWake = DW_NONE;  // power_on_check()

[[noreturn]] inline void poster_deep_sleep() {
  Serial.println("[sleep] deep sleep on the Poster until the top button");
  Serial.flush();
  touch_power(false);
  s_deepPoster = true;
  for (const int p : OFF_LOW_PINS) { pinMode(p, OUTPUT); digitalWrite(p, LOW); gpio_hold_en(gpio_num_t(p)); }
  gpio_hold_en(gpio_num_t(PIN_POWER_HOLD));  // stays high: low cuts the power on battery
  gpio_deep_sleep_hold_en();
  const gpio_num_t top = gpio_num_t(PIN_BTN_TOP);
  rtc_gpio_pullup_en(top);
  rtc_gpio_pulldown_dis(top);
  esp_sleep_enable_ext0_wakeup(top, 0);
  esp_sleep_enable_timer_wakeup(DEEP_CHECK_US);
  esp_deep_sleep_start();
}
inline String sleep_report(float h, bool usb, int mah0, int mah1) {
  return usb ? String("[sleep] last: ") + String(h, 2) + " h on USB, no battery figure"
             : String("[sleep] last: ") + String(h, 2) + " h, " + (mah0 - mah1) + " mAh, " + String(h > 0 ? (mah0 - mah1) / h : 0, 1) + " mA avg";
}

// First thing in setup(). Started by the button (on battery, or woken from USB off): only a 2 s top hold
// turns it on; a tap, a touch or another button goes straight back off. USB plug-in, reset, flashing: on.
inline void power_on_check() {
  for (const int p : OFF_LOW_PINS) gpio_hold_dis(gpio_num_t(p));
  pinMode(PIN_POWER_HOLD, OUTPUT);
  digitalWrite(PIN_POWER_HOLD, HIGH);
  gpio_hold_dis(gpio_num_t(PIN_POWER_HOLD));  // held high through a Poster deep sleep
  rtc_gpio_deinit(gpio_num_t(PIN_BTN_TOP));
  pinMode(PIN_BTN_TOP, INPUT_PULLUP);
  pinMode(PIN_USB_PRESENT, INPUT);
  const esp_sleep_wakeup_cause_t why = esp_sleep_get_wakeup_cause();
  g_deepWake = !s_deepPoster ? DW_NONE : why == ESP_SLEEP_WAKEUP_EXT0 ? DW_BUTTON : why == ESP_SLEEP_WAKEUP_TIMER ? DW_CHECK : DW_NONE;
  s_deepPoster = false;
  if (g_deepWake == DW_BUTTON) { while (!digitalRead(PIN_BTN_TOP) && millis() < 3000) delay(10); return; }  // a short press wakes the Poster
  if (g_deepWake == DW_CHECK) return;
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0 &&
      !(esp_reset_reason() == ESP_RST_POWERON && !digitalRead(PIN_USB_PRESENT))) return;
  while (millis() < ON_HOLD_MS) { if (digitalRead(PIN_BTN_TOP)) power_cut(); delay(10); }
  g_vol = cfg_get("vol", "2").toInt();  // setup() has not loaded it yet
  hw_tune(TUNE_ON);
  while (!digitalRead(PIN_BTN_TOP) && millis() < ON_HOLD_MS + 3000) delay(10);  // this hold only turns it on
}

// The message stays on the e-paper after the power is cut.
[[noreturn]] inline void power_off(bool empty) {
  Serial.printf("[power] off: %s\n", empty ? "battery empty" : "UP+DOWN held");
  hw_tune(TUNE_OFF);
  display.fillScreen(PAPER);
  ui_icon(empty ? ICON_BAT_EMPTY96 : ICON_POWER96, 192, 232);
  ui_text(F_X40, empty ? TR("Battery empty", "Hết pin") : TR("Turned off", "Đã tắt"), W / 2, 360, 52, AL_CENTER);
  ui_text(F_R30, empty ? TR("Charge the Sticky", "Sạc Sticky") : TR("Hold the top button", "Giữ nút trên"), W / 2, 428, 40, AL_CENTER);
  ui_text(F_R30, empty ? TR("to turn it on.", "để bật lại.") : TR("to turn on.", "để bật."), W / 2, 468, 40, AL_CENTER);
  ui_full();
  touch_power(false);
  wifi_off();
  power_cut();
}

// Call about once a minute: two low readings in a row, on battery.
inline bool battery_empty() {
  static int low = 0;
  Battery b;
  if (!hw_battery_read(b) || b.usb || b.percent > BATTERY_EMPTY_PCT) { low = 0; return false; }
  Serial.printf("[power] battery low %d%% %d mV (%d)\n", b.percent, b.mV, low + 1);
  return ++low >= 2;
}

// Asleep or awake on Home: already on Home only the status bar changes (moon, crossed Wi-Fi), so a partial
// refresh of it; from any other screen Home is a screen change (show(): full refresh).
inline void sleep_bar() {  // moon on or off: a partial refresh of the status bar only
  ui_status_bar(ui_battery_pct());
  ui_partial(0, 0, display.width(), 40, g_asleep ? INT_MAX : FULL_EVERY);  // asleep: the hourly full refresh clears ghosts
}
inline void sleep_home() {
  if (g_screen != SCR_HOME || g_redraw) { show(SCR_HOME); return; }
  g_shown.battery = ui_battery_pct();
  g_shown.wifi = ui_online();
  g_shown.plugged = g_plugged;
  sleep_bar();
}

inline void power_sleep() {
  Battery b0;
  hw_battery_read(b0);
  const uint32_t t0 = millis();
  Serial.printf("[sleep] in after %d min idle\n", g_sleepMin);
  if (g_screen == SCR_POSTER && !fr_on(g_run)) {  // deep sleep (a running Focus needs its light sleep to buzz)
    wifi_off();
    s_deepMah = b0.mAh; s_deepUsb = b0.usb; s_deepAt = time(nullptr); s_deepRot = display.getRotation();
    poster_deep_sleep();
  }
  const bool live = live_screen();
  const bool stay = editor_screen() || gs_screen(g_screen) || live || g_screen == SCR_POSTER;  // the Poster stays up  // Get started: no Home behind it yet
  g_asleep = true;
  wifi_off();  // first, so the sleep screen already shows the crossed Wi-Fi
  if (!stay) sleep_home();  // 01b / 01d
  else if (g_screen == SCR_BOOK) { g_menu = false; show(SCR_BOOK); }  // the page stays, with the moon
  else if (gs_screen(g_screen)) show(g_screen);  // the moon; 00c also says how to wake it
  else if (live) { show(g_screen); live_changed(); }  // moon in; a Focus hides its buttons; asleep's face is the one shown
  else if (editor_screen()) sleep_bar();
  touch_power(false);
  setCpuFrequencyMhz(80);
  // Keep these pins as they are while asleep (power hold above all: low = the Sticky turns off on battery).
  for (const int p : {PIN_POWER_HOLD, PIN_CHG_EN, PIN_TP_EN, PIN_BTN_TOP}) gpio_sleep_sel_dis(gpio_num_t(p));
  gpio_wakeup_enable(gpio_num_t(PIN_BTN_TOP), g_btn[0].idle ? GPIO_INTR_LOW_LEVEL : GPIO_INTR_HIGH_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  uint32_t syncAt = g_wx.at && millis() - g_wx.at < SYNC_EVERY_MS ? g_wx.at + SYNC_EVERY_MS : millis();
  while (!top_pressed()) {
    if ((!stay || live) && int32_t(millis() - syncAt) >= 0) { sleep_sync(); syncAt = millis() + SYNC_EVERY_MS; }
    if (fr_on(g_run) && focus_tick() && g_run.phase == FP_RING) break;  // a countdown ran out: wake up and buzz
    if (!stay) home_tick();  // clock each minute; weather, battery and indoor when they changed; an editor only checks the battery
    else if (live) live_sleep_draw();
    if (top_pressed()) break;
    if (battery_empty()) power_off(true);
    Serial.printf("[sleep] tick %s\n", g_shown.clock.c_str());
    Serial.flush();
    uint64_t us = us_to_next_minute();
    if (const long end = fr_end(g_run)) us = min<uint64_t>(us, uint64_t(max(0L, end - epoch_now())) * 1000000ULL + 300000);  // the end of a round, to the second
    esp_sleep_enable_timer_wakeup(us);
    esp_task_wdt_reset();
    esp_light_sleep_start();
    esp_task_wdt_reset();  // loop watchdog (diag.h): asleep for hours inside one loop pass
    hw_rtc_to_clock();
  }
  gpio_wakeup_disable(gpio_num_t(PIN_BTN_TOP));
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  setCpuFrequencyMhz(240);
  for (const uint32_t t = millis(); top_pressed() && millis() - t < 3000;) delay(10);  // this press only wakes
  g_btn[0].down = false;
  Battery b1;
  hw_battery_read(b1);
  g_sleepReport = sleep_report((millis() - t0) / 3600000.0f, b0.usb || b1.usb, b0.mAh, b1.mAh);
  Serial.println(g_sleepReport);
  WiFi.mode(WIFI_STA);
  g_retryAt = 0;  // background join right away
  touch_power(true);
  g_asleep = false;
  g_lastInput = millis();
  if (g_ringAt) show(SCR_FRING);
  else if (!stay) sleep_home();
  else if (g_screen == SCR_BOOK || gs_screen(g_screen) || live) show(g_screen);  // moon gone, buttons back
  else if (editor_screen()) sleep_bar();
}

inline void deep_check() {  // setup(), after hw_begin(): a battery check goes back down unless the battery is empty
  if (g_deepWake != DW_CHECK) return;
  Battery b;
  if (!hw_battery_read(b) || b.usb || b.percent > BATTERY_EMPTY_PCT) poster_deep_sleep();
}
inline bool deep_woken() {  // setup()'s first screen: true = it was the Poster (or the empty battery's off screen)
  if (g_deepWake == DW_CHECK) power_off(true);
  if (g_deepWake != DW_BUTTON) return false;
  Battery b1;
  hw_battery_read(b1);
  g_sleepReport = sleep_report((time(nullptr) - s_deepAt) / 3600.0f, s_deepUsb || b1.usb, s_deepMah, b1.mAh);
  Serial.println(g_sleepReport);
  g_tdRot = s_deepRot;
  open_poster(imu_rotation(g_tdRot) != s_deepRot);  // the art is still on the e-paper: drawn, not refreshed, unless it was turned
  return true;
}

inline void power_loop() {
  static uint32_t both = 0, batAt = 0;  // UP + DOWN held since (0 = not held); last battery check
  const bool held = digitalRead(PIN_BTN_UP) != g_btn[1].idle && digitalRead(PIN_BTN_DOWN) != g_btn[2].idle;
  if (!held) both = 0;
  else if (!both) both = millis() | 1;
  else if (millis() - both >= OFF_HOLD_MS) power_off(false);
  if (millis() - batAt >= 60000 && g_ota != OTA_INSTALLING) { batAt = millis(); if (battery_empty()) power_off(true); }
  if (g_webOn && millis() - g_webSeen >= WEB_IDLE_MS && millis() - g_lastInput >= WEB_IDLE_MS) {  // phone gone: web setup off (either mode)
    Serial.println("[net] no phone for 5 min");
    net_web(false);
    if (g_screen == SCR_WEBSETUP) g_redraw = true;
    else if (g_screen == SCR_GSSCAN) show(SCR_GSWELCOME);  // its QR is gone: Get started turns the hotspot on again
  }
  if (may_sleep()) power_sleep();
}
