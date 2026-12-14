// Chore Stars' screens, 256 x 118 under the status bar: today's chores as big cards to turn through, the week, all done.
#include "chr_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// A tick in a green disc.
static void tick(int16_t cx, int16_t cy, int16_t r){
    if (r <= 0) return;
    mtb_Panel_Fill_Circle(cx, cy, r, KIT_GREEN);
    if (r < 5) return;
    const int16_t s = (int16_t)(r / 2);
    for (int d = 0; d < 2; d++){
        mtb_Panel_Draw_Line((int16_t)(cx - s), (int16_t)(cy + d), (int16_t)(cx - s / 3), (int16_t)(cy + s * 2 / 3 + d), KIT_TEXT);
        mtb_Panel_Draw_Line((int16_t)(cx - s / 3), (int16_t)(cy + s * 2 / 3 + d), (int16_t)(cx + s), (int16_t)(cy - s * 2 / 3 + d), KIT_TEXT);
    }
}

static bool is_Done(const Chr_View_t& v, uint8_t item){
    return item < v.count && chr_Done(*v.s, v.child, v.today, 0, v.list[item]);
}
static uint8_t item_Icon(const Chr_View_t& v, uint8_t item){ return item < v.count ? v.s->chores[v.list[item]].icon : (uint8_t)CHR_IC_WEEK; }

static void name_Of(const Chr_View_t& v, uint8_t item, char* out, size_t size){
    char ascii[CHR_NAME_LEN + 2];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), item < v.count ? chr_Chore_Name(v.s->chores[v.list[item]]) : "MY WEEK");
    snprintf(out, size, "%s", ascii);
    mtb_Kit_Upper(out);
}

static uint8_t done_Today(const Chr_View_t& v){
    uint8_t n = 0;
    for (uint8_t i = 0; i < v.count; i++) n = (uint8_t)(n + is_Done(v, i));
    return n;
}

static void message(const char* big, uint16_t color, const char* a, const char* b){
    big_Centre(128, TOP + 34, 2, color, big);
    if (a) mtb_Kit_Text_Centre(128, TOP + 66, Terminal6x8, KIT_TEXT, a);
    if (b) mtb_Kit_Text_Centre(128, TOP + 78, Terminal6x8, KIT_TEXT, b);
}

