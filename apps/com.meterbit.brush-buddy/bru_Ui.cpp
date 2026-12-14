// Brush Buddy's screens, 256 x 118 under the status bar. Buddy, a friendly round monster, on the left; words on the right.
#include "bru_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define RX  191                                         // the centre of the right-hand side

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }

static const uint16_t BODY = MTB_KIT_RGB(40, 185, 200);
static const uint16_t BODY_DARK = MTB_KIT_RGB(20, 110, 125);
static const uint16_t MOUTH = MTB_KIT_RGB(110, 15, 35);
static const uint16_t TONGUE = MTB_KIT_RGB(235, 90, 120);
static const uint16_t TOOTH_DIRTY = MTB_KIT_RGB(165, 150, 90);
static const uint16_t TOOTH_CLEAN = MTB_KIT_RGB(245, 250, 255);
static const uint16_t HANDLE = MTB_KIT_RGB(255, 120, 40);

static uint16_t zone_Colour(uint8_t zone){
    static const uint16_t C[BRU_ZONES] = {MTB_KIT_RGB(80, 200, 255), MTB_KIT_RGB(255, 196, 0), MTB_KIT_RGB(40, 220, 100), MTB_KIT_RGB(255, 90, 200)};
    return C[zone % BRU_ZONES];
}

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// A four-pointed twinkle.
static void twinkle(int16_t x, int16_t y, int16_t r, uint16_t c){
    mtb_Panel_Draw_HLine(y, (int16_t)(x - r), (int16_t)(x + r), c);
    mtb_Panel_Draw_VLine(x, (int16_t)(y - r), (int16_t)(y + r), c);
    mtb_Panel_Draw_PixelRGB565((int16_t)(x - 1), (int16_t)(y - 1), c);
    mtb_Panel_Draw_PixelRGB565((int16_t)(x + 1), (int16_t)(y + 1), c);
    mtb_Panel_Draw_PixelRGB565((int16_t)(x + 1), (int16_t)(y - 1), c);
    mtb_Panel_Draw_PixelRGB565((int16_t)(x - 1), (int16_t)(y + 1), c);
}

// Mouth geometry.
#define M_X1 22
#define M_X2 108
#define M_Y1 56
#define M_Y2 108
#define T_X0 27
#define T_W  9
#define TOP_Y1 59
#define TOP_Y2 72
#define BOT_Y1 92
#define BOT_Y2 105

enum Face_t : uint8_t { FACE_SMILE = 0, FACE_OPEN, FACE_GRIN };

/**
 * Buddy. @p clean: bit per zone brushed; @p active the zone being brushed (BRU_ZONES none); @p look -1 left, 1 right.
 */
