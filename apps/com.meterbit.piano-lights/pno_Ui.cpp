// Piano Lights' screens, 256 x 118 under the status bar: the notes' lights above, the two-octave keyboard below.
#include "pno_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define RAIN_TOP (TOP + 12)             // the lights fall (or rise) between here...
#define RAIN_BOTTOM 70                  // ...and here, just above the keys
#define KEY_Y 71
#define KEY_BOTTOM 116
#define BLACK_BOTTOM 98
#define PITCH 17                        // a white key and the gap after it
#define HINT_Y 121
#define PX_HALF 6                       // a falling note's height for each half beat

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint16_t dim(uint32_t c, int percent){
    return MTB_KIT_RGB(((c >> 16) & 0xFF) * percent / 100, ((c >> 8) & 0xFF) * percent / 100, (c & 0xFF) * percent / 100);
}
static void hint(const char* text){ mtb_Kit_Text_Centre(128, HINT_Y, Terminal4x6, KIT_LABEL, text); }

// The keys --------------------------------------------------------------------------------------------------------------
static int16_t key_X(uint8_t key){
    const int w = pno_White_Index(key);
    return (int16_t)(pno_Is_Black(key) ? (w + 1) * PITCH - 6 : w * PITCH);
}
static int16_t key_W(uint8_t key){ return pno_Is_Black(key) ? 11 : PITCH - 1; }

/** @brief What a key says on it: its note, its computer-keyboard letter, or nothing. */
static const char* label(const Pno_View_t& v, uint8_t key){
    uint8_t l = v.s ? v.s->labels : PNO_LABEL_AUTO;
    if (l == PNO_LABEL_AUTO) l = v.keyboard ? PNO_LABEL_LETTERS : PNO_LABEL_NOTES;
    if (l == PNO_LABEL_LETTERS) return pno_Key_Letter(key);
    if (l == PNO_LABEL_NOTES) return pno_Is_Black(key) ? "" : pno_Note_Name(key);
    return "";
}

static void keyboard(const Pno_View_t& v){
    const uint16_t ivory = MTB_KIT_RGB(135, 135, 148), ebony = MTB_KIT_RGB(26, 26, 32), ink = MTB_KIT_RGB(40, 40, 52);
    for (uint8_t w = 0; w < PNO_WHITE; w++){
        const uint8_t key = pno_White_Key(w);
        const int16_t x = key_X(key);
        const uint32_t c = pno_Colour(key);
        uint16_t fill = mtb_Kit_Blend(ivory, rgb(c), v.glow[key] / 255.0f);
        if (v.wrong == key) fill = KIT_RED;
        mtb_Panel_Fill_Rect(x, KEY_Y, (int16_t)(x + PITCH - 2), KEY_BOTTOM, fill);
        // A strip of the note's colour at the bottom: "play the red one".
        mtb_Panel_Fill_Rect(x, (int16_t)(KEY_BOTTOM - 3), (int16_t)(x + PITCH - 2), KEY_BOTTOM, v.glow[key] > 60 ? MTB_KIT_RGB(255, 255, 255) : rgb(c));
        const char* t = label(v, key);
        if (t[0]) mtb_Kit_Text_Centre((int16_t)(x + 8), (int16_t)(KEY_BOTTOM - 14), Terminal6x8, v.glow[key] > 120 ? BLACK : ink, t, fill);
    }
    for (uint8_t key = 0; key < PNO_KEYS; key++){
        if (!pno_Is_Black(key)) continue;
        const int16_t x = key_X(key);
        uint16_t fill = mtb_Kit_Blend(ebony, rgb(pno_Colour(key)), v.glow[key] / 255.0f);
        if (v.wrong == key) fill = KIT_RED;
        mtb_Panel_Fill_Rect((int16_t)(x - 1), KEY_Y, (int16_t)(x + 11), (int16_t)(BLACK_BOTTOM + 1), BLACK);
        mtb_Panel_Fill_Rect(x, KEY_Y, (int16_t)(x + 10), BLACK_BOTTOM, fill);
        const char* t = label(v, key);
        if (t[0]) mtb_Kit_Text_Centre((int16_t)(x + 6), (int16_t)(BLACK_BOTTOM - 8), Terminal4x6, v.glow[key] > 120 ? BLACK : KIT_LABEL, t, fill);
    }
    if (v.showCursor){
        // The knob's key: a gold frame, and an arrow above it.
        const int16_t x = (int16_t)(v.cursor * PITCH);
        mtb_Panel_Draw_Rect((int16_t)(x - 1), (int16_t)(KEY_Y - 1), (int16_t)(x + PITCH - 1), (int16_t)(KEY_BOTTOM + 1), KIT_GOLD);
        mtb_Panel_Draw_Rect(x, KEY_Y, (int16_t)(x + PITCH - 2), KEY_BOTTOM, KIT_GOLD);
        mtb_Panel_Fill_Triangle((int16_t)(x + 3), (int16_t)(RAIN_BOTTOM - 5), (int16_t)(x + 13), (int16_t)(RAIN_BOTTOM - 5), (int16_t)(x + 8), (int16_t)(RAIN_BOTTOM - 1), KIT_GOLD);
    }
}

