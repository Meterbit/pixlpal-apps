// Story Spinner's screens, 256 x 118 under the status bar: three reels (who, where, what) over the story they make.
#include "sty_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define REEL_W 76
#define REEL_GAP 6
#define REEL_Y1 (TOP + 19)
#define REEL_Y2 (TOP + 66)
#define CELL_H (REEL_Y2 - REEL_Y1 + 1)
#define STORY_Y (TOP + 70)

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }

static uint16_t reel_Colour(uint8_t reel){
    static const uint16_t C[STY_REELS] = {MTB_KIT_RGB(255, 120, 40), MTB_KIT_RGB(60, 170, 255), MTB_KIT_RGB(200, 90, 255)};
    return C[reel % STY_REELS];
}
static int16_t reel_X(uint8_t reel){ return (int16_t)((PANEL_RES_X - (STY_REELS * REEL_W + (STY_REELS - 1) * REEL_GAP)) / 2 + reel * (REEL_W + REEL_GAP)); }

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// One item in a reel's window, its top at y (it may be partly outside: only what's inside is drawn).
static void cell(uint8_t reel, uint8_t item, int16_t x, int16_t y, uint8_t level, bool word){
    sty_Draw_Art((int16_t)(x + REEL_W / 2 - 16), (int16_t)(y + 3), reel, item, 2, level, REEL_Y1 + 1, REEL_Y2 - 1);
    const int16_t ty = (int16_t)(y + 37);
    if (word && ty >= REEL_Y1 + 1 && ty + 8 <= REEL_Y2 - 1)
        mtb_Kit_Text_Centre((int16_t)(x + REEL_W / 2), ty, Terminal6x8, level < 255 ? KIT_LABEL : KIT_TEXT, sty_Word(reel, item));
}

static void reels(const Sty_View_t& v){
    for (uint8_t r = 0; r < STY_REELS; r++){
        const int16_t x = reel_X(r);
        const uint16_t c = reel_Colour(r);
        const bool on = v.sel == 0 || v.sel == r + 1;
        mtb_Kit_Text_Centre((int16_t)(x + REEL_W / 2), TOP + 12, Terminal4x6, on ? c : mtb_Kit_Dim(c, 110), sty_Reel_Name(r));
        mtb_Panel_Fill_Round_Rect(x, REEL_Y1, (int16_t)(x + REEL_W - 1), REEL_Y2, 6, mtb_Kit_Dim(c, 28));
        if (v.spinning[r]){
            // Items roll down through the window; the next one comes in from the top.
            const uint32_t p = v.pos[r];
            const uint8_t item = (uint8_t)((v.from[r] + p / 256) % STY_ITEMS);
            const int16_t off = (int16_t)((p % 256) * CELL_H / 256);
            const bool fast = p < 256u * 6;                         // a blur at first
            cell(r, item, x, (int16_t)(REEL_Y1 + off + 5), fast ? 140 : 220, false);
            cell(r, (uint8_t)((item + 1) % STY_ITEMS), x, (int16_t)(REEL_Y1 + off + 5 - CELL_H), fast ? 140 : 220, false);
        } else if (v.spun) cell(r, v.items[r], x, REEL_Y1, 255, true);
        else big_Centre((int16_t)(x + REEL_W / 2), TOP + 31, 2, (v.frame / 12 + r) % 3 == 0 ? KIT_TEXT : mtb_Kit_Dim(c, 200), "?");
        // The frame: bright on the reel(s) the knob chose.
        mtb_Panel_Draw_Round_Rect(x, REEL_Y1, (int16_t)(x + REEL_W - 1), REEL_Y2, 6, on ? c : mtb_Kit_Dim(c, 90));
        if (on && v.sel){
            mtb_Panel_Draw_Round_Rect((int16_t)(x + 1), (int16_t)(REEL_Y1 + 1), (int16_t)(x + REEL_W - 2), (int16_t)(REEL_Y2 - 1), 5, c);
            mtb_Panel_Draw_Round_Rect((int16_t)(x - 2), (int16_t)(REEL_Y1 - 2), (int16_t)(x + REEL_W + 1), (int16_t)(REEL_Y2 + 2), 7, KIT_TEXT);
        }
    }
}

