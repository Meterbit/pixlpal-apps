// Space Explorer's screens, 256 x 118 under the status bar, on a sky of stars.
#include "spx_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define LINE (TOP + 96)                 // the line under the choices: how it went
#define SKY_X 52                        // Explore: where the body is
#define SKY_Y (TOP + 56)
#define TEXT_X 104                      // Explore: the words beside it

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

static void upper(char* dst, size_t n, const char* src){
    snprintf(dst, n, "%s", src);
    for (char* p = dst; *p; p++) *p = (char)toupper((unsigned char)*p);
}

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

static int left_Words(const char* text, int16_t x, int16_t y, int16_t width, const uint8_t* font, uint16_t color, int maxLines){
    char lines[6][64];
    if (maxLines > 6) maxLines = 6;
    const int n = mtb_Kit_Wrap(text, font, width, &lines[0][0], sizeof(lines[0]), maxLines);
    const int16_t h = (int16_t)(font[6] + 2);
    for (int i = 0; i < n; i++) mtb_Kit_Text(x, (int16_t)(y + i * h), font, color, lines[i], BLACK);
    return n;
}

/** How big each body is drawn in Explore (not to scale: the Sun would not fit!). */
static int16_t explore_Radius(uint8_t b){
    static const int16_t R[SPX_BODIES] = {33, 16, 24, 25, 14, 19, 38, 25, 27, 26, 14};
    return R[b % SPX_BODIES];
}

static float ease(float t){ return t < 0.5f ? 2 * t * t : 1 - (2 - 2 * t) * (2 - 2 * t) / 2; }

// The menu -----------------------------------------------------------------------------------------------------------
static void menu(const Spx_View_t& v){
    clear();
    spx_Stars(TOP, v.ms, 0, 0);
    kk_Header(*v.k, TOP, "SPACE EXPLORER", KIT_CYAN);
    static const char* const names[SPX_MENU_COUNT] = {"EXPLORE", "QUIZ", "ROCKET TRIP"};
    static const uint16_t colors[SPX_MENU_COUNT] = {KIT_CYAN, KIT_GREEN, KIT_ORANGE};
    char a[32];
    for (int i = 0; i < SPX_MENU_COUNT; i++){
        const int16_t x = (int16_t)(6 + i * 83), y = TOP + 14, w = 77, h = 84;
        const bool sel = v.menu == i;
        const uint16_t c = colors[i], paper = sel ? mtb_Kit_Dim(c, 45) : BLACK;
        mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, paper);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, sel ? c : mtb_Kit_Dim(c, 110));
        const int16_t cx = (int16_t)(x + w / 2);
        switch (i){
            case SPX_MENU_EXPLORE: spx_Draw_Body(SPX_SATURN, cx, (int16_t)(y + 26), 13, v.ms); break;
            case SPX_MENU_QUIZ:
                spx_Draw_Body(SPX_EARTH, (int16_t)(cx - 12), (int16_t)(y + 26), 15, v.ms);
                big_Centre((int16_t)(cx + 20), (int16_t)(y + 9), 3, KIT_GOLD, "?");
                break;
            default:
                spx_Draw_Body(SPX_MOON, (int16_t)(cx + 18), (int16_t)(y + 14), 7, v.ms);
                spx_Rocket((int16_t)(cx - 6), (int16_t)(y + 5), true, sel ? 0.8f : 0.4f, v.ms);
                break;
        }
        mtb_Kit_Text_Centre(cx, (int16_t)(y + 55), i == SPX_MENU_TRIP ? Terminal6x8 : Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, names[i], paper);
        if (i == SPX_MENU_EXPLORE) snprintf(a, sizeof(a), "%d PLACES TO SEE", SPX_BODIES);
        else if (i == SPX_MENU_QUIZ) snprintf(a, sizeof(a), "LEVEL %u: %s", v.level + 1, spx_Level_Name(v.level));
        else snprintf(a, sizeof(a), "VISITED %d OF %d", spx_Visited(*v.s, v.real), SPX_BODIES - 1);
        mtb_Kit_Text_Centre(cx, (int16_t)(y + 71), Terminal4x6, sel ? KIT_TEXT : KIT_DIM, a, paper);
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO START, HOLD: WHO IS PLAYING"
                                                                          : "TURN TO CHOOSE, PRESS TO START");
}

