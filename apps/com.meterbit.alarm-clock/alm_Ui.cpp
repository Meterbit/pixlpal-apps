// Alarm Clock's screens, the whole 256 x 128 panel.
#include "alm_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char* const DAY_NAMES[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char* const DAY_SHORT[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char* const MONTHS[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September",
                                       "October", "November", "December"};

static const uint16_t BELL_GOLD = MTB_KIT_RGB(255, 190, 40);

// Night colours: red, dimmer at each level, and a dimmer red still for the small lines.
static uint16_t night_Red(uint8_t level, bool small){
    static const uint8_t r[3] = {150, 80, 36};
    uint8_t v = r[(level < 1 ? 1 : level > 3 ? 3 : level) - 1];
    if (small) v = (uint8_t)(v * 2 / 3);
    return MTB_KIT_RGB(v, 0, 0);
}

// A bell hung from (px, py), swung by @p angle (radians), @p s tall-ish. Drawn from triangles so it can swing.
static void bell(int px, int py, float s, float angle, uint16_t c){
    const float ca = cosf(angle), sa = sinf(angle);
    auto P = [&](float x, float y, int16_t& ox, int16_t& oy){ ox = (int16_t)lroundf(px + x * s * ca - y * s * sa); oy = (int16_t)lroundf(py + x * s * sa + y * s * ca); };
    auto quad = [&](float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3){
        int16_t ax, ay, bx, by, cx, cy, dx, dy;
        P(x0, y0, ax, ay); P(x1, y1, bx, by); P(x2, y2, cx, cy); P(x3, y3, dx, dy);
        mtb_Panel_Fill_Triangle(ax, ay, bx, by, cx, cy, c);
        mtb_Panel_Fill_Triangle(ax, ay, cx, cy, dx, dy, c);
    };
    auto disc = [&](float x, float y, float r){ int16_t ox, oy; P(x, y, ox, oy); mtb_Panel_Fill_Circle(ox, oy, (int16_t)lroundf(r * s), c); };
    disc(0, 0.10f, 0.10f);                                          // the loop on top
    disc(0, 0.50f, 0.34f);                                          // the dome
    quad(-0.34f, 0.50f, 0.34f, 0.50f, 0.52f, 1.05f, -0.52f, 1.05f); // the body
    quad(-0.64f, 1.02f, 0.64f, 1.02f, 0.64f, 1.16f, -0.64f, 1.16f); // the rim
    disc(0, 1.30f, 0.14f);                                          // the clapper
}

// A small still bell for text lines, 11 x 11 from (x - 5, y): filled when on, an outline crossed out when off.
static void small_Bell(int x, int y, uint16_t c, bool filled){
    if (filled){
        mtb_Panel_Fill_Rect((int16_t)x, (int16_t)y, (int16_t)x, (int16_t)y, c);
        mtb_Panel_Fill_Circle((int16_t)x, (int16_t)(y + 4), 3, c);
        mtb_Panel_Fill_Rect((int16_t)(x - 3), (int16_t)(y + 4), (int16_t)(x + 3), (int16_t)(y + 6), c);
        mtb_Panel_Fill_Rect((int16_t)(x - 4), (int16_t)(y + 7), (int16_t)(x + 4), (int16_t)(y + 7), c);
        mtb_Panel_Fill_Rect((int16_t)(x - 5), (int16_t)(y + 8), (int16_t)(x + 5), (int16_t)(y + 8), c);
        mtb_Panel_Fill_Rect((int16_t)(x - 1), (int16_t)(y + 9), (int16_t)(x + 1), (int16_t)(y + 10), c);
        return;
    }
    mtb_Panel_Draw_Circle((int16_t)x, (int16_t)(y + 4), 3, c);
    mtb_Panel_Fill_Rect((int16_t)(x - 3), (int16_t)(y + 4), (int16_t)(x + 3), (int16_t)(y + 7), BLACK);
    mtb_Panel_Draw_VLine((int16_t)(x - 3), (int16_t)(y + 4), (int16_t)(y + 7), c);
    mtb_Panel_Draw_VLine((int16_t)(x + 3), (int16_t)(y + 4), (int16_t)(y + 7), c);
    mtb_Panel_Draw_HLine((int16_t)(y + 8), (int16_t)(x - 5), (int16_t)(x + 5), c);
    mtb_Panel_Fill_Rect((int16_t)x, (int16_t)(y + 9), (int16_t)x, (int16_t)(y + 10), c);
    mtb_Panel_Draw_Line((int16_t)(x - 5), (int16_t)(y + 10), (int16_t)(x + 5), (int16_t)y, c);
}

