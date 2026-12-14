// Number Garden's screens, 256 x 118 under the status bar.
#include "ngd_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define AREA_CX 92                      // the centre of the question's side (the choices are on the right)
#define STRIP_Y (PANEL_RES_Y - 3)       // the base of the row of little flowers, one per question

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

// A thing to count, 1x or 2x, drawn in one go over @p bg.
static uint16_t art[32 * 32];
static void thing(uint8_t i, int16_t x, int16_t y, int scale, uint16_t bg){
    const char* const* rows = NGD_THINGS[i % NGD_THINGS_COUNT].art;
    if (scale < 1) scale = 1;
    if (scale > 2) scale = 2;
    const int n = 16 * scale;
    for (int r = 0; r < 16; r++){
        for (int c = 0; c < 16; c++){
            const uint32_t col = ngd_Art_Colour(rows[r][c]);
            const uint16_t px = col == 0xFFFFFFFFu ? bg : rgb(col);
            for (int dy = 0; dy < scale; dy++) for (int dx = 0; dx < scale; dx++) art[(r * scale + dy) * n + c * scale + dx] = px;
        }
    }
    mtb_Panel_Draw_FrameRGB565(x, y, (int16_t)n, (int16_t)n, art);
}

// Flowers ------------------------------------------------------------------------------------------------------------------
static uint16_t petal_Colour(uint8_t kind){
    static const uint16_t C[NGD_KINDS] = {MTB_KIT_RGB(240, 40, 50), MTB_KIT_RGB(255, 110, 190), MTB_KIT_RGB(255, 210, 0), MTB_KIT_RGB(170, 80, 255),
                                         MTB_KIT_RGB(255, 140, 0), MTB_KIT_RGB(70, 140, 255), MTB_KIT_RGB(240, 240, 240)};
    return C[kind % NGD_KINDS];
}
static const uint16_t STEM = MTB_KIT_RGB(40, 180, 60), LEAF = MTB_KIT_RGB(60, 210, 80), SOIL = MTB_KIT_RGB(70, 40, 18),
                      SOIL_DARK = MTB_KIT_RGB(45, 25, 10), MOUND = MTB_KIT_RGB(120, 75, 35);

static uint16_t shade(uint16_t c, bool back){ return back ? mtb_Kit_Dim(c, 175) : c; }

static void leaf(int16_t x, int16_t y, int dir, uint16_t c){
    mtb_Panel_Fill_Rect((int16_t)(x + dir), y, (int16_t)(x + dir * 3), y, c);
    mtb_Panel_Fill_Rect((int16_t)(x + dir * 2), (int16_t)(y - 1), (int16_t)(x + dir * 4), (int16_t)(y - 1), c);
}

