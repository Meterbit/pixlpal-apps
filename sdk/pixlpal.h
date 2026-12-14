/**
 * @file pixlpal.h
 * @brief The Pixlpal App API for WebAssembly apps, draft version 0.13. An app includes this file only; it reaches
 *        Pixlpal through nothing else. Set "api" in app.json to the version whose additions it uses (marked "0.3",
 *        "0.4", "0.5", "0.6", "0.7", "0.8", "0.9", "0.10", "0.11", "0.12", "0.13" below); apps written for an older
 *        version run unchanged.
 *
 * The screen is 256 x 128 pixels. Colours are RGB565 (PXL_RGB(r, g, b) makes one). Coordinates outside the screen
 * are clipped.
 *
 * What Pixlpal calls in the app (export the ones you use with PXL_EXPORT):
 *   void pxl_start(void)                       once, after loading. Set the phone page here (pxl_phone_ui and
 *                                              pxl_phone_values): Pixlpal may start an app only to get its page for
 *                                              the phone, and close it again. Don't draw here.
 *   void pxl_frame(uint32_t ms, uint32_t dt)   on every second frame of the panel's (about every 18 ms, evenly): ms
 *                                              since start-up, dt since the last frame. Draw the whole screen here; it
 *                                              is shown all at once, at the next frame, so it never shows half drawn.
 *   void pxl_input(int kind, int a, int b)     the knob, a USB keyboard or mouse (PXL_IN_...)
 *   int  pxl_command(int command, int length)  a command from the app's phone page: its JSON (length bytes) is in
 *                                              the buffer pxl_inbox() returns. Return 0 if it was used.
 *   char* pxl_inbox(void)                      a PXL_INBOX_SIZE byte buffer of the app's, for pxl_command
 *   void pxl_stop(void)                        before the app closes: save what needs saving
 *   void pxl_http_done(int id, int status, int length)   (0.3) an internet request's answer is in its buffer
 *   void pxl_main(void)                        (0.4) instead of pxl_frame: the app as one loop that calls
 *                                              pxl_yield(ms) to wait (its "delay"), and returns when pxl_yield
 *                                              returns 0. Input and commands arrive inside pxl_yield. What it drew
 *                                              since the last pxl_yield is shown all at once at each pxl_yield.
 *
 * Each call into the app may run about 20 million WebAssembly instructions (roughly a second on Pixlpal). One that
 * runs longer, such as an endless loop, is stopped: Pixlpal closes the app and shows why.
 *
 * There is no C library: no printf, malloc, strlen or memcpy. Write the small helpers you need (see the examples).
 *
 * Build and pack (the WASI SDK, github.com/WebAssembly/wasi-sdk/releases):
 *   python3 tools/build.py path/to/app_folder        the folder holds app.json and the app's .c files
 */
#ifndef PIXLPAL_H
#define PIXLPAL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PXL_W 256
#define PXL_H 128

#define PXL_IMPORT(name) __attribute__((import_module("pixlpal"), import_name(name)))
#define PXL_EXPORT(name) __attribute__((export_name(name)))

#define PXL_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define PXL_BLACK  0x0000
#define PXL_WHITE  0xFFFF
#define PXL_CLEAR  (-1)        /* as a background: none, draw on what is there */

/* Fonts and alignment for pxl_text. */
enum { PXL_FONT_SMALL = 0 /* 4x6 */, PXL_FONT_NORMAL = 1 /* 6x8 */, PXL_FONT_LARGE = 2 /* 8x12 */ };
enum { PXL_LEFT = 0, PXL_CENTRE = 1, PXL_RIGHT = 2 };

/* pxl_input kinds. */
enum {
    PXL_IN_TURN = 1,        /* the knob: a = +1 clockwise, -1 back */
    PXL_IN_CLICK = 2,       /* the knob's button, a short press; a = how many in a row (1, or 2 for a double click) */
    PXL_IN_HOLD = 3,        /* the knob's button, held */
    PXL_IN_KEY_DOWN = 4,    /* a USB keyboard: a = the HID key code, b = the character (0 if none) */
    PXL_IN_KEY_UP = 5,      /* a = the HID key code */
    PXL_IN_MOUSE_MOVE = 6,  /* a = dx, b = dy */
    PXL_IN_MOUSE_WHEEL = 7, /* a = + away from the user */
    PXL_IN_MOUSE_BUTTONS = 8 /* a: bit 0 left, 1 right, 2 middle */
};

#define PXL_INBOX_SIZE 512
#define PXL_SAVE_MAX 1024