// Explore: the body, its name, where it is, and its card or a fun fact ---------------------------------------------
static void body_Words(const Spx_View_t& v, uint8_t b){
    const Spx_Info_t& in = SPX_INFO[b];
    const uint16_t colour = rgb(spx_Colour(b));
    if (mtb_Kit_Big_Text_Width(Terminal8x12, 2, in.name) <= 150) mtb_Kit_Big_Text(TEXT_X, TOP + 12, Terminal8x12, 2, KIT_TEXT, in.name);
    else mtb_Kit_Text(TEXT_X, TOP + 18, Terminal8x12, KIT_TEXT, in.name);
    mtb_Kit_Text(TEXT_X, TOP + 39, Terminal4x6, colour, in.where);
    if (v.page == 0){
        for (int i = 0; i < SPX_ROWS; i++){
            const int16_t y = (int16_t)(TOP + 49 + i * 11);
            mtb_Kit_Text(TEXT_X, (int16_t)(y + 1), Terminal4x6, KIT_LABEL, in.rows[i].label);
            mtb_Kit_Text((int16_t)(TEXT_X + 30), y, Terminal6x8, KIT_TEXT, in.rows[i].value);
        }
    } else {
        char t[24];
        snprintf(t, sizeof(t), "FUN FACT %u OF %u", v.page, SPX_FUN);
        mtb_Kit_Text(TEXT_X, TOP + 49, Terminal4x6, KIT_GOLD, t);
        char f[160];
        upper(f, sizeof(f), in.fun[(v.page - 1) % SPX_FUN]);
        left_Words(f, TEXT_X, TOP + 58, 150, Terminal6x8, MTB_KIT_RGB(255, 220, 120), 5);
    }
}

static void explore(const Spx_View_t& v){
    clear();
    if (v.flyMs){
        // Flying: the stars streak past, the body we leave slides away and the next one comes in.
        const float t = ease(v.flyMs / (float)SPX_FLY_MS);
        const float speed = sinf(3.14159f * v.flyMs / SPX_FLY_MS) * 3.0f;
        spx_Stars(TOP, v.ms, speed, v.direction * t * 300.0f);
        spx_Draw_Body(v.from, (int16_t)(SKY_X - v.direction * t * 270), SKY_Y, explore_Radius(v.from), v.ms);
        spx_Draw_Body(v.body, (int16_t)(SKY_X + v.direction * (1 - t) * 270), SKY_Y, explore_Radius(v.body), v.ms);
        kk_Header(*v.k, TOP, "WHOOSH!", KIT_CYAN);
        return;
    }
    spx_Stars(TOP, v.ms, 0, 0);
    spx_Draw_Body(v.body, SKY_X, SKY_Y, explore_Radius(v.body), v.ms);
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.body + 1, SPX_BODIES);
    kk_Header(*v.k, TOP, t, KIT_CYAN);
    body_Words(v, v.body);
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.speak ? "TURN TO FLY, PRESS FOR MORE FACTS, PRESS TWICE TO HEAR"
                                                                   : "TURN TO FLY, PRESS FOR MORE FACTS, HOLD FOR THE MENU");
}

// The quiz -------------------------------------------------------------------------------------------------------------
static uint16_t box(const Spx_View_t& v, int c, int16_t x1, int16_t y1, int16_t x2, int16_t y2){
    const bool answer = c == v.q->answer;
    const uint16_t idle = MTB_KIT_RGB(14, 18, 40);
    uint16_t fill = idle, ring = MTB_KIT_RGB(60, 70, 120);
    if (v.phase == SPX_RIGHT && answer){ fill = MTB_KIT_RGB(20, 110, 40); ring = KIT_GREEN; }
    else if (v.phase == SPX_SHOW && answer){ fill = v.flash ? MTB_KIT_RGB(150, 110, 0) : MTB_KIT_RGB(70, 52, 0); ring = KIT_GOLD; }
    else if (v.wrong == c && (v.phase == SPX_WRONG || v.phase == SPX_SHOW)){ fill = MTB_KIT_RGB(110, 20, 20); ring = KIT_RED; }
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 5, fill);
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 5, ring);
    if (fill != idle) mtb_Panel_Draw_Round_Rect((int16_t)(x1 + 1), (int16_t)(y1 + 1), (int16_t)(x2 - 1), (int16_t)(y2 - 1), 4, ring);
    if (v.phase == SPX_ASKING && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 2), (int16_t)(y1 - 2), (int16_t)(x2 + 2), (int16_t)(y2 + 2), 7, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 1), (int16_t)(y1 - 1), (int16_t)(x2 + 1), (int16_t)(y2 + 1), 6, KIT_TEXT);
    }
    return fill;
}