/** One plant on its place: @p base the soil line. @p grow 0-255 how far into its stage (it springs up). */
static void plant(int16_t x, int16_t base, uint8_t p, bool back, int grow){
    const uint8_t stage = ngd_Stage(p), kind = ngd_Kind(p);
    const uint16_t stem = shade(STEM, back), lf = shade(LEAF, back), petal = shade(petal_Colour(kind), back);
    const uint16_t centre = shade(kind == 2 ? MTB_KIT_RGB(130, 70, 20) : MTB_KIT_RGB(255, 220, 40), back);
    if (stage == 0){ mtb_Panel_Fill_Rect((int16_t)(x - 2), (int16_t)(base - 1), (int16_t)(x + 2), (int16_t)(base - 1), SOIL_DARK); return; }
    mtb_Panel_Fill_Rect((int16_t)(x - 3), (int16_t)(base - 1), (int16_t)(x + 3), (int16_t)(base - 1), shade(MOUND, back));
    if (stage == 1){ mtb_Panel_Fill_Rect(x, (int16_t)(base - 3), (int16_t)(x + 1), (int16_t)(base - 2), shade(MTB_KIT_RGB(230, 190, 120), back)); return; }
    static const int16_t H_FRONT[NGD_BLOOM + 1] = {0, 0, 6, 13, 19, 25}, H_BACK[NGD_BLOOM + 1] = {0, 0, 5, 11, 16, 21};
    int16_t h = back ? H_BACK[stage] : H_FRONT[stage];
    if (grow < 255) h = (int16_t)(h * (128 + grow / 2) / 255);
    const int16_t top = (int16_t)(base - 1 - h);
    mtb_Panel_Draw_VLine(x, (int16_t)(base - 2), top, stem);
    if (stage == 2){ leaf(x, top, -1, lf); leaf(x, top, 1, lf); return; }
    leaf(x, (int16_t)(base - 2 - h / 3), -1, lf);
    leaf(x, (int16_t)(base - 2 - h / 2), 1, lf);
    if (stage == 3){
        mtb_Panel_Fill_Circle(x, top, 2, stem);
        mtb_Panel_Draw_PixelRGB565(x, (int16_t)(top - 2), petal);
        return;
    }
    if (stage == 4){
        mtb_Panel_Fill_Circle(x, top, back ? 3 : 4, petal);
        mtb_Panel_Fill_Circle(x, top, 1, centre);
        return;
    }
    static const int8_t PX[5] = {0, 4, 2, -2, -4}, PY[5] = {-4, -1, 3, 3, -1};
    const int r = back ? 3 : 4;
    for (int i = 0; i < 5; i++) mtb_Panel_Fill_Circle((int16_t)(x + PX[i] * r / 3), (int16_t)(top + PY[i] * r / 3), (int16_t)r, petal);
    mtb_Panel_Fill_Circle(x, top, back ? 1 : 2, centre);
}

static void spot_Place(int i, int16_t& x, int16_t& base, bool& back){
    back = i < NGD_SPOTS / 2;
    const int col = back ? i : i - NGD_SPOTS / 2;
    x = (int16_t)(back ? 13 + col * 24 : 25 + col * 24);
    base = (int16_t)(back ? TOP + 75 : TOP + 85);
}

// The garden: a sun, the soil, two rows of plants; a bee once something blooms; @p grown sparkle.
static void garden(const Ngd_View_t& v, uint32_t grown){
    const Ngd_Garden_t& g = *v.garden;
    // The sun.
    mtb_Panel_Fill_Circle(238, TOP + 22, 6, MTB_KIT_RGB(255, 200, 0));
    for (int i = 0; i < 8; i++){
        const float a = i * 0.785398f + v.ms / 3000.0f;
        mtb_Panel_Draw_PixelRGB565((int16_t)(238 + 9 * cosf(a)), (int16_t)(TOP + 22 + 9 * sinf(a)), MTB_KIT_RGB(255, 170, 0));
    }
    // The soil.
    mtb_Panel_Fill_Rect(0, TOP + 70, PANEL_RES_X - 1, TOP + 86, SOIL);
    mtb_Panel_Draw_HLine(TOP + 70, 0, PANEL_RES_X - 1, MTB_KIT_RGB(30, 120, 40));
    for (int i = 0; i < NGD_SPOTS; i++){
        int16_t x, base; bool back;
        spot_Place(i, x, base, back);
        plant(x, base, g.plant[i], back, 255);
        if ((grown >> i) & 1){
            // A twinkle over what grew.
            const int16_t sy = (int16_t)(base - 6 - (back ? 4 : 5) * ngd_Stage(g.plant[i]));
            if (((v.ms / 160) + i) % 3 != 0){
                mtb_Panel_Draw_HLine(sy, (int16_t)(x - 2), (int16_t)(x + 2), KIT_TEXT);
                mtb_Panel_Draw_VLine(x, (int16_t)(sy - 2), (int16_t)(sy + 2), KIT_TEXT);
            }
        }
    }
    if (ngd_Blooms(g)){
        // A bee visiting.
        const float t = v.ms / 1000.0f;
        const int16_t bx = (int16_t)(30 + fmodf(t * 28.0f, 200.0f)), by = (int16_t)(TOP + 41 + 4 * sinf(t * 3.0f));
        mtb_Panel_Fill_Circle((int16_t)(bx - 1), (int16_t)(by - 3), 2, MTB_KIT_RGB(190, 230, 255));
        mtb_Panel_Fill_Circle((int16_t)(bx + 2), (int16_t)(by - 3), 2, MTB_KIT_RGB(190, 230, 255));
        mtb_Panel_Fill_Circle(bx, by, 3, MTB_KIT_RGB(255, 210, 0));
        mtb_Panel_Draw_VLine(bx, (int16_t)(by - 2), (int16_t)(by + 2), MTB_KIT_RGB(60, 35, 10));
        mtb_Panel_Draw_PixelRGB565((int16_t)(bx + 4), by, MTB_KIT_RGB(60, 35, 10));
    }
}

