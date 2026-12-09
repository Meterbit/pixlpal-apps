// Echo Lights' screens, 256 x 118 under the status bar.
#include "ecl_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define PAD_Y (TOP + 18)
#define PAD_H 62

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }

static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint16_t dim(uint32_t c, int percent){
    return MTB_KIT_RGB(((c >> 16) & 0xFF) * percent / 100, ((c >> 8) & 0xFF) * percent / 100, (c & 0xFF) * percent / 100);
}

// The pads in a row: dim when quiet, bright with a glow when lit, a white ring round the one the knob is on.
static void pads(const Ecl_View_t& v){
    const int n = v.pads ? v.pads : 4;
    const int gap = n == 6 ? 5 : 7, margin = 7;
    const int w = (PANEL_RES_X - 2 * margin - gap * (n - 1)) / n;
    const int x0 = (PANEL_RES_X - (w * n + gap * (n - 1))) / 2;
    for (int p = 0; p < n; p++){
        const int16_t x = (int16_t)(x0 + p * (w + gap)), y = PAD_Y;
        const uint32_t c = ecl_Colour((uint8_t)n, (uint8_t)p);
        const bool lit = v.lit == p;
        if (v.showCursor && v.cursor == p) mtb_Panel_Draw_Round_Rect((int16_t)(x - 3), (int16_t)(y - 3), (int16_t)(x + w + 2), (int16_t)(y + PAD_H + 2), 9, KIT_TEXT);
        mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w - 1), (int16_t)(y + PAD_H - 1), 7, lit ? rgb(c) : dim(c, 22));
        if (lit){
            mtb_Panel_Draw_Round_Rect((int16_t)(x + 1), (int16_t)(y + 1), (int16_t)(x + w - 2), (int16_t)(y + PAD_H - 2), 6, MTB_KIT_RGB(255, 255, 255));
            mtb_Panel_Fill_Circle((int16_t)(x + w / 2), (int16_t)(y + PAD_H / 2 - 6), w > 40 ? 9 : 6, MTB_KIT_RGB(255, 255, 255));
        }
        const uint16_t ink = lit ? BLACK : dim(c, 75), paper = lit ? rgb(c) : dim(c, 22);
        if (v.s && v.s->names == ECL_NAMES_COLOURS){
            const uint8_t* font = (n == 6 || w < 50) ? Terminal4x6 : Terminal6x8;
            mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + PAD_H - 13), font, ink, ecl_Colour_Name((uint8_t)n, (uint8_t)p), paper);
        } else if (v.s && v.s->names == ECL_NAMES_NOTES){
            mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + PAD_H - 17), Terminal8x12, ink, ecl_Note_Name((uint8_t)n, (uint8_t)p), paper);
        }
    }
}

// Tries left, as little hearts at the left of the line under the pads.
static void hearts(uint8_t n){
    for (int i = 0; i < n; i++){
        const int16_t x = (int16_t)(8 + i * 13), y = PAD_Y + PAD_H + 9;
        mtb_Panel_Fill_Circle(x, y, 3, KIT_RED);
        mtb_Panel_Fill_Circle((int16_t)(x + 5), y, 3, KIT_RED);
        mtb_Panel_Fill_Triangle((int16_t)(x - 3), (int16_t)(y + 1), (int16_t)(x + 8), (int16_t)(y + 1), (int16_t)(x + 2), (int16_t)(y + 7), KIT_RED);
    }
}

static void bottom(const char* big, uint16_t color, const char* small){
    if (big) mtb_Kit_Text_Centre(128, PAD_Y + PAD_H + 6, Terminal8x12, color, big);
    if (small) mtb_Kit_Text_Centre(128, PANEL_RES_Y - 7, Terminal4x6, KIT_LABEL, small);
}