/* Drawing. */
PXL_IMPORT("fill")      void pxl_fill(int color);
PXL_IMPORT("rect")      void pxl_rect(int x, int y, int w, int h, int color);           /* filled */
PXL_IMPORT("frame")     void pxl_frame_rect(int x, int y, int w, int h, int color);     /* outline */
PXL_IMPORT("pixel")     void pxl_pixel(int x, int y, int color);
PXL_IMPORT("circle")    void pxl_circle(int x, int y, int r, int color);                /* filled */
PXL_IMPORT("triangle")  void pxl_triangle(int x0, int y0, int x1, int y1, int x2, int y2, int color);
/** Text (at most 64 characters). x is the left edge, the centre or the right edge. background: a colour for the box
 *  behind the text, or PXL_CLEAR (-1) to draw on what is there. Returns the text's left edge. */
PXL_IMPORT("text")      int  pxl_text(int x, int y, int font, int align, int color, int background, const char* text);
PXL_IMPORT("text_width") int pxl_text_width(int font, const char* text);

/* More drawing (0.3). */
PXL_IMPORT("line")       void pxl_line(int x0, int y0, int x1, int y1, int color);
PXL_IMPORT("round_rect") void pxl_round_rect(int x, int y, int w, int h, int radius, int color);   /* filled */
/** A picture: w * h RGB565 pixels, row by row, at an even address (a uint16_t array). */
PXL_IMPORT("bitmap")     void pxl_bitmap_raw(int x, int y, int w, int h, const void* pixels, int bytes);
static inline void pxl_bitmap(int x, int y, int w, int h, const uint16_t* pixels){ pxl_bitmap_raw(x, y, w, h, pixels, w * h * 2); }
/** A one-colour picture: rows of (w + 7) / 8 bytes, bit 0 of each byte the leftmost pixel. background: a colour, or
 *  PXL_CLEAR to leave the screen as it is where a bit is 0. */
PXL_IMPORT("bitmap_mono") void pxl_bitmap_mono_raw(int x, int y, int w, int h, const void* bits, int bytes, int color, int background);
static inline void pxl_bitmap_mono(int x, int y, int w, int h, const uint8_t* bits, int color, int background){
    pxl_bitmap_mono_raw(x, y, w, h, bits, ((w + 7) / 8) * h, color, background);
}

/* Time, chance. */
PXL_IMPORT("millis")    uint32_t pxl_millis(void);
PXL_IMPORT("random")    uint32_t pxl_random(void);

/* The time of day (0.3), in the owner's time zone. valid is 0 until Pixlpal has had the time from the internet. */
typedef struct {
    int32_t year, month, day;             /* 2026, 1-12, 1-31 */
    int32_t hour, minute, second;         /* 0-23 */
    int32_t weekday, yearday;             /* 0 = Sunday; 0-365 */
    int32_t utc_offset_minutes;           /* the time zone, daylight saving included */
    uint32_t unix;                        /* seconds since 1970, UTC */
    int32_t valid;
} pxl_time_t;
PXL_IMPORT("time")      int pxl_time_raw(void* out, int bytes);
static inline int pxl_time(pxl_time_t* t){ return pxl_time_raw(t, (int)sizeof(pxl_time_t)); }   /* returns valid */
/** 1 if the owner chose a 24-hour clock, 0 for 12-hour. */
PXL_IMPORT("clock_24h") int pxl_clock_24h(void);

/* Sound: notes are pairs {frequency Hz (0: a rest), milliseconds}, at most 40. Nothing plays in silent mode. */
typedef struct { int32_t hz, ms; } pxl_note_t;
PXL_IMPORT("sound")     void pxl_sound_raw(const void* notes, int bytes);
PXL_IMPORT("sound_stop") void pxl_sound_stop(void);
static inline void pxl_sound(const pxl_note_t* notes, int count){ pxl_sound_raw(notes, count * (int)sizeof(pxl_note_t)); }
/** (0.3) Speaks text (at most 200 characters) in a language ("en", "fr", "es"...), through Google's text to speech:
 *  it needs the internet, and the text goes to Google. At most once every 2 s. Returns 1 if it started. */
PXL_IMPORT("say")       int pxl_say(const char* text, const char* language);
/** (0.3) 1 while Pixlpal is in Silent Mode (sounds and speech are not played then). */
PXL_IMPORT("silent")    int pxl_silent(void);

/* The app's saved data: one block of up to PXL_SAVE_MAX bytes, kept across restarts and updates, and removed with
 * the app. pxl_save_read fills data only if a block of exactly that many bytes was saved: it returns bytes, or 0
 * (nothing saved yet, or saved with another size: keep your defaults). pxl_save_write returns bytes, or 0 if it
 * failed. Saving writes flash: save when something changes, or in pxl_stop, not every frame. */