// The row of little flowers: one per question, a flower for right first time, a sprout otherwise.
static void strip(const Ngd_View_t& v){
    for (int i = 0; i < NGD_ROUND; i++){
        const int16_t x = (int16_t)(AREA_CX - 70 + i * 20), base = STRIP_Y;
        const bool newest = i == v.number - 1 && v.markMs < 600;
        const int grow = newest ? (int)(v.markMs * 255 / 600) : 255;
        uint8_t p = 0;
        if (v.marks[i] == NGD_MARK_RIGHT) p = (uint8_t)(((i * 3) % NGD_KINDS) << 4 | NGD_BLOOM);
        else if (v.marks[i] == NGD_MARK_MISSED) p = 2;
        else if (i == v.number - 1) p = 1;           // the seed for this question
        plant(x, base, p, true, grow);
    }
}

// A choice box: the knob's ring, green when right, red when picked wrongly, gold when shown as the answer.
static uint16_t box(const Ngd_View_t& v, int c, int16_t x1, int16_t y1, int16_t x2, int16_t y2){
    const bool answer = c == v.q->answer;
    uint16_t fill = MTB_KIT_RGB(18, 30, 22), ring = MTB_KIT_RGB(60, 110, 70);
    if (v.phase == NGD_RIGHT && answer){ fill = MTB_KIT_RGB(20, 110, 40); ring = KIT_GREEN; }
    else if (v.phase == NGD_SHOW && answer){ fill = v.flash ? MTB_KIT_RGB(150, 110, 0) : MTB_KIT_RGB(70, 52, 0); ring = KIT_GOLD; }
    else if (v.wrong == c && (v.phase == NGD_WRONG || v.phase == NGD_SHOW)){ fill = MTB_KIT_RGB(110, 20, 20); ring = KIT_RED; }
    mtb_Panel_Fill_Round_Rect(x1, y1, x2, y2, 6, fill);
    mtb_Panel_Draw_Round_Rect(x1, y1, x2, y2, 6, ring);
    if (v.phase == NGD_ASKING && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 2), (int16_t)(y1 - 2), (int16_t)(x2 + 2), (int16_t)(y2 + 2), 8, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x1 - 1), (int16_t)(y1 - 1), (int16_t)(x2 + 1), (int16_t)(y2 + 1), 7, KIT_TEXT);
    }
    return fill;
}

// Three numbers in a column on the right.
static void number_Choices(const Ngd_View_t& v){
    for (int c = 0; c < 3; c++){
        const int16_t x = 190, y = (int16_t)(TOP + 13 + c * 35);
        box(v, c, x, y, 251, (int16_t)(y + 29));
        char t[4];
        snprintf(t, sizeof(t), "%u", v.q->choice[c]);
        big_Centre(221, (int16_t)(y + 3), 2, KIT_TEXT, t);
    }
}

