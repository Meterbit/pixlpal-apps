// Sleep Trainer's screens: the whole panel, 256 x 128 (no status bar, so nothing bright shows at night).
#include "slt_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>

static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint32_t mix(uint32_t a, uint32_t b, int t){       // t 0-255 from a to b
    uint32_t o = 0;
    for (int sh = 0; sh <= 16; sh += 8){
        const int x = (a >> sh) & 0xFF, y = (b >> sh) & 0xFF;
        o |= (uint32_t)(x + (y - x) * t / 255) << sh;
    }
    return o;
}

// Night colours, all from the night light's colour: red or amber (and red, faintly, with the light off).
static uint32_t night(const Slt_Settings_t& s, int level){
    const uint8_t light = s.light == SLT_LIGHT_OFF ? SLT_LIGHT_RED : s.light;
    if (level > 255) level = 255;
    return slt_Night_Colour(light, (uint8_t)(level < 0 ? 0 : level));
}
static int ink_Level(const Slt_Settings_t& s){ return s.light == SLT_LIGHT_OFF ? 40 : 50 + s.lightLevel * 13; }

// Dozy, the sleepy round creature: body, ears, a face asleep, waking or awake.
static void dozy(int16_t cx, int16_t cy, int16_t r, uint16_t body, uint16_t face, uint8_t eyes /*0 shut 1 half 2 open*/, bool smile){
    mtb_Panel_Fill_Circle((int16_t)(cx - r * 2 / 3), (int16_t)(cy - r * 3 / 4), (int16_t)(r / 3), body);
    mtb_Panel_Fill_Circle((int16_t)(cx + r * 2 / 3), (int16_t)(cy - r * 3 / 4), (int16_t)(r / 3), body);
    mtb_Panel_Fill_Circle(cx, cy, r, body);
    const int16_t ex = (int16_t)(r * 2 / 5), ey = (int16_t)(cy - r / 6), w = (int16_t)(r / 5 > 2 ? r / 5 : 2);
    for (int side = -1; side <= 1; side += 2){
        const int16_t x = (int16_t)(cx + side * ex);
        if (eyes == 0){                                    // shut: a little downward curve
            mtb_Panel_Draw_Line((int16_t)(x - w), ey, (int16_t)(x - w / 2), (int16_t)(ey + 1), face);
            mtb_Panel_Draw_Line((int16_t)(x - w / 2), (int16_t)(ey + 1), (int16_t)(x + w / 2), (int16_t)(ey + 1), face);
            mtb_Panel_Draw_Line((int16_t)(x + w / 2), (int16_t)(ey + 1), (int16_t)(x + w), ey, face);
        } else if (eyes == 1){
            mtb_Panel_Fill_Rect((int16_t)(x - w), ey, (int16_t)(x + w), (int16_t)(ey + 1), face);
        } else {
            mtb_Panel_Fill_Circle(x, ey, w, face);
            mtb_Panel_Fill_Circle((int16_t)(x + w / 2), (int16_t)(ey - w / 2), (int16_t)(w / 3 > 0 ? w / 3 : 1), body);
        }
    }
    const int16_t my = (int16_t)(cy + r / 3), mw = (int16_t)(r / 3);
    if (smile){
        for (int i = -mw; i <= mw; i++){
            const int16_t y = (int16_t)(my + (mw * mw - i * i) * 3 / (mw * mw * 2 + 1));
            mtb_Panel_Draw_PixelRGB565((int16_t)(cx + i), y, face);
            mtb_Panel_Draw_PixelRGB565((int16_t)(cx + i), (int16_t)(y + 1), face);
        }
    } else mtb_Panel_Fill_Rect((int16_t)(cx - 2), my, (int16_t)(cx + 2), (int16_t)(my + 1), face);
}

static void star(int16_t x, int16_t y, uint16_t c, bool big){
    mtb_Panel_Draw_PixelRGB565(x, y, c);
    if (big){ mtb_Panel_Draw_PixelRGB565((int16_t)(x - 1), y, c); mtb_Panel_Draw_PixelRGB565((int16_t)(x + 1), y, c);
              mtb_Panel_Draw_PixelRGB565(x, (int16_t)(y - 1), c); mtb_Panel_Draw_PixelRGB565(x, (int16_t)(y + 1), c); }
}

static void time_Text(const Slt_View_t& v, char* t, size_t n, uint16_t minute){ slt_Time_Text(t, n, minute, v.h24); }