PXL_IMPORT("save_read")  int pxl_save_read(void* data, int bytes);
PXL_IMPORT("save_write") int pxl_save_write(const void* data, int bytes);

/* The phone page. pxl_phone_ui (in pxl_start): the page's manifest and widgets, as JSON (the same format as the
 * built-in apps; widgets up to 24 KB without the indentation, manifest 2 KB). pxl_phone_values: the values the page
 * shows, as a JSON object; sent when it changes. */
PXL_IMPORT("phone_ui")     void pxl_phone_ui(const char* manifest, const char* widgets);
PXL_IMPORT("phone_values") void pxl_phone_values(const char* json);

/* Reading JSON: a phone command, or an internet answer. key is a name, or (0.3) a path through objects and arrays:
 * "current.temperature_2m", "list.0.name". Each call reads the whole text, so read only the values you need. */
PXL_IMPORT("json_int")  int pxl_json_int(const char* json, const char* key, int fallback);
/** Copies a string value (0-terminated, cut to fit). Returns its length, or -1 if there is none. */
PXL_IMPORT("json_str")  int pxl_json_str(const char* json, const char* key, char* out, int outSize);
/** (0.3) A number with decimals. */
PXL_IMPORT("json_float") float pxl_json_float(const char* json, const char* key, float fallback);
/** (0.3) How many entries the array (or object) at key has, -1 if there is none. key "" is the whole document. */
PXL_IMPORT("json_count") int pxl_json_count(const char* json, const char* key);

/* Loops, other apps, the device (0.4). */
/** For an app written as a loop (pxl_main): shows the frame drawn since the last call, passes on input and phone
 *  commands (pxl_input, pxl_command and pxl_http_done run from in here), waits ms, and returns 1; or 0 when the app is
 *  closing, and pxl_main should return. Each loop round may run about 20 million instructions. */
PXL_IMPORT("yield")       int pxl_yield(int ms);
/** 1 while a sound (or speech) is playing. */
PXL_IMPORT("sound_busy")  int pxl_sound_busy(void);
/** Opens another app by its number ("19/8" is 19, 8); this one closes. */
PXL_IMPORT("open_app")    void pxl_open_app(int group, int number);
/** Back to the app that was open before this one (the Calendar Clock if none); this one closes. */
PXL_IMPORT("open_previous_app") void pxl_open_previous_app(void);
/** Bit 0: a USB keyboard is connected; bit 1: a USB mouse. */
PXL_IMPORT("usb_state")   int pxl_usb_state(void);
/** The panel's brightness, the owner's setting, 1-100 %. Setting it keeps it, as turning the knob does. */
PXL_IMPORT("brightness")  int pxl_brightness(void);
PXL_IMPORT("set_brightness") void pxl_set_brightness(int percent);
/** What the knob does in most apps: one step brighter (direction > 0) or dimmer. */
PXL_IMPORT("brightness_step") void pxl_brightness_step(int direction);

/* Files (0.4): the app's own, kept across restarts and updates, removed with the app. Names of letters, digits, '_',
 * '-' and '.' (not first), at most 31 characters. A file up to 64 KB; all of an app's files, 256 KB. A catalogue app
 * with "dataGroup" in its app.json also has its group's folder, shared with its developer's other apps in that group:
 * names starting "group/". These are in Pixlpal's flash: keep settings and keys here, and little else, as flash is
 * small and shared by every app.
 * The card folder (0.10): names starting "card/" are the app's folder on the microSD card, for what can be fetched or
 * made again (caches, downloaded pictures, history): up to 4 MB in all, each file up to 64 KB. It may be missing: no
 * card in, another card, or the card wiped. So read it as a cache, and never keep keys or settings only there. On a
 * Pixlpal older than 0.10, a "card/" name fails (-1): fall back to a flash file or to nothing.
 * Every file is encrypted with a key of the Pixlpal's own, and opens only on it, for the app that wrote it.
 * pxl_file_read returns the bytes read (at most bytes), or -1 if there is no such file. pxl_file_write replaces the
 * file and returns bytes, or -1 (too big, or no room). Writing wears the flash: write when something changes. */
PXL_IMPORT("file_read")   int pxl_file_read(const char* name, void* data, int bytes);
PXL_IMPORT("file_write")  int pxl_file_write(const char* name, const void* data, int bytes);
PXL_IMPORT("file_remove") int pxl_file_remove(const char* name);
/** The app's files: folder "" (its own), "group/" (its group's) or "card/" (its folder on the card, 0.10), as lines of "name<TAB>bytes<TAB>time\n" (time: the
 *  last write, Unix seconds). Returns the bytes written to out, or -1. */