// The line at the top of the question: the question, or how it went.
static void top_Line(const Ngd_View_t& v, bool sum){
    char t[48];
    const Ngd_Question_t& q = *v.q;
    if (sum){
        // A sum: big; once answered, with its answer.
        const uint8_t ans = q.choice[q.answer];
        if (v.phase == NGD_RIGHT || v.phase == NGD_SHOW) snprintf(t, sizeof(t), q.kind == NGD_SUB10 ? "%u - %u = %u" : "%u + %u = %u", q.a, q.b, ans);
        else ngd_Shown(q, t, sizeof(t));
        big_Centre(AREA_CX, TOP + 14, 2, v.phase == NGD_RIGHT ? KIT_GREEN : v.phase == NGD_SHOW ? KIT_GOLD : KIT_TEXT, t);
        if (v.phase == NGD_WRONG) mtb_Kit_Text_Centre(AREA_CX, TOP + 92, Terminal6x8, KIT_ORANGE, "TRY AGAIN!");
        return;
    }
    switch (v.phase){
        case NGD_RIGHT:
            if (q.kind == NGD_COUNT) snprintf(t, sizeof(t), "YES! %u!", q.choice[q.answer]);
            else snprintf(t, sizeof(t), "YES!");
            mtb_Kit_Text_Centre(AREA_CX, TOP + 13, Terminal8x12, KIT_GREEN, t);
            break;
        case NGD_WRONG: mtb_Kit_Text_Centre(AREA_CX, TOP + 13, Terminal8x12, KIT_ORANGE, "TRY AGAIN!"); break;
        case NGD_SHOW: mtb_Kit_Text_Centre(AREA_CX, TOP + 13, Terminal8x12, KIT_GOLD, "IT'S THIS ONE"); break;
        default: ngd_Shown(q, t, sizeof(t)); mtb_Kit_Text_Centre(AREA_CX, TOP + 13, Terminal8x12, KIT_CYAN, t); break;
    }
}

static void ask_Count(const Ngd_View_t& v){
    const Ngd_Question_t& q = *v.q;
    top_Line(v, false);
    const int n = q.a;
    const int rows = n > 5 ? 2 : 1;
    for (int i = 0; i < n; i++){
        const int row = rows == 2 ? i / 5 : 0, inRow = rows == 2 ? (row == 0 ? 5 : n - 5) : n;
        const int col = rows == 2 ? i % 5 : i;
        const int16_t x = (int16_t)(AREA_CX - (inRow * 34 - 2) / 2 + col * 34);
        const int16_t y = (int16_t)(rows == 2 ? TOP + 27 + row * 34 : TOP + 42);
        thing(q.thing, x, y, 2, BLACK);
    }
    number_Choices(v);
}

static void ask_More(const Ngd_View_t& v){
    const Ngd_Question_t& q = *v.q;
    top_Line(v, false);
    for (int c = 0; c < 3; c++){
        const int16_t x = (int16_t)(6 + c * 84), y = TOP + 26;
        const uint16_t fill = box(v, c, x, y, (int16_t)(x + 75), (int16_t)(y + 64));
        const int n = q.choice[c];
        // Centred in the box, in rows of up to 4.
        const int cols = n < 4 ? n : 4, rows = (n + 3) / 4;
        const int16_t gx = (int16_t)(x + 38 - (cols * 17 - 1) / 2), gy = (int16_t)(y + 32 - (rows * 20 - 4) / 2);
        for (int i = 0; i < n; i++){
            const int inRow = i / 4 == rows - 1 ? n - (rows - 1) * 4 : cols;       // the last row centred too
            const int16_t tx = (int16_t)(gx + (cols - inRow) * 17 / 2 + (i % 4) * 17), ty = (int16_t)(gy + (i / 4) * 20);
            thing(q.thing, tx, ty, 1, fill);
        }
    }
}

// A group of @p n things in rows of 5 from (x, y), the last @p crossed crossed out; @p scale 1 or 2.
static int16_t step_Of(int scale){ return (int16_t)(scale == 2 ? 34 : 18); }
static void group(uint8_t th, int n, int16_t x, int16_t y, int crossed, int scale){
    const int16_t st = step_Of(scale), size = (int16_t)(16 * scale);
    for (int i = 0; i < n; i++){
        const int16_t tx = (int16_t)(x + (i % 5) * st), ty = (int16_t)(y + (i / 5) * (st + 1));
        thing(th, tx, ty, scale, BLACK);
        if (i >= n - crossed){
            for (int d = 0; d < 2; d++){
                mtb_Panel_Draw_Line((int16_t)(tx + d), ty, (int16_t)(tx + size - 1 + d), (int16_t)(ty + size - 1), KIT_RED);
                mtb_Panel_Draw_Line((int16_t)(tx + size - 1 - d), ty, (int16_t)(tx - d), (int16_t)(ty + size - 1), KIT_RED);
            }
        }
    }
}
static int16_t group_W(int n, int scale){ return (int16_t)((n < 5 ? n : 5) * step_Of(scale) - 2); }