// The time in segments, centred on cx: "7:05" or "17:05" (and AM/PM to the right in 12-hour time).
static void big_Time(int cx, int y, int w, int h, int t, uint16_t minute, bool h24, uint16_t c, uint16_t ghost, bool colon){
    int hour = minute / 60, mins = minute % 60;
    const char* ampm = nullptr;
    if (!h24){ ampm = hour < 12 ? "AM" : "PM"; hour %= 12; if (!hour) hour = 12; }
    const int gap = t + 2, colonW = t + 6;
    const int digits = hour >= 10 ? 4 : 3;
    const int ampmW = ampm ? 14 : 0;
    const int total = digits * w + (digits - 1) * gap + colonW + gap + ampmW;
    int x = cx - total / 2;
    if (hour >= 10){ mtb_Kit_Segment_Digit((int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)t, hour / 10, c, ghost); x += w + gap; }
    mtb_Kit_Segment_Digit((int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)t, hour % 10, c, ghost); x += w + gap / 2;
    if (colon){
        const int r = t / 2 + 1, mx = x + colonW / 2;
        mtb_Panel_Fill_Circle((int16_t)mx, (int16_t)(y + h * 3 / 10), (int16_t)r, c);
        mtb_Panel_Fill_Circle((int16_t)mx, (int16_t)(y + h * 7 / 10), (int16_t)r, c);
    }
    x += colonW + gap / 2;
    mtb_Kit_Segment_Digit((int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)t, mins / 10, c, ghost); x += w + gap;
    mtb_Kit_Segment_Digit((int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (int16_t)t, mins % 10, c, ghost); x += w + 4;
    if (ampm) mtb_Kit_Text((int16_t)x, (int16_t)(y + 1), Terminal6x8, c, ampm);
}

static void date_Text(const Alm_View_t& v, char* t, size_t n){
    snprintf(t, n, "%s %u %s", DAY_NAMES[v.weekday % 7], v.day, MONTHS[(v.month + 11) % 12]);
}

// The line under the date: the next alarm, a skip, a missed alarm, or none.
static void next_Line(const Alm_View_t& v, int y, uint16_t c, uint16_t bellC){
    char t[96], a[16], u[24];
    if (v.missed >= 0){
        alm_Time_Text(v.missedMinute, v.h24, a, sizeof(a));
        const char* label = v.s->alarms[v.missed].label;
        snprintf(t, sizeof(t), label[0] ? "Missed %s  %s" : "Missed %s", a, label);
        char f[64]; mtb_Kit_Fit(f, sizeof(f), Terminal6x8, t, 220);
        const int w = mtb_Kit_Text_Width(Terminal6x8, f);
        const uint16_t red = v.night ? c : KIT_RED;
        small_Bell(128 - (w + 14) / 2 + 4, y - 1, red, true);
        mtb_Kit_Text((int16_t)(128 - (w + 14) / 2 + 14), (int16_t)y, Terminal6x8, red, f);
        return;
    }
    if (v.next < 0){
        snprintf(t, sizeof(t), v.skipping ? "Next alarm skipped" : "No alarms on");
        const int w = mtb_Kit_Text_Width(Terminal6x8, t);
        small_Bell(128 - (w + 14) / 2 + 4, y - 1, c, false);
        mtb_Kit_Text((int16_t)(128 - (w + 14) / 2 + 14), (int16_t)y, Terminal6x8, c, t);
        return;
    }
    alm_Time_Text(v.s->alarms[v.next].minute, v.h24, a, sizeof(a));
    alm_Until_Text(v.nextAway, u, sizeof(u));
    if (v.nextAway == 0) snprintf(t, sizeof(t), "Next %s now", a);
    else if (v.nextAway >= 1440) snprintf(t, sizeof(t), "Next %s %s, in %s", DAY_SHORT[(v.weekday + (v.minute + v.nextAway) / 1440) % 7], a, u);
    else snprintf(t, sizeof(t), "Next %s in %s", a, u);
    const int w = mtb_Kit_Text_Width(Terminal6x8, t);
    small_Bell(128 - (w + 14) / 2 + 4, y - 1, bellC, true);
    mtb_Kit_Text((int16_t)(128 - (w + 14) / 2 + 14), (int16_t)y, Terminal6x8, c, t);
    if (v.skipping){
        char s[48], b[16];
        alm_Time_Text(v.skipMinute, v.h24, b, sizeof(b));
        snprintf(s, sizeof(s), "skipping %s %s", DAY_SHORT[v.skipWeekday % 7], b);
        mtb_Kit_Text_Centre(128, (int16_t)(y + 10), Terminal4x6, c, s);
    }
}

// How many alarms are on: little bells in the top right corner.
static void corner_Bells(const Alm_View_t& v, uint16_t c){
    int on = 0;
    for (int i = 0; i < ALM_COUNT; i++) if (v.s->alarms[i].used && v.s->alarms[i].on) on++;
    for (int i = 0; i < on && i < 8; i++) small_Bell(249 - i * 13, 3, c, true);
}

static void clock(const Alm_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    char t[48];
    date_Text(v, t, sizeof(t));
    if (v.night){
        const uint8_t lv = v.s->nightLevel;
        const uint16_t red = night_Red(lv, false), dim = night_Red(lv, true);
        big_Time(128, 14, 40, 66, 8, v.minute, v.h24, red, BLACK, true);
        mtb_Kit_Text_Centre(128, 88, Terminal6x8, dim, t);
        next_Line(v, 106, dim, dim);
        corner_Bells(v, dim);
        return;
    }
    big_Time(128, 8, 40, 68, 8, v.minute, v.h24, KIT_TEXT, BLACK, true);
    mtb_Kit_Text_Centre(128, 84, Terminal8x12, KIT_CYAN, t);
    next_Line(v, 104, KIT_LABEL, BELL_GOLD);
    corner_Bells(v, BELL_GOLD);
}

static void wait_Time(const Alm_View_t& v){
    (void)v;
    mtb_Panel_Fill_Screen(BLACK);
    bell(128, 14, 34.0f, 0, KIT_DIM);
    mtb_Kit_Text_Centre(128, 70, Terminal8x12, KIT_TEXT, "Waiting for the time");
    mtb_Kit_Text_Centre(128, 90, Terminal6x8, KIT_LABEL, "Alarms ring once Pixlpal knows the time.");
    mtb_Kit_Text_Centre(128, 104, Terminal6x8, KIT_LABEL, "Check the Wi-Fi on the phone.");
}

static void list(const Alm_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    const uint16_t ink = v.night ? night_Red(v.s->nightLevel, false) : KIT_TEXT;
    const uint16_t soft = v.night ? night_Red(v.s->nightLevel, true) : KIT_LABEL;
    const uint16_t gold = v.night ? ink : BELL_GOLD;
    mtb_Kit_Text(6, 2, Terminal6x8, v.night ? ink : KIT_CYAN, "ALARMS");
    mtb_Kit_Text_Right(250, 2, Terminal4x6, soft, "press: on/off  hold: back");
    int rows[ALM_COUNT], n = 0;
    for (int i = 0; i < ALM_COUNT; i++) if (v.s->alarms[i].used) rows[n++] = i;
    if (!n){
        bell(128, 30, 26.0f, 0, KIT_DIM);
        mtb_Kit_Text_Centre(128, 76, Terminal8x12, ink, "No alarms yet");
        mtb_Kit_Text_Centre(128, 96, Terminal6x8, soft, "Set them up in the Pixlpal app.");
        return;
    }
    const int pitch = n > 6 ? 14 : 17, top = 14;
    for (int r = 0; r < n; r++){
        const Alm_Alarm_t& a = v.s->alarms[rows[r]];
        const int y = top + r * pitch;
        const bool sel = r == v.cursor;
        if (sel) mtb_Panel_Fill_Round_Rect(2, (int16_t)(y - 1), 253, (int16_t)(y + pitch - 3), 3, v.night ? MTB_KIT_RGB(30, 0, 0) : MTB_KIT_RGB(28, 40, 60));
        const uint16_t bg = sel ? (v.night ? MTB_KIT_RGB(30, 0, 0) : MTB_KIT_RGB(28, 40, 60)) : BLACK;
        const uint16_t rowInk = a.on ? ink : (v.night ? soft : KIT_DIM);
        small_Bell(12, y + (pitch - 14) / 2, a.on ? gold : (v.night ? soft : KIT_DIM), a.on != 0);
        char t[48], d[32], l[40];
        alm_Time_Text(a.minute, v.h24, t, sizeof(t));
        const int ty = y + (pitch - 12) / 2 - 1;
        mtb_Kit_Text(22, (int16_t)ty, Terminal8x12, rowInk, t, bg);
        alm_Days_Text(a, d, sizeof(d));
        mtb_Kit_Text(92, (int16_t)(ty + 3), Terminal6x8, a.on ? soft : rowInk, d, bg);
        mtb_Kit_Fit(l, sizeof(l), Terminal6x8, a.label[0] ? a.label : alm_Sound_Name(a.sound), 250 - 172);
        mtb_Kit_Text_Right(250, (int16_t)(ty + 3), Terminal6x8, rowInk, l, bg);
        (void)sel;
    }
}

static void skip(const Alm_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    const uint16_t ink = v.night ? night_Red(v.s->nightLevel, false) : KIT_TEXT;
    const uint16_t soft = v.night ? night_Red(v.s->nightLevel, true) : KIT_LABEL;
    char t[64], a[16];
    if (v.undoSkip){
        alm_Time_Text(v.skipMinute, v.h24, a, sizeof(a));
        snprintf(t, sizeof(t), "Ring %s %s after all?", DAY_SHORT[v.skipWeekday % 7], a);
    } else if (v.next >= 0){
        alm_Time_Text(v.s->alarms[v.next].minute, v.h24, a, sizeof(a));
        const uint32_t days = (v.minute + v.nextAway) / 1440;
        static const char* const OWN[7] = {"Sunday's", "Monday's", "Tuesday's", "Wednesday's", "Thursday's", "Friday's", "Saturday's"};
        snprintf(t, sizeof(t), "Skip %s %s alarm?", days == 0 ? "today's" : days == 1 ? "tomorrow's" : OWN[(v.weekday + days) % 7], a);
    } else snprintf(t, sizeof(t), "No alarm to skip");
    bell(128, 8, 30.0f, 0, v.night ? soft : (v.undoSkip ? BELL_GOLD : KIT_DIM));
    if (!v.undoSkip && v.next >= 0) for (int k = -1; k <= 1; k++) mtb_Panel_Draw_Line((int16_t)(106 + k), 52, (int16_t)(150 + k), 10, v.night ? ink : KIT_RED);
    mtb_Kit_Text_Centre(128, 64, Terminal8x12, ink, t);
    if (!v.undoSkip && v.next >= 0 && v.s->alarms[v.next].label[0]) mtb_Kit_Text_Centre(128, 80, Terminal6x8, soft, v.s->alarms[v.next].label);
    mtb_Kit_Text_Centre(128, 104, Terminal6x8, soft, v.next >= 0 || v.undoSkip ? "press: yes    turn or hold: no" : "press to go back");
}

static void ring(const Alm_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    // Two bells swinging in turn, faster at first glance than a pendulum: a ringing shake.
    const float ph = (float)(v.animMs % 600) / 600.0f * 6.2831853f;
    const float sw = 0.38f * sinf(ph);
    bell(32, 10, 30.0f, sw, BELL_GOLD);
    bell(224, 10, 30.0f, -sw, BELL_GOLD);
    // Little ring marks beside the bells, flashing.
    if ((v.animMs / 300) % 2 == 0){
        for (int side = 0; side < 2; side++){
            const int x = side ? 224 : 32, d = side ? 1 : -1;
            mtb_Panel_Draw_Line((int16_t)(x + d * 24), 18, (int16_t)(x + d * 30), 12, BELL_GOLD);
            mtb_Panel_Draw_Line((int16_t)(x + d * 26), 30, (int16_t)(x + d * 34), 30, BELL_GOLD);
            mtb_Panel_Draw_Line((int16_t)(x + d * 24), 42, (int16_t)(x + d * 30), 48, BELL_GOLD);
        }
    }
    big_Time(128, 6, 26, 50, 6, v.minute, v.h24, KIT_TEXT, BLACK, true);
    const Alm_Alarm_t& a = v.s->alarms[v.ringing >= 0 ? v.ringing : 0];
    char l[48];
    mtb_Kit_Fit(l, sizeof(l), Terminal8x12, a.label[0] ? a.label : "Alarm", 240);
    mtb_Kit_Text_Centre(128, 70, Terminal8x12, BELL_GOLD, l);
    char t[64];
    if (v.radioFallback) mtb_Kit_Text_Centre(128, 88, Terminal4x6, KIT_LABEL, "The radio didn't play: a chime instead");
    snprintf(t, sizeof(t), "press or turn: snooze %u min", v.s->snoozeMin);
    mtb_Kit_Text_Centre(128, 100, Terminal6x8, KIT_TEXT, t);
    mtb_Kit_Text_Centre(128, 114, Terminal6x8, KIT_LABEL, "hold: stop");
}

static void snoozed(const Alm_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    const bool n = v.night;
    const uint16_t ink = n ? night_Red(v.s->nightLevel, false) : KIT_TEXT;
    const uint16_t soft = n ? night_Red(v.s->nightLevel, true) : KIT_LABEL;
    big_Time(128, 6, 34, 56, 7, v.minute, v.h24, ink, BLACK, true);
    const uint16_t blue = n ? soft : KIT_CYAN;
    // "Z z z" rising beside the countdown.
    char t[32];
    snprintf(t, sizeof(t), "Snoozing %lu:%02lu", (unsigned long)(v.snoozeLeft / 60), (unsigned long)(v.snoozeLeft % 60));
    const int w = mtb_Kit_Big_Text_Width(Terminal8x12, 1, t);
    mtb_Kit_Text((int16_t)(128 - w / 2), 72, Terminal8x12, blue, t);
    mtb_Kit_Text((int16_t)(128 + w / 2 + 6), 76, Terminal6x8, blue, "z");
    mtb_Kit_Text((int16_t)(128 + w / 2 + 12), 70, Terminal6x8, blue, "z");
    mtb_Kit_Text((int16_t)(128 + w / 2 + 18), 64, Terminal8x12, blue, "Z");
    const Alm_Alarm_t& a = v.s->alarms[v.ringing >= 0 ? v.ringing : 0];
    if (a.label[0]){ char l[48]; mtb_Kit_Fit(l, sizeof(l), Terminal6x8, a.label, 240); mtb_Kit_Text_Centre(128, 90, Terminal6x8, soft, l); }
    mtb_Kit_Text_Centre(128, 110, Terminal6x8, soft, "hold: stop the alarm");
}

void alm_Draw(const Alm_View_t& v){
    switch (v.screen){
        case ALM_SCR_WAIT: wait_Time(v); break;
        case ALM_SCR_LIST: list(v); break;
        case ALM_SCR_SKIP: skip(v); break;
        case ALM_SCR_RING: ring(v); break;
        case ALM_SCR_SNOOZE: snoozed(v); break;
        default: clock(v); break;
    }
}