/** @brief A falling or rising light over @p key, from @p top to @p bottom (clipped to the rain). */
static void light(uint8_t key, int top, int bottom, uint16_t color){
    if (top < RAIN_TOP) top = RAIN_TOP;
    if (bottom > RAIN_BOTTOM) bottom = RAIN_BOTTOM;
    if (bottom < top) return;
    const int16_t x = key_X(key);
    const int16_t x0 = (int16_t)(pno_Is_Black(key) ? x + 1 : x + 2), x1 = (int16_t)(pno_Is_Black(key) ? x + 9 : x + 13);
    if (bottom - top >= 4) mtb_Panel_Fill_Round_Rect(x0, (int16_t)top, x1, (int16_t)bottom, 2, color);
    else mtb_Panel_Fill_Rect(x0, (int16_t)top, x1, (int16_t)bottom, color);
}

static void header(const Pno_View_t& v, const char* title, uint16_t color){ kk_Header(*v.k, TOP, title, color); }

// The menu --------------------------------------------------------------------------------------------------------------
static void mini_Keys(int16_t x, int16_t y, int lit){
    for (int i = 0; i < 7; i++){
        const uint16_t c = i == lit ? rgb(pno_Colour(pno_White_Key((uint8_t)i))) : MTB_KIT_RGB(150, 150, 162);
        mtb_Panel_Fill_Rect((int16_t)(x + i * 8), y, (int16_t)(x + i * 8 + 6), (int16_t)(y + 18), c);
    }
    for (int i = 0; i < 6; i++) if (i != 2) mtb_Panel_Fill_Rect((int16_t)(x + i * 8 + 5), y, (int16_t)(x + i * 8 + 9), (int16_t)(y + 10), BLACK);
}
static void music_Note(int16_t x, int16_t y, uint16_t c){
    mtb_Panel_Fill_Circle(x, y, 4, c);
    mtb_Panel_Fill_Rect((int16_t)(x + 3), (int16_t)(y - 14), (int16_t)(x + 4), y, c);
    mtb_Panel_Fill_Rect((int16_t)(x + 3), (int16_t)(y - 14), (int16_t)(x + 8), (int16_t)(y - 12), c);
}

static void menu(const Pno_View_t& v){
    clear();
    header(v, "PIANO LIGHTS", KIT_GOLD);
    static const char* const NAMES[3] = {"FREE PLAY", "SONGS", "ECHO"};
    const uint16_t colors[3] = {KIT_CYAN, KIT_GREEN, MTB_KIT_RGB(255, 90, 200)};
    for (int i = 0; i < 3; i++){
        const int16_t x = (int16_t)(6 + i * 84), y = TOP + 14, w = 76, h = 80;
        const bool sel = v.menu == i;
        const uint16_t c = colors[i];
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, mtb_Kit_Dim(c, 60));
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, sel ? c : mtb_Kit_Dim(c, 110));
        const int16_t kx = (int16_t)(x + 11), ky = (int16_t)(y + 36);
        if (i == 0){
            mini_Keys(kx, ky, 4);
            const uint16_t g = rgb(pno_Colour(7));
            mtb_Panel_Fill_Rect((int16_t)(kx + 33), (int16_t)(y + 20), (int16_t)(kx + 37), (int16_t)(y + 32), g);
            mtb_Panel_Fill_Rect((int16_t)(kx + 17), (int16_t)(y + 10), (int16_t)(kx + 21), (int16_t)(y + 18), rgb(pno_Colour(4)));
        } else if (i == 1){
            mini_Keys(kx, ky, 2);
            mtb_Panel_Fill_Rect((int16_t)(kx + 17), (int16_t)(y + 24), (int16_t)(kx + 21), (int16_t)(y + 33), rgb(pno_Colour(4)));
            mtb_Panel_Fill_Rect((int16_t)(kx + 1), (int16_t)(y + 12), (int16_t)(kx + 5), (int16_t)(y + 21), mtb_Kit_Dim(rgb(pno_Colour(0)), 140));
            kk_Star((int16_t)(x + w - 14), (int16_t)(y + 14), 6, KIT_GOLD);
        } else {
            mini_Keys(kx, ky, -1);
            music_Note((int16_t)(x + 24), (int16_t)(y + 28), KIT_GOLD);
            music_Note((int16_t)(x + 46), (int16_t)(y + 24), KIT_CYAN);
        }
        mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + 62), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, NAMES[i], sel ? mtb_Kit_Dim(c, 60) : BLACK);
    }
    if (v.keyboard){
        mtb_Panel_Fill_Circle(36, HINT_Y + 2, 2, KIT_GREEN);
        mtb_Kit_Text(42, HINT_Y, Terminal4x6, KIT_GREEN, "KEYBOARD READY: PLAY Z TO M AND Q TO I");
    } else hint("NO KEYBOARD? TURN AND PRESS THE KNOB TO PLAY");
}

