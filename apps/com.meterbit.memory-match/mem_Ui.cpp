// Memory Match's screens, 256 x 118 under the status bar.
#include "mem_App.h"
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define FOOT (PANEL_RES_Y - 7)          // the small line at the bottom
#define GRID_Y (TOP + 12)
#define GRID_H (PANEL_RES_Y - GRID_Y)

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }

static const uint16_t FACE = MTB_KIT_RGB(22, 24, 44);           // a card's face, under its picture
static const uint16_t FACE_MATCHED = MTB_KIT_RGB(10, 48, 22);

static uint16_t theme_Colour(uint8_t theme){
    static const uint16_t C[MEM_THEMES] = {MTB_KIT_RGB(230, 120, 20), MTB_KIT_RGB(235, 50, 110), MTB_KIT_RGB(50, 110, 255), MTB_KIT_RGB(150, 70, 255)};
    return C[theme < MEM_THEMES ? theme : 0];
}

// A picture, @p scale screen pixels to each of its pixels, over @p bg: drawn in one go.
static uint16_t art[32 * 32];
static void picture(const char* const* rows, int16_t x, int16_t y, int scale, uint16_t bg){
    if (!rows) return;
    if (scale < 1) scale = 1;
    if (scale > 2) scale = 2;
    const int n = 16 * scale;
    for (int r = 0; r < 16; r++){
        for (int c = 0; c < 16; c++){
            const uint32_t col = mem_Art_Colour(rows[r][c]);
            const uint16_t px = col == 0xFFFFFFFFu ? bg : rgb(col);
            for (int dy = 0; dy < scale; dy++) for (int dx = 0; dx < scale; dx++) art[(r * scale + dy) * n + c * scale + dx] = px;
        }
    }
    mtb_Panel_Draw_FrameRGB565(x, y, (int16_t)n, (int16_t)n, art);
}

static void big_Centre(int16_t cx, int16_t y, int scale, uint16_t color, const char* t){
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, t);
    mtb_Kit_Big_Text((int16_t)(cx - w / 2), y, Terminal8x12, scale, color, t);
}

static void upper_Name(char* out, size_t n, const Kk_Session_t& k, uint8_t child, int16_t width, const uint8_t* font){
    char ascii[24];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), child < k.count ? k.names[child] : "");
    mtb_Kit_Upper(ascii);
    mtb_Kit_Fit(out, n, font, ascii, width);
}

// The grid ------------------------------------------------------------------------------------------------------------
struct Grid_t { int16_t x0, y0, w, h, gx, gy; int scale; };

static Grid_t grid(uint8_t level){
    static const int16_t W[MEM_LEVELS] = {46, 36, 34, 29, 26}, H[MEM_LEVELS] = {50, 34, 25, 25, 25};
    static const int16_t GX[MEM_LEVELS] = {4, 3, 3, 3, 2}, GY[MEM_LEVELS] = {4, 2, 2, 2, 2};
    const uint8_t l = level < MEM_LEVELS ? level : 0;
    Grid_t g;
    g.w = W[l]; g.h = H[l]; g.gx = GX[l]; g.gy = GY[l];
    g.scale = l <= 1 ? 2 : 1;
    g.x0 = 4;
    const int16_t height = (int16_t)(mem_Rows(l) * g.h + (mem_Rows(l) - 1) * g.gy);
    g.y0 = (int16_t)(GRID_Y + (GRID_H - height) / 2);
    return g;
}

static int16_t grid_Right(uint8_t level){
    const Grid_t g = grid(level);
    return (int16_t)(g.x0 + mem_Cols(level) * g.w + (mem_Cols(level) - 1) * g.gx);
}

static void card_Back(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t theme, bool full){
    const uint16_t c = theme_Colour(theme);
    mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), w > 8 ? 4 : 1, mtb_Kit_Dim(c, 95));
    if (w > 6) mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), w > 8 ? 4 : 1, c);
    if (!full) return;
    const bool big = h >= 30;
    const uint8_t* font = big ? Terminal8x12 : Terminal6x8;
    mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + h / 2 - (big ? 6 : 4)), font, mtb_Kit_Blend(c, KIT_TEXT, 0.55f), "?", mtb_Kit_Dim(c, 95));
}

