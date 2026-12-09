# HeySticky Roadmap

What comes after **v1.4.0**. Last updated 2026-12-03.

HeySticky turns the reTerminal Sticky into an e-ink **dashboard**: it shows your day at a glance and is not typed on, because the panel is too slow for a keyboard. Input comes by **voice** (hold the top button) and from the **phone**: the setup page today, a native iPhone app over Bluetooth later. Every screen is designed in Figma first, in English and Vietnamese, before it is built.

## Cooking list

| Feature | Status |
| --- | --- |
| [Poster](#poster) | Planned |
| [Reader](#reader) | Released in v1.3.1 |
| [AI (Updated)](#ai-update) | Next |
| [Home widgets](#home-widgets) | Planned |
| [Bambu Lab Monitor](#bambu-lab-monitor) | Released in v1.3.2 |
| [AI Usage](#ai-usage) | Released in v1.4.0 |
| [Home Assistant](#home-assistant) | Planned |
| [Notion and calendar sync](#notion-and-calendar-sync) | Planned |
| [Remote access](#remote-access) | Planned (experimental) |
| [iPhone app over Bluetooth](#iphone-app-over-bluetooth) | Planned |
| [Considering features](#considering-features) | Considering |

## Released

- **v1.0** — dashboard, To-do, Notes, phone setup page, updates over Wi-Fi.
- **v1.1** — AI voice: speak a to-do or a note.
- **v1.2** — phone To-do and Notes pages, RTC clock, 12-hour times.
- **v1.2.1** — Report a bug (GitHub or email), Web setup on home Wi-Fi.
- **v1.3.1** — Reader (EPUB, TXT and Markdown books, card fonts) and a new flash layout so big updates install over Wi-Fi (one USB install).
- **v1.3.2** — Bambu Lab Monitor (live print status, plate picture, horizontal view), Lock rotate, the ZDR switch
  for AI notes, a crash and memory log added to Report a bug, and a fix for the phone page freezing the Sticky.
- **v1.4.0** — AI Usage: Claude and Codex plan limits as rings, read by a helper on your Mac over the USB cable
  or Wi-Fi; Apps gets a second page.

---

## Poster

**Status:** Planned

**Why.** Some tasks matter more than a line in a list. A poster keeps one of them in front of you, big, with your
own picture, until you take it down.

**Tasks**

- [ ] **Display mode** switch on the task screen (02e) and the phone task form. One poster at a time: turning it
      on for another task turns the first off. Only turning it off or deleting the task removes the poster;
      ticking the task does not.
- [ ] **Poster page** as page 1 (1 Poster · 2 Home · 3 Apps), without looping. Status bar kept, no Done button.
      Home, the bottom-edge swipe, waking and sleeping still land on Home.
- [ ] **Phone poster editor:** upload a picture per task, drag and pinch it in the 480 × 800 frame, drag the text
      box (S / M / L / XL, white backing) with the due label under it, and a live black-and-white **Preview**. The
      browser dithers the picture; it is saved on the card next to the task.
- [ ] **Push** turns Display mode on and makes the Sticky jump to the poster at once (after a running recording).
- [ ] **Poster deep sleep:** asleep on the poster, the Sticky stays on it (with a moon) in deep sleep. A short top
      press wakes it to Home; an hourly timer wake (no Wi-Fi) updates the battery and checks for an empty battery.

## Reader

**Status:** Released in v1.3.1

**Why.** A 480 × 800 e-ink screen is good for reading, and the card has room for a whole library.

**What is built.** EPUB (with pictures), TXT and Markdown from `/books/` on the card. The library puts the book
you were reading first; each book opens where you left it, also after sleep or a restart. Tap or swipe to turn the
page; the middle opens the reader menu. Books are uploaded and deleted on the phone page (06s). The reader menu also sets
the text size and the font: Noto Sans built in, or CrossPoint `.cpfont` fonts uploaded on the phone page. Layout
comes from the engine of [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader), built into
the firmware. Two rounds of device tests are done and fixed.

**Tasks**

- [x] Bring in the latest release and merge the phone page changes (Report a bug and the Books row both changed
      it).
- [x] Device test, then release.
- [ ] Later: **PDF** (converted to text on the phone page with pdf.js) and books in sub-folders of `/books/`.

## AI update

**Status:** Next

**Why.** When the AI can't turn a recording into a to-do or a note ("Not sure" 05b, "I didn't catch that", or
speech-to-text, the AI or Wi-Fi down), what you said is lost today.

**Tasks**

- [ ] **Keep failed takes:** save each one on the card with its time, why it failed, and its transcript when there
      is one (a recording is 32 KB a second, 1.92 MB at most).
- [ ] **Retry at the end of the day,** by the Sticky itself with the same services: transcribe again only when there
      is no transcript (speech-to-text, AI or Wi-Fi failed); otherwise send only the saved text to the AI, so
      nothing is transcribed twice. Silence or noise is not retried.
- [ ] **Phone page list** (designed in Figma first): each failed take with its transcript, play it in the browser
      straight from the Sticky, Download and Delete. Over home Wi-Fi a 10 s take loads in under a second (estimate,
      not measured).
- [ ] Later, the same list in the [iPhone app](#iphone-app-over-bluetooth) over Bluetooth (slower: about 20–40 s for
      a 1-minute take).

**Open:** an optional nightly backup of failed takes to Cloudflare (R2 on the free plan), only if keeping them off
the Sticky turns out to matter.

## Home widgets

**Status:** Planned

**Why.** Home is the screen you see most. You should choose what is on it.

**Tasks**

- [ ] Choose and arrange the Home cards. Built together with the first integration widget, so the widget system is
      shaped by a real one rather than guessed.
- [ ] **Deadline reminders:** beep at a task's due time, waking from sleep for it.

**Widget ideas:** smart-home light, [Bambu Lab print progress](#bambu-lab-monitor), stocks.

## Bambu Lab Monitor

**Status:** Released in v1.3.2

**Why.** A print runs for hours; a glance at the Sticky should say how far it is, without opening Bambu Handy.

**Tasks**

- [x] **Sign in** to the Bambu account on the phone page (password plus the email code or 2FA) and pick the printer.
      The token expires, so the Sticky asks to sign in again when it does. Sign-in with two-step verification is
      untested.
- [x] **Live status** over Bambu's cloud MQTT (`us.mqtt.bambulab.com:8883`, TLS, topic `device/<serial>/report`):
      print name, state, progress, layer X / Y and time left. Works on any Wi-Fi with internet. Bambu's
      [third-party rules](https://wiki.bambulab.com/en/software/third-party-integration) leave status pushes open;
      only control, starting prints and remote video need authorization.
- [x] **Model picture:** the plate preview from the cloud task list (`cover` in
      `GET api.bambulab.com/v1/user-service/my/tasks`), fetched once per print and dithered for e-ink (PNGdec is
      already in the build).
- [x] **Horizontal layout** chosen by the IMU, and **Lock rotate** in Settings to keep the screen portrait.

## AI Usage

**Status:** Released in v1.4.0

**Why.** Claude and Codex plans run out by the 5-hour and weekly window. A glance at the Sticky should say how much
is left and when it resets, without typing `/usage`.

**Tasks**

- [x] **HeySticky Helper** on the Mac (`helper/`, Python standard library): reads Claude Code's limits
      (`get_usage` control request, then `claude -p /usage` and `~/.claude.json`) and Codex's
      (`codex app-server`, `account/rateLimits/read`), the methods of vorssaint-utils and Agent Jam. One-line
      installer from the GitHub Release; starts at login.
- [x] **Pairing over the USB cable only:** the helper finds the Sticky by its USB-serial chip (`1A86:55D3`), checks
      it is a HeySticky, and sends a 256-bit key plus its certificate fingerprint; the Sticky keeps them after a
      tap on Pair (10e). No code to type, nothing about pairing on the Wi-Fi.
- [x] **Readings over the USB cable (default):** the helper asks the Sticky every 5 s whether a reading is due and
      sends it signed with the pairing key (HMAC-SHA256). Works on any network, or none. Every minute while the
      screen is open; it never sleeps there (10f warns on battery).
- [x] **Readings over Wi-Fi (option, off by default; 06x / 06x1 "Read over Wi-Fi"):** with it on, the Sticky picks
      per reading: the cable while it is plugged in and the helper asks on it, Wi-Fi otherwise. TLS to the pinned
      certificate, the key sent only after that check, the Mac found by its `.local` name (mDNS
      query, no announcement) or the address the helper last gave over the cable. For networks that drop the Mac's
      ARP replies, the Sticky pins the Mac's Wi-Fi hardware address (from the helper) for each request.
- [x] **Screens** (Figma 10–10f, 10b1, EN and VI): rings for each window, Claude and Codex pages, horizontal layout,
      computer not found, not signed in, the pairing screens. Apps gets a second page (Home moves there).
- [x] **Phone page:** Integrations › AI Usage with the install command, and the paired Mac with unpair.
- [ ] Linux and Windows: the readers and the server are portable; finding the USB port (`ioreg`), the Mac's names
      (`scutil`), the serial port (Unix `termios`, not Windows) and start-at-login (launchd) are macOS-only today.

## Home Assistant

**Status:** Planned

**Why.** The Sticky sits on a desk or a wall, where a glance at the house is useful.

**Tasks**

- [ ] A dashboard of chosen Home Assistant entities, opened from the Home tile in Apps (now marked "later").
- [ ] Set up on the phone page; its row (06j) is already designed and hidden.
- [ ] Offer entities as Home widgets once [Home widgets](#home-widgets) exist.

## Notion and calendar sync

**Status:** Planned

**Why.** Many people keep their to-dos and notes in Notion and their day in a calendar; the Sticky should show the
same.

**Tasks**

- [ ] Daily two-way sync of to-dos and notes with Notion; its phone page row (06i) is already designed and hidden.
- [ ] **Google Calendar and Apple Calendar, read-only:** every event from both calendars on Home, from each
      calendar's private iCal address (Google's "Secret address in iCal format", Apple's public calendar link),
      pasted on the phone page. Fetched at midnight and with the hourly refresh while asleep, plus a Sync now
      button. The Sticky never writes to a calendar. Google's file holds every past event, so the Sticky reads it
      in pieces and keeps only the days it shows.
- [ ] Phone page rows for both calendars, designed in Figma first.

Failed voice recordings moved to the phone are now part of [AI update](#ai-update).

## Remote access

**Status:** Planned (experimental)

**Why.** Reach the phone page away from home, without opening ports on the router.

**Tasks**

- [ ] Tailscale on the ESP32-S3, possible only with community ESP-IDF libraries. Prove it builds, fits in flash
      and stays stable before any screen work.
- [ ] Set up on the phone page; its row (06k) is already designed and hidden.

**Open:** memory and battery cost of keeping the tunnel up.

## iPhone app over Bluetooth

**Status:** Planned

**Why.** Safari has no Web Bluetooth, and joining the Sticky's hotspot every time is slow. A native app talks to
the Sticky directly, next to Wi-Fi.

**Tasks**

- [ ] Native iPhone app talking to the Sticky over BLE 5: to-dos, notes and fonts, without the hotspot.
- [ ] Convert TTF / OTF in the app into the Sticky's 13 font slots (about 1.1 MB a font, roughly 20–40 s to send).
- [ ] Chrome on Android and desktop could reuse the phone page's font converter through Web Bluetooth.

**Cost:** a few hundred KB of flash for the BLE stack.

---

## Considering features

Ideas being weighed. None of them is promised.

- **Repeat tasks** (2026-11-20) and other to-do extras.
- **Downloadable integrations** (2026-12-01). Every Sticky comes with To-do, Notes, Settings and Reader (plus Home,
  AI voice and updates, which they rely on). Bambu Lab Monitor, Home Assistant and later integrations become apps you
  install or delete from a list, like an app store, so a Sticky only runs what its owner uses. The chip can't load
  separately built code, so an install downloads the whole firmware built with the chosen apps (3–4 MB, about a
  minute, then a restart), picked from one release file per combination. *Alternative:* script apps (a script
  engine of about 300 KB in the firmware, each app a few KB on the card, no restart), worth it only if other people
  write apps; heavy work like Bambu's MQTT over TLS and plate pictures stays in the firmware either way.
  *Open:* the release files double with each app (2 now, 4 with Home Assistant, 8 with a third); whether Delete also
  erases the app's data. Size is not urgent: the firmware is 4.3 MB of an 8 MB slot.
- **My reports** (2026-11-26), taken out of Report a bug for now. The Sticky (04u) and the phone page (06v) listed
  each report and followed its GitHub issue through GitHub's issue search: Waiting, Open, Fixed, Won't fix. A
  report not on GitHub within an hour (cancelled, never sent) dropped off; email reports can't be seen, so they
  weren't listed. *Open:* email reports could be followed if each daily summary issue names their `HS-XXXX` IDs.
  The working code is in commit `519b05c`; the Figma frames are kept as
  "Considering · 04u My reports".
- **Raise to wake** (2026-11-25), still in development. Picking the Sticky up and
  tilting it 30° wakes it, and pushes or knocks don't, but in a trouser pocket it kept waking: the IMU alone can't
  tell when someone is looking at the screen (there is no proximity or light sensor).
- **NFC module.** A 3D-printed case with an NFC reader that sticks to the back of the Sticky with magnets and sends
  each tag tap over Bluetooth (its own small BLE chip and battery). The magnets stay away from the NFC coil, with a
  ferrite sheet behind it. *Open:* what a tap does (tick a to-do, show a poster, log a check-in…).
- **Voice stand.** A 3D-printed, USB-powered stand with a speaker and microphone, like a smart speaker: it listens
  for a wake word, runs the AI and speaks the reply while the Sticky shows it, and charges the Sticky. Needs a
  mute switch and a listening light. Shares the BLE link with the iPhone app.
- **Gemini 3.5 Transcribe** (2026-11-30). Speech-to-text through Google's Gemini API instead of OpenAI:
  `gemini-3.5-transcribe` costs about $0.003/min in and $0.002/min out. Google AI Pro's $10 monthly Cloud credit
  covers it, and Google doesn't train on data sent with a paid key. Gemini has no `/audio/transcriptions`, so the
  Sticky sends the WAV as base64 in one request (`input_audio` in `/chat/completions`), converting it while
  sending so PSRAM holds no second copy. The sorting step works already: set the AI URL on the phone page to
  `https://generativelanguage.googleapis.com/v1beta/openai`.
- **OpenRouter credit in AI Usage** (2026-12-08). A page that shows what is left on OpenRouter. `GET /api/v1/credits`
  gives the account's `total_credits` and `total_usage` (balance = credits − usage) but needs a management key, which
  can also make and delete keys. `GET /api/v1/key` works with a normal key and gives that key's `limit`,
  `limit_remaining`, `limit_reset` and spend per day, week and month; `limit_remaining` is `null` when the key has no
  limit. No CLI to find on the Mac, so the user pastes a key. *Open:* read it in the Mac helper (key stays on the Mac)
  or on the Sticky over Wi-Fi (no Mac needed, key on the device); a dollar figure, or a ring when the key has a weekly
  or monthly limit.

## Imporve Battery Usage

- [ ] **Battery:** measure one night on battery with hourly weather and the RTC clock, then decide on **hourly deep sleep on Home** (clock updated hourly instead of every minute) for longer battery life.