// Sleeping: the night light's glow, a moon, slow stars, Dozy asleep with z's floating up.
static void sleeping(const Slt_View_t& v){
    const Slt_Settings_t& s = *v.s;
    const int ink = ink_Level(s);
    const uint16_t glow = s.light == SLT_LIGHT_OFF ? BLACK : rgb(night(s, s.lightLevel * 3));
    mtb_Panel_Fill_Screen(glow);
    const uint16_t moon = rgb(night(s, ink)), dimInk = rgb(night(s, ink * 2 / 3)), faint = rgb(night(s, ink / 2));
    mtb_Panel_Fill_Circle(212, 30, 17, moon);
    mtb_Panel_Fill_Circle(203, 24, 15, glow);              // the crescent
    static const int16_t SX[] = {24, 58, 150, 176, 236, 92, 128, 18};
    static const int16_t SY[] = {18, 40, 14, 44, 70, 20, 36, 62};
    for (int i = 0; i < 8; i++){
        const bool on = ((v.frame / 6 + i * 5) % 9) != 0;     // each star dims now and then
        star(SX[i], SY[i], on ? dimInk : faint, i % 3 == 0);
    }
    dozy(96, 78, 24, moon, glow, 0, false);
    // A blanket over Dozy.
    mtb_Panel_Fill_Round_Rect(58, 96, 134, 127, 6, dimInk);
    for (int x = 64; x < 132; x += 10) mtb_Panel_Draw_Line((int16_t)x, 100, (int16_t)(x + 4), 124, faint);
    // z's rising and fading.
    for (int i = 0; i < 3; i++){
        const int phase = (int)((v.frame + i * 20) % 60);
        const int16_t x = (int16_t)(124 + i * 10 + phase / 10), y = (int16_t)(64 - phase / 2 - i * 6);
        mtb_Kit_Text(x, y, i == 2 ? Terminal8x12 : Terminal6x8, phase < 45 ? dimInk : faint, "z", s.light == SLT_LIGHT_OFF ? BLACK : glow);
    }
    char a[24], b[40];
    time_Text(v, a, sizeof(a), v.minute);
    mtb_Kit_Text_Right(250, 100, Terminal6x8, dimInk, a, glow);
    if (v.note){
        time_Text(v, a, sizeof(a), v.now.wakeAt);
        mtb_Kit_Text_Right(250, 110, Terminal4x6, dimInk, v.now.nap ? "STILL NAP TIME" : "STILL SLEEPING TIME", glow);
        snprintf(b, sizeof(b), "THE SUN COMES AT %s", a);
        mtb_Kit_Text_Right(250, 118, Terminal4x6, dimInk, b, glow);
    } else mtb_Kit_Text_Right(250, 112, Terminal4x6, faint, v.now.nap ? "NAP TIME" : "SLEEPING TIME", glow);
}

// Nearly time: a sunrise, Dozy's eyes half open, "stay in bed".
static void sunrise(const Slt_View_t& v){
    const Slt_Settings_t& s = *v.s;
    const int p = v.now.progress;
    const uint32_t top = mix(0x050510, 0x3060A0, p), low = mix(night(s, ink_Level(s)), 0xFF9040, p);
    for (int y = 0; y < 100; y++){
        const uint32_t c = mix(top, low, y * 255 / 99);
        mtb_Panel_Fill_Rect(0, (int16_t)y, 255, (int16_t)y, rgb(mix(c, 0, 255 - (60 + p * 195 / 255))));
    }
    const int16_t sunY = (int16_t)(126 - p * 36 / 255);
    mtb_Panel_Fill_Circle(200, sunY, 20, rgb(mix(0xC05010, 0xFFD040, p)));
    mtb_Panel_Fill_Rect(0, 100, 255, 127, rgb(mix(0x101808, 0x205020, p)));
    const uint16_t body = rgb(mix(night(s, ink_Level(s)), 0xF0B060, p)), face = rgb(0x201008);
    dozy(70, 96, 22, body, face, 1, false);
    mtb_Panel_Fill_Round_Rect(36, 104, 104, 127, 6, rgb(mix(0x402010, 0x6080C0, p)));
    const uint16_t text = rgb(mix(0x806040, 0xFFFFFF, p));
    mtb_Kit_Text_Centre(176, 12, Terminal8x12, text, "NEARLY TIME...");
    mtb_Kit_Text_Centre(176, 30, Terminal6x8, text, "STAY IN BED A");
    mtb_Kit_Text_Centre(176, 40, Terminal6x8, text, "LITTLE LONGER");
    char a[24];
    time_Text(v, a, sizeof(a), v.minute);
    mtb_Kit_Text_Right(250, 112, Terminal6x8, text, a, rgb(mix(0x101808, 0x205020, p)));
}