static void card(const Mem_View_t& v, const Grid_t& gr, uint8_t c){
    const Mem_Game_t& g = *v.g;
    const int16_t x = (int16_t)(gr.x0 + (c % g.cols) * (gr.w + gr.gx)), y = (int16_t)(gr.y0 + (c / g.cols) * (gr.h + gr.gy));
    const bool flipping = v.flipAll || v.flipCard[0] == c || v.flipCard[1] == c;
    bool face = g.state[c] != MEM_DOWN || v.phase == MEM_PEEK;
    int16_t w = gr.w;
    if (flipping){
        // Turning: one side narrows to an edge, then the other side widens.
        const int t = v.flipT;
        const bool firstHalf = t < 128;
        face = v.flipUp ? !firstHalf : firstHalf;
        const int part = firstHalf ? 128 - t : t - 128;
        w = (int16_t)(gr.w * part / 128);
        if (w < 2) w = 2;
        const int16_t xx = (int16_t)(x + (gr.w - w) / 2);
        if (!face) card_Back(xx, y, w, gr.h, g.theme, false);
        else mtb_Panel_Fill_Round_Rect(xx, y, (int16_t)(xx + w - 1), (int16_t)(y + gr.h - 1), w > 8 ? 4 : 1, FACE);
        return;
    }
    if (!face){
        card_Back(x, y, w, gr.h, g.theme, true);
    } else {
        const bool matched = g.state[c] == MEM_MATCHED;
        const uint16_t bg = matched ? FACE_MATCHED : FACE;
        uint16_t ring = matched ? KIT_GREEN : KIT_TEXT;
        if (matched && g.players == 2) ring = kk_Child_Color(v.names[g.owner[c] & 1]);
        if (v.phase == MEM_MATCH && (c == v.matchA || c == v.matchB)) ring = (v.ms / 120) % 2 ? KIT_TEXT : KIT_GREEN;
        if (v.phase == MEM_MISS && (c == g.first || c == g.second)) ring = KIT_ORANGE;
        mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + gr.w - 1), (int16_t)(y + gr.h - 1), 4, bg);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + gr.w - 1), (int16_t)(y + gr.h - 1), 4, ring);
        int n = 0;
        const Mem_Pic_t* pics = mem_Theme_Pics(g.theme, n);
        const int16_t size = (int16_t)(16 * gr.scale);
        if (g.pic[c] < n) picture(pics[g.pic[c]].art, (int16_t)(x + (gr.w - size) / 2), (int16_t)(y + (gr.h - size) / 2), gr.scale, bg);
    }
    if (v.phase == MEM_PLAY && v.cursor == c){
        mtb_Panel_Draw_Round_Rect((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(x + gr.w), (int16_t)(y + gr.h), 5, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + gr.w - 1), (int16_t)(y + gr.h - 1), 4, KIT_TEXT);
        mtb_Panel_Draw_Round_Rect((int16_t)(x + 1), (int16_t)(y + 1), (int16_t)(x + gr.w - 2), (int16_t)(y + gr.h - 2), 3, KIT_TEXT);
    }
}

