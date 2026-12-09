// Phonics Pals' screens, 256 x 118 under the status bar.
#include "phn_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define LINE (TOP + 94)                 // the line under the choices: how it went

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

// A picture, @p scale screen pixels to each of its pixels.
static void picture(uint8_t i, int16_t x, int16_t y, int scale){
    if (i >= PHN_ART_COUNT) return;
    for (int r = 0; r < PHN_ART_SIZE; r++){
        const char* row = PHN_ART[i][r];
        for (int c = 0; c < PHN_ART_SIZE; c++){
            const uint32_t col = phn_Art_Colour(row[c]);
            if (col == 0xFFFFFFFFu) continue;
            const int16_t px = (int16_t)(x + c * scale), py = (int16_t)(y + r * scale);
            mtb_Panel_Fill_Rect(px, py, (int16_t)(px + scale - 1), (int16_t)(py + scale - 1), rgb(col));
        }
    }
}

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// A choice box: the knob's ring, green when right, red when picked wrongly, gold when shown as the answer.
static uint16_t box(const Phn_View_t& v, int c, int16_t x1, int16_t y1, int16_t x2, int16_t y2){
    const bool answer = c == phn_Answer(*v.q);
    uint16_t fill = MTB_KIT_RGB(18, 22, 40), ring = MTB_KIT_RGB(60, 70, 110);
    if (v.phase == PHN_RIGHT && answer){ fill = MTB_KIT_RGB(20, 110, 40); ring = KIT_GREEN; }
    else if (v.phase == PHN_SHOW && answer){ fill = v.flash ? MTB_KIT_RGB(150, 110, 0) : MTB_KIT_RGB(70, 52, 0); ring = KIT_GOLD; }
    else if (v.wrong == c && (v.phase == PHN_WRONG || v.phase == PHN_SHOW)){ fill = MTB_KIT_RGB(110, 20, 20); ring = KIT_RED; }
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 6, fill);
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 6, ring);
    if (v.phase == PHN_ASKING && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 2), (int16_t)(y1 - 2), (int16_t)(x2 + 2), (int16_t)(y2 + 2), 8, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 1), (int16_t)(y1 - 1), (int16_t)(x2 + 1), (int16_t)(y2 + 1), 7, KIT_TEXT);
    }
    return fill;
}

// How it went, or what to do, under the choices; and the line at the bottom.
static void status(const Phn_View_t& v, const char* asking){
    static const char* const yes[4] = {"GREAT!", "YES!", "WELL DONE!", "SUPER!"};
    switch (v.phase){
        case PHN_RIGHT: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GREEN, yes[v.number % 4]); break;
        case PHN_WRONG: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_ORANGE, "OOPS! TRY AGAIN"); break;
        case PHN_SHOW: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GOLD, "IT'S THIS ONE"); break;
        default: if (asking) mtb_Kit_Text_Centre(128, LINE + 2, Terminal6x8, KIT_CYAN, asking); break;
    }
    if (!v.speak) mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_DIM, "TURN ON SPEAKING IN KIDS LEARNING TO HEAR THE WORDS");
    else mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "TURN TO CHOOSE, PRESS TO PICK, PRESS TWICE TO HEAR AGAIN");
}

static void header(const Phn_View_t& v){
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.number, PHN_ROUND);
    kk_Header(*v.k, TOP, t, KIT_GOLD);
}

// Find the letter: three big letters.
static void ask_Letter(const Phn_View_t& v){
    const Phn_Question_t& q = *v.q;
    const int16_t y = TOP + 15;
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(12 + c * 82);
        const uint16_t fill = box(v, c, x, y, (int16_t)(x + 67), (int16_t)(y + 70));
        (void)fill;
        big_Centre((int16_t)(x + 34), (int16_t)(y + 11), 4, KIT_TEXT, q.choice[c]);
    }
    char t[32];
    if (!v.speak){ snprintf(t, sizeof(t), q.small ? "FIND THE SMALL %c" : "FIND THE LETTER %c", q.target[0]); }
    else snprintf(t, sizeof(t), q.small ? "WHICH SMALL LETTER?" : "WHICH LETTER?");
    status(v, t);
}