static void ask_Add(const Ngd_View_t& v){
    const Ngd_Question_t& q = *v.q;
    top_Line(v, true);
    // Big things when both groups fit on one row; else small ones, in rows of 5.
    const int scale = group_W(q.a, 2) + group_W(q.b, 2) + 22 <= 184 ? 2 : 1;
    const int16_t wa = group_W(q.a, scale), wb = group_W(q.b, scale);
    const int rows = q.a > 5 || q.b > 5 ? 2 : 1;
    const int16_t h = (int16_t)(rows * step_Of(scale) - 2);
    const int16_t x0 = (int16_t)(AREA_CX - (wa + 22 + wb) / 2), y = (int16_t)(TOP + 68 - h / 2);
    group(q.thing, q.a, x0, y, 0, scale);
    mtb_Kit_Text_Centre((int16_t)(x0 + wa + 11), (int16_t)(TOP + 62), Terminal8x12, KIT_GOLD, "+");
    group(q.thing, q.b, (int16_t)(x0 + wa + 22), y, 0, scale);
    number_Choices(v);
}

static void ask_Sub(const Ngd_View_t& v){
    const Ngd_Question_t& q = *v.q;
    top_Line(v, true);
    const int scale = q.a <= 5 ? 2 : 1;
    const int rows = q.a > 5 ? 2 : 1;
    const int16_t h = (int16_t)(rows * step_Of(scale) - 2);
    group(q.thing, q.a, (int16_t)(AREA_CX - group_W(q.a, scale) / 2), (int16_t)(TOP + 68 - h / 2), q.b, scale);
    number_Choices(v);
}

// Add to 20: two ten-frames, the first number's dots then the second's.
static void ask_Add20(const Ngd_View_t& v){
    const Ngd_Question_t& q = *v.q;
    top_Line(v, true);
    const int16_t cell = 12, fw = 5 * cell, x0 = (int16_t)(AREA_CX - fw - 5), y0 = TOP + 50;
    for (int f = 0; f < 2; f++){
        const int16_t fx = (int16_t)(x0 + f * (fw + 10));
        mtb_Panel_Draw_Rect(fx, y0, (int16_t)(fx + fw), (int16_t)(y0 + 2 * cell), KIT_DIM);
        mtb_Panel_Draw_HLine((int16_t)(y0 + cell), fx, (int16_t)(fx + fw), KIT_LINE);
        for (int c = 1; c < 5; c++) mtb_Panel_Draw_VLine((int16_t)(fx + c * cell), y0, (int16_t)(y0 + 2 * cell), KIT_LINE);
        for (int i = 0; i < 10; i++){
            const int n = f * 10 + i;
            if (n >= q.a + q.b) break;
            const uint16_t c = n < q.a ? KIT_ORANGE : KIT_CYAN;
            mtb_Panel_Fill_Circle((int16_t)(fx + (i % 5) * cell + cell / 2), (int16_t)(y0 + (i / 5) * cell + cell / 2), 4, c);
        }
    }
    number_Choices(v);
}