PXL_IMPORT("file_list")   int pxl_file_list(const char* folder, char* out, int size);

/** A searchPicker's results on the phone page: resultsJson is [{"name": "Shown", "value": ...}, ...]; error "" if
 *  none. searchId and query are the ones the search command carried. */
/** The phone page's datasets, which its list widgets name: {"datasets": {"name": [{"name": "Shown", "value": ...}]}}. */
PXL_IMPORT("phone_data")  void pxl_phone_data(const char* json);
/** A notice scrolled along Pixlpal's status bar (120 characters, once a second at most). */
PXL_IMPORT("status_text") void pxl_status_text(const char* text, int color);
/** A message of the app's own to its phone page (a JSON object, up to 4 KB), such as a file in pieces (247). */
PXL_IMPORT("phone_send")  void pxl_phone_send(const char* json);
PXL_IMPORT("phone_search") void pxl_phone_search(const char* searchId, const char* query, const char* resultsJson, const char* error);

/* The internet (0.3). An app reaches only the hosts its app.json lists in "net" (["api.example.com",
 * "*.example.org"]), over https. Owners see that list in the Pixlpal Store, and Meterbit reviews it.
 *
 * (0.5) "http://host" in "net": that host over plain http too, for a service that has no https (the Pixlpal Store tells
 * owners it isn't encrypted). POST is https only. "ownerNet": true: the app may also reach sites its owner chooses,
 * such as an RSS feed or a site to watch. When a phone command of the app's carries an address the app may not reach
 * yet, the phone app asks the owner, and Pixlpal keeps the sites they allow (up to 16) where the app can't change
 * them; the owner sees and removes them on the app's page in the Pixlpal Store. A request to a site not allowed (yet)
 * returns PXL_HTTP_NOT_ALLOWED.
 *
 * pxl_http_get starts a request and returns at once: its number (1 and up), or a reason it didn't start (PXL_HTTP_...).
 * Pixlpal fetches the answer while the app keeps drawing, puts it in buffer, and then calls the app's
 * pxl_http_done(id, status, length). status is the HTTP status (200...), PXL_HTTP_FAILED (no answer) or
 * PXL_HTTP_TOO_BIG (the start of the answer is in buffer). If there is room, a 0 follows the answer, so text can be
 * read as a string. Keep buffer untouched until pxl_http_done. A buffer outside the app's memory stops the app, as
 * any bad pointer does.
 *
 * headers: "" or lines of "Name: value" (at most 4), such as "X-Api-Key: abc". One request at a time, at most 30 a
 * minute, answers of up to 64 KB, a POST body of up to 8 KB. An API key the owner typed on the phone page can go in a
 * header or the URL: it only ever reaches the hosts the app lists. */
enum { PXL_HTTP_BUSY = -1, PXL_HTTP_NOT_ALLOWED = -2, PXL_HTTP_BAD = -3, PXL_HTTP_OFFLINE = -4, PXL_HTTP_TOO_OFTEN = -5 };
enum { PXL_HTTP_FAILED = -1, PXL_HTTP_TOO_BIG = -2 };
PXL_IMPORT("http_request") int pxl_http_request_raw(int method, const char* url, const char* headers, const void* body,
                                                    int bodyBytes, void* buffer, int bufferSize);
static inline int pxl_http_get(const char* url, const char* headers, void* buffer, int bufferSize){
    return pxl_http_request_raw(0, url, headers, 0, 0, buffer, bufferSize);
}
static inline int pxl_http_post(const char* url, const char* headers, const void* body, int bodyBytes, void* buffer, int bufferSize){
    return pxl_http_request_raw(1, url, headers, body, bodyBytes, buffer, bufferSize);
}

/* Pictures (0.5): PNG, JPEG (baseline) or SVG bytes, such as an internet answer or a file, decoded by Pixlpal. A PNG
 * or JPEG is at most 512 x 512 pixels, any of them at most 256 KB. A picture is fitted into the box: a PNG or JPEG
 * enlarged by the largest whole factor that fits (pixel art stays sharp) or reduced by the smallest whole divisor,
 * an SVG drawn at the largest size that fits; centred, its shape kept. The results are width << 16 | height (what
 * was drawn), or 0 if it isn't a picture Pixlpal can decode. */
/** Draws a picture fitted into the box (at most 512 x 256), over background where it is transparent. */
PXL_IMPORT("image")        int pxl_image(int x, int y, int w, int h, const void* data, int bytes, int background);
/** The picture's own size, from its header (an SVG's from its markup). */
PXL_IMPORT("image_size")   int pxl_image_size(const void* data, int bytes);
/** The picture fitted into a box of w x h (at most 256 x 256) as pxl_image fits it, as RGBA rows (4 bytes a pixel:
 *  red, green, blue, alpha) into out, not drawn: for an app that keeps it, or blends it over what it draws. 0 if
 *  out is smaller than its width * height * 4 bytes. */