static void today(const Chr_View_t& v){
    clear();
    char t[40];
    const uint8_t doneCount = done_Today(v);
    if (v.timeKnown && v.count) snprintf(t, sizeof(t), "%u OF %u DONE", doneCount, v.count);
    else snprintf(t, sizeof(t), "CHORE STARS");
    kk_Header(*v.k, TOP, t, doneCount == v.count && v.count ? KIT_GREEN : KIT_GOLD);
    if (!v.timeKnown){ message("HELLO!", KIT_GOLD, "WAITING FOR THE TIME...", "PIXLPAL NEEDS WI-FI ONCE"); return; }
    bool any = false;
    for (const Chr_Chore_t& c : v.s->chores) any |= c.used != 0;
    if (!any){ message("NO CHORES YET", KIT_GOLD, "A GROWN-UP CAN ADD THEM", "IN THE PIXLPAL PHONE APP"); return; }

    const uint8_t items = (uint8_t)(v.count + 1);          // the chores, then the week
    const uint8_t cur = v.cursor < items ? v.cursor : 0;
    const bool week = cur == v.count;
    const bool done = is_Done(v, cur);
    const uint16_t kc = kk_Child_Color(v.k->child);
    const uint16_t edge = week ? KIT_GOLD : done ? KIT_GREEN : kc;

    // Neighbours, small, either side, with arrows.
    if (items > 1){
        for (int side = -1; side <= 1; side += 2){
            const uint8_t n = (uint8_t)((cur + items + side) % items);
            const int16_t x = side < 0 ? 16 : 208;
            chr_Draw_Art(x, TOP + 36, item_Icon(v, n), 2, 110);
            if (is_Done(v, n)) tick((int16_t)(x + 30), TOP + 36, 6);
            const int16_t ax = side < 0 ? 5 : 250;
            mtb_Panel_Fill_Triangle(ax, TOP + 52, (int16_t)(ax - side * 5), TOP + 46, (int16_t)(ax - side * 5), TOP + 58, KIT_DIM);
        }
    }
    // The card.
    const int16_t x1 = 62, x2 = 193, y1 = TOP + 13, y2 = TOP + 92;
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 8, mtb_Kit_Dim(edge, 45));
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 8, edge);
    // A small bounce on the picture when the knob arrives or a chore is ticked.
    int16_t bounce = 0;
    if (v.popMs && v.popMs < 400) bounce = (int16_t)(-6.0f * sinf((float)v.popMs / 400.0f * 3.14159f));
    chr_Draw_Art(104, (int16_t)(TOP + 16 + bounce), item_Icon(v, cur), 3, done ? 170 : 255);
    if (done){
        int16_t r = 10;
        if (v.popMs && v.popMs < 300) r = (int16_t)(4 + v.popMs * 8 / 300);
        tick(176, TOP + 28, r);
    }
    char name[CHR_NAME_LEN + 2];
    name_Of(v, cur, name, sizeof(name));
    const uint16_t paper = mtb_Kit_Dim(edge, 45);
    const uint16_t ink = done ? KIT_GREEN : KIT_TEXT;
    if (mtb_Kit_Text_Width(Terminal8x12, name) <= x2 - x1 - 8) mtb_Kit_Text_Centre(128, TOP + 65, Terminal8x12, ink, name, paper);
    else kk_Words(name, 128, TOP + 64, x2 - x1 - 8, Terminal6x8, ink, 2, paper);
    if (week) mtb_Kit_Text_Centre(128, TOP + 80, Terminal4x6, KIT_LABEL, "PRESS TO SEE IT", paper);
    else if (done) mtb_Kit_Text_Centre(128, TOP + 81, Terminal6x8, KIT_GREEN, "DONE!", paper);
    else {
        const uint8_t n = v.s->chores[v.list[cur]].stars;
        const int16_t sx = (int16_t)(128 - (n - 1) * 6);
        for (int i = 0; i < n; i++) kk_Star((int16_t)(sx + i * 12), TOP + 84, 5, KIT_GOLD);
    }
    // Stars flying up from a chore just done.
    if (v.popMs && v.popMs < 1200 && v.popStars){
        const int16_t y = (int16_t)(TOP + 44 - v.popMs * 26 / 1200);
        snprintf(t, sizeof(t), "+%u", v.popStars);
        kk_Star(74, (int16_t)(y + 5), 6, KIT_GOLD);
        mtb_Kit_Text(83, y, Terminal8x12, KIT_GOLD, t, mtb_Kit_Dim(edge, 45));
    }
    // Every item along the bottom: done ones on green, the one shown framed.
    const int16_t gap = 20, sx = (int16_t)(128 - (items * gap - 4) / 2);
    for (uint8_t i = 0; i < items; i++){
        const int16_t x = (int16_t)(sx + i * gap), y = TOP + 98;
        if (is_Done(v, i)) mtb_Panel_Fill_Round_Rect((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(x + 16), (int16_t)(y + 16), 3, mtb_Kit_Dim(KIT_GREEN, 110));
        chr_Draw_Art(x, y, item_Icon(v, i), 1, i == cur ? 255 : 150);
        if (i == cur) mtb_Panel_Draw_Round_Rect((int16_t)(x - 2), (int16_t)(y - 2), (int16_t)(x + 17), (int16_t)(y + 17), 3, KIT_TEXT);
    }
}

