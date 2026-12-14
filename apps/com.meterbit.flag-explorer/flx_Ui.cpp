// Flag Explorer's screens, 256 x 118 under the status bar.
#include "flx_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define LINE (TOP + 94)                 // the line under the choices: how it went

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint16_t continent_Colour(uint8_t c){ return rgb(flx_Continent_Colour(c)); }

static void upper(char* dst, size_t n, const char* src){
    snprintf(dst, n, "%s", src);
    for (char* p = dst; *p; p++) *p = (char)toupper((unsigned char)*p);
}

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// Text cut into lines that fit @p width, left aligned from (x, y). Returns the lines used.
static int left_Words(const char* text, int16_t x, int16_t y, int16_t width, const uint8_t* font, uint16_t color, int maxLines){
    char lines[3][64];
    if (maxLines > 3) maxLines = 3;
    const int n = mtb_Kit_Wrap(text, font, width, &lines[0][0], sizeof(lines[0]), maxLines);
    const int16_t h = (int16_t)(font[6] + 2);
    for (int i = 0; i < n; i++) mtb_Kit_Text(x, (int16_t)(y + i * h), font, color, lines[i]);
    return n;
}

// A flag in a box, with a thin frame so white flags show their edge.
static void flag(const Flx_View_t& v, int country, int16_t x, int16_t y, int16_t w, int16_t h){
    mtb_Panel_Draw_Rect((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(x + w), (int16_t)(y + h), MTB_KIT_RGB(50, 50, 70));
    if (v.flag) v.flag(country, {x, y, w, h});
}

// A passport stamp: two red rings and a star.
static void stamp(int16_t cx, int16_t cy, int16_t r){
    const uint16_t red = MTB_KIT_RGB(230, 40, 50);
    mtb_Panel_Fill_Circle(cx, cy, r, MTB_KIT_RGB(40, 6, 10));
    mtb_Panel_Draw_Circle(cx, cy, r, red);
    mtb_Panel_Draw_Circle(cx, cy, (int16_t)(r - 1), red);
    mtb_Panel_Draw_Circle(cx, cy, (int16_t)(r - 4), red);
    kk_Star(cx, cy, (int16_t)(r - 6), red);
}

// A globe: the sea, some land, the lines of longitude.
static void globe(int16_t cx, int16_t cy, int16_t r){
    mtb_Panel_Fill_Circle(cx, cy, r, MTB_KIT_RGB(30, 90, 200));
    const uint16_t land = MTB_KIT_RGB(60, 190, 80);
    mtb_Panel_Fill_Circle((int16_t)(cx - r / 3), (int16_t)(cy - r / 3), (int16_t)(r / 3), land);
    mtb_Panel_Fill_Circle((int16_t)(cx - r / 4), (int16_t)(cy + r / 4), (int16_t)(r / 4), land);
    mtb_Panel_Fill_Circle((int16_t)(cx + r / 3), (int16_t)(cy), (int16_t)(r / 3), land);
    mtb_Panel_Fill_Circle((int16_t)(cx + r / 3), (int16_t)(cy + r / 2), (int16_t)(r / 5), land);
    mtb_Panel_Draw_Circle(cx, cy, r, MTB_KIT_RGB(150, 200, 255));
    mtb_Panel_Draw_Line(cx, (int16_t)(cy - r), cx, (int16_t)(cy + r), MTB_KIT_RGB(120, 170, 255));
    mtb_Panel_Draw_Line((int16_t)(cx - r), cy, (int16_t)(cx + r), cy, MTB_KIT_RGB(120, 170, 255));
}

// A little flag on a pole, in the colours given.
static void mini_Flag(int16_t x, int16_t y, uint16_t a, uint16_t b, uint16_t c){
    mtb_Panel_Fill_Rect(x, y, (int16_t)(x + 1), (int16_t)(y + 30), MTB_KIT_RGB(200, 200, 210));
    mtb_Panel_Fill_Rect((int16_t)(x + 2), (int16_t)(y + 1), (int16_t)(x + 9), (int16_t)(y + 15), a);
    mtb_Panel_Fill_Rect((int16_t)(x + 10), (int16_t)(y + 1), (int16_t)(x + 17), (int16_t)(y + 15), b);
    mtb_Panel_Fill_Rect((int16_t)(x + 18), (int16_t)(y + 1), (int16_t)(x + 25), (int16_t)(y + 15), c);
}

static void passport_Book(int16_t x, int16_t y, int16_t w, int16_t h, const char* line){
    mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 4, MTB_KIT_RGB(120, 20, 40));
    mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 4, MTB_KIT_RGB(200, 60, 80));
    const int16_t cx = (int16_t)(x + w / 2);
    mtb_Kit_Text_Centre(cx, (int16_t)(y + 5), Terminal4x6, KIT_GOLD, "PASSPORT", MTB_KIT_RGB(120, 20, 40));
    const int16_t r = (int16_t)(w / 4);
    const int16_t cy = (int16_t)(y + 14 + r);
    mtb_Panel_Draw_Circle(cx, cy, r, KIT_GOLD);
    mtb_Panel_Draw_Line(cx, (int16_t)(cy - r), cx, (int16_t)(cy + r), KIT_GOLD);
    mtb_Panel_Draw_Line((int16_t)(cx - r), cy, (int16_t)(cx + r), cy, KIT_GOLD);
    for (int16_t d = -r + 2; d < r - 1; d++){
        // An ellipse for a line of longitude: x = r/2 * sqrt(1 - (d/r)^2)
        const float f = 1.0f - (float)(d * d) / (float)(r * r);
        const int16_t ex = (int16_t)((r / 2) * __builtin_sqrtf(f > 0 ? f : 0));
        mtb_Panel_Draw_PixelRGB565((int16_t)(cx - ex), (int16_t)(cy + d), KIT_GOLD);
        mtb_Panel_Draw_PixelRGB565((int16_t)(cx + ex), (int16_t)(cy + d), KIT_GOLD);
    }
    if (line) mtb_Kit_Text_Centre(cx, (int16_t)(cy + r + 6), Terminal6x8, KIT_TEXT, line, MTB_KIT_RGB(120, 20, 40));
}

