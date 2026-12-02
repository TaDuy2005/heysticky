# HeySticky

Personal assistant firmware for the **Seeed reTerminal Sticky** (ESP32-S3, 3.97" e-paper, portrait).
The e-paper screen is a dashboard you read at a glance; you add things by voice or from your phone.
Works in **English and Tiếng Việt (Vietnamese)**: every screen, the phone page and voice input, including sentences that mix both.

> [!WARNING]
> **Installed HeySticky before v1.3.1? Update once over USB.** Earlier versions use a flash layout that can't take a Wi-Fi update as big as v1.3.1, so Software Update can't install it. Install the latest version once with esptool ([Install](#install)) or from Sticky Playground; after that, updates come over Wi-Fi again. Settings stay; to-dos, notes and books are on the card.

<p align="center">
  <img src="assets/preview.jpg" alt="HeySticky Home on a reTerminal Sticky: greeting, 6:57 PM clock, weather, indoor climate and 3 tasks today" width="320">
</p>

## Features

Screens below are from the Figma design; the photo above is the real device.

<table>
<tr>
<td width="220"><img src="assets/screens/todo.png" alt="To-do list" width="200"></td>
<td><b>To-do.</b> Tap to tick, long-tap to open. Each task can have a deadline (date and/or time) and keeps the date and time it was created. Pages loop as you swipe.</td>
</tr>
<tr>
<td><img src="assets/screens/todo-deadline.png" alt="Task with deadline" width="200"></td>
<td><b>Task details.</b> Deadline drop-down with date and 12-hour time, Created stamp, Delete and Done.</td>
</tr>
<tr>
<td><img src="assets/screens/note.png" alt="Note view" width="200"></td>
<td><b>Notes.</b> Read (scrolls) and delete on the Sticky; create and edit by voice or on the phone.</td>
</tr>
<tr>
<td><img src="assets/screens/reader.png" alt="Reader library" width="200"><br><br>
<img src="assets/screens/reader-page.png" alt="Book page with a picture" width="200"></td>
<td><b>Reader.</b> EPUB (with pictures), TXT and Markdown books is saved on the card. The library puts the book you were reading first, with how far you got; a book opens where you left it, also after sleep or
a restart. Tap the right or left side or UP / DOWN to turn the page, the middle for Contents, Font, Text size S / M and the Library. The font is Noto Sans, built in, or a CrossPoint <code>.cpfont</code> font added on the
phone page. Laid out by the engine of <a href="https://github.com/crosspoint-reader/crosspoint-reader">CrossPoint
Reader</a> (hyphenation, pictures), built into the HeySticky firmware.</td>
</tr>
<tr>
<td><img src="assets/screens/listening.png" alt="Listening" width="200"></td>
<td><b>AI voice.</b> Hold the top button and talk (up to 60 s). Speech-to-text, then an AI turns it into to-dos
with deadlines ("tomorrow at 9") or a note written your way. English and Vietnamese, also mixed. Needs your own
API key (see <a href="#ai-setup">AI setup</a>).</td>
</tr>
<tr>
<td><img src="assets/screens/ai-done.png" alt="Added" width="200"></td>
<td><b>Done.</b> The Sticky shows what it saved, with Try again if it got it wrong.</td>
</tr>
<tr>
<td><img src="assets/screens/bambu.png" alt="Bambu Lab Monitor printing" width="200"></td>
<td><b>Bambu Lab Monitor.</b> Apps → Bambu Lab shows a print at a glance: state, progress, layer, time left and
finish time, nozzle, bed and chamber temperatures with the air mode, and the AMS trays with how much filament is
left. The plate picture comes from Bambu cloud and is dithered for e-ink; when nothing is printing, the last
print's picture stays. Sign in to a global Bambu account and pick the printer on the phone page; the Sticky keeps a
token, not the password. Live status comes over Bambu's cloud MQTT, only while this screen is open. Stand the Sticky
on its long edge for a horizontal layout, or turn on Lock rotate to keep it portrait. The screen doesn't sleep, so on
battery it asks you to plug in first.</td>
</tr>
<tr>
<td><img src="assets/screens/ai-usage.png" alt="AI Usage: Claude limits as rings" width="200"></td>
<td><b>AI Usage.</b> Apps → AI Usage shows your Claude and Codex plan limits as rings, a page each: how much of
the 5-hour and weekly window is used (or Codex's 30-day window on a free plan), when each resets, and how old the
reading is. A small helper on your Mac reads them from Claude Code and Codex and sends them over the USB cable
(Wi-Fi is an option in Web setup; see <a href="#ai-usage-setup">AI Usage setup</a>). It refreshes every minute while
the screen is open and turns horizontal
like Bambu Lab. The screen doesn't sleep, so on battery it warns you first.</td>
</tr>
<tr>
<td><img src="assets/screens/sleep.png" alt="Asleep" width="200"></td>
<td><b>Sleep.</b> After 1–10 min idle the Sticky sleeps on Home with a moon; the clock still updates every
minute and the weather every 60 min. UP + DOWN shuts it down; it turns itself off when the battery is empty.</td>
</tr>
<tr>
<td><img src="assets/screens/settings.png" alt="Settings" width="200"></td>
<td><b>Settings.</b> Lock rotate, Sound (volume Low / Medium / High), Language &amp; Font, Software Update, Configuration (city,
timezone, °C / °F), Auto-sleep, Web setup, Report a bug, About (SN, MAC, version, SD card and its files).</td>
</tr>
<tr>
<td><img src="assets/screens/home-vi.png" alt="Home in Vietnamese" width="200"></td>
<td><b>English and Tiếng Việt.</b> Every screen and the phone page in both languages. Home shows the clock
(built-in RTC, keeps time with Wi-Fi off, 12-hour AM / PM), weather from Open-Meteo (no API key), indoor
temperature and humidity, and today's to-do count. User fonts can be added from the phone.</td>
</tr>
<tr>
<td><img src="assets/screens/update.png" alt="Software Update" width="200"></td>
<td><b>Software Update.</b> Checks this repository's GitHub Releases and installs over Wi-Fi, with rollback if the
new version fails to start. Notes, to-dos and settings stay.</td>
</tr>
<tr>
<td><img src="assets/screens/web-setup.png" alt="Web setup on the Sticky: Hotspot and Home Wi-Fi buttons, QR code, hotspot name and password, 192.168.4.1" width="200"><br><br>
<img src="assets/screens/web-setup-home-wifi.png" alt="Web setup on the Sticky with Home Wi-Fi picked: QR code and 192.168.1.42 on the home network" width="200"></td>
<td><b>Web setup.</b> Turn it on in Settings (it opens by itself on first start, with no Wi-Fi saved). Two buttons
at the top pick how your phone connects: <b>Hotspot</b> or <b>Home Wi-Fi</b>. Web setup turns itself off after
5 min without the phone.
<br><br>
<b>Hotspot.</b> The Sticky starts its own hotspot, <code>HeySticky-Setup</code>, with a new random password each time (the one in the picture
is an example). Scan the QR code to join, then open <code>192.168.4.1</code>, or let the page open by itself.
<br><br>
<b>Home Wi-Fi.</b> Once the Sticky is on your Wi-Fi, pick <b>Home Wi-Fi</b> instead of Hotspot: after a
warning (anyone on that Wi-Fi can open the page, and it is not encrypted) it shows a QR code and its address on
your network, for example <code>192.168.1.42</code>. Your phone stays on your Wi-Fi.</td>
</tr>
<tr>
<td><img src="assets/screens/phone-setup.png" alt="Phone setup page" width="200"></td>
<td><b>Phone setup page.</b> Name, city, Wi-Fi (up to 5 networks, joined automatically, or a switch to stay
offline), fonts, AI keys, the To-do, Notes and Reader pages, and Report a bug (greyed out on the hotspot, since it needs
internet).</td>
</tr>
<tr>
<td><img src="assets/screens/phone-todo.png" alt="Phone To-do page" width="200"><br><br>
<img src="assets/screens/phone-notes.png" alt="Phone Notes page" width="200"></td>
<td><b>Phone To-do and Notes pages.</b> On the Sticky's hotspot or your home Wi-Fi: add, edit, tick and delete; the Sticky
redraws at once.</td>
</tr>
<tr>
<td><img src="assets/screens/phone-books.png" alt="Phone Books page" width="200"><br><br>
<img src="assets/screens/phone-fonts.png" alt="Phone Fonts page" width="200"></td>
<td><b>Phone Reader page.</b> Two pages. <b>Books:</b> upload EPUB, MD or TXT books to the card (several at once,
with progress) and delete them, or copy them into <code>/books/</code> with the card in a computer. <b>Fonts:</b>
upload <code>.cpfont</code> fonts, built from a TTF or OTF or picked ready-made at
<a href="https://crosspointreader.com/fonts">crosspointreader.com/fonts</a> and named like
<code>Literata_12.cpfont</code> (sizes 12 and 14); tap one to read with it, or delete it.</td>
</tr>
<tr>
<td><img src="assets/screens/report-bug.png" alt="Report a bug" width="200"></td>
<td><b>Report a bug.</b> In Settings, hold the top button and tell the AI what went wrong, or tap GitHub or Email
and scan the QR code with your phone. GitHub opens a new issue and Email opens your mail app to
<code>heystickyreport@gmail.com</code>, both already filled in with the report and its ticket number.</td>
</tr>
</table>

## Controls

| Action | How |
|---|---|
| Home | Press the top button, or swipe up from the bottom edge |
| Back | DOWN, or swipe left-to-right |
| Next / previous page (To-do, Notes) | Swipe up / down (pages loop) |
| Apps page 2 (Home) | On Apps, swipe right-to-left or press UP |
| Claude / Codex page (AI Usage) | Swipe right-to-left or up / down, or DOWN / UP |
| Scroll a note or SD Files | Swipe, or DOWN = later / UP = earlier |
| Turn a book page (Reader) | Tap the right / left third, swipe up / down, or DOWN / UP |
| Reader menu (Contents, Font, Text size, Library) | Tap the middle of the page |
| Tick a to-do | Tap it |
| Open a to-do | Long-tap it |
| Talk to AI | Hold the top button while you speak (up to 60 s), then let go |
| Wake from sleep | Press the top button |
| Turn off | Hold UP + DOWN together for 3 s |
| Turn on | Hold the top button for 2 s (a short tap does nothing) |

## First setup

1. Insert a microSD card (FAT32) and flash the firmware (below).
2. With no saved Wi-Fi the Sticky opens **Web setup** by itself: scan the QR code with your phone
   (or join `HeySticky-Setup` with the password shown), then open `192.168.4.1`.
3. Set **Profile** (name, city) and **Wi-Fi**. Turn Web setup off on the Sticky when done.

## AI setup

The Sticky does no speech recognition itself: your recording goes to a speech-to-text service and the text to a chat AI. Any OpenAI-compatible service works. The default is one [OpenRouter](https://openrouter.ai) key for both.

1. Sign in at [openrouter.ai](https://openrouter.ai), then create a key under **Keys**.
2. On the Sticky turn on **Web setup** and open `192.168.4.1` on your phone (First setup).
3. **Integrations › AI › Speech-to-text › + Add model provider.** The Base URL and model are filled in (`https://openrouter.ai/api/v1`, `mistralai/voxtral-small-transcribe-3-0`); paste your key and tap **Save**. The Sticky sends a short test (half a second of silence) and saves the provider only if it answers.
4. **AI for notes & to-dos › + Add model provider.** Leave Base URL and API key empty to use the same OpenRouter key; leave Model empty for `deepseek/deepseek-v4.1-flash-1017`. Under **Advanced ›**, **Mode** (Balanced, Fastest or Cheapest) tells OpenRouter how to pick the host; turn on **Provider** to name hosts yourself instead.
   Tap **Save** (tested with a one-word chat).
5. Optional, on the same page: **Note instructions** (how notes should be written: an outline, a template or rules; typed or uploaded as .txt, up to 2,000 characters) or **Plain text** (save your exact words).

**Cost:** about $0.80–0.95 a month at 20 memos a day of 15 s each (Voxtral Small ≈ $0.60, DeepSeek V4.1 Flash ≈ $0.18–0.36), plus OpenRouter's fee when you buy credit (5.5 %, at least $0.80). Prices checked 2026-11-19.

**Privacy:** each recording is sent over HTTPS to the speech-to-text service you set; with OpenRouter it is passed on to the model's provider, and the Sticky asks OpenRouter for zero-data-retention providers only. For AI for notes & to-dos you can turn this off under **Advanced › Zero Data Retention (ZDR)**: on Save, a model with no such provider asks whether to turn ZDR off, and with it off the provider may keep your transcripts and note instructions. Speech-to-text always uses ZDR. The transcript, your note instructions, the date, time and language go to the chat
service. Nothing else leaves the Sticky. Keys stay in the Sticky's flash: the phone page only ever shows their first few characters, and they are never in the source or the `.bin`.

## AI Usage setup

AI Usage needs **HeySticky Helper** on a Mac (macOS only for now) that has Claude Code and/or Codex signed in. The
helper is one Python file (macOS's own Python 3, nothing else to install) that starts at login.

1. Sign in on the Mac if you haven't: run `claude` and type `/login`; for Codex run `codex login`.
2. On the Sticky open **Apps › AI Usage** and plug it into the Mac with a USB-C **data** cable (charge-only
   cables don't work; the helper says so).
3. Paste into Terminal (also on the phone page: **Integrations › AI Usage**, with a Copy button; open Web setup on
   **Home Wi-Fi** so the Mac can open it):

   ```bash
   curl -fsSL https://github.com/TaDuy2005/heysticky/releases/latest/download/install-helper.sh | sh
   ```

4. Tap **Pair** when the Sticky asks "Pair with this Mac?". The rings appear within a minute.

Readings come over the **USB cable** by default: keep the Sticky plugged into the Mac. To read over **Wi-Fi**
instead (the Sticky away from the Mac, on the same network), turn on **Read over Wi-Fi** on the phone page
(Integrations › AI Usage); macOS may then ask whether `python3` may accept incoming connections: allow it. One link
at a time: with Read over Wi-Fi on, the cable isn't used, and the other way round. Office and guest networks that
keep devices apart don't work in Wi-Fi mode; use the cable there.

Remove it with the same command ending in `| sh -s uninstall`; unpair from the phone page (the bin) to keep the
helper but forget the Sticky.

**How it stays private:** pairing runs over the cable only: the helper sends the Sticky a random 256-bit key and
the fingerprint of its own TLS certificate, and nothing about pairing crosses the Wi-Fi. Over the cable, each
reading is signed with that key (HMAC-SHA256), so the Sticky shows only readings from its own Mac and the key never
crosses again; nothing goes on the network. In Wi-Fi mode the Sticky connects to the Mac over TLS, checks that
certificate before it sends anything, then sends the key; the helper answers nothing without it. Nothing is announced on the network: the Sticky finds the Mac by its own
`.local` name. Only percentages, reset times, plan names and the Mac's name leave the Mac, never a sign-in token.
The helper reads the limits the way [vorssaint-utils](https://github.com/vorssaint/vorssaint-utils) and
[Agent Jam](https://github.com/alxv2016/agent-jam-sticky) do (Claude Code's `get_usage`, `claude -p /usage`,
Codex's app-server); the code is HeySticky's own.

**When it can't update:** with the Mac asleep or off, the Sticky keeps the last reading and its "Updated … ago"
grows; with no reading since it started it shows "Plug into your Mac" (cable) or "Computer not found" (Wi-Fi). On battery the Sticky sleeps as usual and
catches up when you open AI Usage again. The helper logs to `~/.heysticky/helper.log`;
`python3 ~/.heysticky/heysticky_helper.py check` prints what it reads.

## microSD layout

Plain text, readable on any computer:

```
microSD
├── todo.md                    every to-do, one per line: - [ ] Call the dentist @due(2026-11-17 09:00)
├── notes/
│   └── 012.md                 one note per file: "# Title", then the body
├── fonts/
│   ├── <Name>/
│   │   └── R20.vlw … I25.vlw  user font, one file per size/style, added from the phone page (Font book)
│   └── <Family>/
│       └── <Family>_12.cpfont Reader font (CrossPoint .cpfont, sizes 12 and 14), added on the phone page (Reader)
├── ai/
│   └── note-instructions.txt  how the AI writes notes, set on the phone page (Integrations › AI)
├── books/
│   └── Frankenstein.epub      Reader books: .epub, .txt, .md
└── .reader/                   Reader data: books.tsv (titles, your place in each book) and layout caches
```

On the Sticky, **Settings › About › SD card › Files** opens the same folders.

## Install

**Seeed Sticky Playground:** flash it in the browser from the [Firmware page](https://www.seeedstudio.com/sticky/playground/heysticky/).

**From a GitHub Release:** download the files from the latest [release](https://github.com/TaDuy2005/heysticky/releases)
and write them with [esptool](https://github.com/espressif/esptool):

```bash
esptool --chip esp32s3 --baud 460800 write-flash --flash-mode dio --flash-freq 80m --flash-size 32MB \
  0x0 bootloader.bin 0x8000 partition-table.bin 0xe000 boot_app0.bin 0x10000 heysticky.bin
```

Later versions install from **Settings › Software Update** over Wi-Fi; the notes, to-dos and settings stay.

**Installed before v1.3.1?** Install the latest version once this way (or from Sticky Playground). Earlier versions put the second update slot past 16 MB, where the Sticky can't check an image as big as the Reader's, so Software Update says the new version needs a USB install. Settings stay; to-dos, notes and books are on the card.

## Build from source

Needs [arduino-cli](https://arduino.github.io/arduino-cli/). The ESP32 core 3.3.12 and ArduinoJson are pinned in `heysticky/sketch.yaml`, with the image decoders the Reader uses (JPEGDEC, PNGdec, AnimatedGIF). The Reader's layout engine is in the repository, in `third_party/crosspoint/`. Seeed_GFX2 is not in the Arduino index, so clone it next to the sketch:

```bash
git clone https://github.com/Seeed-Studio/Seeed_GFX2 libs/Seeed_GFX2
git -C libs/Seeed_GFX2 checkout 002798b7b0adc7b3ada8cfd4db6d8a7ca11030f3
```

```bash
tools/build.sh                              # compile
tools/build.sh -u -p /dev/cu.usbmodemXXXX   # compile and upload
tools/release.sh v1.0.0                     # release files + manifest.json into release/v1.0.0/
```

Always build through `tools/build.sh`: it selects the 32 MB flash with the partition table in `heysticky/partitions.csv` (two 8 MB OTA slots, both below 16 MB), which an update can never change later. Host tests for the data formats:

```bash
for t in notes todo settings wifi reader; do c++ -std=c++17 -I heysticky tools/${t}_test.cpp -o /tmp/${t}_test && /tmp/${t}_test; done
```

The AI and report tests also need ArduinoJson (installed by the build profile):

```bash
for t in ai report bambu usage; do c++ -std=c++17 -I heysticky -I "$(ls -d ~/Library/Arduino15/internal/ArduinoJson_7.4.3_*/ArduinoJson/src)" tools/${t}_test.cpp -o /tmp/${t}_test && /tmp/${t}_test; done
```

Report a bug opens GitHub's New issue page or the phone's mail app (to `heystickyreport@gmail.com`), both filled in.

Fonts and icons are generated: `python3 tools/make_fonts.py` (JetBrains Mono TTFs in `fonts/`) and `python3 tools/make_icons.py` (PNGs in `tools/icons/`).

### Releasing an update

1. Raise `FW_VERSION` in `heysticky/settings.h`, commit and push.
2. `tools/release.sh vX.Y.Z`
3. Create GitHub Release `vX.Y.Z` with the files from `release/vX.Y.Z/` (not `heysticky.elf`). The Sticky downloads the asset named `heysticky-app.bin`; the AI Usage install command downloads `install-helper.sh` and `heysticky_helper.py`.

## Roadmap

The full list with details is in [ROADMAP.md](ROADMAP.md).

- [Poster](ROADMAP.md#poster)
- [Reader](ROADMAP.md#reader)
- [AI update](ROADMAP.md#ai-update)
- [Home widgets](ROADMAP.md#home-widgets)
- [Bambu Lab Monitor](ROADMAP.md#bambu-lab-monitor)
- [AI Usage](ROADMAP.md#ai-usage)
- [Home Assistant](ROADMAP.md#home-assistant)
- [Notion and calendar sync](ROADMAP.md#notion-and-calendar-sync)
- [Remote access](ROADMAP.md#remote-access)
- [iPhone app over Bluetooth](ROADMAP.md#iphone-app-over-bluetooth)
- [Considering features](ROADMAP.md#considering-features)

## Credits and licences

- HeySticky: MIT, see [LICENSE](LICENSE).
- [Seeed_GFX2](https://github.com/Seeed-Studio/Seeed_GFX2) display library (MIT), Seeed Studio.
- [ArduinoJson](https://arduinojson.org/) (MIT), Benoît Blanchon.
- Reader engine from [CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader) (MIT), with Expat and miniz (MIT), uzlib (zlib), Noto Sans (SIL OFL 1.1) and hyphenation patterns; notices in `third_party/crosspoint/licenses/`. JPEGDEC, PNGdec and AnimatedGIF (Apache-2.0), Larry Bank.
- [JetBrains Mono](https://www.jetbrains.com/lp/mono/) font (SIL Open Font License 1.1, `fonts/OFL.txt`).
- Weather and city search: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0 data).
- Pin map from Seeed's open-source sticky-2048 firmware.
- AI Usage app icon: "gauge" from [Tabler Icons](https://tabler.io/icons) (MIT).