static void status(const Spx_View_t& v, const char* asking){
    static const char* const yes[4] = {"GREAT!", "YES!", "WELL DONE!", "SUPER!"};
    switch (v.phase){
        case SPX_RIGHT: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GREEN, yes[v.number % 4]); break;
        case SPX_WRONG: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_ORANGE, "OOPS! TRY AGAIN"); break;
        case SPX_SHOW: mtb_Kit_Text_Centre(128, LINE, Terminal8x12, KIT_GOLD, "IT'S THIS ONE"); break;
        default: if (asking) mtb_Kit_Text_Centre(128, LINE + 2, Terminal6x8, KIT_CYAN, asking); break;
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.speak ? "TURN TO CHOOSE, PRESS TO PICK, PRESS TWICE TO HEAR AGAIN"
                                                                   : "TURN TO CHOOSE, PRESS TO PICK, HOLD FOR THE MENU");
}

// Which is this: the body on the left, three names.
static void ask_Which(const Spx_View_t& v){
    const Spx_Question_t& q = *v.q;
    const int16_t r = (int16_t)(explore_Radius(q.body) * (q.body == SPX_JUPITER ? 0.9f : 1.0f));
    spx_Draw_Body(q.body, 56, (int16_t)(TOP + 50), r, v.ms);
    for (int c = 0; c < 3; c++){
        const int16_t x = 118, y = (int16_t)(TOP + 14 + c * 26);
        const uint16_t fill = box(v, c, x, y, 250, (int16_t)(y + 21));
        mtb_Kit_Text_Centre(184, (int16_t)(y + 5), Terminal8x12, KIT_TEXT, spx_Choice_Text(q, c), fill);
    }
    status(v, spx_Question_Text(q));
}

// Pick one: the question at the top, three bodies.
static void ask_Pick(const Spx_View_t& v){
    const Spx_Question_t& q = *v.q;
    const char* t = spx_Question_Text(q);
    mtb_Kit_Text_Centre(128, TOP + 14, mtb_Kit_Text_Width(Terminal8x12, t) <= 250 ? Terminal8x12 : Terminal6x8, KIT_GOLD, t);
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(8 + c * 82), y = TOP + 30;
        const uint16_t fill = box(v, c, x, y, (int16_t)(x + 76), (int16_t)(y + 61));
        const uint8_t b = q.choice[c];
        const int16_t r = b == SPX_SATURN ? 12 : b == SPX_SUN ? 13 : b == SPX_URANUS ? 13 : b == SPX_COMET ? 8 : 16;
        spx_Draw_Body(b, (int16_t)(x + 38), (int16_t)(y + 22), r, v.ms);
        mtb_Kit_Text_Centre((int16_t)(x + 38), (int16_t)(y + 48), Terminal6x8, KIT_TEXT, SPX_INFO[b].name, fill);
    }
    status(v, nullptr);
}

// A fact: the question, three answers.
static void ask_Fact(const Spx_View_t& v){
    const Spx_Question_t& q = *v.q;
    char t[96];
    upper(t, sizeof(t), spx_Question_Text(q));
    kk_Words(t, 128, TOP + 13, 250, Terminal6x8, KIT_GOLD, 2);
    for (int c = 0; c < 3; c++){
        const int16_t y = (int16_t)(TOP + 35 + c * 20);
        const uint16_t fill = box(v, c, 30, y, 226, (int16_t)(y + 17));
        char a[40];
        upper(a, sizeof(a), spx_Choice_Text(q, c));
        mtb_Kit_Text_Centre(128, (int16_t)(y + 3), Terminal8x12, KIT_TEXT, a, fill);
    }
    status(v, nullptr);
}

static void result(const Spx_View_t& v){
    clear();
    spx_Stars(TOP, v.ms, 0, 0);
    kk_Header(*v.k, TOP, "SPACE QUIZ", KIT_GOLD);
    char t[48];
    mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "YOU GOT");
    snprintf(t, sizeof(t), "%u / %u", v.right, SPX_ROUND);
    big_Centre(128, TOP + 24, 3, v.right >= 7 ? KIT_GOLD : KIT_TEXT, t);
    const char* words = v.right >= 7 ? "OUT OF THIS WORLD!" : v.right >= 5 ? "WELL DONE!" : v.right >= 3 ? "GOOD WORK!" : "GOOD TRY!";
    if (v.stars) snprintf(t, sizeof(t), "%s   +%u STAR%s", words, v.stars, v.stars == 1 ? "" : "S");
    else snprintf(t, sizeof(t), "%s", words);
    mtb_Kit_Text_Centre(128, TOP + 66, Terminal6x8, KIT_TEXT, t);
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", spx_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_GREEN, t); }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", spx_Level_Name(v.level)); mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_CYAN, t); }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.right * 7919u, TOP);
}