// Free Play -------------------------------------------------------------------------------------------------------------
static void free_Play(const Pno_View_t& v){
    clear();
    header(v, "FREE PLAY", KIT_CYAN);
    if (v.lastKey >= 0){
        const uint16_t c = rgb(pno_Colour((uint8_t)v.lastKey));
        mtb_Kit_Big_Text(6, RAIN_TOP + 2, Terminal8x12, 2, c, pno_Note_Name((uint8_t)v.lastKey));
    }
    char t[24];
    snprintf(t, sizeof(t), "SOUND: %s", pno_Sound_Name(v.sound));
    mtb_Kit_Text_Right(251, RAIN_TOP + 2, Terminal4x6, KIT_LABEL, t);
    // Each note played rises as a light, as long as it was held.
    for (int i = 0; v.lights && i < PNO_LIGHTS; i++){
        const Pno_Light_t& l = v.lights[i];
        if (l.key < 0) continue;
        const int top = RAIN_BOTTOM - (int)((v.ms - l.start) * 40 / 1000);
        int bottom = l.end ? RAIN_BOTTOM - (int)((v.ms - l.end) * 40 / 1000) : RAIN_BOTTOM;
        const int t2 = bottom - top < 3 ? bottom - 3 : top;
        if (bottom < RAIN_TOP) continue;
        const int fade = 35 + 65 * (bottom - RAIN_TOP) / (RAIN_BOTTOM - RAIN_TOP);
        light((uint8_t)l.key, t2, bottom, dim(pno_Colour((uint8_t)l.key), fade));
    }
    keyboard(v);
    hint(v.keyboard ? "PLAY THE LETTER KEYS.  TAB: NEW SOUND.  ESC: MENU"
                    : "TURN AND PRESS TO PLAY. DOUBLE PRESS: NEW SOUND");
}

// Learn a Song ----------------------------------------------------------------------------------------------------------
static void songs(const Pno_View_t& v){
    clear();
    header(v, "LEARN A SONG", KIT_GREEN);
    const uint8_t real = v.k->real[v.k->child] % PNO_CHILDREN;
    for (uint8_t i = 0; i < PNO_SONGS; i++){
        const int16_t y = (int16_t)(TOP + 13 + i * 15);
        const bool sel = v.song == i;
        const uint32_t c = pno_Colour(pno_White_Key(i));
        if (sel) mtb_Panel_Fill_Round_Rect(8, y, 247, (int16_t)(y + 13), 4, dim(c, 45));
        mtb_Panel_Fill_Circle(16, (int16_t)(y + 6), 3, sel ? KIT_TEXT : rgb(c));
        mtb_Kit_Text(26, (int16_t)(y + 1), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, pno_Song(i).name, sel ? dim(c, 45) : BLACK);
        const uint8_t got = v.s->songStars[real][i];
        for (int s = 0; s < 3; s++) kk_Star((int16_t)(214 + s * 12), (int16_t)(y + 6), 5, s < got ? KIT_GOLD : KIT_DIM);
    }
    hint("TURN TO CHOOSE, PRESS TO PLAY, HOLD FOR THE MENU");
}