PXL_IMPORT("image_pixels") int pxl_image_pixels(const void* data, int bytes, int w, int h, void* out, int outBytes);
static inline int pxl_image_w(int result){ return result >> 16; }
static inline int pxl_image_h(int result){ return result & 0xFFFF; }

/* Tasks (0.6): work that waits (an internet request, a slow file) without stopping the app's own loop. A task runs
 * fn(arg) with stack (a region of the app's memory, at least 4 KB, 16-byte aligned; it must stay valid until fn
 * returns) as its C stack. At most three at a time; start them from the app's main code (not from a task).
 *
 * A task and the app's main code take turns: never both at once, so they share data without locks. The turn changes
 * only while one of them waits: the main code in pxl_yield (or between frames), a task in pxl_task_wait. So a task
 * should wait now and then (while its request is out, or every few thousand items of work): a task that runs about
 * a second without waiting stops the app. pxl_task_wait returns 0 when the app is closing: the task should return.
 * Tasks draw like the main code does, but their drawing shows with the main code's next frame. Internet answers still
 * arrive through pxl_http_done, in the main code. */
PXL_IMPORT("task_start") int pxl_task_start(void (*fn)(void* arg), void* arg, void* stack, int stackBytes);
PXL_IMPORT("task_wait")  int pxl_task_wait(int ms);
/** 0 in the app's main code, the task's number (1, 2) in a task. */
PXL_IMPORT("task_id")    int pxl_task_id(void);

/* Tickers (0.7): text scrolled right to left across a strip of the screen by Pixlpal itself, as its built-in apps'
 * tickers are. It moves on evenly, one pixel every speed ms (10 to 1000, in step with the panel's frames), whatever
 * the app is doing meanwhile: waiting for an internet answer, a long redraw. (Scrolling an app draws itself moves
 * only when the app waits.) The strip is w pixels from (x, y), the font's height tall; the text comes in from the
 * right and leaves at the left, passes times (1 to 1000). Up to 1000 characters, ' ' to '~'.
 *
 * A ticker is known by its position (x, y): a new text at the same place replaces it. An app has up to 4. Don't
 * draw over the strip while it scrolls (what the app draws there shows over the ticker until its next step). It
 * pauses while the app is paused and ends when the app closes.
 * pxl_ticker returns 1 if it started, 0 if not (a bad strip, 4 already, or none of Pixlpal's scrolling free): then
 * the app can draw the text itself. */
PXL_IMPORT("ticker")        int  pxl_ticker(int x, int y, int w, int font, int color, int background, int speed,
                                            int passes, const char* text);
/** 1 while the app's ticker at (x, y) is still scrolling: 0 once it has gone through all its passes. */
PXL_IMPORT("ticker_active") int  pxl_ticker_active(int x, int y);
/** Stops the app's ticker at (x, y) and clears its strip to its background. */
PXL_IMPORT("ticker_stop")   void pxl_ticker_stop(int x, int y);

/* Sharing what the app knows (0.9), for Pixlpal's assistant and morning briefing: topic "weather" or "news", a JSON
 * object of at most 2048 bytes, replacing what was shared before (by any app). At most once a minute; returns 1 if
 * taken. Pixlpal keeps it over a restart. The shapes it reads:
 *   weather  {"place": "Lagos", "units": "C", "now": {"temp": 29, "text": "Partly cloudy"},
 *             "today": {"high": 32, "low": 25, "rain": 40, "text": "Showers later"}}
 *   news     {"headlines": [{"title": "...", "source": "BBC"}, ...]}   (up to about 8)
 */
PXL_IMPORT("share")       int pxl_share(const char* topic, const char* json);

/* TCP connections (0.8): plain TCP to the hosts the app may reach (app.json's "net", and with "ownerNet" the sites its
 * owner allows), on any port: a device on the owner's network that speaks Modbus TCP, MQTT or its own protocol. A host
 * in "net" is written as for requests ("broker.example.com"); TCP is never encrypted. Nothing waits:
 *   pxl_tcp_open(host, port)  starts connecting (the name is looked up meanwhile) and returns a handle (1 and up), or
 *                             PXL_TCP_BUSY (4 open already), _NOT_ALLOWED, _BAD or _TOO_OFTEN (20 opens a minute);
 *   pxl_tcp_state(h)          PXL_TCP_CONNECTING, PXL_TCP_OPEN, or why it isn't: PXL_TCP_CLOSED (the other side
 *                             closed, or the connection broke), _NO_HOST, _REFUSED, _TIMEOUT (8 s), _FAILED;
 *   pxl_tcp_send(h, data, n)  the bytes it took (up to 8 KB; 0 if there's no room now: send the rest later);
 *   pxl_tcp_recv(h, buf, n)   the bytes that have arrived (0: none yet), or PXL_TCP_CLOSED;
 *   pxl_tcp_close(h)          closes it. The app's connections close when it closes.
 * pxl_mqtt.h (an MQTT 3.1.1 client) and pxl_modbus.h (Modbus TCP, and Solarman data loggers) are built on these. */