// Good morning: the sun up, Dozy awake, the child's name, a star to collect.
static void morning(const Slt_View_t& v){
    const uint32_t sky = 0x2878D8;
    mtb_Panel_Fill_Screen(BLACK);
    mtb_Panel_Fill_Round_Rect(0, 0, 118, 127, 8, rgb(sky));
    mtb_Panel_Fill_Rect(0, 104, 118, 127, rgb(0x30A040));
    mtb_Panel_Fill_Circle(30, 28, 14, rgb(0xFFD030));
    for (int i = 0; i < 8; i++){
        static const int8_t DX[8] = {0, 14, 20, 14, 0, -14, -20, -14}, DY[8] = {-20, -14, 0, 14, 20, 14, 0, -14};
        const int len = (v.frame / 4) % 2 ? 5 : 3;
        mtb_Panel_Draw_Line((int16_t)(30 + DX[i]), (int16_t)(28 + DY[i]), (int16_t)(30 + DX[i] + DX[i] * len / 20),
                            (int16_t)(28 + DY[i] + DY[i] * len / 20), rgb(0xFFE060));
    }
    dozy(78, 84, 22, rgb(0xF0B060), rgb(0x201008), 2, true);
    char name[24], ascii[24];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), kk_Name(*v.k));
    for (char* c = ascii; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
    mtb_Kit_Fit(name, sizeof(name), Terminal8x12, ascii, 128);
    mtb_Kit_Text_Centre(188, 8, Terminal8x12, KIT_GOLD, v.now.nap ? "NAP'S OVER," : "GOOD MORNING,");
    mtb_Kit_Text_Centre(188, 24, Terminal8x12, KIT_TEXT, name);
    if (v.test) mtb_Kit_Text_Centre(188, 44, Terminal4x6, KIT_LABEL, "(A TEST FROM THE PHONE)");
    if (v.starToday){
        kk_Star(188, 70, 12, KIT_GOLD);
        mtb_Kit_Text_Centre(188, 90, Terminal6x8, KIT_GREEN, "WELL DONE!");
        mtb_Kit_Text_Centre(188, 102, Terminal4x6, KIT_LABEL, v.now.nap ? "A STAR FOR YOUR NAP" : "A STAR FOR STAYING IN BED");
    } else {
        kk_Star(188, 70, 12, (v.frame / 5) % 2 ? KIT_GOLD : mtb_Kit_Dim(KIT_GOLD, 120));
        mtb_Kit_Text_Centre(188, 90, Terminal6x8, KIT_TEXT, "PRESS FOR");
        mtb_Kit_Text_Centre(188, 100, Terminal6x8, KIT_TEXT, "YOUR STAR");
    }
    char a[24];
    time_Text(v, a, sizeof(a), v.minute);
    mtb_Kit_Text_Centre(188, 117, Terminal4x6, KIT_LABEL, a);
    if (v.confettiMs) kk_Confetti(v.confettiMs, 4241u, 0);
}

// The day: a friendly clock and how long until the next sleep.
static void day(const Slt_View_t& v){
    mtb_Panel_Fill_Screen(BLACK);
    kk_Header(*v.k, 0, "", KIT_CYAN);
    char t[24], a[40];
    time_Text(v, t, sizeof(t), v.minute);
    char* space = strchr(t, ' ');
    char ampm[4] = "";
    if (space){ snprintf(ampm, sizeof(ampm), "%s", space + 1); *space = '\0'; }
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 4, t);
    const int16_t x = (int16_t)(150 - w / 2);
    mtb_Kit_Big_Text(x, 22, Terminal8x12, 4, KIT_TEXT, t);
    if (ampm[0]) mtb_Kit_Text((int16_t)(x + w + 3), 58, Terminal6x8, KIT_LABEL, ampm);
    dozy(34, 98, 16, rgb(0xF0B060), rgb(0x201008), 2, true);
    const int m = v.now.minutes;
    if (m >= 60) snprintf(a, sizeof(a), "%s IN %d H %d MIN", v.now.nextIsNap ? "NAP" : "BEDTIME", m / 60, m % 60);
    else snprintf(a, sizeof(a), "%s IN %d MIN", v.now.nextIsNap ? "NAP" : "BEDTIME", m);
    mtb_Kit_Text_Centre(150, 82, Terminal8x12, v.now.nextIsNap ? KIT_CYAN : KIT_GOLD, a);
    const uint16_t bed = slt_Bed(*v.s, v.weekday);
    char b[16], c[16];
    time_Text(v, b, sizeof(b), bed);
    time_Text(v, c, sizeof(c), slt_Wake(*v.s, v.weekday));
    snprintf(a, sizeof(a), "TONIGHT: BED %s, UP %s", b, c);
    mtb_Kit_Text_Centre(150, 104, Terminal4x6, KIT_LABEL, a);
}

