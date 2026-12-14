// Animal Quiz's screens, 256 x 118 under the status bar.
#include "anq_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define LINE (TOP + 97)                 // the line under the choices: the question, or how it went

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c, int percent){
    return MTB_KIT_RGB(((c >> 16) & 0xFF) * percent / 100, ((c >> 8) & 0xFF) * percent / 100, (c & 0xFF) * percent / 100);
}

// A picture, @p scale screen pixels to each of its pixels (up to 5), over @p bg, drawn in one go; @p percent dims it.
static uint16_t art[80 * 80];
static void picture(const char* const* rows, int16_t x, int16_t y, int scale, uint16_t bg, int percent = 100){
    if (!rows) return;
    if (scale < 1) scale = 1;
    if (scale > 5) scale = 5;
    const int n = 16 * scale;
    for (int r = 0; r < 16; r++){
        for (int c = 0; c < 16; c++){
            const uint32_t col = anq_Art_Colour(rows[r][c]);
            const uint16_t px = col == 0xFFFFFFFFu ? bg : rgb(col, percent);
            for (int dy = 0; dy < scale; dy++){
                uint16_t* p = &art[(r * scale + dy) * n + c * scale];
                for (int dx = 0; dx < scale; dx++) p[dx] = px;
            }
        }
    }
    mtb_Panel_Draw_FrameRGB565(x, y, (int16_t)n, (int16_t)n, art);
}
static const char* const* animal_Art(uint8_t a){ return ANQ_ANIMALS[a % ANQ_ANIMAL_COUNT].art; }

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// A choice box: the knob's ring, green when right, red when picked wrongly, gold when shown as the answer.
static uint16_t box(const Anq_View_t& v, int c, int16_t x1, int16_t y1, int16_t x2, int16_t y2){
    const bool answer = c == v.q->answer;
    uint16_t fill = MTB_KIT_RGB(20, 22, 44), ring = MTB_KIT_RGB(70, 80, 130);
    if (v.phase == ANQ_RIGHT && answer){ fill = MTB_KIT_RGB(20, 100, 40); ring = KIT_GREEN; }
    else if (v.phase == ANQ_SHOW && answer){ fill = v.flash ? MTB_KIT_RGB(140, 100, 0) : MTB_KIT_RGB(70, 52, 0); ring = KIT_GOLD; }
    else if (v.wrong == c && (v.phase == ANQ_WRONG || v.phase == ANQ_SHOW)){ fill = MTB_KIT_RGB(110, 20, 20); ring = KIT_RED; }
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 6, fill);
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 6, ring);
    if (v.phase == ANQ_ASKING && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 2), (int16_t)(y1 - 2), (int16_t)(x2 + 2), (int16_t)(y2 + 2), 8, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 1), (int16_t)(y1 - 1), (int16_t)(x2 + 1), (int16_t)(y2 + 1), 7, KIT_TEXT);
    }
    return fill;
}

// A right answer hops.
static int16_t hop(const Anq_View_t& v, int c){
    if (v.phase != ANQ_RIGHT || c != v.q->answer) return 0;
    const float t = (v.ms - v.phaseMs) / 1000.0f;
    if (t > 1.2f) return 0;
    return (int16_t)(-fabsf(sinf(t * 7.85f)) * 5.0f);
}

// How it went, or the question, on the line under the choices; and the line at the bottom.
static void status(const Anq_View_t& v, const char* asking){
    char t[48];
    const Anq_Question_t& q = *v.q;
    const char* name = ANQ_ANIMALS[q.animal % ANQ_ANIMAL_COUNT].name;
    switch (v.phase){
        case ANQ_RIGHT:
            if (q.kind == ANQ_PLACE) snprintf(t, sizeof(t), "YES! %s!", ANQ_PLACES[q.choice[q.answer] % ANQ_PLACE_COUNT].name);
            else snprintf(t, sizeof(t), "YES! %s %s!", anq_Article(q.animal), name);
            for (char* p = t; *p; p++) *p = (char)toupper((unsigned char)*p);
            mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GREEN, t);
            break;
        case ANQ_WRONG: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_ORANGE, "OOPS! TRY AGAIN"); break;
        case ANQ_SHOW: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GOLD, "IT'S THIS ONE"); break;
        default: if (asking) mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_CYAN, asking); break;
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "TURN TO CHOOSE, PRESS TO PICK, PRESS TWICE TO HEAR AGAIN");
}