// The panel beside the grid: pairs and tries, or the two players' scores; and what is happening.
static void side(const Mem_View_t& v, int16_t x0){
    const Mem_Game_t& g = *v.g;
    const int16_t cx = (int16_t)((x0 + PANEL_RES_X) / 2), w = (int16_t)(PANEL_RES_X - x0 - 2);
    char t[40];
    const char* say = nullptr;
    uint16_t sayColor = KIT_TEXT;
    switch (v.phase){
        case MEM_PEEK: say = "LOOK CLOSELY!"; sayColor = KIT_GOLD; break;
        case MEM_MATCH: say = "A PAIR!"; sayColor = KIT_GREEN; break;
        case MEM_MISS: say = "NOT A PAIR"; sayColor = KIT_ORANGE; break;
        default: break;
    }
    if (g.players == 2){
        for (int p = 0; p < 2; p++){
            const int16_t y = (int16_t)(GRID_Y + 2 + p * 36);
            const uint8_t who = v.names[p];
            const uint16_t c = kk_Child_Color(who);
            const bool on = g.turn == p && v.phase != MEM_SWAP;
            if (on) mtb_Panel_Fill_Round_Rect(x0, y, (int16_t)(PANEL_RES_X - 2), (int16_t)(y + 32), 5, mtb_Kit_Dim(c, 60));
            mtb_Panel_Draw_Round_Rect(x0, y, (int16_t)(PANEL_RES_X - 2), (int16_t)(y + 32), 5, on ? c : mtb_Kit_Dim(c, 110));
            char name[20];
            upper_Name(name, sizeof(name), *v.k, who, (int16_t)(w - 8), Terminal6x8);
            mtb_Kit_Text_Centre(cx, (int16_t)(y + 3), Terminal6x8, on ? KIT_TEXT : KIT_LABEL, name, on ? mtb_Kit_Dim(c, 60) : BLACK);
            snprintf(t, sizeof(t), "%u", g.score[p]);
            const int16_t tw = mtb_Kit_Big_Text_Width(Terminal8x12, 1, t);
            mtb_Kit_Big_Text((int16_t)(cx - tw / 2), (int16_t)(y + 15), Terminal8x12, 1, on ? KIT_GOLD : KIT_LABEL, t);
        }
        if (!say && v.phase != MEM_SWAP){ say = "YOUR GO!"; sayColor = kk_Child_Color(v.names[g.turn & 1]); }
        if (v.phase == MEM_SWAP){
            char name[20];
            upper_Name(name, sizeof(name), *v.k, v.names[g.turn & 1], (int16_t)(w - 4), Terminal6x8);
            snprintf(t, sizeof(t), "%s'S GO", name);
            kk_Words(t, cx, (int16_t)(GRID_Y + 78), w, Terminal6x8, kk_Child_Color(v.names[g.turn & 1]), 2);
        } else if (say) mtb_Kit_Text_Centre(cx, (int16_t)(GRID_Y + 80), Terminal6x8, sayColor, say);
        snprintf(t, sizeof(t), "%u OF %u PAIRS", g.found, g.pairs);
        mtb_Kit_Text_Centre(cx, FOOT, Terminal4x6, KIT_LABEL, t);
        return;
    }
    mtb_Kit_Text_Centre(cx, (int16_t)(GRID_Y + 3), Terminal6x8, KIT_LABEL, "PAIRS");
    snprintf(t, sizeof(t), "%u/%u", g.found, g.pairs);
    big_Centre(cx, (int16_t)(GRID_Y + 13), w >= 80 ? 2 : 1, KIT_GOLD, t);
    mtb_Kit_Text_Centre(cx, (int16_t)(GRID_Y + 44), Terminal6x8, KIT_LABEL, "TRIES");
    snprintf(t, sizeof(t), "%u", g.tries);
    big_Centre(cx, (int16_t)(GRID_Y + 54), w >= 80 ? 2 : 1, KIT_TEXT, t);
    if (say) mtb_Kit_Text_Centre(cx, (int16_t)(GRID_Y + 84), Terminal6x8, sayColor, say);
    else mtb_Kit_Text_Centre(cx, (int16_t)(GRID_Y + 84), Terminal4x6, KIT_DIM, "FIND THE PAIRS");
    mtb_Kit_Text_Centre(cx, FOOT, Terminal4x6, KIT_LABEL, "TURN, PRESS TO FLIP");
}

static void game(const Mem_View_t& v){
    clear();
    char title[24];
    if (v.g->players == 2) snprintf(title, sizeof(title), "%s", mem_Theme_Name(v.g->theme));
    else snprintf(title, sizeof(title), "%s  LEVEL %u", mem_Theme_Name(v.g->theme), v.g->level + 1);
    kk_Header(*v.k, TOP, title, theme_Colour(v.g->theme));
    const Grid_t gr = grid(v.g->level);
    for (uint8_t c = 0; c < v.g->count; c++) if (!(v.phase == MEM_PLAY && c == v.cursor)) card(v, gr, c);
    if (v.cursor < v.g->count) card(v, gr, v.cursor);       // last, so its ring is on top
    side(v, (int16_t)(grid_Right(v.g->level) + 6));
}