static void buddy(const Bru_View_t& v, uint8_t face, uint8_t clean, uint8_t active, int look){
    // Tufts, body, cheeks.
    mtb_Panel_Fill_Circle(28, 28, 7, BODY_DARK);
    mtb_Panel_Fill_Circle(102, 28, 7, BODY_DARK);
    mtb_Panel_Fill_Round_Rect(8, 26, 122, 117, 22, BODY);
    const int16_t cheekY = face == FACE_SMILE ? 64 : 52;
    mtb_Panel_Fill_Circle(17, cheekY, 4, MTB_KIT_RGB(255, 130, 160));
    mtb_Panel_Fill_Circle(113, cheekY, 4, MTB_KIT_RGB(255, 130, 160));
    // Eyes: they follow the brush, and blink now and then.
    const bool blink = (v.frame % 90) < 4;
    for (int side = -1; side <= 1; side += 2){
        const int16_t ex = (int16_t)(65 + side * 21), ey = 42;
        if (face == FACE_GRIN){                             // happy eyes: little arches
            for (int dx = -7; dx <= 7; dx++){
                const int16_t y = (int16_t)(ey + 2 - (49 - dx * dx) / 9);
                mtb_Panel_Fill_Rect((int16_t)(ex + dx), y, (int16_t)(ex + dx), (int16_t)(y + 2), BLACK);
            }
            continue;
        }
        if (blink){ mtb_Panel_Fill_Rect((int16_t)(ex - 8), ey, (int16_t)(ex + 8), (int16_t)(ey + 1), BLACK); continue; }
        mtb_Panel_Fill_Circle(ex, ey, 9, KIT_TEXT);
        mtb_Panel_Fill_Circle((int16_t)(ex + look * 3), (int16_t)(ey + (face == FACE_OPEN ? 2 : 0)), 4, BLACK);
        mtb_Panel_Fill_Circle((int16_t)(ex + look * 3 + 1), (int16_t)(ey - 2), 1, KIT_TEXT);
    }
    if (face == FACE_SMILE){
        // A wide closed smile.
        for (int dx = -26; dx <= 26; dx++){
            const int16_t y = (int16_t)(70 + (676 - dx * dx) / 48);
            mtb_Panel_Fill_Rect((int16_t)(65 + dx), y, (int16_t)(65 + dx), (int16_t)(y + 2), MOUTH);
        }
        mtb_Panel_Fill_Rect(36, 68, 38, 72, MOUTH);
        mtb_Panel_Fill_Rect(92, 68, 94, 72, MOUTH);
        // One shiny tooth peeking out.
        mtb_Panel_Fill_Rect(70, 85, 77, 89, TOOTH_CLEAN);
        return;
    }
    // Open mouth, tongue, teeth: four zones of four teeth.
    mtb_Panel_Fill_Round_Rect(M_X1, M_Y1, M_X2, M_Y2, 9, MOUTH);
    mtb_Panel_Fill_Circle(65, 93, 13, TONGUE);
    for (int z = 0; z < BRU_ZONES; z++){
        const bool topRow = z < 2, right = z & 1;
        const bool done = face == FACE_GRIN || ((clean >> z) & 1);
        const bool now = z == active;
        uint16_t c = done ? TOOTH_CLEAN : TOOTH_DIRTY;
        if (now) c = (v.frame / 6) % 2 ? KIT_TEXT : mtb_Kit_Blend(KIT_TEXT, zone_Colour((uint8_t)z), 0.35f);
        for (int t = 0; t < 4; t++){
            const int16_t x = (int16_t)(T_X0 + (right ? 4 : 0) * (T_W + 1) + t * (T_W + 1));
            if (topRow) mtb_Panel_Fill_Round_Rect(x, TOP_Y1, (int16_t)(x + T_W - 1), TOP_Y2, 3, c);
            else mtb_Panel_Fill_Round_Rect(x, BOT_Y1, (int16_t)(x + T_W - 1), BOT_Y2, 3, c);
        }
        if (done && !now){
            // A twinkle moving along the clean teeth.
            const int t = (int)((v.frame / 5 + z * 3) % 6);
            if (t < 4){
                const int16_t x = (int16_t)(T_X0 + (right ? 4 : 0) * (T_W + 1) + t * (T_W + 1) + 4);
                twinkle(x, (int16_t)(topRow ? TOP_Y1 + 4 : BOT_Y1 + 4), 3, (v.frame / 3) % 2 ? KIT_GOLD : KIT_CYAN);
            }
        }
    }
    if (active >= BRU_ZONES) return;
    // The toothbrush, scrubbing to and fro over the zone, with bubbles.
    const bool topRow = active < 2, right = active & 1;
    const int16_t zx = (int16_t)(T_X0 + (right ? 4 : 0) * (T_W + 1)), zw = 4 * (T_W + 1);
    const int16_t hy = topRow ? TOP_Y1 + 2 : BOT_Y1 + 2;
    const bool moving = v.phase == BRU_BRUSHING;
    const float s = moving ? sinf((float)v.frame * 0.9f) : 0.0f;
    const int16_t hx = (int16_t)(zx + zw / 2 - 9 + (int)(s * 9.0f));
    // The handle goes out of the mouth on the zone's side.
    if (right) mtb_Panel_Fill_Rect((int16_t)(hx + 18), (int16_t)(hy + 3), 127, (int16_t)(hy + 6), HANDLE);
    else mtb_Panel_Fill_Rect(0, (int16_t)(hy + 3), hx, (int16_t)(hy + 6), HANDLE);
    mtb_Panel_Fill_Round_Rect(hx, hy, (int16_t)(hx + 18), (int16_t)(hy + 9), 2, KIT_TEXT);
    for (int b = 0; b < 6; b++) mtb_Panel_Draw_VLine((int16_t)(hx + 2 + b * 3), (int16_t)(hy + (topRow ? 6 : 1)), (int16_t)(hy + (topRow ? 9 : 4)), KIT_CYAN);
    if (!moving) return;
    for (int b = 0; b < 7; b++){
        const uint32_t seed = (v.frame / 2 + b * 7) % 16;
        const int16_t bx = (int16_t)(zx + 3 + ((b * 13 + v.frame / 3) % (zw - 6)));
        const int16_t by = (int16_t)(topRow ? TOP_Y2 + 2 + seed : BOT_Y1 - 3 - seed);
        if (by > M_Y1 + 2 && by < M_Y2 - 2) mtb_Panel_Draw_Circle(bx, by, b % 3 == 0 ? 2 : 1, KIT_TEXT);
    }
}