// Find it, who says: the question above three pictures.
static void ask_Pictures(const Anq_View_t& v){
    const Anq_Question_t& q = *v.q;
    char t[48];
    anq_Shown(q, t, sizeof(t));
    const bool asking = v.phase == ANQ_ASKING || v.phase == ANQ_WRONG;
    if (asking) mtb_Kit_Text_Centre(128, TOP + 12, Terminal8x12, q.kind == ANQ_SOUND ? KIT_GOLD : KIT_CYAN, t);
    else {
        char a[64];
        anq_Answer_Text(q, a, sizeof(a));
        for (char* p = a; *p; p++) *p = (char)toupper((unsigned char)*p);
        char fit[48];
        mtb_Kit_Fit(fit, sizeof(fit), Terminal8x12, a, 250);
        mtb_Kit_Text_Centre(128, TOP + 12, Terminal8x12, v.phase == ANQ_RIGHT ? KIT_GREEN : KIT_GOLD, fit);
    }
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(10 + c * 84), y = TOP + 26;
        const uint16_t fill = box(v, c, x, y, (int16_t)(x + 71), (int16_t)(y + 67));
        picture(animal_Art(q.choice[c]), (int16_t)(x + 4), (int16_t)(y + 2 + hop(v, c)), 4, fill);
    }
    status(v, nullptr);
}

// The big picture on the left, in a frame.
static void left_Picture(const Anq_View_t& v){
    const int16_t dy = v.phase == ANQ_RIGHT ? hop(v, v.q->answer) : 0;
    mtb_Panel_Draw_Round_Rect(4, TOP + 11, 89, TOP + 95, 6, MTB_KIT_RGB(70, 80, 130));
    picture(animal_Art(v.q->animal), 7, (int16_t)(TOP + 13 + dy), 5, BLACK);
}

// Name it: the big picture, three names.
static void ask_Name(const Anq_View_t& v){
    const Anq_Question_t& q = *v.q;
    left_Picture(v);
    for (int c = 0; c < 3; c++){
        const int16_t y = (int16_t)(TOP + 11 + c * 29);
        box(v, c, 98, y, 251, (int16_t)(y + 25));
        char w[16];
        snprintf(w, sizeof(w), "%s", ANQ_ANIMALS[q.choice[c] % ANQ_ANIMAL_COUNT].name);
        for (char* p = w; *p; p++) *p = (char)toupper((unsigned char)*p);
        const int scale = mtb_Kit_Big_Text_Width(Terminal8x12, 2, w) <= 148 ? 2 : 1;
        big_Centre(175, (int16_t)(y + (scale == 2 ? 1 : 7)), scale, KIT_TEXT, w);
    }
    status(v, "WHAT ANIMAL IS THIS?");
}

// Homes: the big picture, three places.
static void ask_Place(const Anq_View_t& v){
    const Anq_Question_t& q = *v.q;
    left_Picture(v);
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(98 + c * 52), y = TOP + 11;
        const uint16_t fill = box(v, c, x, y, (int16_t)(x + 49), (int16_t)(y + 84));
        const Anq_Place_t& p = ANQ_PLACES[q.choice[c] % ANQ_PLACE_COUNT];
        picture(p.art, (int16_t)(x + 9), (int16_t)(y + 12 + hop(v, c)), 2, fill);
        const uint8_t* font = mtb_Kit_Text_Width(Terminal6x8, p.name) <= 46 ? Terminal6x8 : Terminal4x6;
        mtb_Kit_Text_Centre((int16_t)(x + 25), (int16_t)(y + 58), font, KIT_TEXT, p.name, fill);
    }
    char t[48];
    snprintf(t, sizeof(t), "WHERE DOES THE %s LIVE?", ANQ_ANIMALS[q.animal % ANQ_ANIMAL_COUNT].name);
    for (char* p = t; *p; p++) *p = (char)toupper((unsigned char)*p);
    char fit[48];
    mtb_Kit_Fit(fit, sizeof(fit), Terminal8x12, t, 250);
    status(v, fit);
}