// A picture on the left (with its word under it when it should show).
static void left_Picture(const Phn_View_t& v, bool word){
    const Phn_Question_t& q = *v.q;
    picture(q.picture, 6, TOP + 14, 4);
    if (word && q.picture < PHN_WORD_COUNT){
        char w[16];
        snprintf(w, sizeof(w), "%s", PHN_WORDS[q.picture].word);
        if (!q.small) for (char* p = w; *p; p++) *p = (char)toupper((unsigned char)*p);
        mtb_Kit_Text_Centre(38, TOP + 80, Terminal8x12, KIT_GOLD, w);
    }
}

// What does it start with: the picture, three letters.
static void ask_Sound(const Phn_View_t& v){
    const Phn_Question_t& q = *v.q;
    left_Picture(v, !v.speak || v.phase != PHN_ASKING);
    const int16_t y = TOP + 15;
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(84 + c * 58);
        box(v, c, x, y, (int16_t)(x + 49), (int16_t)(y + 70));
        big_Centre((int16_t)(x + 25), (int16_t)(y + 17), 3, KIT_TEXT, q.choice[c]);
    }
    status(v, "WHAT DOES IT START WITH?");
}

// Spell: the picture, the word so far in slots, three letters for the next one.
static void ask_Spell(const Phn_View_t& v){
    const Phn_Question_t& q = *v.q;
    left_Picture(v, !v.speak);
    const bool done = q.step >= 3 || v.phase == PHN_SHOW;
    for (int i = 0; i < 3; i++){
        const int16_t x = (int16_t)(110 + i * 40), y = TOP + 13;
        const bool have = done || i < q.step;
        const bool now = !done && i == q.step;
        mtb_Panel_Fill_Rect(x, (int16_t)(y + 38), (int16_t)(x + 31), (int16_t)(y + 39), now ? KIT_TEXT : KIT_DIM);
        if (have){
            char l[2] = {q.target[i], 0};
            const uint16_t ink = v.phase == PHN_SHOW ? KIT_GOLD : done && v.phase == PHN_RIGHT ? KIT_GREEN : KIT_TEXT;
            big_Centre((int16_t)(x + 16), (int16_t)(y + 1), 3, ink, l);
        }
    }
    if (!done){
        const int16_t y = TOP + 58;
        for (int c = 0; c < 3; c++){
            const int16_t x = (int16_t)(92 + c * 56);
            box(v, c, x, y, (int16_t)(x + 45), (int16_t)(y + 31));
            const char l[2] = {q.stepChoice[q.step][c], 0};
            big_Centre((int16_t)(x + 23), (int16_t)(y + 4), 2, KIT_TEXT, l);
        }
    }
    if (done){
        // The word, said and spelt: no box to point at.
        char t[24];
        snprintf(t, sizeof(t), v.phase == PHN_SHOW ? "THAT SPELLS %s" : "YES! %s!", q.target);
        for (char* p = t; *p; p++) *p = (char)toupper((unsigned char)*p);
        mtb_Kit_Text_Centre(128, LINE, Terminal8x12, v.phase == PHN_SHOW ? KIT_GOLD : KIT_GREEN, t);
        Phn_View_t quiet = v;
        quiet.phase = PHN_ASKING;
        status(quiet, nullptr);
        return;
    }
    status(v, q.step == 0 ? "WHICH LETTER COMES FIRST?" : q.step == 1 ? "WHICH LETTER IS NEXT?" : "AND THE LAST LETTER?");
}

// Read: the word, three pictures.
static void ask_Read(const Phn_View_t& v){
    const Phn_Question_t& q = *v.q;
    big_Centre(128, TOP + 13, 2, KIT_GOLD, q.target);
    const int16_t y = TOP + 41;
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(26 + c * 72);
        box(v, c, x, y, (int16_t)(x + 59), (int16_t)(y + 50));
        picture(q.choicePicture[c], (int16_t)(x + 6), (int16_t)(y + 2), 3);
    }
    status(v, "WHICH PICTURE IS IT?");
}

// Find the word: three words.
static void ask_Sight(const Phn_View_t& v){
    const Phn_Question_t& q = *v.q;
    char t[24];
    if (!v.speak){ snprintf(t, sizeof(t), "FIND: %s", q.target); mtb_Kit_Text_Centre(128, TOP + 16, Terminal8x12, KIT_GOLD, t); }
    else mtb_Kit_Text_Centre(128, TOP + 18, Terminal6x8, KIT_CYAN, "LISTEN, THEN FIND THE WORD");
    const int16_t y = TOP + 36;
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(8 + c * 82);
        box(v, c, x, y, (int16_t)(x + 75), (int16_t)(y + 46));
        big_Centre((int16_t)(x + 38), (int16_t)(y + 11), 2, KIT_TEXT, q.choice[c]);
    }
    status(v, nullptr);
}