// Little sun and moon marks: brushed (bright) or not yet (dim outline).
static void sun(int16_t x, int16_t y, bool on){
    if (!on){ mtb_Panel_Fill_Circle(x, y, 5, mtb_Kit_Dim(KIT_GOLD, 45)); return; }
    static const int8_t DX[8] = {0, 6, 8, 6, 0, -6, -8, -6}, DY[8] = {-8, -6, 0, 6, 8, 6, 0, -6};
    for (int i = 0; i < 8; i++) mtb_Panel_Draw_PixelRGB565((int16_t)(x + DX[i]), (int16_t)(y + DY[i]), KIT_GOLD);
    mtb_Panel_Fill_Circle(x, y, 5, KIT_GOLD);
}
static void moon(int16_t x, int16_t y, bool on){
    const uint16_t c = on ? MTB_KIT_RGB(200, 210, 255) : MTB_KIT_RGB(40, 42, 62);
    mtb_Panel_Fill_Circle(x, y, 6, c);
    mtb_Panel_Fill_Circle((int16_t)(x + 4), (int16_t)(y - 3), 5, BLACK);
}

static const Bru_Record_t& record(const Bru_View_t& v){ return v.s->rec[v.k->real[v.k->child] % BRU_CHILDREN]; }

static void menu(const Bru_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "", KIT_GOLD);
    buddy(v, FACE_SMILE, 0, BRU_ZONES, 0);
    mtb_Kit_Text_Centre(RX, TOP + 13, Terminal6x8, KIT_GOLD, !v.timeKnown ? "HELLO!" : v.evening ? "GOOD EVENING!" : "GOOD MORNING!");
    // Two choices: brush, my week.
    for (int i = 0; i < 2; i++){
        const int16_t y = (int16_t)(TOP + 26 + i * 44), x1 = 132, x2 = 251;
        const bool sel = v.menu == i;
        const uint16_t c = i == 0 ? KIT_CYAN : KIT_GOLD;
        if (sel) mtb_Panel_Fill_Round_Rect(x1, y, x2, (int16_t)(y + 38), 7, mtb_Kit_Dim(c, 60));
        mtb_Panel_Draw_Round_Rect(x1, y, x2, (int16_t)(y + 38), 7, sel ? c : mtb_Kit_Dim(c, 110));
        const uint16_t paper = sel ? mtb_Kit_Dim(c, 60) : BLACK;
        if (i == 0){
            mtb_Kit_Text_Centre(RX, (int16_t)(y + 7), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, "BRUSH!", paper);
            char t[24];
            snprintf(t, sizeof(t), "%u MINUTE%s", v.s->minutes, v.s->minutes == 1 ? "" : "S");
            mtb_Kit_Text_Centre(RX, (int16_t)(y + 24), Terminal6x8, sel ? c : KIT_LABEL, t, paper);
        } else {
            mtb_Kit_Text_Centre(RX, (int16_t)(y + 7), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, "MY WEEK", paper);
            // Today: morning and evening.
            const Bru_Record_t& r = record(v);
            const bool am = v.timeKnown && bru_Done(r, v.today, 0, false), pm = v.timeKnown && bru_Done(r, v.today, 0, true);
            mtb_Kit_Text((int16_t)(x1 + 12), (int16_t)(y + 24), Terminal4x6, KIT_LABEL, "TODAY", paper);
            if (sel) mtb_Panel_Fill_Rect((int16_t)(RX + 2), (int16_t)(y + 20), (int16_t)(RX + 40), (int16_t)(y + 33), paper);
            sun((int16_t)(RX + 10), (int16_t)(y + 26), am);
            moon((int16_t)(RX + 32), (int16_t)(y + 26), pm);
        }
    }
}