static void learn(const Pno_View_t& v){
    clear();
    const Pno_Song_t& song = pno_Song(v.song);
    header(v, song.name, KIT_GREEN);
    // Progress along the song, a thin line under the header.
    mtb_Panel_Draw_HLine(RAIN_TOP - 1, 0, 255, KIT_LINE);
    mtb_Panel_Draw_HLine(RAIN_TOP - 1, 0, (int16_t)(256 * v.pos / song.count), KIT_GREEN);
    // The notes to come fall onto their keys; the next one waits there, glowing.
    const float pulse = 0.8f + 0.2f * sinf(v.ms * 0.008f);
    int start = 0;
    for (uint8_t i = 0; i < song.count; i++){
        const int h = song.halves[i] * PX_HALF;
        const int bottom = RAIN_BOTTOM - (int)lroundf((start - v.scroll) * PX_HALF);
        start += song.halves[i];
        if (bottom < RAIN_TOP) break;
        if (i + 1 < v.pos - 1) continue;
        const uint8_t key = song.keys[i];
        const uint32_t c = pno_Colour(key);
        uint16_t color;
        if (i < v.pos) color = MTB_KIT_RGB(255, 255, 255);
        else if (i == v.pos && !v.demo) color = dim(c, (int)(100 * pulse));
        else color = dim(c, v.demo ? 80 : 45);
        light(key, bottom - h + 2, bottom, color);
        if (i == v.pos && !v.demo){
            // The next note: framed in white, so it stands out from the ones to come.
            const int16_t x = key_X(key);
            const int16_t x0 = (int16_t)(pno_Is_Black(key) ? x : x + 1), x1 = (int16_t)(pno_Is_Black(key) ? x + 10 : x + 14);
            const int top = bottom - h + 1 < RAIN_TOP ? RAIN_TOP : bottom - h + 1;
            mtb_Panel_Draw_Round_Rect(x0, (int16_t)top, x1, (int16_t)(bottom + 1 > RAIN_BOTTOM ? RAIN_BOTTOM : bottom + 1), 3, MTB_KIT_RGB(255, 255, 255));
        }
        if (i == v.pos && !v.demo && h >= 9){
            const char* t = label(v, key);
            if (t[0]){
                const int16_t x = key_X(key), cx = (int16_t)(pno_Is_Black(key) ? x + 5 : x + 8);
                const int16_t ty = (int16_t)(bottom - h / 2 - 2 < RAIN_TOP ? RAIN_TOP : bottom - h / 2 - 2);
                mtb_Kit_Text_Centre(cx, ty, Terminal4x6, BLACK, t, color);
            }
        }
    }
    keyboard(v);
    if (v.demo) hint("LISTEN...");
    else if (v.pos == 0) hint(v.keyboard ? "PLAY THE KEY THAT GLOWS.  TAB: HEAR THE SONG FIRST"
                                         : "TURN TO THE KEY THAT GLOWS AND PRESS. DOUBLE PRESS: HEAR IT");
    else hint(v.keyboard ? "PLAY THE KEY THAT GLOWS.  ESC: SONGS" : "TURN TO THE KEY THAT GLOWS AND PRESS IT");
}

static void song_Done(const Pno_View_t& v){
    clear();
    header(v, "PIANO LIGHTS", KIT_GOLD);
    const char* big = "WELL DONE!";
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 2, big);
    mtb_Kit_Big_Text((int16_t)(128 - w / 2), TOP + 13, Terminal8x12, 2, KIT_GOLD, big);
    char t[48];
    snprintf(t, sizeof(t), "YOU PLAYED %s", pno_Song(v.song).name);
    mtb_Kit_Text_Centre(128, TOP + 41, Terminal6x8, KIT_TEXT, t);
    for (int s = 0; s < 3; s++) kk_Star((int16_t)(98 + s * 30), TOP + 65, 12, s < v.songStars ? KIT_GOLD : KIT_DIM);
    if (v.firstTime) snprintf(t, sizeof(t), "FIRST TIME!   +%u STARS", v.stars);
    else snprintf(t, sizeof(t), "+%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
    mtb_Kit_Text_Centre(128, TOP + 84, Terminal6x8, v.firstTime ? KIT_GREEN : KIT_GOLD, t);
    hint("PRESS FOR THE NEXT SONG, HOLD FOR ALL THE SONGS");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.song * 7919u + 3, TOP);
}

// Echo ------------------------------------------------------------------------------------------------------------------
static void hearts(uint8_t n){
    for (int i = 0; i < n; i++){
        const int16_t x = (int16_t)(8 + i * 13), y = RAIN_TOP + 4;
        mtb_Panel_Fill_Circle(x, y, 3, KIT_RED);
        mtb_Panel_Fill_Circle((int16_t)(x + 5), y, 3, KIT_RED);
        mtb_Panel_Fill_Triangle((int16_t)(x - 3), (int16_t)(y + 1), (int16_t)(x + 8), (int16_t)(y + 1), (int16_t)(x + 2), (int16_t)(y + 7), KIT_RED);
    }
}