static void week(const Chr_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "MY WEEK", KIT_GOLD);
    static const char* const DAY[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    const int16_t cw = 34, x0 = (int16_t)(128 - 7 * cw / 2);
    uint16_t total = 0;
    uint8_t full = 0;
    for (int i = 0; i < 7; i++){
        const uint8_t ago = (uint8_t)(6 - i);                   // today on the right
        const uint8_t wd = (uint8_t)((v.weekday + 7 - ago) % 7);
        const int16_t cx = (int16_t)(x0 + i * cw + cw / 2);
        uint8_t list[CHR_CHORES];
        const uint8_t due = (uint8_t)chr_List(*v.s, v.child, wd, list);
        uint8_t done = 0;
        for (int c = 0; c < due; c++) done = (uint8_t)(done + chr_Done(*v.s, v.child, v.today, ago, list[c]));
        total = (uint16_t)(total + done);
        if (ago == 0) mtb_Panel_Draw_Round_Rect((int16_t)(cx - 15), TOP + 12, (int16_t)(cx + 15), TOP + 94, 5, KIT_CYAN);
        // A box for each chore that day, from the bottom: green when done.
        for (int c = 0; c < due; c++){
            const int16_t y = (int16_t)(TOP + 78 - c * 7);
            const bool d = chr_Done(*v.s, v.child, v.today, ago, list[c]);
            if (d) mtb_Panel_Fill_Rect((int16_t)(cx - 9), y, (int16_t)(cx + 9), (int16_t)(y + 4), KIT_GREEN);
            else mtb_Panel_Draw_Rect((int16_t)(cx - 9), y, (int16_t)(cx + 9), (int16_t)(y + 4), KIT_DIM);
        }
        if (due && done >= due){ kk_Star(cx, TOP + 19, 6, KIT_GOLD); full++; }
        else if (!due) mtb_Kit_Text_Centre(cx, TOP + 66, Terminal4x6, KIT_DIM, "FREE");
        mtb_Kit_Text_Centre(cx, TOP + 85, Terminal6x8, ago == 0 ? KIT_CYAN : KIT_LABEL, ago == 0 ? "NOW" : DAY[wd]);
    }
    char t[40];
    snprintf(t, sizeof(t), "%u CHORE%s DONE THIS WEEK", total, total == 1 ? "" : "S");
    mtb_Kit_Text_Centre(128, TOP + 98, Terminal6x8, total ? KIT_GOLD : KIT_TEXT, t);
    if (full) snprintf(t, sizeof(t), "%u STAR DAY%s: ALL DONE!", full, full == 1 ? "" : "S");
    else snprintf(t, sizeof(t), "DO THEM ALL FOR A STAR DAY");
    mtb_Kit_Text_Centre(128, TOP + 109, Terminal4x6, KIT_LABEL, t);
}

static void all_Done(const Chr_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "", KIT_GOLD);
    // A ring of stars turning round a big one.
    const float a0 = (float)v.frame * 0.05f;
    for (int i = 0; i < 8; i++){
        const float a = a0 + i * 0.785398f;
        kk_Star((int16_t)(128 + 112 * cosf(a)), (int16_t)(TOP + 56 + 46 * sinf(a)), 4, i % 2 ? KIT_GOLD : KIT_ORANGE);
    }
    big_Centre(128, TOP + 16, 3, KIT_GOLD, "ALL DONE!");
    char name[20], t[48];
    mtb_Kit_To_Ascii(name, sizeof(name), kk_Name(*v.k));
    mtb_Kit_Upper(name);
    snprintf(t, sizeof(t), "AMAZING, %s!", name);
    mtb_Kit_Text_Centre(128, TOP + 58, Terminal8x12, KIT_TEXT, t);
    if (v.bonus){
        kk_Star(86, TOP + 82, 7, KIT_GOLD);
        mtb_Kit_Text(98, TOP + 78, Terminal8x12, KIT_GOLD, "+1 BONUS");
    } else mtb_Kit_Text_Centre(128, TOP + 78, Terminal6x8, KIT_GREEN, "EVERY CHORE TODAY");
    mtb_Kit_Text_Centre(128, PANEL_RES_Y - 8, Terminal4x6, KIT_LABEL, "PRESS TO SEE YOUR CHORES");
    if (v.confettiMs) kk_Confetti(v.confettiMs, 777u, TOP);
}

void chr_Draw(const Chr_View_t& v){
    switch (v.screen){
        case CHR_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case CHR_SCR_WEEK: week(v); break;
        case CHR_SCR_ALL_DONE: all_Done(v); break;
        default: today(v); break;
    }
}