// The menu: the picture sets, and two players; the knob's tile is lit ---------------------------------------------------
static void menu(const Mem_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "MEMORY MATCH", KIT_GOLD);
    const int n = v.twoTile ? MEM_THEMES + 1 : MEM_THEMES;
    const int16_t gap = 4, w = (int16_t)((PANEL_RES_X - 8 - gap * (n - 1)) / n), y = TOP + 14, h = 76;
    static const uint8_t SAMPLE[MEM_THEMES] = {0, 0, 5, 3};       // cat, apple, rocket, star
    for (int i = 0; i < n; i++){
        const int16_t x = (int16_t)(4 + i * (w + gap));
        const bool two = i == MEM_THEMES, sel = v.menu == i;
        const bool on = two || (v.s->themes & (1u << i));
        const uint16_t c = two ? KIT_CYAN : on ? theme_Colour((uint8_t)i) : KIT_DIM;
        const uint16_t fill = sel ? mtb_Kit_Dim(c, 60) : BLACK;
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), 7, fill);
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), 7, sel ? c : mtb_Kit_Dim(c, 110));
        const char* name = two ? "2 PLAYERS" : mem_Theme_Name((uint8_t)i);
        if (two){
            // Two faces side by side, in the children's colours.
            for (int p = 0; p < 2; p++){
                const int16_t fx = (int16_t)(x + w / 2 + (p ? 9 : -9)), fy = (int16_t)(y + 24);
                mtb_Panel_Fill_Circle(fx, fy, 9, kk_Child_Color(v.names[p]));
                mtb_Panel_Fill_Circle((int16_t)(fx - 3), (int16_t)(fy - 2), 1, BLACK);
                mtb_Panel_Fill_Circle((int16_t)(fx + 3), (int16_t)(fy - 2), 1, BLACK);
                mtb_Panel_Draw_HLine((int16_t)(fy + 4), (int16_t)(fx - 2), (int16_t)(fx + 2), BLACK);
                mtb_Panel_Draw_PixelRGB565((int16_t)(fx - 3), (int16_t)(fy + 3), BLACK);
                mtb_Panel_Draw_PixelRGB565((int16_t)(fx + 3), (int16_t)(fy + 3), BLACK);
            }
        } else if (on){
            int count = 0;
            const Mem_Pic_t* pics = mem_Theme_Pics((uint8_t)i, count);
            picture(pics[SAMPLE[i]].art, (int16_t)(x + (w - 32) / 2), (int16_t)(y + 8), 2, fill);
        } else mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + 20), Terminal6x8, KIT_DIM, "OFF");
        const uint8_t* font = mtb_Kit_Text_Width(Terminal6x8, name) <= w - 4 ? Terminal6x8 : Terminal4x6;
        mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + 50), font, sel ? KIT_TEXT : (on ? KIT_LABEL : KIT_DIM), name, fill);
        if (sel && !two){
            // Little card backs under the name: the set's colour.
            for (int b = 0; b < 3; b++){
                const int16_t bx = (int16_t)(x + w / 2 - 16 + b * 11);
                card_Back(bx, (int16_t)(y + 62), 9, 10, (uint8_t)i, false);
            }
        }
    }
    char a[56];
    const uint8_t real = v.k->real[v.k->child] % MEM_CHILDREN;
    const uint16_t best = v.s->best[real][v.level];
    if (v.menu == MEM_MENU_TWO) snprintf(a, sizeof(a), "PLAY TOGETHER: TAKE TURNS, MOST PAIRS WINS");
    else if (best) snprintf(a, sizeof(a), "LEVEL %u: %s   BEST %u TRIES", v.level + 1, mem_Level_Name(v.level), best);
    else snprintf(a, sizeof(a), "LEVEL %u: %s  (%u PAIRS)", v.level + 1, mem_Level_Name(v.level), mem_Pairs(v.level));
    mtb_Kit_Text_Centre(128, TOP + 95, Terminal6x8, KIT_GOLD, a);
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, v.k->count > 1 ? "TURN TO CHOOSE, PRESS TO PLAY, HOLD: WHO IS PLAYING"
                                                                          : "TURN TO CHOOSE, PRESS TO PLAY");
}

// Who plays with the child: the other children ----------------------------------------------------------------------------
static void partner(const Mem_View_t& v){
    clear();
    char name[20], t[48];
    upper_Name(name, sizeof(name), *v.k, v.k->child, 120, Terminal8x12);
    snprintf(t, sizeof(t), "WHO PLAYS WITH %s?", name);
    mtb_Kit_Text_Centre(128, TOP + 4, Terminal8x12, KIT_GOLD, t);
    int n = 0;
    uint8_t list[KK_CHILDREN];
    for (uint8_t i = 0; i < v.k->count; i++) if (i != v.k->child) list[n++] = i;
    const int16_t w = 76, gap = 6, x0 = (int16_t)(128 - (n * w + (n - 1) * gap) / 2);
    for (int i = 0; i < n; i++){
        const int16_t x = (int16_t)(x0 + i * (w + gap)), y = TOP + 26;
        const uint16_t c = kk_Child_Color(list[i]);
        const bool sel = v.pick == list[i];
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + 70), 6, mtb_Kit_Dim(c, 70));
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + 70), 6, sel ? c : mtb_Kit_Dim(c, 120));
        mtb_Panel_Fill_Circle((int16_t)(x + w / 2), (int16_t)(y + 22), 13, c);
        mtb_Panel_Fill_Circle((int16_t)(x + w / 2 - 5), (int16_t)(y + 19), 2, BLACK);
        mtb_Panel_Fill_Circle((int16_t)(x + w / 2 + 5), (int16_t)(y + 19), 2, BLACK);
        for (int dx = -6; dx <= 6; dx++){                       // a smile
            const int16_t sy = (int16_t)(y + 25 + (36 - dx * dx) / 9);
            mtb_Panel_Fill_Rect((int16_t)(x + w / 2 + dx), sy, (int16_t)(x + w / 2 + dx), (int16_t)(sy + 1), BLACK);
        }
        upper_Name(name, sizeof(name), *v.k, list[i], w - 4, Terminal6x8);
        mtb_Kit_Text_Centre((int16_t)(x + w / 2), (int16_t)(y + 44), Terminal6x8, KIT_TEXT, name, sel ? mtb_Kit_Dim(c, 70) : BLACK);
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "TURN TO CHOOSE, PRESS TO START, HOLD TO GO BACK");
}