// The story: big letters when it fits in three lines, else smaller.
static void story(const char* text, uint16_t color){
    char ascii[STY_STORY_LEN], lines[6][64];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), text);
    const int big = mtb_Kit_Wrap(ascii, Terminal8x12, 250, &lines[0][0], sizeof(lines[0]), 6);
    if (big <= 3) kk_Words(ascii, 128, (int16_t)(STORY_Y + (3 - big) * 7 + 1), 250, Terminal8x12, color, 3);
    else {
        const int small = mtb_Kit_Wrap(ascii, Terminal6x8, 252, &lines[0][0], sizeof(lines[0]), 6);
        kk_Words(ascii, 128, (int16_t)(STORY_Y + (small < 5 ? (5 - small) * 5 : 0)), 252, Terminal6x8, color, 5);
    }
}

static bool any_Spinning(const Sty_View_t& v){ return v.spinning[0] || v.spinning[1] || v.spinning[2]; }

static void spin_Screen(const Sty_View_t& v){
    clear();
    char t[24];
    if (v.telling){
        const uint32_t s = (v.tellLeftMs + 999) / 1000;
        snprintf(t, sizeof(t), "TELL IT!  %lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
        kk_Header(*v.k, TOP, t, KIT_GREEN);
    } else kk_Header(*v.k, TOP, "STORY SPINNER", KIT_GOLD);
    reels(v);
    if (any_Spinning(v)){
        static const char* const DOTS[4] = {"SPINNING", "SPINNING.", "SPINNING..", "SPINNING..."};
        mtb_Kit_Text_Centre(128, STORY_Y + 14, Terminal8x12, KIT_GOLD, DOTS[(v.frame / 6) % 4]);
    } else if (!v.spun){
        mtb_Kit_Text_Centre(128, STORY_Y + 8, Terminal8x12, (v.frame / 15) % 2 ? KIT_GOLD : KIT_ORANGE, "PRESS TO SPIN!");
        mtb_Kit_Text_Centre(128, STORY_Y + 28, Terminal4x6, KIT_LABEL, "TURN TO CHOOSE ONE REEL TO SPIN AGAIN");
    } else story(v.story, KIT_TEXT);
    if (v.telling && v.tellTotalMs){
        const float f = 1.0f - (float)v.tellLeftMs / (float)v.tellTotalMs;
        mtb_Kit_Bar(0, PANEL_RES_Y - 2, PANEL_RES_X, 2, f, KIT_GREEN, KIT_LINE);
    }
}

static void told(const Sty_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "", KIT_GOLD);
    big_Centre(128, TOP + 14, 2, KIT_GOLD, "WHAT A STORY!");
    for (uint8_t r = 0; r < STY_REELS; r++){
        const int16_t x = (int16_t)(128 - 3 * 40 / 2 + r * 40 + 4);
        const int16_t bob = (int16_t)(((v.frame / 4 + r * 2) % 6) < 3 ? 0 : -2);
        sty_Draw_Art(x, (int16_t)(TOP + 44 + bob), r, v.items[r], 2, 255, TOP, PANEL_RES_Y - 1);
    }
    kk_Star(108, TOP + 91, 7, KIT_GOLD);
    mtb_Kit_Text(120, TOP + 86, Terminal8x12, KIT_GOLD, "+1 STAR");
    mtb_Kit_Text_Centre(128, PANEL_RES_Y - 8, Terminal4x6, KIT_LABEL, "PRESS TO SPIN A NEW STORY");
    if (v.confettiMs) kk_Confetti(v.confettiMs, 1234u, TOP);
}

void sty_Draw(const Sty_View_t& v){
    switch (v.screen){
        case STY_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case STY_SCR_TOLD: told(v); break;
        case STY_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); break;
        default: spin_Screen(v); break;
    }
}