// The menu: the four activities; the child's level has a gold star.
static void menu(const Anq_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "ANIMAL QUIZ", KIT_GOLD);
    static const uint16_t colors[ANQ_LEVELS] = {KIT_CYAN, KIT_GOLD, KIT_ORANGE, KIT_GREEN};
    for (int i = 0; i < ANQ_LEVELS; i++){
        const int16_t x = (int16_t)(6 + i * 62), y = TOP + 13;
        const bool on = v.s->activities & (1u << i), sel = v.menu == i;
        const uint16_t c = on ? colors[i] : KIT_DIM;
        const uint16_t fill = sel ? mtb_Kit_Dim(c, 50) : BLACK;
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + 57), (int16_t)(y + 80), 7, fill);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + 57), (int16_t)(y + 80), 7, sel ? c : mtb_Kit_Dim(c, 110));
        if (on){
            switch (i){
                case ANQ_FIND: picture(animal_Art(8), (int16_t)(x + 13), (int16_t)(y + 6), 2, fill); break;       // the lion
                case ANQ_SOUND:
                    picture(animal_Art(2), (int16_t)(x + 13), (int16_t)(y + 8), 2, fill);                         // the cow
                    mtb_Kit_Text((int16_t)(x + 30), (int16_t)(y + 3), Terminal4x6, KIT_TEXT, "MOO!", fill);
                    break;
                case ANQ_NAME:
                    picture(animal_Art(9), (int16_t)(x + 9), (int16_t)(y + 6), 2, fill);                          // the elephant
                    mtb_Kit_Text((int16_t)(x + 44), (int16_t)(y + 8), Terminal8x12, KIT_GOLD, "?", fill);
                    break;
                default: picture(ANQ_PLACES[ANQ_FARM].art, (int16_t)(x + 13), (int16_t)(y + 6), 2, fill); break;
            }
        } else mtb_Kit_Text_Centre((int16_t)(x + 29), (int16_t)(y + 18), Terminal6x8, KIT_DIM, "OFF");
        mtb_Kit_Text_Centre((int16_t)(x + 29), (int16_t)(y + 46), Terminal6x8, sel ? KIT_TEXT : (on ? KIT_LABEL : KIT_DIM), anq_Level_Name((uint8_t)i), fill);
        if (on && v.level == i) kk_Star((int16_t)(x + 29), (int16_t)(y + 66), 7, KIT_GOLD);
    }
    char a[64], name[20];
    mtb_Kit_To_Ascii(name, sizeof(name), kk_Name(*v.k));
    mtb_Kit_Upper(name);
    snprintf(a, sizeof(a), "%s'S LEVEL: %s   ANIMALS KNOWN %u/%u", name, anq_Level_Name(v.level), v.met, ANQ_ANIMAL_COUNT);
    char fit[64];
    mtb_Kit_Fit(fit, sizeof(fit), Terminal6x8, a, 252);
    mtb_Kit_Text_Centre(128, TOP + 98, Terminal6x8, KIT_GOLD, fit);
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO PLAY, HOLD: WHO IS PLAYING"
                                                                          : "TURN TO CHOOSE, PRESS TO PLAY");
}

// The result: the score, and the round's animals (the ones missed dim).
static void result(const Anq_View_t& v){
    clear();
    kk_Header(*v.k, TOP, anq_Level_Name(v.activity), KIT_GOLD);
    char t[48];
    snprintf(t, sizeof(t), "%u / %u", v.right, ANQ_ROUND);
    big_Centre(128, TOP + 12, 2, v.right >= 7 ? KIT_GOLD : KIT_TEXT, t);
    const char* words = v.right >= 7 ? "AMAZING!" : v.right >= 5 ? "WELL DONE!" : v.right >= 3 ? "GOOD WORK!" : "GOOD TRY!";
    if (v.stars) snprintf(t, sizeof(t), "%s   +%u STAR%s", words, v.stars, v.stars == 1 ? "" : "S");
    else snprintf(t, sizeof(t), "%s", words);
    mtb_Kit_Text_Centre(128, TOP + 39, Terminal6x8, KIT_TEXT, t);
    for (int i = 0; i < ANQ_ROUND; i++){
        const uint8_t a = v.found[i];
        const bool missed = a & 0x80;
        picture(animal_Art(a & 0x7F), (int16_t)(2 + i * 32), TOP + 51, 2, BLACK, missed ? 20 : 100);
    }
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", anq_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 89, Terminal6x8, KIT_GREEN, t); }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", anq_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 89, Terminal6x8, KIT_CYAN, t); }
    else { snprintf(t, sizeof(t), "ANIMALS KNOWN: %u OF %u", v.met, ANQ_ANIMAL_COUNT); mtb_Kit_Text_Centre(128, TOP + 89, Terminal6x8, KIT_LABEL, t); }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.right * 7919u + v.activity, TOP);
}

void anq_Draw(const Anq_View_t& v){
    switch (v.screen){
        case ANQ_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); return;
        case ANQ_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); return;
        case ANQ_SCR_RESULT: result(v); return;
        case ANQ_SCR_ASK: break;
        default: menu(v); return;
    }
    clear();
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.number, ANQ_ROUND);
    kk_Header(*v.k, TOP, t, KIT_GOLD);
    switch (v.q->kind){
        case ANQ_NAME: ask_Name(v); break;
        case ANQ_PLACE: ask_Place(v); break;
        default: ask_Pictures(v); break;
    }
}