static void echo(const Pno_View_t& v){
    clear();
    char t[32];
    snprintf(t, sizeof(t), "ECHO  %u NOTES", v.length);
    header(v, t, MTB_KIT_RGB(255, 90, 200));
    hearts(v.tries);
    snprintf(t, sizeof(t), "COPIED %u", v.copied);
    mtb_Kit_Text_Right(251, RAIN_TOP + 1, Terminal6x8, KIT_GOLD, t);
    const char* big;
    uint16_t c;
    switch (v.phase){
        case PNO_ECHO_TURN: big = "YOUR TURN!"; c = KIT_GREEN; break;
        case PNO_ECHO_GOOD: big = "YES! WELL DONE!"; c = KIT_GREEN; break;
        case PNO_ECHO_FAIL: big = v.tries ? "OOPS! LISTEN AGAIN" : "GOOD TRY!"; c = KIT_ORANGE; break;
        default: big = "LISTEN..."; c = KIT_GOLD; break;
    }
    mtb_Kit_Text_Centre(128, RAIN_TOP + 13, Terminal8x12, c, big);
    // A dot for each note of the phrase: lit as Pixlpal plays it, then as the child copies it.
    const int n = v.length, gap = 18;
    const int16_t x0 = (int16_t)(128 - (n - 1) * gap / 2), y = RAIN_TOP + 37;
    for (int i = 0; i < n; i++){
        const int16_t x = (int16_t)(x0 + i * gap);
        const bool on = v.phase == PNO_ECHO_TURN || v.phase == PNO_ECHO_FAIL ? i < v.input
                      : v.phase == PNO_ECHO_GOOD ? true : i < v.input;
        const bool showColour = v.phase != PNO_ECHO_TURN && v.phase != PNO_ECHO_FAIL;
        const uint16_t col = showColour ? rgb(pno_Colour(v.phrase[i])) : KIT_GREEN;
        if (on) mtb_Panel_Fill_Circle(x, y, 6, col);
        else mtb_Panel_Draw_Circle(x, y, 6, KIT_DIM);
    }
    keyboard(v);
    if (v.phase == PNO_ECHO_TURN) hint(v.keyboard ? "PLAY THE SAME NOTES BACK.  ESC: MENU" : "TURN AND PRESS TO PLAY THE SAME NOTES BACK");
    else hint("WATCH THE KEYS AND LISTEN");
}

static void echo_Done(const Pno_View_t& v){
    clear();
    header(v, "ECHO", MTB_KIT_RGB(255, 90, 200));
    char t[40];
    if (v.copied == 0){
        const char* big = "GOOD TRY!";
        const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 2, big);
        mtb_Kit_Big_Text((int16_t)(128 - w / 2), TOP + 24, Terminal8x12, 2, KIT_GOLD, big);
        mtb_Kit_Text_Centre(128, TOP + 58, Terminal6x8, KIT_TEXT, "LISTEN CLOSELY, THEN PLAY");
        mtb_Kit_Text_Centre(128, TOP + 69, Terminal6x8, KIT_TEXT, "THE SAME NOTES BACK");
    } else {
        mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "YOU COPIED");
        snprintf(t, sizeof(t), "%u", v.copied);
        const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 3, t);
        mtb_Kit_Big_Text((int16_t)(128 - w / 2), TOP + 24, Terminal8x12, 3, v.newBest ? KIT_GOLD : KIT_TEXT, t);
        mtb_Kit_Text_Centre(128, TOP + 62, Terminal6x8, KIT_LABEL, v.copied == 1 ? "TUNE" : "TUNES IN A ROW");
        char stars[16] = "";
        if (v.stars) snprintf(stars, sizeof(stars), "   +%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
        if (v.newBest) snprintf(t, sizeof(t), "NEW BEST!%s", stars);
        else snprintf(t, sizeof(t), "BEST %u%s", v.best, stars);
        mtb_Kit_Text_Centre(128, TOP + 78, Terminal6x8, v.newBest ? KIT_GOLD : KIT_TEXT, t);
    }
    hint("PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.copied * 7919u, TOP);
}

void pno_Draw(const Pno_View_t& v){
    switch (v.screen){
        case PNO_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case PNO_SCR_FREE: free_Play(v); break;
        case PNO_SCR_SONGS: songs(v); break;
        case PNO_SCR_LEARN: learn(v); break;
        case PNO_SCR_SONG_DONE: song_Done(v); break;
        case PNO_SCR_ECHO: echo(v); break;
        case PNO_SCR_ECHO_DONE: echo_Done(v); break;
        case PNO_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); break;
        default: menu(v); break;
    }
}