static void menu(const Ecl_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "ECHO LIGHTS", KIT_GOLD);
    const char* names[2] = {"PLAY", "FREE PLAY"};
    const uint16_t colors[2] = {KIT_GREEN, KIT_CYAN};
    for (int i = 0; i < 2; i++){
        const int16_t x = (int16_t)(18 + i * 116), y = TOP + 16;
        const bool sel = v.menu == i;
        const uint16_t c = colors[i];
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, x + 104, y + 82, 8, mtb_Kit_Dim(c, 60));
        mtb_Panel_Draw_Round_Rect(x, y, x + 104, y + 82, 8, sel ? c : mtb_Kit_Dim(c, 110));
        // Little pads: lit in turn on PLAY, all lit on FREE PLAY.
        for (int p = 0; p < 4; p++){
            const int16_t px = (int16_t)(x + 16 + p * 19), py = (int16_t)(y + 18);
            const uint32_t pc = ecl_Colour(4, (uint8_t)p);
            const bool on = i == 1 || p == 2;
            mtb_Panel_Fill_Round_Rect(px, py, (int16_t)(px + 14), (int16_t)(py + 24), 3, on ? rgb(pc) : dim(pc, 30));
        }
        mtb_Kit_Text_Centre((int16_t)(x + 52), (int16_t)(y + 60), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, names[i], sel ? mtb_Kit_Dim(c, 60) : BLACK);
    }
    char a[48];
    const uint8_t real = v.k->real[v.k->child] % ECL_CHILDREN;
    const uint8_t best = v.s->best[real][v.level];
    if (best) snprintf(a, sizeof(a), "LEVEL %u: %s   BEST %u", v.level + 1, ecl_Level_Name(v.level), best);
    else snprintf(a, sizeof(a), "LEVEL %u: %s", v.level + 1, ecl_Level_Name(v.level));
    mtb_Kit_Text_Centre(128, PANEL_RES_Y - 8, Terminal4x6, KIT_LABEL, a);
}

static void game(const Ecl_View_t& v){
    clear();
    char title[24];
    snprintf(title, sizeof(title), "ROUND %u", v.length ? v.length : 1);
    kk_Header(*v.k, TOP, title, KIT_GOLD);
    pads(v);
    hearts(v.tries);
    char t[32];
    switch (v.phase){
        case ECL_READY: bottom("WATCH AND LISTEN", KIT_GOLD, nullptr); break;
        case ECL_SHOW: bottom("WATCH AND LISTEN", KIT_GOLD, nullptr); break;
        case ECL_TURN:
            snprintf(t, sizeof(t), "YOUR TURN  %u / %u", v.input, v.length);
            bottom(t, KIT_GREEN, "TURN TO MOVE, PRESS TO TAP A PAD");
            break;
        case ECL_GOOD: bottom("WELL DONE!", KIT_GREEN, nullptr); break;
        default: bottom("OOPS! IT WAS THIS ONE", KIT_ORANGE, v.tries ? "WATCH AGAIN AND HAVE ANOTHER GO" : nullptr); break;
    }
}

static void result(const Ecl_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "ECHO LIGHTS", KIT_GOLD);
    char t[40];
    if (v.score == 0){
        const char* big = "GOOD TRY!";
        const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 2, big);
        mtb_Kit_Big_Text((int16_t)(128 - w / 2), TOP + 26, Terminal8x12, 2, KIT_GOLD, big);
        mtb_Kit_Text_Centre(128, TOP + 62, Terminal6x8, KIT_TEXT, "WATCH THE LIGHTS CLOSELY,");
        mtb_Kit_Text_Centre(128, TOP + 73, Terminal6x8, KIT_TEXT, "THEN TAP THE SAME PADS");
    } else {
        mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "YOU REMEMBERED");
        snprintf(t, sizeof(t), "%u", v.score);
        const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 3, t);
        mtb_Kit_Big_Text((int16_t)(128 - w / 2), TOP + 24, Terminal8x12, 3, v.newBest ? KIT_GOLD : KIT_TEXT, t);
        mtb_Kit_Text_Centre(128, TOP + 62, Terminal6x8, KIT_LABEL, v.score == 1 ? "LIGHT IN A ROW" : "LIGHTS IN A ROW");
        char stars[16] = "";
        if (v.stars) snprintf(stars, sizeof(stars), "   +%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
        if (v.newBest) snprintf(t, sizeof(t), "NEW BEST!%s", stars);
        else snprintf(t, sizeof(t), "BEST %u%s", v.best, stars);
        mtb_Kit_Text_Centre(128, TOP + 76, Terminal6x8, v.newBest ? KIT_GOLD : KIT_TEXT, t);
    }
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", ecl_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 89, Terminal6x8, KIT_GREEN, t); }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", ecl_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 89, Terminal6x8, KIT_CYAN, t); }
    mtb_Kit_Text_Centre(128, PANEL_RES_Y - 8, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.score * 7919u, TOP);
}

static void free_Play(const Ecl_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "FREE PLAY", KIT_CYAN);
    pads(v);
    bottom("MAKE A TUNE!", KIT_CYAN, "TURN TO MOVE, PRESS TO PLAY, HOLD FOR THE MENU");
}

void ecl_Draw(const Ecl_View_t& v){
    switch (v.screen){
        case ECL_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case ECL_SCR_GAME: game(v); break;
        case ECL_SCR_RESULT: result(v); break;
        case ECL_SCR_FREE: free_Play(v); break;
        case ECL_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); break;
        default: menu(v); break;
    }
}