static void result(const Mem_View_t& v){
    clear();
    const Mem_Game_t& g = *v.g;
    kk_Header(*v.k, TOP, mem_Theme_Name(g.theme), theme_Colour(g.theme));
    char t[56];
    if (g.players == 2){
        char a[20], b[20];
        upper_Name(a, sizeof(a), *v.k, v.names[0], 90, Terminal8x12);
        upper_Name(b, sizeof(b), *v.k, v.names[1], 90, Terminal8x12);
        const int win = g.score[0] > g.score[1] ? 0 : g.score[1] > g.score[0] ? 1 : -1;
        if (win < 0) big_Centre(128, TOP + 16, 2, KIT_GOLD, "IT'S A TIE!");
        else {
            snprintf(t, sizeof(t), "%s WINS!", win ? b : a);
            const int scale = mtb_Kit_Big_Text_Width(Terminal8x12, 2, t) <= 250 ? 2 : 1;
            big_Centre(128, (int16_t)(TOP + (scale == 2 ? 16 : 22)), scale, kk_Child_Color(v.names[win]), t);
        }
        // The scores, each in the child's colour.
        for (int p = 0; p < 2; p++){
            const int16_t cx = (int16_t)(p ? 190 : 66);
            mtb_Kit_Text_Centre(cx, TOP + 50, Terminal8x12, kk_Child_Color(v.names[p]), p ? b : a);
            snprintf(t, sizeof(t), "%u", g.score[p]);
            big_Centre(cx, TOP + 64, 2, p == win ? KIT_GOLD : KIT_TEXT, t);
        }
        mtb_Kit_Text_Centre(128, TOP + 70, Terminal8x12, KIT_LABEL, "PAIRS");
        for (int p = 0; p < 2; p++){
            if (!v.starsP[p]) continue;
            snprintf(t, sizeof(t), "+%u STAR%s", v.starsP[p], v.starsP[p] == 1 ? "" : "S");
            mtb_Kit_Text_Centre((int16_t)(p ? 190 : 66), TOP + 92, Terminal6x8, KIT_GOLD, t);
        }
    } else {
        mtb_Kit_Text_Centre(128, TOP + 14, Terminal8x12, KIT_GOLD, "ALL PAIRS FOUND!");
        for (int i = 0; i < 3; i++) kk_Star((int16_t)(98 + i * 30), TOP + 44, 13, i < v.rating ? KIT_GOLD : KIT_LINE);
        snprintf(t, sizeof(t), "IN %u TRIES", g.tries);
        mtb_Kit_Text_Centre(128, TOP + 62, Terminal8x12, KIT_TEXT, t);
        char stars[20] = "";
        if (v.stars) snprintf(stars, sizeof(stars), "+%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
        if (v.newBest) snprintf(t, sizeof(t), "NEW BEST!   %s", stars);
        else if (v.best) snprintf(t, sizeof(t), "BEST %u   %s", v.best, stars);
        else snprintf(t, sizeof(t), "%s", stars);
        mtb_Kit_Text_Centre(128, TOP + 79, Terminal6x8, v.newBest ? KIT_GOLD : KIT_TEXT, t);
        if (v.levelUp){ snprintf(t, sizeof(t), "LEVEL UP: %s, %u PAIRS", mem_Level_Name(v.level), mem_Pairs(v.level)); mtb_Kit_Text_Centre(128, TOP + 91, Terminal6x8, KIT_GREEN, t); }
        else if (v.levelDown){ snprintf(t, sizeof(t), "NEXT: %s, %u PAIRS", mem_Level_Name(v.level), mem_Pairs(v.level)); mtb_Kit_Text_Centre(128, TOP + 91, Terminal6x8, KIT_CYAN, t); }
    }
    mtb_Kit_Text_Centre(128, FOOT, Terminal4x6, KIT_LABEL, "PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, g.tries * 7919u + g.theme, TOP);
}

void mem_Draw(const Mem_View_t& v){
    switch (v.screen){
        case MEM_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case MEM_SCR_PARTNER: partner(v); break;
        case MEM_SCR_GAME: game(v); break;
        case MEM_SCR_RESULT: result(v); break;
        case MEM_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); break;
        default: menu(v); break;
    }
}