enum { PXL_TCP_CONNECTING = 0, PXL_TCP_OPEN = 1, PXL_TCP_BUSY = -1, PXL_TCP_NOT_ALLOWED = -2, PXL_TCP_BAD = -3,
       PXL_TCP_TOO_OFTEN = -5, PXL_TCP_FAILED = -6, PXL_TCP_CLOSED = -10, PXL_TCP_NO_HOST = -11, PXL_TCP_REFUSED = -12,
       PXL_TCP_TIMEOUT = -13 };
PXL_IMPORT("tcp_open")      int  pxl_tcp_open(const char* host, int port);
PXL_IMPORT("tcp_state")     int  pxl_tcp_state(int handle);
PXL_IMPORT("tcp_send")      int  pxl_tcp_send(int handle, const void* data, int length);
PXL_IMPORT("tcp_recv")      int  pxl_tcp_recv(int handle, void* buffer, int size);
PXL_IMPORT("tcp_close")     void pxl_tcp_close(int handle);

/* Screen transitions (0.11): the next frame the app shows comes in with the effect the owner chose for Pixlpal
 * (System > Display > Screen transitions on the phone: a fade, wipes, pushes, ...), from the screen that was. Call it
 * when the screen changes to something new (the next page, picture or story), not on every frame. Pixlpal waits for
 * the effect (200 ms to 2 s) before the app's next frame; nothing happens if the owner turned transitions off.
 * Set "api" in app.json to "0.11" to use it. */
PXL_IMPORT("transition")  void pxl_transition(void);

/* Focus sounds and the mixer (0.12). Pixlpal makes the sound; the app only asks for it, so it costs the app nothing.
 * The app's first pxl_ambient or pxl_mix opens a sound session: from then on its pxl_sound notes and pxl_say words
 * also go through the mixer (words after the tones already queued, the focus sound fading for them), and the session
 * plays in Silent mode, as a sound the person chose in the app (Silent mode is for notifications). Everything stops
 * when the app closes: an installed app never plays off the screen. Set "api" in app.json to "0.12" to use these. */
enum { PXL_AMB_OFF = 0, PXL_AMB_RAIN, PXL_AMB_CAFE, PXL_AMB_BROWN, PXL_AMB_PINK, PXL_AMB_WHITE, PXL_AMB_OCEAN,
       PXL_AMB_FIRE };
/** Fades to a focus sound (made on Pixlpal as it plays: rain, a cafe, brown, pink or white noise, the sea, a
 *  fireplace) at level 1-10; PXL_AMB_OFF or level 0 fades it out. Returns 1 if accepted. */
PXL_IMPORT("ambient")   int pxl_ambient(int kind, int level);
#define PXL_MIX_QUEUE 1   /* a melody: after the tones queued (a newer one replaces one waiting); without it, a tone at once */
#define PXL_MIX_SOFT  2   /* each note rings and fades like a music box (melodies) */
/** Notes into the mixer at volume 1-10: a tone (at once, up to 12 notes; one held up over 0.7 s behind words is
 *  dropped, as a late "3, 2, 1" is worse than none) or, with PXL_MIX_QUEUE, a melody (up to 64 notes). Returns the
 *  notes taken, 0 if none. */
PXL_IMPORT("mix")       int pxl_mix_raw(const void* notes, int bytes, int volume, int flags);
static inline int pxl_mix(const pxl_note_t* notes, int count, int volume, int flags){
    return pxl_mix_raw(notes, count * (int)sizeof(pxl_note_t), volume, flags);
}
/** Bit 0: a melody is playing or waiting; bit 1: words are waiting, being fetched or spoken. */
PXL_IMPORT("mix_state") int pxl_mix_state(void);

/* The microphones (0.12): the room's loudness only, never the sound itself, for sound meters, noise lights and clap
 * triggers. Needs "permissions": ["micLevel"] (or, from 0.13, "micRaw") in app.json (shown on the phone before the app installs). While the app
 * listens, Pixlpal shows a red microphone light (on the status bar, or a small red dot near the top-right corner of a
 * full-screen app, drawn on top of the app's pixels); it stops when the app closes. */