// The menu: the child's garden, and the activity the knob is on --------------------------------------------------------
static void menu(const Ngd_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "NUMBER GARDEN", KIT_GREEN);
    garden(v, 0);
    const Ngd_Garden_t& g = *v.garden;
    char t[48];
    if (v.grewOvernight) mtb_Kit_Text(4, TOP + 13, Terminal6x8, KIT_GREEN, "YOUR GARDEN GREW OVERNIGHT!");
    else {
        snprintf(t, sizeof(t), "FLOWERS %u/%u", ngd_Blooms(g), NGD_SPOTS);
        mtb_Kit_Text(4, TOP + 13, Terminal4x6, KIT_LABEL, t);
        if (g.gardens){ snprintf(t, sizeof(t), "GARDENS %u", g.gardens); mtb_Kit_Text(4, TOP + 20, Terminal4x6, KIT_GOLD, t); }
    }
    // The activity: arrows either side, its name, a gold star on the child's level.
    const uint16_t ink = v.menu == v.level ? KIT_GOLD : KIT_TEXT;
    snprintf(t, sizeof(t), "%u. %s", v.menu + 1, ngd_Level_Name(v.menu));
    const int16_t w = mtb_Kit_Text_Width(Terminal8x12, t);
    mtb_Kit_Text_Centre(128, TOP + 89, Terminal8x12, ink, t);
    mtb_Panel_Fill_Triangle((int16_t)(128 - w / 2 - 14), TOP + 95, (int16_t)(128 - w / 2 - 8), TOP + 91, (int16_t)(128 - w / 2 - 8), TOP + 99, KIT_LABEL);
    mtb_Panel_Fill_Triangle((int16_t)(128 + w / 2 + 14), TOP + 95, (int16_t)(128 + w / 2 + 8), TOP + 91, (int16_t)(128 + w / 2 + 8), TOP + 99, KIT_LABEL);
    if (v.menu == v.level) kk_Star((int16_t)(128 + w / 2 + 24), TOP + 95, 5, KIT_GOLD);
    mtb_Kit_Text_Centre(128, TOP + 102, Terminal4x6, KIT_LABEL, ngd_Level_Hint(v.menu));
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_DIM, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO PLAY, HOLD: WHO IS PLAYING"
                                                                        : "TURN TO CHOOSE, PRESS TO PLAY");
}

static void result(const Ngd_View_t& v){
    clear();
    kk_Header(*v.k, TOP, ngd_Level_Name(v.activity), KIT_GREEN);
    garden(v, v.grown);
    char t[48];
    if (v.stars) snprintf(t, sizeof(t), "%u / %u   +%u STARS", v.right, NGD_ROUND, v.stars);
    else snprintf(t, sizeof(t), "%u / %u", v.right, NGD_ROUND);
    mtb_Kit_Text_Centre(120, TOP + 13, Terminal8x12, v.right >= 7 ? KIT_GOLD : KIT_TEXT, t);
    const char* line = v.complete ? "YOUR GARDEN IS IN FULL BLOOM!" : v.right ? "LOOK, YOUR GARDEN GREW!" : "GOOD TRY! WATER IT AGAIN";
    uint16_t c = v.complete ? KIT_GOLD : KIT_GREEN;
    if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s", ngd_Level_Name(v.level)); line = t; c = KIT_GREEN; }
    else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s", ngd_Level_Name(v.level)); line = t; c = KIT_CYAN; }
    mtb_Kit_Text_Centre(120, TOP + 27, Terminal6x8, c, line);
    mtb_Kit_Text_Centre(128, TOP + 95, Terminal6x8, KIT_TEXT, v.complete ? "A NEW GARDEN IS READY TO PLANT" : "");
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.right * 7919u + v.activity, TOP);
}

void ngd_Draw(const Ngd_View_t& v){
    switch (v.screen){
        case NGD_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); return;
        case NGD_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); return;
        case NGD_SCR_RESULT: result(v); return;
        case NGD_SCR_ASK: break;
        default: menu(v); return;
    }
    clear();
    char t[16];
    snprintf(t, sizeof(t), "%u / %u", v.number, NGD_ROUND);
    kk_Header(*v.k, TOP, t, KIT_GREEN);
    switch (v.q->kind){
        case NGD_COUNT: ask_Count(v); break;
        case NGD_MORE: ask_More(v); break;
        case NGD_ADD10: ask_Add(v); break;
        case NGD_SUB10: ask_Sub(v); break;
        default: ask_Add20(v); break;
    }
    strip(v);
}