// The menu -----------------------------------------------------------------------------------------------------------
static void menu(const Flx_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "FLAG EXPLORER", KIT_GOLD);
    static const char* const names[FLX_MENU_COUNT] = {"EXPLORE", "QUIZ", "PASSPORT"};
    static const uint16_t colors[FLX_MENU_COUNT] = {KIT_CYAN, KIT_GREEN, MTB_KIT_RGB(255, 90, 110)};
    char a[32];
    for (int i = 0; i < FLX_MENU_COUNT; i++){
        const int16_t x = (int16_t)(6 + i * 83), y = TOP + 14, w = 77, h = 84;
        const bool sel = v.menu == i;
        const uint16_t c = colors[i], paper = sel ? mtb_Kit_Dim(c, 50) : BLACK;
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, paper);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, sel ? c : mtb_Kit_Dim(c, 110));
        const int16_t cx = (int16_t)(x + w / 2);
        switch (i){
            case FLX_MENU_EXPLORE: globe(cx, (int16_t)(y + 25), 18); break;
            case FLX_MENU_QUIZ:
                mini_Flag((int16_t)(cx - 22), (int16_t)(y + 8), MTB_KIT_RGB(0, 150, 70), KIT_TEXT, MTB_KIT_RGB(0, 150, 70));
                big_Centre((int16_t)(cx + 17), (int16_t)(y + 10), 3, KIT_GOLD, "?");
                break;
            default: passport_Book((int16_t)(cx - 16), (int16_t)(y + 5), 32, 41, nullptr); break;
        }
        mtb_Kit_Text_Centre(cx, (int16_t)(y + 53), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, names[i], paper);
        if (i == FLX_MENU_EXPLORE) upper(a, sizeof(a), v.s->continent == FLX_ALL ? "THE WORLD" : flx_Continent_Name(v.s->continent));
        else if (i == FLX_MENU_QUIZ) snprintf(a, sizeof(a), "LEVEL %u: %s", v.level + 1, flx_Level_Name(v.level));
        else snprintf(a, sizeof(a), "%d OF %d FLAGS", flx_Stamps(*v.s, v.real), FLX_COUNTRY_COUNT);
        mtb_Kit_Text_Centre(cx, (int16_t)(y + 70), Terminal4x6, sel ? KIT_TEXT : KIT_DIM, a, paper);
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO START, HOLD: WHO IS PLAYING"
                                                                          : "TURN TO CHOOSE, PRESS TO START");
}

