# Making Pixlpal apps

This guide takes you from nothing to an app running on your Pixlpal, then through everything an app can do. You need
to know a little C. You don't need to know WebAssembly or anything about Pixlpal's firmware.

1. [How an app works](#how-an-app-works)
2. [Setting up, once](#setting-up-once)
3. [Your first app](#your-first-app)
4. [Running it on your Pixlpal](#running-it-on-your-pixlpal)
5. [What Pixlpal calls in your app](#what-pixlpal-calls-in-your-app)
6. [What your app can call](#what-your-app-can-call)
7. [The phone page](#the-phone-page)
8. [The internet](#the-internet)
9. [Permissions: the microphone and the owner's files](#permissions-the-microphone-and-the-owners-files)
10. [What apps can and can't do](#what-apps-can-and-cant-do)
11. [Limits](#limits)
12. [Writing C without a C library](#writing-c-without-a-c-library), [or with one, and C++](#c-the-c-library-and-loop-style-apps)
13. [When something goes wrong](#when-something-goes-wrong)
14. [app.json](#appjson)

## How an app works

You write the app in C. A compiler, the **WASI SDK**, turns it into **WebAssembly**: a compact program format that
runs the same on any processor. `tools/build.py` packs it with its description (`app.json`) into a **package**, an
`.pxa` file. Pixlpal downloads that file, keeps it, and runs it in its WebAssembly runtime.

An app only ever talks to Pixlpal through the **Pixlpal App API**, the functions in [`sdk/pixlpal.h`](../sdk/pixlpal.h).
Pixlpal checks every call: drawing outside the screen is clipped, and an app that reaches outside its own memory is
stopped. So an app can't harm Pixlpal, and you can experiment freely.

There are two kinds of installed app:

- **Personal apps** are what you build. They aren't signed, so Pixlpal runs them only with **Developer Mode** on. You
  turn that on at the Pixlpal itself, by holding its knob.
- **Catalogue apps** were reviewed and signed by Meterbit ([CONTRIBUTING.md](../CONTRIBUTING.md)). Every Pixlpal
  installs them, from the phone app's Pixlpal Store.

## Setting up, once

You need:

- **A Pixlpal** whose firmware has **App Manager**: it's in the Pixlpal Store (the phone app's **Store** tab), under **Maker & Developer**.
- **The Pixlpal phone app**, connected to your Pixlpal.
- **Python 3.** macOS and Linux have it. On Windows, install it from python.org.
- **The WASI SDK, version 34.** Download it from
  [github.com/WebAssembly/wasi-sdk/releases](https://github.com/WebAssembly/wasi-sdk/releases/tag/wasi-sdk-34): the
  file for your computer, such as `wasi-sdk-34.0-arm64-macos.tar.gz` for an Apple Silicon Mac,
  `wasi-sdk-34.0-x86_64-linux.tar.gz` for Linux or `wasi-sdk-34.0-x86_64-windows.tar.gz` for Windows. Unpack it
  and rename the folder so it's at `~/.pixlpal-tools/wasi-sdk` (on Windows, `C:\Users\<you>\.pixlpal-tools\wasi-sdk`).
  Or put it anywhere and set the environment variable `WASI_SDK` to that folder.

  On a Mac, the first time you build, macOS may refuse to run the downloaded compiler. Run
  `xattr -dr com.apple.quarantine ~/.pixlpal-tools/wasi-sdk` once to allow it.
- **This repository:** `git clone https://github.com/Meterbit/pixlpal-apps.git`, or download it as a ZIP from
  GitHub.

Check it works, from the repository's folder:

```
python3 tools/build.py examples/hello
```

It should print `examples/hello/hello.pxa: 1400 bytes ... not signed (a personal app: Developer Mode)`.

## Your first app

Copy `examples/hello` to a new folder, for example `my-apps/clock`. It holds two files.

**`app.json`** describes the app:

```json
{
  "id": "io.github.yourname.clock",
  "name": "My Clock",
  "version": "1.0.0",
  "author": "Your Name",
  "api": "0.3",
  "about": "A big clock."
}
```

`id` must be unique to your app. A good choice is a domain you control, reversed: your GitHub user name works as
`io.github.yourname`. Installing a package with the same `id` again updates the app and keeps its saved data.

**The C file** is the app. Here is a complete one:

```c
#include "pixlpal.h"

static char inbox[PXL_INBOX_SIZE];
PXL_EXPORT("pxl_inbox") char* pxl_inbox(void){ return inbox; }

static int size = 1;

PXL_EXPORT("pxl_input") void pxl_input(int kind, int a, int b){
    if (kind == PXL_IN_TURN){ size += a; if (size < 0) size = 0; if (size > 2) size = 2; }
}

PXL_EXPORT("pxl_frame") void pxl_frame(uint32_t ms, uint32_t dt){
    uint32_t s = ms / 1000;
    char t[9] = "00:00:00";
    t[0] += (s / 36000) % 10; t[1] += (s / 3600) % 10;
    t[3] += (s / 600) % 6;    t[4] += (s / 60) % 10;
    t[6] += (s / 10) % 6;     t[7] += s % 10;
    pxl_fill(PXL_BLACK);
    pxl_text(PXL_W / 2, 58, size, PXL_CENTRE, PXL_RGB(0, 200, 255), PXL_BLACK, t);
}
```

It shows the time since Pixlpal started, and the knob changes the size of the text. For the real time of day, use
`pxl_time` ([below](#what-your-app-can-call)).

Build it:

```
python3 tools/build.py my-apps/clock
```

This writes `my-apps/clock/clock.pxa`. If something is wrong, it says what: a compile error, a missing
`pxl_frame`, or a C library function the app can't have (see [Writing C without a C library](#writing-c-without-a-c-library)).

## Running it on your Pixlpal

1. **Turn on Developer Mode, once.** In the phone app, open the **Store** tab, then **Maker & Developer** → **App Manager**. Open its
   **Developer** section and switch on **Developer Mode**. Pixlpal asks you to hold its knob; hold it within 20
   seconds. It stays on until you switch it off.
2. **Serve the app from your computer.** In the app's folder, run:
   ```
   python3 -m http.server
   ```
   Leave it running. It prints `Serving HTTP on :: port 8000 (http://[::]:8000/)`. That `[::]` is not an address
   you can use: it means "on every network connection".
3. **Find your computer's address** on the network: on a Mac, `ipconfig getifaddr en0`; on Linux, `hostname -I`; on
   Windows, `ipconfig` (the IPv4 address). It looks like `192.168.1.20`.
4. **Install it.** In App Manager, under **Install an App From a Link**, enter
   `http://192.168.1.20:8000/clock.pxa`, with your address and your file's name. Pixlpal and your computer must
   be on the same Wi-Fi network. The terminal shows a line ending in `"GET /clock.pxa HTTP/1.0" 200` when Pixlpal
   downloads it.
5. **Open it.** It appears in the phone app's **Installed** tab, and in App Manager's list on Pixlpal
   (turn the knob, click). Pixlpal gives personal apps numbers from 200/0 upwards.

To try a change, build again and install from the same link. Pixlpal replaces the old copy.

To remove an app, enter its number (such as `200/0`) under **Remove an App** in App Manager's Developer section. Its
saved data is removed with it.

## What Pixlpal calls in your app

You write these functions and mark each with `PXL_EXPORT`. Only `pxl_frame` is required.

| Function | When Pixlpal calls it |
|---|---|
| `void pxl_start(void)` | Once, after loading. Read your saved data and set up your phone page here. Don't draw: Pixlpal sometimes starts an app only to fetch its phone page, then closes it. |
| `void pxl_frame(uint32_t ms, uint32_t dt)` | On every second frame of the panel's: about every 18 ms, evenly. `ms` is the time since Pixlpal started, `dt` the time since the last frame. Draw the whole screen each time; Pixlpal shows it all at once at the next frame, so it never shows half drawn. |
| `void pxl_input(int kind, int a, int b)` | When the knob, a USB keyboard or a USB mouse is used. See below. |
| `int pxl_command(int command, int length)` | When someone uses your phone page. See [The phone page](#the-phone-page). Return 0 if you used the command. |
| `char* pxl_inbox(void)` | Return a buffer of `PXL_INBOX_SIZE` (512) bytes. Pixlpal puts each phone command's JSON there before calling `pxl_command`. |
| `void pxl_stop(void)` | Before the app closes. Save here. |

Input kinds (`pxl_input`):

| `kind` | Meaning | `a` | `b` |
|---|---|---|---|
| `PXL_IN_TURN` | The knob turned | +1 clockwise, −1 back | |
| `PXL_IN_CLICK` | The knob's button, a short press | | |
| `PXL_IN_HOLD` | The knob's button, held | | |
| `PXL_IN_KEY_DOWN` | A key pressed on a USB keyboard | the HID key code | the character, or 0 |
| `PXL_IN_KEY_UP` | That key released | the HID key code | |
| `PXL_IN_MOUSE_MOVE` | A USB mouse moved | dx | dy |
| `PXL_IN_MOUSE_WHEEL` | Its wheel turned | + away from you | |
| `PXL_IN_MOUSE_BUTTONS` | Its buttons changed | bit 0 left, 1 right, 2 middle | |

## What your app can call

The screen is `PXL_W` × `PXL_H`, 256 × 128 pixels. (0, 0) is the top left. Colours are RGB565: `PXL_RGB(r, g, b)`
makes one from 0–255 values, and `PXL_BLACK` and `PXL_WHITE` are there. Anything drawn off the screen is clipped.

**Drawing**

| Call | What it does |
|---|---|
| `pxl_fill(color)` | Fills the whole screen |
| `pxl_rect(x, y, w, h, color)` | A filled rectangle |
| `pxl_frame_rect(x, y, w, h, color)` | A rectangle's outline |
| `pxl_pixel(x, y, color)` | One pixel |
| `pxl_circle(x, y, r, color)` | A filled circle |
| `pxl_triangle(x0, y0, x1, y1, x2, y2, color)` | A filled triangle |
| `pxl_text(x, y, font, align, color, background, text)` | Text, at most 64 characters. `font`: `PXL_FONT_SMALL` (4 × 6), `PXL_FONT_NORMAL` (6 × 8), `PXL_FONT_LARGE` (8 × 12). `align`: `PXL_LEFT` (x is the left edge), `PXL_CENTRE` or `PXL_RIGHT`. `background`: a colour for the box behind the text, or `PXL_CLEAR` to draw on what is there. Returns the text's left edge. |
| `pxl_text_width(font, text)` | How wide that text would be, in pixels |
| `pxl_line(x0, y0, x1, y1, color)` | A line (0.3) |
| `pxl_round_rect(x, y, w, h, radius, color)` | A filled rectangle with rounded corners (0.3) |
| `pxl_bitmap(x, y, w, h, pixels)` | A picture: `w × h` RGB565 colours from a `uint16_t` array, row by row (0.3) |
| `pxl_bitmap_mono(x, y, w, h, bits, color, background)` | A one-colour picture: rows of `(w + 7) / 8` bytes, bit 0 of each byte the leftmost pixel. `background` a colour, or `PXL_CLEAR` to leave the screen as it is (0.3) |

Pictures are how an app brings icons, sprites and fonts of its own: put them in `static const` arrays. A
one-colour picture takes an eighth of the space of a colour one, and can be drawn in any colour.

Each call costs time, so draw big areas with `pxl_rect` rather than many `pxl_pixel`s. Clearing the screen with
`pxl_fill` takes about 1.5 ms of the 18 ms a frame has.

`pxl_blend(a, b, t)` (mix two colours, t from 0 to 1) and `pxl_dim(color, level)` (darken, level 0–255) are helpers
in `pixlpal.h` and cost nothing.

**Time and chance**

| Call | What it does |
|---|---|
| `pxl_millis()` | Milliseconds since Pixlpal started |
| `pxl_random()` | A random 32-bit number |
| `pxl_time(&t)` | The time of day in the owner's time zone (0.3): `t.year`, `month` (1–12), `day`, `hour` (0–23), `minute`, `second`, `weekday` (0 is Sunday), `yearday`, `utc_offset_minutes` and `unix` (seconds since 1970, UTC). Returns `t.valid`: 0 until Pixlpal has had the time from the internet, so show something like `--:--` until then. |
| `pxl_clock_24h()` | 1 if the owner chose a 24-hour clock, 0 for 12-hour (0.3) |

```c
pxl_time_t t;
if (pxl_time(&t)){
    char hm[6] = "00:00";
    int h = pxl_clock_24h() ? t.hour : (t.hour + 11) % 12 + 1;
    hm[0] += h / 10; hm[1] += h % 10; hm[3] += t.minute / 10; hm[4] += t.minute % 10;
    pxl_text(PXL_W / 2, 50, PXL_FONT_LARGE, PXL_CENTRE, PXL_WHITE, PXL_CLEAR, hm);
}
```

**Sound**

| Call | What it does |
|---|---|
| `pxl_sound(notes, count)` | Plays notes, an array of `pxl_note_t {hz, ms}` (at most 40; `hz` 0 is a rest). It plays while your app carries on. Nothing plays if Pixlpal is in Silent Mode. |
| `pxl_sound_stop()` | Stops it |
| `pxl_say(text, language)` | Speaks up to 200 characters in a language (`"en"`, `"fr"`, `"es"`...), with Google's text to speech (0.3). It needs the internet, the text goes to Google, and it plays at most once every 2 seconds. Returns 1 if it started. |
| `pxl_silent()` | 1 while Pixlpal is in Silent Mode, when sounds and speech don't play (0.3) |

```c
static const pxl_note_t win[] = {{523, 80}, {659, 80}, {784, 160}};
pxl_sound(win, 3);
```

**Focus sounds and the mixer (0.12).** For apps whose sound is the point: timers, workouts, focus and sleep aids.
Pixlpal makes the sound as it plays, so it costs your app no memory or time.

| Call | What it does |
|---|---|
| `pxl_ambient(kind, level)` | Fades to a focus sound at level 1-10: `PXL_AMB_RAIN`, `_CAFE`, `_BROWN`, `_PINK`, `_WHITE` (noise), `_OCEAN`, `_FIRE`. `PXL_AMB_OFF` or level 0 fades it out. |
| `pxl_mix(notes, count, volume, flags)` | Notes mixed over the focus sound at volume 1-10. Without flags, a tone that plays at once (up to 12 notes): a beep that lands on the second. A tone held up over 0.7 s behind words is dropped, as a late "3, 2, 1" is worse than none. With `PXL_MIX_QUEUE`, a melody (up to 64 notes) after the tones queued; a newer one replaces one waiting. `PXL_MIX_SOFT` makes each note ring and fade like a music box. Returns the notes taken. |
| `pxl_mix_state()` | Bit 0: a melody is playing or waiting. Bit 1: words are waiting or being spoken. |

Your first `pxl_ambient` or `pxl_mix` opens a **sound session**. From then on, `pxl_sound` and `pxl_say` go through the
mixer too: words wait for the tones queued before them, and the focus sound fades down while they're spoken.
`pxl_sound_busy` and `pxl_sound_stop` cover the whole session (stopping keeps the focus sound; `pxl_ambient(PXL_AMB_OFF, 0)` ends it).

A sound session plays in **Silent Mode**. Silent Mode is for notifications, and a focus sound or a workout's beeps are
what the owner chose in your app, on its screen. Plain `pxl_sound` without a session still stays quiet in Silent Mode.

**All sound stops when your app closes.** An installed app never plays from behind another app or with the screen
showing something else.

```c
pxl_ambient(PXL_AMB_RAIN, 4);                                   /* rain, quietly */
static const pxl_note_t go[] = {{880, 120}, {0, 60}, {1320, 250}};
pxl_mix(go, 3, 8, 0);                                           /* a beep at once, over the rain */
pxl_say("Ten seconds left", "en");                              /* the rain fades for it */
```

**Playback (0.13).** Long audio through Pixlpal's player: music, radio, podcasts, audio books. MP3, AAC/M4A, FLAC,
Ogg Vorbis, Opus and WAV.

| Call | What it does |
|---|---|
| `pxl_play_url(url)` | Plays a stream or file (http or https; PLS, M3U and HLS playlists too) from a host your app may reach, as its requests: `net`, and with `ownerNet` the sites its owner allows. No permission. Returns 1, or `PXL_PLAY_NOT_ALLOWED`, `PXL_PLAY_BAD` or `PXL_PLAY_OFFLINE`. |
| `pxl_play_file(path)` | Plays a file of the owner's, such as `"sd/Music/song.mp3"`. Needs `userFiles` ([Permissions](#permissions-the-microphone-and-the-owners-files)). Returns 1, or `PXL_PLAY_NOT_ALLOWED`, `PXL_PLAY_BAD` or `PXL_PLAY_MISSING`. |
| `pxl_play_status(&s)` | Fills a `pxl_play_t`: `state`, `position` and `duration` in seconds (0 for a stream), `bitrate`, and `title` and `artist` from the file's tags or the stream. Returns the state: `PXL_PLAY_STOPPED`, `_CONNECTING`, `_PLAYING`, `_PAUSED`, `_ENDED` or `_FAILED`. |
| `pxl_play_pause()` | Pauses, or goes on if paused |
| `pxl_play_seek(seconds)` | Jumps within a file (not a stream) |
| `pxl_play_stop()` | Stops |
| `pxl_volume()`, `pxl_set_volume(v)` | The device volume, 0-21: the owner's setting, which the knob changes. Setting it keeps it. |

Nothing waits: a start returns at once and the player connects meanwhile, so call `pxl_play_status` each frame and
show "Connecting" until it says playing. A new start replaces what plays. While the player plays, it has the speakers:
your app's `pxl_sound`, mixer and speech are silent until `pxl_play_stop`. Like a sound session, playback is something
the owner chose in your app, so it plays in Silent Mode, and it stops when your app closes. A playlist or a redirect
may lead on to hosts that aren't in your `net` (radio stations' often do): that's allowed for playback only.

```c
pxl_play_url("https://ice1.somafm.com/groovesalad-128-mp3");    /* with "ice1.somafm.com" in net */
pxl_play_t s;
if (pxl_play_status(&s) == PXL_PLAY_PLAYING) pxl_text(4, 100, PXL_FONT_SMALL, PXL_LEFT, PXL_WHITE, PXL_CLEAR, s.title);
```

**The microphone**: `pxl_mic_level()`, the room's loudness (0.12), and from 0.13 the sound itself, `pxl_mic_read()`
and `pxl_mic_bands()`. They need a permission: see [Permissions](#permissions-the-microphone-and-the-owners-files).

**The owner's files (0.13)**: `pxl_user_list()`, `pxl_user_read()`, `pxl_user_write()` and the rest: the owner's
music, photos and documents on the card or USB drive. They need a permission too.

**Saved data.** One block of up to `PXL_SAVE_MAX` (1024) bytes, kept across restarts and updates:

| Call | What it does |
|---|---|
| `pxl_save_write(data, bytes)` | Saves. Returns bytes, or 0 if it failed. |
| `pxl_save_read(data, bytes)` | Fills `data` if a block of exactly `bytes` was saved, and returns bytes. Returns 0 if nothing was saved yet, or it was saved with another size: keep your defaults then. |

Save a struct, and save when something changes or in `pxl_stop`, not every frame: saving writes flash. If you
change the struct in an update, old saves won't load (the size differs), so add a version field if you want to read
them.

**The phone page**: `pxl_phone_ui`, `pxl_phone_values`, `pxl_json_int`, `pxl_json_str`. See the next section.

**The log**: `pxl_log(text)` writes a line to Pixlpal's serial log, as `WASM_APP: text`.

## The phone page

Your app can have a page in the phone app with buttons, switches, sliders, text fields and status panels. It shows
when someone taps your app in the **Installed** tab. Without one, the page just shows your `about`.

Set the page in `pxl_start` with `pxl_phone_ui(manifest, widgets)`, two JSON texts:

```c
static const char UI_MANIFEST[] = "{\"name\": \"My Clock\", \"author\": \"Your Name\", \"version\": \"1.0.0\","
                                  " \"about\": \"A big clock.\"}";
static const char UI_WIDGETS[] = "{\"widgets\": ["
    "{\"type\": \"statusPanel\", \"title\": \"Now\", \"source\": \"now\"},"
    "{\"type\": \"slider\", \"title\": \"Text Size\", \"min\": 0, \"max\": 2, \"default\": 1,"
    " \"command\": {\"app_command\": 1, \"args\": [\"size\"]}},"
    "{\"type\": \"borderButton\", \"label\": \"Reset\", \"command\": {\"app_command\": 2}}"
    "]}";

PXL_EXPORT("pxl_start") void pxl_start(void){ pxl_phone_ui(UI_MANIFEST, UI_WIDGETS); }
```

**Commands.** A widget's `command` is `{"app_command": N, "args": ["name"]}`, with N from 0 to 30. When it's used,
Pixlpal calls `pxl_command(N, length)` with the JSON in your inbox, for the slider above
`{"app_command": 1, "size": 2}`. Read it with:

| Call | What it does |
|---|---|
| `pxl_json_int(json, key, fallback)` | The whole number under `key`, or `fallback` |
| `pxl_json_str(json, key, out, outSize)` | Copies the text under `key` into `out`, cut to fit and 0-terminated. Returns its length, or −1 if there is none. |
| `pxl_json_float(json, key, fallback)` | A number with decimals (0.3) |
| `pxl_json_count(json, key)` | How many entries the array or object under `key` has, or −1 (0.3) |

`key` can also be a path, such as `"settings.size"` (0.3): see [The internet](#the-internet).

```c
PXL_EXPORT("pxl_command") int pxl_command(int command, int length){
    if (command == 1){ size = pxl_json_int(inbox, "size", size); send_values(); return 0; }
    if (command == 2){ size = 1; send_values(); return 0; }
    return -1;
}
```

**Values.** `pxl_phone_values(json)` sends what the page shows, as one JSON object. Send it in `pxl_start` and
whenever something changes. Two kinds of field:

- **A widget's own value**, under its argument's name: `{"size": 2}` sets the slider, so it shows the device's
  value rather than its default.
- **Rows for a `statusPanel`**, under the panel's `source`:
  `{"now": [{"label": "Size", "value": "Large", "state": "ok"}]}`. `state` colours the row's dot: `ok`, `warn`,
  `error`, `info` or `off`.

**Widgets** an installed app can use:

| `type` | Fields | Sends |
|---|---|---|
| `richTextBlock` | `title`, `blocks`: `{type: paragraph\|heading\|subheading\|bullet\|note, text}` | nothing |
| `writeup` | `title`, `body` | nothing |
| `borderButton` | `label`, `command`, `confirm` (asks first: `true` or a text) | `{app_command}` |
| `switch` | `title`, `default` | `{arg: 1\|0}` |
| `slider` | `title`, `min`, `max`, `default`, `step`, `suffix`, `decimals` | `{arg: number}` |
| `radioGroup` | `title`, `default`, `options`: `[{label, value}]` (each value a whole number or text) | `{arg: value}` |
| `textField` | `title`, `emptyHint`, `filledHint`, `secret` (hides what is typed, for keys and passwords) | `{arg: text}` when sent |
| `textColorField` | `title`, `defaultText`, `defaultColor`; args `[text, color]` | `{text, color: "0xAARRGGBB"}` |
| `timeRange` | `title`, `mode` (`range` or `single`), `defaultFrom`, `defaultTo`; args `[from, to]` | `{from: "22:00", to: "07:00"}` |
| `statusPanel` | `title`, `source` (a value holding rows), `emptyText` | nothing |
| `section` | `title`, `subtitle`, `widgets`, `collapsed` | nothing (a group that folds) |

Any widget can have `visibleWhen`, such as `{"arg": "mode", "equals": 1}`, to show only while a value matches. A
page can also have `"toasts": [{"when": {"app_command": 2}, "text": "Reset"}]`, a short message when a command is
sent.

**An older phone app.** A phone app that doesn't know a widget type skips it, and shows a card at the top of your page
asking its owner to update the phone app. A new *field* on a widget it knows is skipped without the card, so a page
that uses one says which UI format it needs with `"uiFormat"` in its manifest: 3 for a `searchPicker`'s `customEntry`.
Leave it out for the widgets above.

[apps/com.meterbit.pixel-arcade/include/arc_Mobile_Ui.h](../apps/com.meterbit.pixel-arcade/include/arc_Mobile_Ui.h) has a full page:
status panels, a game choice and a game pad.

Size limits: the manifest 2 KB, the widgets 24 KB, the values 4 KB. The widgets are measured compact: Pixlpal
strips the indentation, so lay the JSON out as you like. A page over a limit, or not valid JSON, is not shown (the
serial log says which), and the phone gets the page made from the package's manifest.

## The internet

An app can fetch data from the internet (0.3): weather, prices, scores, news. It can only reach the hosts its
`app.json` lists, over https:

```json
{ "...": "...", "api": "0.3", "net": ["api.open-meteo.com", "*.example.org"] }
```

`"*.example.org"` allows any subdomain of `example.org`, but not `example.org` itself; list that separately if you
need it. Owners see the list on the app's page in the Pixlpal Store, and the review checks it. A redirect to a host
that isn't listed is not followed.

- **A service with no https** (0.5): list it as `"http://calendar.example.cz"`. The app may then reach that host over
  plain http too. The Pixlpal Store tells owners it isn't encrypted, and the review asks why the service needs it. POST
  is https only.
- **Sites the owner chooses** (0.5): with `"ownerNet": true`, the app may also reach the sites its owner allows, such
  as an RSS feed or a website to watch. When a command from your phone page carries an address your app can't reach
  yet (a `textField` value, a picked search result), the phone app asks the owner first, and Pixlpal keeps the sites
  they allow (up to 16) where your app can't change them. Owners see and take them back on the app's page in the Pixlpal
  Store. Until a site is allowed, a request to it returns `PXL_HTTP_NOT_ALLOWED`: tell the owner, rather than
  reporting the site down. Keep the hosts your app always uses (its ready-made feeds) in `net`.

A request doesn't stop your app: it returns at once, and Pixlpal calls your `pxl_http_done` when the answer is in.

```c
static char answer[4096];
static float temperature;

static void ask(void){
    int id = pxl_http_get("https://api.open-meteo.com/v1/forecast?latitude=6.5&longitude=3.4&current=temperature_2m",
                          "", answer, sizeof(answer));
    if (id < 0) pxl_log("didn't start");      /* PXL_HTTP_BUSY, _NOT_ALLOWED, _BAD, _OFFLINE or _TOO_OFTEN */
}

PXL_EXPORT("pxl_http_done") void pxl_http_done(int id, int status, int length){
    if (status != 200) return;                 /* or PXL_HTTP_FAILED (no answer), PXL_HTTP_TOO_BIG (cut short) */
    /* answer holds length bytes, then a 0 if there was room: {"current": {"temperature_2m": 27.4, ...}, ...} */
    temperature = pxl_json_float(answer, "current.temperature_2m", temperature);
}
```

| Call | What it does |
|---|---|
| `pxl_http_get(url, headers, buffer, size)` | Starts a GET. `headers` is `""` or lines of `"Name: value"` (at most 4), such as `"X-Api-Key: abc"`. Returns the request's number, or a negative reason. |
| `pxl_http_post(url, headers, body, bytes, buffer, size)` | Starts a POST with a body of up to 8 KB. Give its `Content-Type` among the headers. |

- One request at a time, at most 30 a minute. Ask when you need fresh data, every few minutes, not every frame.
- Answers of up to 64 KB: make `buffer` as big as the answers you expect. Many APIs can return less, such as only the
  fields you ask for.
- **Reading JSON:** `pxl_json_int`, `pxl_json_float`, `pxl_json_str` and `pxl_json_count` take a path through objects
  and arrays, such as `"current.temperature_2m"` or `"list.0.name"` (`"list.0"` is the first entry). Each call reads
  the whole answer again, so read the values you need once, when the answer arrives, and keep them.
- **API keys.** If a service needs the owner's own key, ask for it on your phone page with a `textField` with
  `"secret": true`, which hides it and never keeps it on the phone. Keep it with `pxl_save_write`, and send it in a
  header or the URL. It can only ever reach the hosts you listed. Never put your own key in an app's source: anyone
  can read it there.

## Permissions: the microphone and the owner's files

Some parts of Pixlpal need a **permission**, named in app.json's `permissions`. The phone shows it on the app's store
page before the owner installs, in plain words. Pixlpal refuses to install an app that asks for one its firmware
doesn't have, and the build refuses one it doesn't know. A permission only ever works while the app is on the screen.

| Permission | API | What the app gets | What it never gets |
|---|---|---|---|
| `micLevel` | 0.12 | `pxl_mic_level()`: the room's loudness in dB × 10 (about 30 for a quiet room to 100 for a shout), averaged over each 100 ms | The sound itself: no samples, no frequencies, nothing that could be speech |
| `micRaw` | 0.13 | The microphones' sound: `pxl_mic_read()` (16 kHz samples), `pxl_mic_bands()` (a spectrum) and `pxl_mic_level()` | The internet, or any other way off Pixlpal (see below) |
| `userFiles` | 0.13 | The owner's files on the microSD card and USB drive: list, read and play them; write in its own folder there | Pixlpal's own folder (installed apps, other apps' data), and the internet or any other way off Pixlpal |

**What an app hears or reads stays on Pixlpal.** An app with `micRaw` or `userFiles` can't have the internet (`net` or
`ownerNet`), can't share a folder with your other apps (`dataGroup`, as one of them could have the internet), and
`pxl_say` (the text goes to Google) and `pxl_share` (the assistant's briefing goes to OpenAI) do nothing in it. That's
checked when the app is built, when it's reviewed, when it's installed, and as it runs. It can still show what it
found on the screen and on its phone page, which only reach the owner.

While your app listens, **a red microphone light** shows on Pixlpal's status bar, and listening stops when your app
closes. A full-screen app has no status bar, so Pixlpal draws a small red dot near the top-right corner instead, on top of
whatever the app draws: keep nothing important under it. Owners can always see when an app hears them.

**The loudness (`micLevel`).** `pxl_mic_level()` starts listening at its first call and returns `PXL_MIC_STARTING`
(-1) for the first 100 ms. Without the permission it returns `PXL_MIC_NOT_ALLOWED` (-2), and `PXL_MIC_UNAVAILABLE`
(-3) if the microphones are busy or missing. Each call returns the energy averaged since the last one, so call it once
a frame or once a second, as you like: nothing is missed. The figure is approximate: Pixlpal's microphones aren't
calibrated, so show it as a guide, not a measurement.

```json
"api": "0.12",
"permissions": ["micLevel"]
```

```c
int lv = pxl_mic_level();
if (lv >= 0 && lv > 850) pxl_text(PXL_W / 2, 64, PXL_FONT_LARGE, PXL_CENTRE, PXL_RGB(255, 0, 0), PXL_CLEAR, "Too loud!");
```

**The sound (`micRaw`, 0.13).** For tuners, clap and whistle detectors, visualisers, and recorders that keep voice
notes on the card. Both microphones mixed, 16 kHz, 16-bit, with no automatic gain.

| Call | What it does |
|---|---|
| `pxl_mic_read(out, count)` | The oldest samples not read yet, up to `count`. Returns how many (0: none since the last call), or `PXL_MIC_NOT_ALLOWED` / `_UNAVAILABLE`. Pixlpal keeps the last second: read at least that often (every frame is easiest), or the oldest samples are lost. |
| `pxl_mic_bands(out, count)` | The spectrum since the last call, as `count` bands (1-64) spaced evenly on a log scale from 50 Hz to 8 kHz, each 0-255: 0 is -96 dBFS or less, 255 is 0 dBFS (a full-scale tone in the band). Energy averaged over each 32 ms, so nothing is missed between calls. `PXL_MIC_STARTING` for the first 32 ms. |
| `pxl_mic_level()` | The loudness, as above, from the same sound |

The first call of any of them starts listening. The microphones also hear what Pixlpal's speakers play: there's no
echo cancelling for apps.

```json
"api": "0.13",
"permissions": ["micRaw"]
```

```c
static int16_t samples[1024];
static uint8_t bands[32];
int n;
while ((n = pxl_mic_read(samples, 1024)) > 0) { /* every sample since the last frame */ }
if (pxl_mic_bands(bands, 32) == 32) { /* draw 32 bars, bands[i] * height / 255 */ }
```

**The owner's files (`userFiles`, 0.13).** For music and photo players, readers, and recorders and loggers whose
files the owner takes to a computer. The files are the owner's, as they keep them: not encrypted, FAT32 drives only.

- **Paths** start with the drive, `"sd/"` for the microSD card or `"usb/"` for the USB drive, and go down from its
  root: `"sd/Music/Album/01 Song.mp3"`. No `..`, no hidden names (starting with `.`), and never into Pixlpal's own
  folder (`pixlpal`) or `System Volume Information`: those return `PXL_USER_BAD`. Long names work.
- **Reading** covers every other file on the drive. **Writing** is only in the app's own folder, `Pixlpal Apps/<its
  id>` on each drive: `pxl_user_write("sd/notes.txt", ...)` writes `sd/Pixlpal Apps/com.you.app/notes.txt`, which
  the owner can open on a computer. Read it back with that full path.

| Call | What it does |
|---|---|
| `pxl_user_list(folder, start, out, size)` | The folder's entries from the `start`-th on, as lines `name<TAB>bytes<TAB>time<TAB>F` (`D` for a folder; time: the last write, Unix seconds). Folder `""` lists the drives that are in (`sd`, `usb`). Returns the bytes written to `out`. A list that doesn't fit is cut at a line: call again with `start` past the lines you got. |
| `pxl_user_size(path)` | The file's size |
| `pxl_user_read(path, offset, data, bytes)` | Up to `bytes` (64 KB) from `offset`: the bytes read, 0 past the end. Read a big file in pieces. |
| `pxl_user_write(name, data, bytes, flags)` | In its own folder (`name` like `"sd/rec 1.wav"`: letters, digits, space, `_`, `-`, `.`, up to 63 characters): replaces the file, or adds to its end with `PXL_USER_APPEND`. Up to 64 KB a call, a file up to 64 MB, and 32 MB of the card always left free. |
| `pxl_user_remove(name)` | Removes a file in its own folder |
| `pxl_play_file(path)` | Plays an audio file ([Playback](#what-your-app-can-call)) |

They return `PXL_USER_MISSING` (-1) for no such file or folder, or a drive that isn't in; `_NOT_ALLOWED` (-2) without
the permission; `_BAD` (-3) for a path that isn't allowed; `_FULL` (-4) and `_FAILED` (-5) when writing. A picture
read from the drive can go straight to `pxl_image` (up to 256 KB).

```json
"api": "0.13",
"permissions": ["userFiles"]
```

```c
static char list[4096];
int n = pxl_user_list("sd/Music", 0, list, sizeof(list));     /* "01 Song.mp3\t4210688\t1733500000\tF\n..." */
pxl_play_file("sd/Music/01 Song.mp3");
pxl_user_write("sd/played.txt", "01 Song.mp3\n", 12, PXL_USER_APPEND);
```

Your app's **own** files (`pxl_file_...`, its flash folder and its `card/` folder) need no permission, and nor does
streaming from the hosts in your `net`: neither touches the owner's data. Examples of all three permissions' calls
are in [examples/](../examples): `file-player`, `mic-bands` and `stream-player`.

## What apps can and can't do

The App API is built so an app can't reach anything it doesn't need, whoever wrote it. Meterbit also reads every
catalogue app's source code before signing it ([CONTRIBUTING.md](../CONTRIBUTING.md)). Here is what that leaves you.

**Apps you can build now**

- Clocks, timers, calendars, dashboards and tickers: anything drawn on the screen from the clock, saved settings and the phone page
- Anything that reads a web API, a feed or a device on the network: the hosts in `net`, or the owner's own sites with `ownerNet` (0.5), over HTTP, TCP (0.8) or MQTT and Modbus with the compat kit
- Games played with the knob and buttons, with sounds
- Focus, sleep and workout aids: focus sounds, beeps on the second, melodies and spoken cues, in Silent Mode too (0.12)
- Sound meters, noise lights and "too loud" warnings from the room's loudness (`micLevel`, 0.12)
- Radio, podcast and music players streaming from your hosts (0.13)
- Music and photo players, readers, recorders and loggers on the owner's card or USB drive (`userFiles`, 0.13)
- Tuners, clap and whistle detectors, spectrum displays and sound-reactive lights from the microphones' sound (`micRaw`, 0.13)
- Spoken announcements (Google's text to speech, so the text goes to Google: say so in your app's description)
- Pictures and animations: drawn, from your package, or downloaded from your hosts

**What apps can't do, and why**

| Not possible | Why |
|---|---|
| Run, play sound or listen while another app is on the screen | Apps run only on the screen. Reminders that must fire whatever is on the screen stay built in (Medicine). |
| Send the microphone's sound or the owner's files anywhere | An app with `micRaw` or `userFiles` has no internet, no `dataGroup`, no speech and no sharing: what it hears or reads stays on Pixlpal |
| Recognise speech in the cloud, or transcribe a recording | That needs the internet, which `micRaw` never has. On-device recognition isn't in the App API. |
| Read Pixlpal's own folder on the card, or another app's files | Installed apps, their data and caches are Pixlpal's (`pixlpal`); each app's own files are encrypted for it alone |
| Write over the owner's files | `userFiles` writes only in the app's own folder, `Pixlpal Apps/<its id>` |
| Reach any host not named in `net` or allowed by the owner | Every request is checked against the list. Owners see your hosts before they install. |
| Hold the owner's passwords, OAuth sign-ins or a shared API key | No secrets in apps: owners type their own keys on the phone page; OAuth sign-ins (Spotify, Google, Strava...) need Meterbit's sign-in server, so those apps stay built in |
| Read other apps' saved data, the Wi-Fi password, the owner's account or other settings | Each app has its own saved block and nothing else; a `dataGroup` shares a folder only between apps by the same developer |
| Send email (SMTP) or open a server on Pixlpal | Not in the App API |
| Use Bluetooth, USB, the camera port or the GPIO pins directly | The hardware stays Pixlpal's; apps use what the API offers |
| Run more than about a second at a time, or use over 128 KB of memory | Pixlpal stays responsive whatever an app does: see [Limits](#limits) |

If your idea needs one of these, tell us in an issue: the API grows with what developers need, as long as owners stay safe.

## Limits

| What | Limit |
|---|---|
| The package | 512 KB |
| TCP | 4 connections, 20 opens a minute, 8 KB a send or receive, only the hosts in `net` and the owner's sites |
| The app's memory | 128 KB: 16 KB of stack, the rest your globals and static arrays |
| One call into the app | About 20 million WebAssembly instructions, roughly a second. An app that runs longer, such as one stuck in a loop, is stopped. |
| Text | 64 characters per `pxl_text` |
| Saved data | 1 KB |
| Sound | 40 notes per `pxl_sound`; 12 per `pxl_mix` tone, 64 per melody |
| Microphone | the level every 100 ms (`micLevel`); 16 kHz samples, a second kept, and up to 64 bands every 32 ms (`micRaw`) |
| The owner's files | 64 KB a read or write call; a written file up to 64 MB, only in the app's own folder; 32 MB of the card left free |
| Playback | one stream or file at a time, from the hosts in `net` or the owner's files |
| Phone command JSON | 512 bytes |
| Installed apps | 48 on one Pixlpal |
| Internet | one request at a time, 30 a minute, answers up to 64 KB, POST bodies up to 8 KB, only the hosts in `net` |
| Speech | 200 characters, once every 2 seconds |

A frame has about 18 ms. If yours take longer, the app still works, but runs slower: its next frame starts at the
panel's next frame (about every 8.8 ms), so each one is still shown whole.

## Writing C without a C library

Apps are built with `-nostdlib`, so there is no `printf`, `sprintf`, `malloc`, `strlen`, `strcpy`, `memset`,
`memcpy`, `rand` or `sin`. Calling one fails the build with `undefined symbol: memcpy` (or whichever it was).

What to do instead:

- **Memory:** use global and static arrays, sized for the most you need.
- **Text:** write the small helper you need, such as the number-to-text function in
  [examples/hello/hello.c](../examples/hello/hello.c).
- **Copying and clearing:** `__builtin_memcpy(d, s, n)` and `__builtin_memset(d, c, n)` work: they become
  WebAssembly's own copy and fill instructions. Copying a struct with `=` works too.
- **Random numbers:** `pxl_random()`.
- **Maths:** `float` and `double` arithmetic and `__builtin_sqrtf` work. For `sin` and `cos`, use a small table or a
  short approximation.

You can split an app into several `.c` files in its folder: `build.py` compiles them all.

## C++, the C library, and loop-style apps

An app can also use the C and C++ libraries (`malloc`, `snprintf`, `strtol`, maths, `new`, containers): write `.cpp`
files, or put `"libc": true` in `app.json` for a C app. `build.py` then builds it for WASI, and Pixlpal provides the few
WASI functions the libraries need (the time, random numbers, and `printf` into its log). Files, sockets and threads
are not there: use the API's files (`pxl_file_*`) and internet (`pxl_http_*`). Exceptions and RTTI are off. Such an
app is bigger (about 50 KB more), and its memory can grow to 4 MB.

**Loop-style apps (0.4).** Instead of `pxl_frame`, an app can export `pxl_main` and run as one loop, waiting with
`pxl_yield(ms)`. Pixlpal shows the frame at each yield, and calls your `pxl_input` and `pxl_command` from inside it.
When `pxl_yield` returns 0, return from `pxl_main`: the app is closing.

```c
PXL_EXPORT("pxl_main") void pxl_main(void){
    while (pxl_yield(20)){
        pxl_fill(PXL_BLACK);
        /* draw, as in a frame */
    }
}
```

**Files (0.4)**: `pxl_file_read`, `pxl_file_write`, `pxl_file_remove`, `pxl_file_list`. Up to 64 KB a file and 256 KB
in all, kept across updates and removed with the app. They are in Pixlpal's flash, which every app shares and which is
small: keep settings and keys there, and little else.

**The card folder (0.10)**: a name starting `card/` (`pxl_file_write("card/stories.bin", ...)`) is your app's folder
on the microSD card, for whatever can be fetched or made again: caches, downloaded pictures, history. Up to 4 MB in
all, 64 KB a file; `pxl_file_list("card/")` lists it. It can be missing at any time (no card in, another card, a
wiped card), so treat it as a cache and never keep settings or keys only there. On a Pixlpal older than 0.10 a
`card/` name returns -1: fall back to a small flash file, or to nothing. An app that works without the card can keep
an older `"api"`; one that needs it says `"api": "0.10"`.

Every file, in flash or on the card, is encrypted with a key that belongs to that Pixlpal and opens only there, for
the app that wrote it. Nothing to do in your app.

**The device (0.4)**: `pxl_usb_state()` (bit 0 a keyboard, bit 1 a mouse), `pxl_brightness()` and
`pxl_set_brightness(percent)`, `pxl_brightness_step(direction)` (what the knob usually does),
`pxl_open_app(group, number)`, `pxl_open_previous_app()`, `pxl_sound_busy()`, `pxl_status_text(text, color)` (a notice
along the status bar of a `"screen": "statusbar"` app). `PXL_IN_CLICK` carries how many clicks (2 for a double).

**The phone (0.4)**: `pxl_phone_data` (the datasets list widgets name), `pxl_phone_search` (a searchPicker's results),
`pxl_phone_send` (a message of your own on your app's route).

**Pictures (0.5)**: Pixlpal decodes PNG, JPEG (baseline) and SVG for you, from bytes in your app's memory (an
internet answer, a file): `pxl_image(x, y, w, h, data, bytes, background)` draws a picture fitted into a box, centred,
over `background` where it is transparent; `pxl_image_size(data, bytes)` gives its own size; and
`pxl_image_pixels(data, bytes, w, h, out, outBytes)` fits it into a box as RGBA pixels (4 bytes each) without
drawing, for an app that keeps it (a cache of logos) or blends it itself. Each returns `width << 16 | height`
(`pxl_image_w`, `pxl_image_h`), or 0. A PNG or JPEG is scaled by whole steps, so pixel art stays sharp; an SVG is drawn
at the largest size that fits. Pictures up to 256 KB, PNG and JPEG up to 512 x 512 pixels.

**Tasks (0.6)**: work that waits, such as a request or a slow parse, can run beside your app's loop instead of
stopping it. `pxl_task_start(fn, arg, stack, bytes)` runs `fn(arg)` on a task, with `stack` (a buffer of yours, at
least 4 KB, 16-byte aligned, kept until `fn` returns) as its C stack; up to three at a time, started from your main
code. A task and your main code take turns, never running at once, so they share variables without locks; the turn
changes only while one of them waits (`pxl_yield` in the main code, `pxl_task_wait(ms)` in a task). Wait in a task
now and then: one that runs about a second without waiting stops the app. `pxl_task_wait` returns 0 when the app is
closing; then return from `fn`. Internet answers still arrive in your main code's `pxl_http_done`.

```c
static char stack[16384] __attribute__((aligned(16)));
static volatile int ready;
static void fetch(void* arg){
    /* ... start a request; the answer arrives in pxl_http_done, which sets ready ... */
    while (!ready && pxl_task_wait(50)) {}
}
/* in pxl_start or pxl_main: */ pxl_task_start(fetch, 0, stack, sizeof stack);
```

**Tickers (0.7)**: `pxl_ticker(x, y, w, font, color, background, speed, passes, text)` scrolls text right to left
across a strip of the screen, `w` pixels wide and the font's height tall, by Pixlpal itself, as its built-in apps'
tickers are. It moves one pixel every `speed` ms (10 to 1000) in step with the panel, `passes` times, whatever your
app is doing meanwhile; scrolling you draw yourself moves only when your app waits, so it stutters through a request or
a long redraw. A ticker is known by its position: a new text at the same `(x, y)` replaces it. `pxl_ticker_active(x, y)`
says whether it is still going, and `pxl_ticker_stop(x, y)` stops it and clears the strip. Up to 4 per app, up to 1000
characters each. Don't draw over the strip while it scrolls. `pxl_ticker` returns 0 if it couldn't start (then draw
the text yourself). A compat app's `Mtb_ScrollText_t` uses it once the app says `"api": "0.7"`.

```c
if (!pxl_ticker_active(0, 120))
    pxl_ticker(0, 120, PXL_W, PXL_FONT_NORMAL, PXL_RGB(255, 255, 0), PXL_BLACK, 20, 1, "BTC 64,210  ETH 3,105");
```

**Screen transitions (0.11)**: `pxl_transition()` makes the next frame your app shows come in with the effect the
owner chose for Pixlpal (System > Display > Screen transitions on the phone: a fade, wipes, pushes, an iris...), from
the screen that was. Call it when the screen changes to something new, such as the next page, picture or story, not on
every frame. Pixlpal waits for the effect (200 ms to 2 s, as the owner set it) before your next frame, so `dt` jumps
once; nothing happens if the owner turned transitions off. It needs `"api": "0.11"`. A compat app gets it from
`mtb_Transition_Picture_Begin()`.

```c
if (page_changed) pxl_transition();     /* then draw the new page as usual */
```

**TCP connections (0.8)**: plain TCP to the hosts your app may reach (its `net`, and with `"ownerNet": true` the sites
its owner allows: a bare address such as `192.168.1.30` typed on your phone page is one), on any port, for devices on
the owner's network that speak Modbus TCP, MQTT or a protocol of their own. Nothing waits: `pxl_tcp_open(host, port)`
returns a handle at once and connects meanwhile; `pxl_tcp_state(h)` says `PXL_TCP_CONNECTING`, `PXL_TCP_OPEN` or why
not (`PXL_TCP_NO_HOST`, `_REFUSED`, `_TIMEOUT`, `_CLOSED`...); `pxl_tcp_send` and `pxl_tcp_recv` move what there is
room for or has arrived (0: nothing now), up to 8 KB a call; `pxl_tcp_close(h)`. Up to 4 connections, 20 opens a
minute; they close when the app closes. Never encrypted, so keep it to the owner's own network or a service that has
nothing to protect. Two header-only helpers come with the SDK:

- [`sdk/pxl_mqtt.h`](../sdk/pxl_mqtt.h): an MQTT 3.1.1 client. `pxl_mqtt_start`, then call `pxl_mqtt_poll` often; your
  function gets each message; `pxl_mqtt_subscribe`, `pxl_mqtt_publish`, and `pxl_mqtt_number` for a payload that is a
  number (or `{"value": ...}`).
- [`sdk/pxl_modbus.h`](../sdk/pxl_modbus.h): `pxl_modbus_read` (Modbus TCP, functions 3 and 4) and `pxl_solarman_read`
  (the same through a Solarman logger stick on port 8899). A read waits for its answer, so it takes a wait function:
  `pxl_task_wait` in a task, `pxl_yield` in a loop.

```c
#include "pxl_modbus.h"
int h = pxl_tcp_open("192.168.1.30", 502);
uint16_t r[2];
if (pxl_tcp_wait_open(h, 8000, pxl_task_wait) == PXL_TCP_OPEN &&
    pxl_modbus_read(h, 1, PXL_MODBUS_HOLDING, 40000, 2, r, 3000, pxl_task_wait) == PXL_MODBUS_OK) { /* r[0], r[1] */ }
```

**Apps written for Pixlpal's firmware** build almost unchanged with `"kit": "compat"`: the compat layer provides the
firmware's app framework on the API. [sdk/compat/README.md](../sdk/compat/README.md) explains it; the catalogue's
`com.meterbit.*` apps are all built that way.

## When something goes wrong

- **Pixlpal shows a problem screen** when an app stops. It says why: an out-of-bounds memory access, an endless
  loop, or Developer Mode being off.
- **App Manager's Status panel** in the phone app shows why an install failed, such as "could not download it"
  (check the address and that both are on the same network) or "the app does not load".
- **The serial log.** With Pixlpal connected to your computer by USB, a serial monitor shows your `pxl_log` lines.
- **Inspect a build:** `python3 tools/build.py my-apps/clock --keep-wasm` also keeps `clock.wasm`, and
  `python3 tools/wasm_info.py my-apps/clock/clock.wasm` lists what it imports and exports.

## app.json

| Field | Required | Meaning |
|---|---|---|
| `id` | yes | Unique to the app, lower case: `io.github.yourname.clock` (at most 47 bytes) |
| `name` | yes | What owners see (at most 39 bytes) |
| `version` | yes | Numbers and dots, like `1.2.0`. Raise it with every change you publish. |
| `author` | yes | You or your team (at most 31 bytes) |
| `api` | yes | The Pixlpal App API version the app was written for: `0.8` (or older, for an app that uses nothing newer; an app built with `"kit": "compat"` needs `0.6` or newer, and
`0.7` for its `Mtb_ScrollText_t` to be scrolled by Pixlpal). The build refuses an app that uses a function newer than
its `api`. A Pixlpal with older software refuses an app that needs a newer API, and asks its owner to update. |
| `about` | catalogue | One or two sentences on what it does |
| `category` | catalogue | Where the phone app lists it, beside the built-in apps of that category: `clocks`, `calendars`, `news`, `weather`, `sports`, `audio`, `kids`, `games`, `productivity`, `ai`, `notifications`, `markets`, `art`, `maker`, `home`, `learning`, `travel`, `faith`, `health`, `tools` or `other` (listed last, as Other). Personal apps can have one too. |
| `net` | no | The hosts the app reaches over the internet: `["api.example.com", "*.example.org"]`, and (0.5) `"http://host"` for one with no https. Up to 8 (24 with `api` 0.5). |
| `ownerNet` | no | `true` (0.5): it may also reach the sites its owner allows on the phone ([The internet](#the-internet)) |
| `permissions` | no | What else of Pixlpal's it uses: `"micLevel"` (0.12), `"micRaw"`, `"userFiles"` (0.13). Shown on the phone before installing ([Permissions](#permissions-the-microphone-and-the-owners-files)) |
| `screen` | no | `"full"` (the default) or `"statusbar"`: the app runs below Pixlpal's status bar (rows 10 and down are its) |
| `libc` | no | `true`: a C app built with the C library (C++ apps always are) |
| `kit` | no | `"compat"`: built with the compat layer, the firmware's app framework |
| `dataGroup` | no | Catalogue apps: a folder shared with your other apps in the group, `"com.example.games"`, under your own id's developer part |
| `migrateNvs`, `sharedNvs` | no | Meterbit's apps moved out of the firmware: the settings keys they kept, copied into their files when installed (`migrateNvs`), and those kept in their group's folder (`sharedNvs`) |
| `appID` | no | Given by Meterbit to catalogue apps (100/0 to 199/255). Leave it out. |

Ready to share your app? See [CONTRIBUTING.md](../CONTRIBUTING.md).