// The menu: the four activities; the child's level has a gold star.
static void menu(const Phn_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "PHONICS PALS", KIT_GOLD);
    static const uint16_t colors[PHN_LEVELS] = {KIT_CYAN, KIT_GREEN, KIT_ORANGE, KIT_BLUE};
    for (int i = 0; i < PHN_LEVELS; i++){
        const int16_t x = (int16_t)(6 + i * 62), y = TOP + 15;
        const bool on = v.s->activities & (1u << i), sel = v.menu == i;
        const uint16_t c = on ? colors[i] : KIT_DIM;
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + 57), (int16_t)(y + 78), 7, mtb_Kit_Dim(c, 50));
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + 57), (int16_t)(y + 78), 7, sel ? c : mtb_Kit_Dim(c, 110));
        const uint16_t ink = on ? KIT_TEXT : KIT_DIM;
        switch (i){
            case PHN_LV_LETTERS: big_Centre((int16_t)(x + 29), (int16_t)(y + 8), 2, ink, "Ab"); break;
            case PHN_LV_SOUNDS:
                if (on) picture(25, (int16_t)(x + 13), (int16_t)(y + 4), 2);     // the sun
                else big_Centre((int16_t)(x + 29), (int16_t)(y + 8), 2, ink, "s");
                break;
            case PHN_LV_SPELL:
                big_Centre((int16_t)(x + 29), (int16_t)(y + 8), 2, ink, "c_t");
                break;
            default: big_Centre((int16_t)(x + 29), (int16_t)(y + 8), 2, ink, "the"); break;
        }
        mtb_Kit_Text_Centre((int16_t)(x + 29), (int16_t)(y + 44), Terminal6x8, sel ? KIT_TEXT : (on ? KIT_LABEL : KIT_DIM),
                            phn_Level_Name((uint8_t)i), sel ? mtb_Kit_Dim(c, 50) : BLACK);
        if (!on) mtb_Kit_Text_Centre((int16_t)(x + 29), (int16_t)(y + 60), Terminal4x6, KIT_DIM, "OFF");
        else if (v.level == i) kk_Star((int16_t)(x + 29), (int16_t)(y + 63), 7, KIT_GOLD);
    }
    char a[48];
    snprintf(a, sizeof(a), "%s'S LEVEL: %s", kk_Name(*v.k), phn_Level_Name(v.level));
    for (char* p = a; *p; p++) *p = (char)toupper((unsigned char)*p);
    mtb_Kit_Text_Centre(128, TOP + 98, Terminal6x8, KIT_GOLD, a);
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO PLAY, HOLD: WHO IS PLAYING"
                                                                          : "TURN TO CHOOSE, PRESS TO PLAY");
}

static void result(const Phn_View_t& v){
    clear();
    kk_Header(*v.k, TOP, phn_Level_Name(v.activity), KIT_GOLD);
    char t[40];
    mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "YOU GOT");
    snprintf(t, sizeof(t), "%u / %u", v.right, PHN_ROUND);
    big_Centre(128, TOP + 24, 3, v.right >= 7 ? KIT_GOLD : KIT_TEXT, t);
    const char* words = v.right >= 7 ? "AMAZING!" : v.right >= 5 ? "WELL DONE!" : v.right >= 3 ? "GOOD WORK!" : "GOOD TRY!";
    if (v.stars) snprintf(t, sizeof(t), "%s   +%u STAR%s", words, v.stars, v.stars == 1 ? "" : "S");
    else snprintf(t, sizeof(t), "%s", words);
    mtb_Kit_Text_Centre(128, TOP + 66, Terminal6x8, KIT_TEXT, t);
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", phn_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_GREEN, t); }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", phn_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_CYAN, t); }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.right * 7919u + v.activity, TOP);
}

void phn_Draw(const Phn_View_t& v){
    switch (v.screen){
        case PHN_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); return;
        case PHN_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); return;
        case PHN_SCR_RESULT: result(v); return;
        case PHN_SCR_ASK: break;
        default: menu(v); return;
    }
    clear();
    header(v);
    switch (v.q->kind){
        case PHN_LETTER: ask_Letter(v); break;
        case PHN_SOUND: ask_Sound(v); break;
        case PHN_SPELL: ask_Spell(v); break;
        case PHN_READ: ask_Read(v); break;
        default: ask_Sight(v); break;
    }
}