// A country's page: the flag, its name, capital and fact (Explore, and a passport page) ------------------------------
static void country_Page(const Flx_View_t& v, bool passport){
    const int c = v.country;
    if (c < 0 || c >= FLX_COUNTRY_COUNT) return;
    const Flx_Country_t& k = FLX_COUNTRIES[c];
    // A short slide in from the side the knob turned to.
    int16_t dx = 0;
    if (v.animMs && v.animMs < 220){
        const float t = v.animMs / 220.0f;
        dx = (int16_t)(v.direction * (1.0f - t) * (1.0f - t) * 60.0f);
    }
    flag(v, c, (int16_t)(6 + dx), TOP + 13, 108, 72);
    if (passport) stamp((int16_t)(106 + dx), TOP + 72, 13);

    const int16_t x = (int16_t)(122 + dx / 2), w = 130;
    char name[48];
    upper(name, sizeof(name), k.name);
    int16_t y = TOP + 14;
    const int n = left_Words(name, x, y, w, Terminal8x12, KIT_TEXT, 2);
    y = (int16_t)(y + n * 14 + 4);
    mtb_Kit_Text(x, y, Terminal4x6, KIT_LABEL, "CAPITAL");
    y += 8;
    char cap[40];
    upper(cap, sizeof(cap), k.capital);
    y = (int16_t)(y + left_Words(cap, x, y, w, Terminal6x8, KIT_CYAN, 2) * 10 + 4);
    if (y <= TOP + 66){
        mtb_Kit_Text(x, y, Terminal4x6, KIT_LABEL, "CONTINENT");
        mtb_Kit_Text(x, (int16_t)(y + 8), Terminal6x8, continent_Colour(k.continent), flx_Continent_Name(k.continent));
    }
    char pos[40];
    if (!passport && flx_Stamped(*v.s, v.real, c)){
        kk_Star((int16_t)(x + 3), TOP + 83, 3, KIT_GOLD);
        mtb_Kit_Text((int16_t)(x + 9), TOP + 81, Terminal4x6, KIT_GOLD, "IN YOUR PASSPORT");
    }
    if (!passport){
        snprintf(pos, sizeof(pos), "%d/%d", v.position, v.total);
        mtb_Kit_Text_Right(252, TOP + 81, Terminal4x6, KIT_DIM, pos);
    }
    // The fun fact, two lines under the flag.
    char fact[160];
    upper(fact, sizeof(fact), k.fact);
    kk_Words(fact, 128, TOP + 89, 250, Terminal6x8, MTB_KIT_RGB(255, 220, 120), 2);
}

static void explore(const Flx_View_t& v){
    clear();
    const int c = v.country >= 0 ? v.country : 0;
    const uint8_t cont = FLX_COUNTRIES[c].continent;
    kk_Header(*v.k, TOP, flx_Continent_Name(cont), continent_Colour(cont));
    country_Page(v, false);
    const char* hint;
    if (v.s->continent != FLX_ALL) hint = v.speak ? "TURN: NEXT COUNTRY   PRESS TWICE: HEAR IT   HOLD: MENU" : "TURN: NEXT COUNTRY   HOLD: MENU";
    else hint = v.speak ? "TURN: NEXT COUNTRY   PRESS: NEXT CONTINENT   PRESS TWICE: HEAR IT"
                        : "TURN: NEXT COUNTRY   PRESS: NEXT CONTINENT   HOLD: MENU";
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, hint);
}