enum { PXL_MIC_STARTING = -1, PXL_MIC_NOT_ALLOWED = -2, PXL_MIC_UNAVAILABLE = -3 };
/** The level in dB SPL x 10 (approximate, uncalibrated: 655 is 65.5 dB), the energy averaged since the last call, so
 *  nothing is missed between calls (the meter measures every 100 ms; calling more often repeats the last value).
 *  Starts listening at the first call: PXL_MIC_STARTING until the first 100 ms. PXL_MIC_NOT_ALLOWED without the
 *  permission, PXL_MIC_UNAVAILABLE if the microphones can't be had. */
PXL_IMPORT("mic_level") int pxl_mic_level(void);

/* Playback (0.13): long audio through Pixlpal's player (MP3, AAC/M4A, FLAC, Ogg Vorbis, Opus, WAV): music, radio,
 * podcasts. Nothing waits: a start returns at once and the player connects meanwhile; follow it with pxl_play_status.
 * The player has the speakers while it plays: the app's notes, mixer and speech are silent until pxl_play_stop. The
 * owner chose to play it, so it plays in Silent Mode too. It stops when the app closes.
 *   pxl_play_url(url)    a stream or file (http/https; PLS, M3U and HLS playlists too) from a host the app may reach, as
 *                        its requests ("net", and with "ownerNet" the sites its owner allows). Returns 1, or
 *                        PXL_PLAY_NOT_ALLOWED, PXL_PLAY_BAD, PXL_PLAY_OFFLINE. A playlist or a redirect may lead on to
 *                        other hosts (radio stations' often do).
 *   pxl_play_file(path)  a file of the owner's ("sd/Music/song.mp3"), with "userFiles". Returns 1, or
 *                        PXL_PLAY_NOT_ALLOWED, PXL_PLAY_BAD, PXL_PLAY_MISSING (no such file, or the drive isn't in).
 * A new start replaces what plays. Set "api" in app.json to "0.13" to use these. */
enum { PXL_PLAY_STOPPED = 0, PXL_PLAY_CONNECTING = 1, PXL_PLAY_PLAYING = 2, PXL_PLAY_PAUSED = 3, PXL_PLAY_ENDED = 4,
       PXL_PLAY_FAILED = 5 };
enum { PXL_PLAY_NOT_ALLOWED = -2, PXL_PLAY_BAD = -3, PXL_PLAY_OFFLINE = -4, PXL_PLAY_MISSING = -6 };
typedef struct {
    int32_t state;              /* PXL_PLAY_... */
    int32_t position, duration; /* seconds; duration 0 for a stream */
    int32_t bitrate;            /* bits a second */
    char title[64];             /* the file's tags or the stream's title, "" until known */
    char artist[48];            /* the file's tags or the station's name */
} pxl_play_t;
PXL_IMPORT("play_url")    int  pxl_play_url(const char* url);
PXL_IMPORT("play_file")   int  pxl_play_file(const char* path);
/** Pauses, or goes on if paused. */
PXL_IMPORT("play_pause")  void pxl_play_pause(void);
/** Stops; the app's own sounds play again. */
PXL_IMPORT("play_stop")   void pxl_play_stop(void);
/** To a second of a file (not a stream). */
PXL_IMPORT("play_seek")   void pxl_play_seek(int seconds);
PXL_IMPORT("play_status") int  pxl_play_status_raw(void* out, int bytes);
static inline int pxl_play_status(pxl_play_t* s){ return pxl_play_status_raw(s, (int)sizeof(pxl_play_t)); }   /* returns state */
/** The device volume, 0-21: the owner's setting, which the knob changes. Setting it keeps it, as the knob does. */
PXL_IMPORT("volume")      int  pxl_volume(void);
PXL_IMPORT("set_volume")  void pxl_set_volume(int volume);