// The rocket trip ------------------------------------------------------------------------------------------------------
static void ground(void){
    mtb_Panel_Fill_Rect(0, 112, 255, 117, MTB_KIT_RGB(40, 90, 50));
    mtb_Panel_Fill_Rect(40, 110, 80, 112, MTB_KIT_RGB(120, 120, 130));     // the launch pad
    mtb_Panel_Fill_Rect(76, 74, 78, 110, MTB_KIT_RGB(90, 90, 100));        // its tower
    for (int16_t y = 76; y < 110; y += 6) mtb_Panel_Draw_Line(70, y, 76, (int16_t)(y + 3), MTB_KIT_RGB(90, 90, 100));
}

static void trip(const Spx_View_t& v){
    clear();
    const Spx_Info_t& in = SPX_INFO[v.body];
    char t[48];
    switch (v.trip){
        case SPX_TRIP_CHOOSE: {
            spx_Stars(TOP, v.ms, 0, 0);
            snprintf(t, sizeof(t), "VISITED %d OF %d", spx_Visited(*v.s, v.real), SPX_BODIES - 1);
            kk_Header(*v.k, TOP, "ROCKET TRIP", KIT_ORANGE);
            mtb_Kit_Text_Centre(128, TOP + 13, Terminal6x8, KIT_LABEL, "WHERE SHALL WE GO?");
            const int16_t r = (int16_t)(explore_Radius(v.body) * 0.8f);
            spx_Draw_Body(v.body, 128, TOP + 52, r < 12 ? 12 : r, v.ms);
            // Arrows: there is more either way.
            mtb_Panel_Fill_Triangle(30, TOP + 52, 40, TOP + 44, 40, TOP + 60, KIT_ORANGE);
            mtb_Panel_Fill_Triangle(226, TOP + 52, 216, TOP + 44, 216, TOP + 60, KIT_ORANGE);
            mtb_Kit_Text_Centre(128, TOP + 86, Terminal8x12, rgb(spx_Colour(v.body)), in.name);
            const bool been = (v.s->visited[v.real % SPX_CHILDREN] >> v.body) & 1;
            if (been){ kk_Star(176, TOP + 92, 4, KIT_GOLD); mtb_Kit_Text(183, TOP + 89, Terminal4x6, KIT_GOLD, "VISITED"); }
            mtb_Kit_Text(4, TOP + 108, Terminal4x6, KIT_DIM, t);
            mtb_Kit_Text_Right(252, TOP + 108, Terminal4x6, KIT_LABEL, "PRESS TO BLAST OFF");
            return;
        }
        case SPX_TRIP_COUNT:
        case SPX_TRIP_LIFT: {
            spx_Stars(TOP, v.ms, 0, 0);
            kk_Header(*v.k, TOP, "ROCKET TRIP", KIT_ORANGE);
            const bool lift = v.trip == SPX_TRIP_LIFT;
            const float t2 = lift ? v.tripMs / (float)SPX_LIFT_MS : 0;
            // Smoke billows at the pad as it lifts.
            if (lift){
                for (int i = 0; i < 7; i++){
                    const float grow = t2 * (10 + i * 3);
                    mtb_Panel_Fill_Circle((int16_t)(60 + (i - 3) * (6 + t2 * 8)), (int16_t)(108 - (i % 2) * 3), (int16_t)(3 + grow * 0.5f),
                                          MTB_KIT_RGB(150 - i * 8, 150 - i * 8, 160 - i * 8));
                }
            }
            ground();
            const int16_t y = (int16_t)(TOP + 69 - (lift ? t2 * t2 * 170.0f : 0));
            spx_Rocket(60, y, true, lift ? 1.0f : (v.count <= 1 ? 0.5f : 0.0f), v.ms);
            snprintf(t, sizeof(t), "TO %s", in.name);
            mtb_Kit_Text_Centre(176, TOP + 14, Terminal8x12, rgb(spx_Colour(v.body)), t);
            if (lift) big_Centre(176, TOP + 44, 2, KIT_GOLD, "BLAST OFF!");
            else {
                char n[4];
                snprintf(n, sizeof(n), "%u", v.count);
                big_Centre(176, TOP + 34, 5, v.count <= 3 ? KIT_GOLD : KIT_TEXT, n);
            }
            return;
        }
        case SPX_TRIP_FLY: {
            const float t2 = v.tripMs / (float)SPX_CRUISE_MS;
            spx_Stars(TOP + 12, v.ms, 3.0f, v.ms * 0.25f);
            // The place grows as we come closer.
            const int16_t full = (int16_t)(explore_Radius(v.body) * 0.8f);
            const int16_t r = (int16_t)(2 + (full - 2) * t2 * t2);
            spx_Draw_Body(v.body, (int16_t)(236 - 34 * t2), TOP + 52, r < 2 ? 2 : r, v.ms);
            const int16_t bob = (int16_t)(2.0f * sinf(v.ms / 180.0f));
            spx_Rocket((int16_t)(70 + 20 * t2), (int16_t)(TOP + 52 + bob), false, 1.0f, v.ms);
            kk_Header(*v.k, TOP, "ON OUR WAY!", KIT_ORANGE);
            // How far: Earth to the place.
            mtb_Kit_Text(4, TOP + 98, Terminal4x6, MTB_KIT_RGB(60, 140, 255), "EARTH");
            mtb_Kit_Text_Right(252, TOP + 98, Terminal4x6, rgb(spx_Colour(v.body)), in.name);
            mtb_Kit_Bar(4, TOP + 106, 248, 3, t2, KIT_ORANGE, MTB_KIT_RGB(35, 35, 50));
            return;
        }
        default: {
            spx_Stars(TOP, v.ms, 0, 0);
            spx_Draw_Body(v.body, SKY_X, SKY_Y, explore_Radius(v.body), v.ms);
            kk_Header(*v.k, TOP, "ROCKET TRIP", KIT_ORANGE);
            const bool sun = v.body == SPX_SUN;
            mtb_Kit_Text(TEXT_X, TOP + 13, Terminal6x8, sun ? KIT_ORANGE : KIT_GREEN, sun ? "WE FLEW CLOSE TO" : v.body == SPX_COMET ? "WE MET" : "WE MADE IT TO");
            if (mtb_Kit_Big_Text_Width(Terminal8x12, 2, in.name) <= 150) mtb_Kit_Big_Text(TEXT_X, TOP + 23, Terminal8x12, 2, KIT_TEXT, in.name);
            else mtb_Kit_Text(TEXT_X, TOP + 28, Terminal8x12, KIT_TEXT, in.name);
            mtb_Kit_Text(TEXT_X, TOP + 51, Terminal4x6, KIT_LABEL, sun ? "TOO HOT TO LAND!" : "IN REAL LIFE:");
            mtb_Kit_Text(TEXT_X, TOP + 59, Terminal8x12, KIT_GOLD, in.tripShort);
            char f[160];
            upper(f, sizeof(f), in.trip);
            left_Words(f, TEXT_X, TOP + 73, 150, Terminal4x6, MTB_KIT_RGB(255, 220, 120), 3);
            if (v.newPlace){
                kk_Star((int16_t)(TEXT_X + 4), TOP + 103, 4, KIT_GOLD);
                mtb_Kit_Text((int16_t)(TEXT_X + 11), TOP + 100, Terminal6x8, KIT_GOLD, "NEW PLACE! +2");
            }
            mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS FOR ANOTHER TRIP, HOLD FOR THE MENU");
            if (v.confettiMs) kk_Confetti(v.confettiMs, v.body * 7919u, TOP);
            return;
        }
    }
}

void spx_Draw(const Spx_View_t& v){
    switch (v.screen){
        case SPX_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); return;
        case SPX_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); return;
        case SPX_SCR_RESULT: result(v); return;
        case SPX_SCR_EXPLORE: explore(v); return;
        case SPX_SCR_TRIP: trip(v); return;
        case SPX_SCR_ASK: break;
        default: menu(v); return;
    }
    clear();
    spx_Stars(TOP, v.ms, 0, 0);
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.number, SPX_ROUND);
    kk_Header(*v.k, TOP, t, KIT_GOLD);
    switch (v.q->kind){
        case SPX_Q_PICK: ask_Pick(v); break;
        case SPX_Q_FACT: ask_Fact(v); break;
        default: ask_Which(v); break;
    }
}