// The passport: how many flags from each continent, then the flags one by one -----------------------------------------
static void passport(const Flx_View_t& v){
    clear();
    if (v.position > 0 && v.country >= 0){
        char t[32];
        snprintf(t, sizeof(t), "PASSPORT %d / %d", v.position, v.total);
        kk_Header(*v.k, TOP, t, MTB_KIT_RGB(255, 110, 130));
        country_Page(v, true);
        mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "TURN TO SEE YOUR FLAGS, HOLD FOR THE MENU");
        return;
    }
    kk_Header(*v.k, TOP, "MY PASSPORT", MTB_KIT_RGB(255, 110, 130));
    const int have = flx_Stamps(*v.s, v.real);
    char t[32];
    snprintf(t, sizeof(t), "%d/%d", have, FLX_COUNTRY_COUNT);
    passport_Book(8, TOP + 14, 66, 84, t);
    static const char* const SHORT[FLX_CONTINENTS] = {"AFRICA", "ASIA", "EUROPE", "N. AMERICA", "S. AMERICA", "OCEANIA"};
    for (int c = 0; c < FLX_CONTINENTS; c++){
        const int16_t y = (int16_t)(TOP + 15 + c * 14);
        const int got = flx_Stamps(*v.s, v.real, c), all = flx_Count(c);
        const uint16_t col = continent_Colour((uint8_t)c);
        mtb_Kit_Text(86, y, Terminal6x8, col, SHORT[c]);
        mtb_Kit_Bar(150, (int16_t)(y + 2), 70, 4, all ? (float)got / all : 0, col, MTB_KIT_RGB(35, 35, 45));
        snprintf(t, sizeof(t), "%d/%d", got, all);
        mtb_Kit_Text_Right(252, y, Terminal6x8, got == all ? KIT_GOLD : KIT_TEXT, t);
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, have ? "TURN TO SEE YOUR FLAGS, HOLD FOR THE MENU"
                                                                : "PLAY THE QUIZ TO COLLECT FLAG STAMPS!");
}

// The quiz -------------------------------------------------------------------------------------------------------------
// A choice box: the knob's ring, green when right, red when picked wrongly, gold when shown as the answer.
static uint16_t box(const Flx_View_t& v, int c, int16_t x1, int16_t y1, int16_t x2, int16_t y2){
    const bool answer = c == v.q->answer;
    uint16_t fill = MTB_KIT_RGB(18, 22, 40), ring = MTB_KIT_RGB(60, 70, 110);
    if (v.phase == FLX_RIGHT && answer){ fill = MTB_KIT_RGB(20, 110, 40); ring = KIT_GREEN; }
    else if (v.phase == FLX_SHOW && answer){ fill = v.flash ? MTB_KIT_RGB(150, 110, 0) : MTB_KIT_RGB(70, 52, 0); ring = KIT_GOLD; }
    else if (v.wrong == c && (v.phase == FLX_WRONG || v.phase == FLX_SHOW)){ fill = MTB_KIT_RGB(110, 20, 20); ring = KIT_RED; }
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 5, fill);
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 5, ring);
    if (fill != MTB_KIT_RGB(18, 22, 40)){        // right, wrong or the answer: a thicker ring, seen round a flag
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 + 1), (int16_t)(y1 + 1), (int16_t)(x2 - 1), (int16_t)(y2 - 1), 4, ring);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 + 2), (int16_t)(y1 + 2), (int16_t)(x2 - 2), (int16_t)(y2 - 2), 3, ring);
    }
    if (v.phase == FLX_ASKING && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 2), (int16_t)(y1 - 2), (int16_t)(x2 + 2), (int16_t)(y2 + 2), 7, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 1), (int16_t)(y1 - 1), (int16_t)(x2 + 1), (int16_t)(y2 + 1), 6, KIT_TEXT);
    }
    return fill;
}

static void status(const Flx_View_t& v, const char* asking, uint16_t askColour = KIT_CYAN){
    static const char* const yes[4] = {"GREAT!", "YES!", "WELL DONE!", "SUPER!"};
    char t[48];
    switch (v.phase){
        case FLX_RIGHT:
            if (v.newStamp){
                snprintf(t, sizeof(t), "%s NEW STAMP!", yes[v.number % 4]);
                mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GREEN, t);
            } else mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GREEN, yes[v.number % 4]);
            break;
        case FLX_WRONG: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_ORANGE, "OOPS! TRY AGAIN"); break;
        case FLX_SHOW: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GOLD, "IT'S THIS ONE"); break;
        default: if (asking) mtb_Kit_Text_Centre(128, LINE + 2, Terminal6x8, askColour, asking); break;
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.speak ? "TURN TO CHOOSE, PRESS TO PICK, PRESS TWICE TO HEAR AGAIN"
                                                                   : "TURN TO CHOOSE, PRESS TO PICK, HOLD FOR THE MENU");
}