static void brushing(const Bru_View_t& v){
    clear();
    const bool going = v.phase != BRU_READY;
    char title[24];
    if (going && v.zone < BRU_ZONES) snprintf(title, sizeof(title), "PART %u OF 4", v.zone + 1);
    else title[0] = 0;
    kk_Header(*v.k, TOP, title, KIT_LABEL);
    uint8_t clean = 0;
    for (int z = 0; z < v.zone && z < BRU_ZONES; z++) clean |= (uint8_t)(1 << z);
    const uint8_t active = v.zone < BRU_ZONES ? v.zone : 0;
    buddy(v, FACE_OPEN, clean, active, (active & 1) ? 1 : -1);
    if (v.phase == BRU_READY){
        mtb_Kit_Text_Centre(RX, TOP + 16, Terminal8x12, KIT_GOLD, "READY?");
        char n[4];
        snprintf(n, sizeof(n), "%u", v.countdown ? v.countdown : 1);
        big_Centre(RX, TOP + 36, 4, KIT_TEXT, n);
        mtb_Kit_Text_Centre(RX, TOP + 90, Terminal6x8, KIT_LABEL, "START AT THE");
        mtb_Kit_Text_Centre(RX, TOP + 101, Terminal6x8, zone_Colour(0), "TOP LEFT");
        return;
    }
    const uint16_t zc = zone_Colour(active);
    big_Centre(RX, TOP + 14, 2, zc, bru_Zone_Word(active, false));
    big_Centre(RX, TOP + 40, 2, zc, bru_Zone_Word(active, true));
    // Time left, all four parts.
    const uint32_t left = v.totalMs > v.elapsedMs ? (v.totalMs - v.elapsedMs + 999) / 1000 : 0;
    char t[12];
    snprintf(t, sizeof(t), "%lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
    if (v.phase == BRU_PAUSED){
        mtb_Kit_Text_Centre(RX, TOP + 70, Terminal8x12, (v.frame / 15) % 2 ? KIT_TEXT : KIT_DIM, "PAUSED");
        mtb_Kit_Text_Centre(RX, TOP + 85, Terminal4x6, KIT_LABEL, "PRESS TO GO ON");
    } else big_Centre(RX, TOP + 67, 2, KIT_TEXT, t);
    // The four parts, each filling as it goes.
    const int16_t bx = 134, bw = 27, by = TOP + 96;
    const uint32_t part = v.totalMs / BRU_ZONES;
    for (int z = 0; z < BRU_ZONES; z++){
        const int16_t x = (int16_t)(bx + z * (bw + 3));
        float f = 0.0f;
        if (z < v.zone) f = 1.0f;
        else if (z == v.zone && part) f = (float)(v.elapsedMs - z * part) / (float)part;
        mtb_Kit_Bar(x, by, bw, 9, f, zone_Colour((uint8_t)z), mtb_Kit_Dim(zone_Colour((uint8_t)z), 50));
    }
}

static void done(const Bru_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "", KIT_GOLD);
    buddy(v, FACE_GRIN, 0x0F, BRU_ZONES, 0);
    big_Centre(RX, TOP + 12, 2, KIT_GOLD, "SPARKLY");
    big_Centre(RX, TOP + 38, 2, KIT_TEXT, "CLEAN!");
    char t[32];
    if (v.stars){
        snprintf(t, sizeof(t), "+%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
        const int16_t w = mtb_Kit_Text_Width(Terminal8x12, t);
        kk_Star((int16_t)(RX - w / 2 - 8), TOP + 72, 6, KIT_GOLD);
        mtb_Kit_Text((int16_t)(RX - w / 2 + 2), TOP + 67, Terminal8x12, KIT_GOLD, t);
    } else mtb_Kit_Text_Centre(RX, TOP + 67, Terminal6x8, KIT_GREEN, v.timeKnown ? "BRUSHED AGAIN!" : "WELL DONE!");
    if (v.timeKnown){
        const Bru_Record_t& r = record(v);
        const uint16_t streak = bru_Streak(r, v.today);
        if (v.fullDay && streak > 1) snprintf(t, sizeof(t), "%u DAYS IN A ROW!", streak);
        else if (v.fullDay) snprintf(t, sizeof(t), "MORNING AND NIGHT!");
        else snprintf(t, sizeof(t), v.evening ? "TONIGHT: DONE" : "THIS MORNING: DONE");
        mtb_Kit_Text_Centre(RX, TOP + 85, Terminal6x8, v.fullDay ? KIT_GREEN : KIT_LABEL, t);
        sun(RX - 12, TOP + 101, bru_Done(r, v.today, 0, false));
        moon(RX + 12, TOP + 101, bru_Done(r, v.today, 0, true));
    }
    if (v.confettiMs) kk_Confetti(v.confettiMs, 2027u, TOP);
}

static void week(const Bru_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "MY WEEK", KIT_GOLD);
    static const char* const DAY[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    const Bru_Record_t& r = record(v);
    const int16_t cw = 34, x0 = (int16_t)(128 - 7 * cw / 2);
    mtb_Kit_Text(2, TOP + 40, Terminal4x6, KIT_LABEL, "AM");
    mtb_Kit_Text(2, TOP + 64, Terminal4x6, KIT_LABEL, "PM");
    for (int i = 0; i < 7; i++){
        const uint8_t ago = (uint8_t)(6 - i);                       // today on the right
        const int16_t cx = (int16_t)(x0 + i * cw + cw / 2);
        const bool today = ago == 0;
        if (today) mtb_Panel_Draw_Round_Rect((int16_t)(cx - 15), TOP + 15, (int16_t)(cx + 15), TOP + 78, 5, KIT_CYAN);
        const char* d = v.timeKnown ? DAY[(v.weekday + 7 - ago) % 7] : "-";
        mtb_Kit_Text_Centre(cx, TOP + 19, Terminal6x8, today ? KIT_CYAN : KIT_LABEL, today ? "NOW" : d);
        const bool am = v.timeKnown && bru_Done(r, v.today, ago, false), pm = v.timeKnown && bru_Done(r, v.today, ago, true);
        sun(cx, TOP + 43, am);
        moon(cx, TOP + 66, pm);
    }
    char t[40];
    const uint16_t streak = v.timeKnown ? bru_Streak(r, v.today) : 0;
    if (streak > 1) snprintf(t, sizeof(t), "%u DAYS IN A ROW!", streak);
    else if (streak == 1) snprintf(t, sizeof(t), "1 FULL DAY - KEEP GOING!");
    else snprintf(t, sizeof(t), "BRUSH MORNING AND NIGHT!");
    mtb_Kit_Text_Centre(128, TOP + 84, Terminal8x12, streak ? KIT_GOLD : KIT_TEXT, t);
    snprintf(t, sizeof(t), "%u OF 14 THIS WEEK", v.timeKnown ? bru_Week_Count(r, v.today) : 0);
    mtb_Kit_Text_Centre(128, TOP + 101, Terminal6x8, KIT_LABEL, t);
}

void bru_Draw(const Bru_View_t& v){
    switch (v.screen){
        case BRU_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case BRU_SCR_BRUSH: brushing(v); break;
        case BRU_SCR_DONE: done(v); break;
        case BRU_SCR_WEEK: week(v); break;
        default: menu(v); break;
    }
}