/* The owner's files (0.13): the microSD card ("sd/...") and the USB drive ("usb/...") as the owner keeps them, for
 * music and photo players, readers and recorders. Needs "permissions": ["userFiles"] in app.json; an app with it can't
 * have "net", "ownerNet" or "dataGroup", and can't use pxl_say or pxl_share: nothing it reads can leave Pixlpal.
 *   Paths go down from a drive's root: "sd/Music/Album/01.mp3". No "..", no hidden names (starting with '.'), and
 *   never into Pixlpal's own folder ("pixlpal") or "System Volume Information" (PXL_USER_BAD). Names are as the drive
 *   has them (long names too); FAT32 drives only.
 *   The app reads anything else there, and writes only in its own folder: "Pixlpal Apps/<its id>" on each drive,
 *   which the owner can open on a computer. pxl_user_write and pxl_user_remove take "sd/name" or "usb/name" for a
 *   file there (names of letters, digits, ' ', '_', '-' and '.', not first, up to 63 characters); read it back as
 *   "sd/Pixlpal Apps/<its id>/name". Files are as written (not encrypted): don't keep keys there.
 *   pxl_user_list(folder, start, out, size)  the folder's entries from the start-th on, as lines
 *       "name<TAB>bytes<TAB>time<TAB>F
" (D for a folder; time: the last write, Unix seconds). Folder "" lists the
 *       drives that are in ("sd", "usb"). Returns the bytes written to out (a list that doesn't fit is cut at a line:
 *       call again with start past the lines you got), or a PXL_USER_ reason.
 *   pxl_user_size(path)                       the file's size, or a reason.
 *   pxl_user_read(path, offset, data, bytes)  up to bytes (64 KB) from offset: the bytes read, 0 past the end.
 *   pxl_user_write(name, data, bytes, flags)  replaces the file, or adds to its end with PXL_USER_APPEND; up to 64 KB a
 *       call, a file up to 64 MB, and 32 MB of the card always left free. Returns bytes, or a reason.
 *   pxl_user_remove(name)                     0, or a reason.
 * A card or drive taken out mid-way: calls return PXL_USER_MISSING until it is back. */
enum { PXL_USER_MISSING = -1, PXL_USER_NOT_ALLOWED = -2, PXL_USER_BAD = -3, PXL_USER_FULL = -4, PXL_USER_FAILED = -5 };
#define PXL_USER_APPEND 1
PXL_IMPORT("user_list")   int pxl_user_list(const char* folder, int start, char* out, int size);
PXL_IMPORT("user_size")   int pxl_user_size(const char* path);
PXL_IMPORT("user_read")   int pxl_user_read(const char* path, int offset, void* data, int bytes);
PXL_IMPORT("user_write")  int pxl_user_write(const char* name, const void* data, int bytes, int flags);
PXL_IMPORT("user_remove") int pxl_user_remove(const char* name);

/* The microphones' sound (0.13): for tuners, clap and whistle detectors, visualisers, recorders and voice notes kept
 * on the card. Needs "permissions": ["micRaw"] in app.json; as with "userFiles", such an app can't have the internet,
 * a "dataGroup", pxl_say or pxl_share, so what it hears stays on Pixlpal. The microphone light shows while it listens.
 * Both microphones mixed, 16 kHz, 16-bit, no automatic gain (pxl_mic_level then comes from the same sound). Pixlpal
 * keeps the last second for the app: read at least that often, or the oldest samples are lost. What the speakers play
 * is heard too (there is no echo cancelling here). */
/** The oldest samples not read yet, up to count. Returns how many (0: none since the last call), or PXL_MIC_NOT_ALLOWED,
 *  PXL_MIC_UNAVAILABLE. The first call starts listening. */
PXL_IMPORT("mic_read")  int pxl_mic_read_raw(void* out, int bytes);
static inline int pxl_mic_read(int16_t* out, int count){ return pxl_mic_read_raw(out, count * 2); }
/** The spectrum since the last call (energy averaged over each 32 ms meanwhile) as count bands (1-64) spaced evenly
 *  on a log scale from 50 Hz to 8 kHz, each 0-255: 0 is -96 dBFS or less, 255 is 0 dBFS (a full-scale tone in the
 *  band). Returns count, or PXL_MIC_STARTING (before the first 32 ms), _NOT_ALLOWED, _UNAVAILABLE. */
PXL_IMPORT("mic_bands") int pxl_mic_bands(uint8_t* out, int count);

/* A line in Pixlpal's log (the serial monitor). */
PXL_IMPORT("log")       void pxl_log(const char* text);

/* Colour helpers. */
static inline uint16_t pxl_blend(uint16_t a, uint16_t b, float t){
    if (t <= 0) return a;
    if (t >= 1) return b;
    const int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
    const int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
    const int r = ar + (int)((br - ar) * t + ((br - ar) * t >= 0 ? 0.5f : -0.5f));
    const int g = ag + (int)((bg - ag) * t + ((bg - ag) * t >= 0 ? 0.5f : -0.5f));
    const int bl = ab + (int)((bb - ab) * t + ((bb - ab) * t >= 0 ? 0.5f : -0.5f));
    return (uint16_t)((r << 11) | (g << 5) | bl);
}
static inline uint16_t pxl_dim(uint16_t c, uint8_t level){
    const int r = ((c >> 11) & 31) * level / 255, g = ((c >> 5) & 63) * level / 255, b = (c & 31) * level / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
}

#ifdef __cplusplus
}
#endif

#endif