static void no_Time(const Slt_View_t& v){
    (void)v;
    mtb_Panel_Fill_Screen(BLACK);
    dozy(60, 70, 22, rgb(0x704020), rgb(0x201008), 1, false);
    mtb_Kit_Text_Centre(170, 50, Terminal6x8, KIT_LABEL, "WAITING FOR");
    mtb_Kit_Text_Centre(170, 62, Terminal6x8, KIT_LABEL, "THE TIME...");
    mtb_Kit_Text_Centre(170, 80, Terminal4x6, KIT_DIM, "PIXLPAL NEEDS WI-FI ONCE");
}

// For parents (a long press): tonight's times and what plays.
static void info(const Slt_View_t& v){
    const Slt_Settings_t& s = *v.s;
    const bool dark = v.now.phase == SLT_SLEEP || v.now.phase == SLT_NEARLY;
    const uint16_t ink = dark ? rgb(night(s, ink_Level(s))) : KIT_TEXT, label = dark ? rgb(night(s, ink_Level(s) * 2 / 3)) : KIT_LABEL;
    mtb_Panel_Fill_Screen(BLACK);
    char a[48], b[16], c[16], name[20];
    mtb_Kit_To_Ascii(name, sizeof(name), kk_Name(*v.k));
    snprintf(a, sizeof(a), "SLEEP TRAINER: %s", name);
    mtb_Kit_Text_Centre(128, 4, Terminal8x12, ink, a);
    const uint8_t tonight = (uint8_t)(v.minute < 12 * 60 ? (v.weekday + 6) % 7 : v.weekday);
    time_Text(v, b, sizeof(b), slt_Bed(s, tonight));
    time_Text(v, c, sizeof(c), slt_Wake(s, tonight));
    snprintf(a, sizeof(a), "%s: BED %s, UP %s", slt_Weekend_Night(tonight) ? "WEEKEND NIGHT" : "SCHOOL NIGHT", b, c);
    mtb_Kit_Text(6, 20, Terminal6x8, label, a);
    if (s.napOn){ time_Text(v, b, sizeof(b), s.napStart); snprintf(a, sizeof(a), "NAP: %s FOR %u MIN", b, s.napMinutes); }
    else snprintf(a, sizeof(a), "NAP: NONE");
    mtb_Kit_Text(6, 33, Terminal6x8, label, a);
    static const char* const LIGHT[] = {"OFF", "RED", "AMBER"};
    snprintf(a, sizeof(a), "NIGHT LIGHT: %s %u/10, PANEL %u%%", LIGHT[s.light % 3], s.lightLevel, s.nightBrightness);
    if (!s.nightBrightness) snprintf(a, sizeof(a), "NIGHT LIGHT: %s %u/10", LIGHT[s.light % 3], s.lightLevel);
    mtb_Kit_Text(6, 46, Terminal6x8, label, a);
    static const char* const AMB[] = {"NO SOUND", "RAIN", "A CAFE", "BROWN NOISE", "PINK NOISE", "WHITE NOISE", "THE SEA", "A FIRE"};
    if (s.soundMinutes) snprintf(b, sizeof(b), "%u MIN", s.soundMinutes); else snprintf(b, sizeof(b), "ALL NIGHT");
    snprintf(a, sizeof(a), "BEDTIME: %s%s%s", s.lullaby ? "LULLABY" : "", s.lullaby && s.ambient ? ", " : "",
             s.ambient ? AMB[s.ambient % 8] : (s.lullaby ? "" : "QUIET"));
    mtb_Kit_Text(6, 59, Terminal6x8, label, a);
    if (s.ambient){ snprintf(a, sizeof(a), "SOUND FOR %s", b); mtb_Kit_Text(6, 72, Terminal6x8, label, a); }
    snprintf(a, sizeof(a), "MORNING: %s%s", s.chime ? "CHIME" : "NO CHIME", s.speak ? ", SPOKEN HELLO" : "");
    mtb_Kit_Text(6, 85, Terminal6x8, label, a);
    mtb_Kit_Text_Centre(128, 110, Terminal4x6, label, "CHANGE THESE IN THE PIXLPAL PHONE APP");
}

void slt_Draw(const Slt_View_t& v){
    if (v.screen == SLT_SCR_PICK){ kk_Pick_Screen(*v.k, 0, v.pick); return; }
    if (v.screen == SLT_SCR_INFO){ info(v); return; }
    if (v.test){ morning(v); return; }
    if (!v.timeKnown){ no_Time(v); return; }
    switch (v.now.phase){
        case SLT_SLEEP: sleeping(v); break;
        case SLT_NEARLY: sunrise(v); break;
        case SLT_WAKE: morning(v); break;
        default: day(v); break;
    }
}