// A flag on the left, three names (or capitals) on the right.
static void ask_Flag(const Flx_View_t& v){
    const Flx_Question_t& q = *v.q;
    flag(v, q.country, 6, TOP + 14, 108, 72);
    for (int c = 0; c < 3; c++){
        const int16_t x = 122, y = (int16_t)(TOP + 14 + c * 25);
        const uint16_t fill = box(v, c, x, y, 250, (int16_t)(y + 21));
        const Flx_Country_t& k = FLX_COUNTRIES[q.choice[c]];
        char t[40];
        upper(t, sizeof(t), q.kind == FLX_CAPITAL ? k.capital : k.name);
        const uint8_t* font = mtb_Kit_Text_Width(Terminal8x12, t) <= 122 ? Terminal8x12 : Terminal6x8;
        mtb_Kit_Text_Centre(186, (int16_t)(y + (font == Terminal8x12 ? 5 : 7)), font, KIT_TEXT, t, fill);
    }
    if (q.kind == FLX_CAPITAL){
        char t[48], n[40];
        upper(n, sizeof(n), FLX_COUNTRIES[q.country].name);
        snprintf(t, sizeof(t), "THE CAPITAL OF %s?", n);
        status(v, t, KIT_GOLD);
    } else status(v, "WHICH COUNTRY'S FLAG IS THIS?");
}

// A name at the top, three flags.
static void ask_Name(const Flx_View_t& v){
    const Flx_Question_t& q = *v.q;
    char n[40];
    upper(n, sizeof(n), FLX_COUNTRIES[q.country].name);
    if (mtb_Kit_Big_Text_Width(Terminal8x12, 2, n) <= 248) big_Centre(128, TOP + 12, 2, KIT_GOLD, n);
    else mtb_Kit_Text_Centre(128, TOP + 18, Terminal8x12, KIT_GOLD, n);
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(8 + c * 82), y = TOP + 39;
        box(v, c, x, y, (int16_t)(x + 76), (int16_t)(y + 50));
        flag(v, q.choice[c], (int16_t)(x + 5), (int16_t)(y + 4), 67, 43);
    }
    status(v, nullptr);
    if (v.phase == FLX_ASKING) mtb_Kit_Text_Centre(128, LINE + 2, Terminal6x8, KIT_CYAN, "WHICH FLAG IS IT?");
}

static void header(const Flx_View_t& v){
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.number, FLX_ROUND);
    kk_Header(*v.k, TOP, t, KIT_GOLD);
}

static void result(const Flx_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "FLAG QUIZ", KIT_GOLD);
    char t[48];
    mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "YOU GOT");
    snprintf(t, sizeof(t), "%u / %u", v.right, FLX_ROUND);
    big_Centre(128, TOP + 24, 3, v.right >= 7 ? KIT_GOLD : KIT_TEXT, t);
    const char* words = v.right >= 7 ? "AMAZING!" : v.right >= 5 ? "WELL DONE!" : v.right >= 3 ? "GOOD WORK!" : "GOOD TRY!";
    if (v.stars) snprintf(t, sizeof(t), "%s   +%u STAR%s", words, v.stars, v.stars == 1 ? "" : "S");
    else snprintf(t, sizeof(t), "%s", words);
    mtb_Kit_Text_Centre(128, TOP + 64, Terminal6x8, KIT_TEXT, t);
    int16_t y = TOP + 76;
    if (v.newStamps){
        snprintf(t, sizeof(t), "%u NEW STAMP%s IN YOUR PASSPORT", v.newStamps, v.newStamps == 1 ? "" : "S");
        mtb_Kit_Text_Centre(128, y, Terminal6x8, MTB_KIT_RGB(255, 110, 130), t);
        y += 12;
    }
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", flx_Level_Name(v.level)); mtb_Kit_Text_Centre(128, y, Terminal6x8, KIT_GREEN, t); }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", flx_Level_Name(v.level)); mtb_Kit_Text_Centre(128, y, Terminal6x8, KIT_CYAN, t); }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.right * 7919u + v.newStamps, TOP);
}

void flx_Draw(const Flx_View_t& v){
    switch (v.screen){
        case FLX_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); return;
        case FLX_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); return;
        case FLX_SCR_RESULT: result(v); return;
        case FLX_SCR_EXPLORE: explore(v); return;
        case FLX_SCR_PASSPORT: passport(v); return;
        case FLX_SCR_ASK: break;
        default: menu(v); return;
    }
    clear();
    header(v);
    if (v.q->kind == FLX_NAME_TO_FLAG) ask_Name(v);
    else ask_Flag(v);
}
