// Pixel Pet's screens, 256 x 118 under the status bar. The pet is drawn from shapes each frame, so it can bounce,
// blink, look round, chew, splash and snooze.
#include "pet_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define TOP MTB_KIT_TOP
#define FLOOR_Y 99                      // where the pet stands
#define MENU_Y 103

static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint16_t shade(uint32_t c, int percent){
    int r = (int)((c >> 16) & 0xFF) * percent / 100, g = (int)((c >> 8) & 0xFF) * percent / 100, b = (int)(c & 0xFF) * percent / 100;
    if (r > 255) r = 255; if (g > 255) g = 255; if (b > 255) b = 255;
    return MTB_KIT_RGB(r, g, b);
}
static const uint16_t WHITE_ = MTB_KIT_RGB(255, 255, 255);
static const uint16_t PET_PINK = MTB_KIT_RGB(255, 120, 160);
static const uint16_t PET_NIGHT = MTB_KIT_RGB(8, 10, 40);
static const uint16_t PET_ROOM = MTB_KIT_RGB(14, 22, 34);

static void px(int x, int y, uint16_t c){ mtb_Panel_Draw_PixelRGB565((int16_t)x, (int16_t)y, c); }

// A smile (curve > 0), a flat line (0) or a frown (< 0), w wide, centred on (cx, cy).
static void mouth_Line(int cx, int cy, int w, int curve, uint16_t c){
    const int h = w / 2;
    for (int dx = -h; dx <= h; dx++){
        const int dy = curve == 0 ? 0 : curve * (h * h - dx * dx) / (h * h * 2 > 0 ? h * h * 2 : 1);
        px(cx + dx, cy + (curve > 0 ? dy : -dy - (curve < 0 ? 0 : 0)) , c);
    }
}

static void heart(int cx, int cy, int s, uint16_t c){
    mtb_Panel_Fill_Circle((int16_t)(cx - s), (int16_t)cy, (int16_t)s, c);
    mtb_Panel_Fill_Circle((int16_t)(cx + s), (int16_t)cy, (int16_t)s, c);
    mtb_Panel_Fill_Triangle((int16_t)(cx - 2 * s), (int16_t)(cy + 1), (int16_t)(cx + 2 * s), (int16_t)(cy + 1), (int16_t)cx, (int16_t)(cy + 3 * s), c);
}

// Expressions.
enum { EYES_OPEN = 0, EYES_BLINK, EYES_SLEEP, EYES_HAPPY };
enum { MOUTH_SMILE = 0, MOUTH_FLAT, MOUTH_SAD, MOUTH_OPEN, MOUTH_CHEW, MOUTH_O };

/**
 * The pet: a round body in its colour with a lighter belly, two feet, rosy cheeks, big eyes and a sprout on its head
 * (one leaf as a baby, two when young, a flower when grown). @p cy is its middle.
 */
static void critter(int cx, int cy, int r, uint32_t colour, uint8_t stage, int eyes, int mouth, int look, bool grubby, int squash){
    const uint16_t body = rgb(colour), dark = shade(colour, 60), belly = mtb_Kit_Blend(body, WHITE_, 0.45f);
    // The sprout.
    const int top = cy - r + squash;
    const uint16_t stem = MTB_KIT_RGB(60, 170, 70), leaf = MTB_KIT_RGB(110, 220, 90);
    mtb_Panel_Draw_Line((int16_t)cx, (int16_t)top, (int16_t)cx, (int16_t)(top - r / 3 - 2), stem);
    const int ly = top - r / 3 - 1, ls = r / 4 + 2;
    mtb_Panel_Fill_Triangle((int16_t)cx, (int16_t)ly, (int16_t)(cx + ls + 2), (int16_t)(ly - ls), (int16_t)(cx + 2), (int16_t)(ly + 2), leaf);
    if (stage >= PET_CHILD) mtb_Panel_Fill_Triangle((int16_t)cx, (int16_t)ly, (int16_t)(cx - ls - 2), (int16_t)(ly - ls), (int16_t)(cx - 2), (int16_t)(ly + 2), leaf);
    if (stage >= PET_GROWN){
        const int fy = ly - 2;
        for (int a = 0; a < 5; a++){
            const float t = a * 1.2566f;
            mtb_Panel_Fill_Circle((int16_t)(cx + lroundf(3 * cosf(t))), (int16_t)(fy + lroundf(3 * sinf(t))), 2, PET_PINK);
        }
        mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)fy, 1, KIT_GOLD);
    }
    // Feet, then the body (a circle squashed a little on landings), then the belly.
    if (squash > 0){
        mtb_Panel_Fill_Round_Rect((int16_t)(cx - r - squash / 2), (int16_t)(cy - r + squash), (int16_t)(cx + r + squash / 2), (int16_t)(cy + r - 1), (int16_t)(r - 1), body);
    } else mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, (int16_t)r, body);
    mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(cy + r / 3 + 1), (int16_t)(r * 3 / 5), belly);
    // Two little feet peeping out below.
    const int fr = r / 5 + 1, fy = cy + r - fr + 1;
    mtb_Panel_Fill_Round_Rect((int16_t)(cx - r / 2 - fr - 1), (int16_t)fy, (int16_t)(cx - r / 2 + fr + 1), (int16_t)(fy + fr + 1), (int16_t)fr, dark);
    mtb_Panel_Fill_Round_Rect((int16_t)(cx + r / 2 - fr - 1), (int16_t)fy, (int16_t)(cx + r / 2 + fr + 1), (int16_t)(fy + fr + 1), (int16_t)fr, dark);
    // Mud when grubby.
    if (grubby){
        const uint16_t mud = MTB_KIT_RGB(95, 60, 25);
        mtb_Panel_Fill_Circle((int16_t)(cx - r / 2 - 3), (int16_t)(cy + r / 2 + 1), 3, mud);
        mtb_Panel_Fill_Circle((int16_t)(cx + r / 2 + 1), (int16_t)(cy + r / 2), 2, mud);
        mtb_Panel_Fill_Circle((int16_t)(cx + r / 4), (int16_t)(cy - r + 4), 2, mud);
        px(cx + r / 3, cy - r / 2, mud); px(cx + r / 3 + 1, cy - r / 2, mud);
    }
    // Eyes.
    const int ex = r / 3 + 1, ey = cy - r / 5 + squash / 2, er = r / 5 + 1;
    const int lookX = look == 1 ? -1 : look == 2 ? 1 : 0;
    for (int s = -1; s <= 1; s += 2){
        const int x = cx + s * ex;
        if (eyes == EYES_OPEN){
            mtb_Panel_Fill_Circle((int16_t)x, (int16_t)ey, (int16_t)er, WHITE_);
            mtb_Panel_Fill_Circle((int16_t)(x + lookX * (er / 2)), (int16_t)(ey + 1), (int16_t)(er * 2 / 3 > 1 ? er * 2 / 3 : 1), BLACK);
            px(x + lookX * (er / 2) - 1, ey - 1, WHITE_);                     // a twinkle
        } else if (eyes == EYES_HAPPY){
            for (int dx = -er; dx <= er; dx++) px(x + dx, ey - (er - (dx < 0 ? -dx : dx)) / 2, BLACK);   // ^ ^
            for (int dx = -er; dx <= er; dx++) px(x + dx, ey + 1 - (er - (dx < 0 ? -dx : dx)) / 2, BLACK);
        } else {
            mtb_Panel_Draw_HLine((int16_t)(ey + (eyes == EYES_SLEEP ? 1 : 0)), (int16_t)(x - er), (int16_t)(x + er), BLACK);
            if (eyes == EYES_SLEEP){ px(x - er, ey, BLACK); px(x + er, ey, BLACK); }
        }
    }
    // Cheeks.
    mtb_Panel_Fill_Circle((int16_t)(cx - ex - er), (int16_t)(ey + er + 2), (int16_t)(r / 8 + 1), PET_PINK);
    mtb_Panel_Fill_Circle((int16_t)(cx + ex + er), (int16_t)(ey + er + 2), (int16_t)(r / 8 + 1), PET_PINK);
    // Mouth.
    const int my = ey + er + 3, mw = r / 2 + 2;
    switch (mouth){
        case MOUTH_SMILE: mouth_Line(cx, my, mw, 3, BLACK); mouth_Line(cx, my + 1, mw - 2, 3, BLACK); break;
        case MOUTH_FLAT: mtb_Panel_Draw_HLine((int16_t)(my + 1), (int16_t)(cx - mw / 3), (int16_t)(cx + mw / 3), BLACK); break;
        case MOUTH_SAD:
            for (int dx = -mw / 2; dx <= mw / 2; dx++) px(cx + dx, my + 2 - (mw * mw / 4 - dx * dx) * 2 / (mw * mw / 4 > 0 ? mw * mw / 4 : 1), BLACK);
            break;
        case MOUTH_OPEN:
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(my + 1), (int16_t)(r / 6 + 2), MTB_KIT_RGB(90, 20, 30));
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(my + 2 + r / 12), (int16_t)(r / 10 + 1), PET_PINK);
            break;
        case MOUTH_CHEW: mtb_Panel_Fill_Round_Rect((int16_t)(cx - r / 5), (int16_t)my, (int16_t)(cx + r / 5), (int16_t)(my + 2), 1, MTB_KIT_RGB(90, 20, 30)); break;
        default: mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(my + 1), 2, MTB_KIT_RGB(90, 20, 30)); break;
    }
}

// The egg: cream with spots of the pet's colour, rocking, with cracks for each tap.
static void egg(int cx, int baseY, uint32_t colour, uint8_t taps, int rock){
    const uint16_t shell = MTB_KIT_RGB(250, 240, 215), spot = rgb(colour);
    const int cy = baseY - 17;
    for (int y = -17; y <= 16; y++){
        const float u = (y + 0.5f) / 17.0f;                                  // -1 top .. 1 bottom
        const float half = 12.5f * sqrtf(1.0f - u * u > 0 ? 1.0f - u * u : 0) * (0.86f + 0.16f * u + 0.12f);
        const int shift = rock * (16 - y) / 16;
        mtb_Panel_Draw_HLine((int16_t)(cy + y), (int16_t)(cx + shift - lroundf(half)), (int16_t)(cx + shift + lroundf(half)), shell);
    }
    mtb_Panel_Fill_Circle((int16_t)(cx - 5 + rock / 2), (int16_t)(cy - 3), 3, spot);
    mtb_Panel_Fill_Circle((int16_t)(cx + 6 + rock / 2), (int16_t)(cy + 6), 3, spot);
    mtb_Panel_Fill_Circle((int16_t)(cx - 2 + rock / 2), (int16_t)(cy + 11), 2, spot);
    const uint16_t crack = MTB_KIT_RGB(110, 90, 70);
    static const int8_t Z[8][2] = {{-9, -4}, {-5, -7}, {-2, -3}, {2, -7}, {5, -3}, {8, -6}, {10, -2}, {12, -5}};
    const int n = taps >= 4 ? 8 : taps * 2;
    for (int i = 0; i + 1 < n; i++)
        mtb_Panel_Draw_Line((int16_t)(cx + Z[i][0] + rock / 2), (int16_t)(cy + Z[i][1]), (int16_t)(cx + Z[i + 1][0] + rock / 2), (int16_t)(cy + Z[i + 1][1]), crack);
}

static int body_Radius(uint8_t stage){ return stage == PET_BABY ? 12 : stage == PET_CHILD ? 16 : 20; }

// Little icons for the needs and the menu (12 x 12 around their centre).
static void icon(int what, int cx, int cy, uint16_t tint){
    switch (what){
        case 0:     // an apple
            mtb_Panel_Fill_Circle((int16_t)(cx - 2), (int16_t)(cy + 1), 4, MTB_KIT_RGB(235, 50, 50));
            mtb_Panel_Fill_Circle((int16_t)(cx + 2), (int16_t)(cy + 1), 4, MTB_KIT_RGB(235, 50, 50));
            mtb_Panel_Draw_Line((int16_t)cx, (int16_t)(cy - 3), (int16_t)(cx + 1), (int16_t)(cy - 6), MTB_KIT_RGB(120, 80, 40));
            mtb_Panel_Fill_Triangle((int16_t)(cx + 1), (int16_t)(cy - 4), (int16_t)(cx + 5), (int16_t)(cy - 6), (int16_t)(cx + 2), (int16_t)(cy - 2), KIT_GREEN);
            break;
        case 1:     // a ball
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, 5, MTB_KIT_RGB(60, 140, 255));
            mtb_Panel_Draw_HLine((int16_t)cy, (int16_t)(cx - 5), (int16_t)(cx + 5), KIT_GOLD);
            mtb_Panel_Draw_VLine((int16_t)cx, (int16_t)(cy - 5), (int16_t)(cy + 5), KIT_GOLD);
            break;
        case 2:     // a drop
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(cy + 2), 4, KIT_CYAN);
            mtb_Panel_Fill_Triangle((int16_t)(cx - 4), (int16_t)(cy + 1), (int16_t)(cx + 4), (int16_t)(cy + 1), (int16_t)cx, (int16_t)(cy - 6), KIT_CYAN);
            break;
        case 3:     // a moon
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, 5, MTB_KIT_RGB(255, 225, 120));
            mtb_Panel_Fill_Circle((int16_t)(cx + 3), (int16_t)(cy - 2), 4, tint);
            break;
        case 4:     // "i"
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, 5, MTB_KIT_RGB(200, 200, 200));
            mtb_Panel_Fill_Rect((int16_t)cx, (int16_t)(cy - 1), (int16_t)cx, (int16_t)(cy + 3), BLACK);
            px(cx, cy - 3, BLACK);
            break;
        case 5:     // a cupcake (a treat)
            mtb_Panel_Fill_Triangle((int16_t)(cx - 5), (int16_t)cy, (int16_t)(cx + 5), (int16_t)cy, (int16_t)(cx + 3), (int16_t)(cy + 6), MTB_KIT_RGB(240, 170, 60));
            mtb_Panel_Fill_Triangle((int16_t)(cx - 5), (int16_t)cy, (int16_t)(cx - 3), (int16_t)(cy + 6), (int16_t)(cx + 3), (int16_t)(cy + 6), MTB_KIT_RGB(240, 170, 60));
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(cy - 1), 4, PET_PINK);
            mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)(cy - 5), 1, KIT_RED);
            break;
        default:    // a bowl
            mtb_Panel_Fill_Circle((int16_t)(cx - 2), (int16_t)(cy - 1), 2, MTB_KIT_RGB(240, 200, 120));
            mtb_Panel_Fill_Circle((int16_t)(cx + 2), (int16_t)(cy - 2), 2, MTB_KIT_RGB(120, 200, 90));
            mtb_Panel_Fill_Round_Rect((int16_t)(cx - 6), (int16_t)cy, (int16_t)(cx + 6), (int16_t)(cy + 4), 2, MTB_KIT_RGB(80, 160, 230));
            break;
    }
}

static void bubble(int x, int y, const char* text, int tailX){
    char t[32];
    snprintf(t, sizeof(t), "%s", text);
    mtb_Kit_Upper(t);
    const int w = mtb_Kit_Text_Width(Terminal6x8, t) + 8;
    if (tailX > x + w - 9) tailX = x + w - 9;
    mtb_Panel_Fill_Round_Rect((int16_t)x, (int16_t)y, (int16_t)(x + w), (int16_t)(y + 13), 5, WHITE_);
    mtb_Panel_Fill_Triangle((int16_t)(tailX - 3), (int16_t)(y + 12), (int16_t)(tailX + 4), (int16_t)(y + 12), (int16_t)(tailX + 5), (int16_t)(y + 18), WHITE_);
    mtb_Kit_Text((int16_t)(x + 4), (int16_t)(y + 3), Terminal6x8, BLACK, t, WHITE_);
}

static void needs_Panel(const Pet_t& p, uint16_t bg){
    for (int i = 0; i < PET_NEEDS; i++){
        const int y = TOP + 18 + i * 17;
        icon(i, 208, y + 3, bg);
        const uint8_t n = p.need[i];
        const uint16_t c = n >= 60 ? KIT_GREEN : n >= 30 ? KIT_GOLD : KIT_ORANGE;
        mtb_Kit_Bar(217, (int16_t)(y + 1), 34, 5, n / 100.0f, c, MTB_KIT_RGB(45, 45, 60));
    }
}

static void menu_Bar(const Pet_View_t& v, bool feed){
    mtb_Panel_Fill_Rect(0, MENU_Y, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK);
    static const char* const MAIN[PET_MENU_COUNT] = {"FEED", "PLAY", "WASH", "SLEEP", "INFO"};
    const int n = feed ? 3 : PET_MENU_COUNT;
    const int w = feed ? 70 : 50, x0 = (PANEL_RES_X - n * w) / 2;
    for (int i = 0; i < n; i++){
        const int x = x0 + i * w;
        const bool sel = feed ? v.feed == i : v.menu == i;
        const uint16_t c = sel ? KIT_GOLD : KIT_DIM;
        if (sel) mtb_Panel_Fill_Round_Rect((int16_t)(x + 2), MENU_Y + 1, (int16_t)(x + w - 3), PANEL_RES_Y - 1, 4, MTB_KIT_RGB(60, 45, 0));
        mtb_Panel_Draw_Round_Rect((int16_t)(x + 2), MENU_Y + 1, (int16_t)(x + w - 3), PANEL_RES_Y - 1, 4, c);
        const uint16_t bg = sel ? MTB_KIT_RGB(60, 45, 0) : BLACK;
        char label[16];
        int ic;
        if (feed){
            ic = i == 0 ? 6 : i == 1 ? 5 : -1;
            if (i == 0) snprintf(label, sizeof(label), "DINNER");
            else if (i == 1) snprintf(label, sizeof(label), "TREAT x%u", v.pet->treats);
            else snprintf(label, sizeof(label), "BACK");
        } else {
            ic = i == PET_MENU_FEED ? 0 : i == PET_MENU_PLAY ? 1 : i == PET_MENU_WASH ? 2 : i == PET_MENU_SLEEP ? 3 : 4;
            snprintf(label, sizeof(label), "%s", MAIN[i]);
        }
        if (ic >= 0){
            icon(ic, x + 11, MENU_Y + 12, bg);
            mtb_Kit_Text((int16_t)(x + 19), MENU_Y + 9, feed ? Terminal6x8 : Terminal4x6, sel ? KIT_TEXT : KIT_LABEL, label, bg);
        } else mtb_Kit_Text_Centre((int16_t)(x + w / 2), MENU_Y + 9, Terminal6x8, sel ? KIT_TEXT : KIT_LABEL, label, bg);
    }
}

static void header(const Pet_View_t& v, uint16_t bg){
    char name[PET_NAME_LEN + 2], ascii[PET_NAME_LEN + 2];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), v.pet->name);
    snprintf(name, sizeof(name), "%s", ascii);
    mtb_Kit_Upper(name);
    mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, TOP + 10, bg);
    kk_Header(*v.k, TOP, name, rgb(pet_Colour(v.pet->colour)));
}

// Floating "z"s over a sleeper.
static void zzz(int x, int y, uint32_t ms){
    for (int i = 0; i < 3; i++){
        const uint32_t t = (ms / 30 + i * 40) % 120;
        const int zx = x + (int)t / 8 + i * 2, zy = y - (int)t / 5;
        const uint16_t c = mtb_Kit_Dim(MTB_KIT_RGB(170, 200, 255), (uint8_t)(255 - t * 2));
        mtb_Kit_Text((int16_t)zx, (int16_t)zy, i == 1 ? Terminal6x8 : Terminal4x6, c, "Z", PET_NIGHT);
    }
}

static int bubbleY = MTB_KIT_TOP + 14;
static void scene(const Pet_View_t& v){
    bubbleY = v.banner ? TOP + 28 : TOP + 14;
    const Pet_t& p = *v.pet;
    const bool asleep = v.act == PET_ACT_SLEEP || v.screen == PET_SCR_STOP;
    const uint16_t bg = asleep ? PET_NIGHT : PET_ROOM;
    mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, bg);
    // The room: a window (sun or moon), a rug.
    mtb_Panel_Fill_Round_Rect(12, TOP + 30, 44, TOP + 56, 3, asleep ? MTB_KIT_RGB(20, 25, 70) : MTB_KIT_RGB(90, 170, 230));
    if (asleep){ mtb_Panel_Fill_Circle(36, TOP + 38, 4, MTB_KIT_RGB(255, 230, 140)); mtb_Panel_Fill_Circle(38, TOP + 36, 4, MTB_KIT_RGB(20, 25, 70)); px(18, TOP + 35, WHITE_); px(26, TOP + 48, WHITE_); }
    else { mtb_Panel_Fill_Circle(20, TOP + 37, 4, KIT_GOLD); mtb_Panel_Fill_Round_Rect(27, TOP + 44, 41, TOP + 49, 2, WHITE_); }
    mtb_Panel_Draw_Round_Rect(12, TOP + 30, 44, TOP + 56, 3, MTB_KIT_RGB(120, 90, 60));
    mtb_Panel_Draw_VLine(28, TOP + 30, TOP + 56, MTB_KIT_RGB(120, 90, 60));
    mtb_Panel_Fill_Rect(0, FLOOR_Y + 1, PANEL_RES_X - 1, MENU_Y - 1, asleep ? MTB_KIT_RGB(20, 20, 50) : MTB_KIT_RGB(70, 50, 40));
    mtb_Panel_Fill_Round_Rect(78, FLOOR_Y - 1, 162, FLOOR_Y + 3, 2, asleep ? MTB_KIT_RGB(50, 30, 70) : MTB_KIT_RGB(170, 60, 80));
    header(v, bg);
    if (p.stage != PET_EGG) needs_Panel(p, bg);

    const int cx = 120;
    if (p.stage == PET_EGG){
        int rock = 0;
        if (v.act == PET_ACT_TAP && v.actMs < 500) rock = (int)lroundf(4.0f * sinf(v.actMs / 40.0f));
        else if ((v.ms / 2500) % 2 == 0 && v.ms % 2500 < 400) rock = (int)lroundf(2.0f * sinf(v.ms / 50.0f));
        egg(cx, FLOOR_Y, pet_Colour(p.colour), p.hatchTaps, rock);
        bubble(56, bubbleY, p.hatchTaps ? "It's moving!" : "Tap me!", 112);
        return;
    }
    const int r = body_Radius(p.stage);
    const uint8_t mood = pet_Mood(p);
    // Motion: a gentle bob; a jump for joy; a wobble when washing.
    int bob = (int)lroundf(1.2f * sinf(v.ms / 260.0f)), dx = 0, squash = 0;
    int eyes = EYES_OPEN, mouth = mood == PET_HAPPY ? MOUTH_SMILE : mood == PET_OK ? MOUTH_SMILE : MOUTH_SAD;
    if (mood == PET_SLEEPY) mouth = MOUTH_FLAT;
    if ((v.ms % 3400) < 140) eyes = EYES_BLINK;
    if (asleep){ eyes = EYES_SLEEP; mouth = MOUTH_O; bob = (int)lroundf(1.0f * sinf(v.ms / 600.0f)); }
    switch (v.act){
        case PET_ACT_EAT: case PET_ACT_TREAT:
            mouth = (v.actMs / 180) % 2 ? MOUTH_CHEW : MOUTH_OPEN;
            if (v.actMs > 1300){ mouth = MOUTH_SMILE; eyes = EYES_HAPPY; }
            break;
        case PET_ACT_JOY: case PET_ACT_HATCH: {
            const uint32_t t = v.actMs % 520;
            bob = -(int)lroundf(10.0f * sinf(t / 520.0f * 3.14159f));
            if (t > 470) squash = 2;
            eyes = EYES_HAPPY; mouth = MOUTH_OPEN;
            break;
        }
        case PET_ACT_WASH:
            dx = (int)lroundf(2.0f * sinf(v.actMs / 70.0f));
            eyes = v.actMs < 2000 ? EYES_BLINK : EYES_HAPPY; mouth = MOUTH_SMILE;
            break;
        default: break;
    }
    const int cy = FLOOR_Y - r - 2 + bob;
    critter(cx + dx, cy, r, pet_Colour(p.colour), p.stage, eyes, mouth, asleep ? 0 : v.look, p.need[PET_CLEAN] < 35 && v.act != PET_ACT_WASH, squash);

    // What goes with the act.
    if (v.act == PET_ACT_EAT || v.act == PET_ACT_TREAT){
        if (v.actMs < 1300){
            const int left = 3 - (int)(v.actMs / 430);
            if (v.act == PET_ACT_TREAT) icon(5, cx + r + 8, FLOOR_Y - 6, bg);
            else icon(6, cx + r + 9, FLOOR_Y - 4, bg);
            for (int i = 0; i < left && v.act == PET_ACT_EAT; i++) px(cx + r + 5 + i * 3, FLOOR_Y - 8, MTB_KIT_RGB(240, 200, 120));
        } else bubble(56, bubbleY, v.act == PET_ACT_TREAT ? "Yummy! A treat!" : "Yum!", cx - 8);
        if (v.act == PET_ACT_TREAT && v.actMs > 1300) for (int i = 0; i < 3; i++){
            const int hy = cy - r - 6 - (int)((v.actMs - 1300) / 40 + i * 7) % 24;
            heart(cx - 14 + i * 14, hy, 2, PET_PINK);
        }
    } else if (v.act == PET_ACT_WASH){
        for (int i = 0; i < 12; i++){
            const uint32_t t = (v.actMs / 20 + i * 37) % 60;
            const int bx = cx - r - 6 + (i * 29) % (2 * r + 12), by = FLOOR_Y - (int)t - (i % 3) * 4;
            if (by > TOP + 12) mtb_Panel_Draw_Circle((int16_t)bx, (int16_t)by, (int16_t)(1 + i % 3), MTB_KIT_RGB(200, 235, 255));
        }
        if (v.actMs > 2000){ kk_Star(cx - r - 4, cy - r, 3, WHITE_); kk_Star(cx + r + 5, cy - 4, 2, WHITE_); bubble(56, bubbleY, "Squeaky clean!", cx - 8); }
    } else if (asleep){
        zzz(cx + r - 2, cy - r - 2, v.ms);
    } else if (v.act == PET_ACT_JOY || v.act == PET_ACT_HATCH){
        for (int i = 0; i < 3; i++) heart(cx - 22 + i * 22, cy - r - 8 - (int)(v.actMs / 60 + i * 5) % 14, 2, PET_PINK);
    }
    // What it says.
    if (v.act == PET_ACT_NONE || v.act == PET_ACT_JOY || v.act == PET_ACT_HATCH){
        const char* says = v.line ? v.line : (mood == PET_HAPPY && (v.ms / 4000) % 3 != 0) ? nullptr : pet_Says(mood);
        if (says) bubble(56, bubbleY, says, cx - 8);
        if (mood == PET_HAPPY && v.act == PET_ACT_NONE && (v.ms / 4000) % 3 == 1) heart(cx + r + 4, cy - r - 2 - (int)(v.ms % 4000) / 400, 2, PET_PINK);
    }
    if (v.banner){
        const int w = mtb_Kit_Text_Width(Terminal6x8, v.banner) + 10;
        mtb_Panel_Fill_Round_Rect((int16_t)(120 - w / 2), TOP + 13, (int16_t)(120 + w / 2), TOP + 25, 4, MTB_KIT_RGB(80, 60, 0));
        mtb_Kit_Text_Centre(120, TOP + 16, Terminal6x8, KIT_GOLD, v.banner, MTB_KIT_RGB(80, 60, 0));
    }
}

static void home(const Pet_View_t& v, bool feed){
    scene(v);
    if (v.pet->stage == PET_EGG){
        mtb_Panel_Fill_Rect(0, MENU_Y, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK);
        mtb_Kit_Text_Centre(128, MENU_Y + 8, Terminal6x8, KIT_GOLD, "PRESS TO TAP THE EGG");
        return;
    }
    if (v.act == PET_ACT_SLEEP){
        mtb_Panel_Fill_Rect(0, MENU_Y, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK);
        mtb_Kit_Text_Centre(128, MENU_Y + 8, Terminal6x8, MTB_KIT_RGB(140, 160, 220), "SHHH... PRESS TO WAKE UP");
        return;
    }
    menu_Bar(v, feed);
}

static void game(const Pet_View_t& v){
    const uint16_t sky = MTB_KIT_RGB(10, 14, 45);
    mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, sky);
    for (int i = 0; i < 18; i++) px((i * 53 + 11) % 256, TOP + 14 + (i * 37) % 80, MTB_KIT_RGB(70, 70, 120));
    header(v, sky);
    // Time left and the catch.
    char t[16];
    snprintf(t, sizeof(t), "CAUGHT %u", v.caught);
    mtb_Kit_Text(4, TOP + 13, Terminal6x8, KIT_GOLD, t, sky);
    mtb_Kit_Bar(72, TOP + 15, 180, 3, v.gameLeftMs / 20000.0f, KIT_CYAN, MTB_KIT_RGB(30, 30, 70));
    for (int i = 0; i < PET_DROPS; i++){
        if (!v.drops[i].live) continue;
        kk_Star(v.drops[i].x, v.drops[i].y, 4, KIT_GOLD);
    }
    mtb_Panel_Fill_Rect(0, PANEL_RES_Y - 4, PANEL_RES_X - 1, PANEL_RES_Y - 1, MTB_KIT_RGB(40, 90, 50));
    const int r = 10;
    critter(v.gameX, PANEL_RES_Y - 6 - r, r, pet_Colour(v.pet->colour), v.pet->stage, EYES_OPEN, MOUTH_OPEN, 0, false, 0);
    if (v.gameLeftMs > 18500) mtb_Kit_Text_Centre(128, TOP + 34, Terminal8x12, KIT_TEXT, "CATCH THE STARS!", sky);
}

static void info(const Pet_View_t& v){
    const Pet_t& p = *v.pet;
    mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK);
    header(v, BLACK);
    static const char* const N[PET_NEEDS] = {"FOOD", "FUN", "CLEAN", "REST"};
    for (int i = 0; i < PET_NEEDS; i++){
        const int y = TOP + 16 + i * 15;
        icon(i, 10, y + 4, BLACK);
        mtb_Kit_Text(20, y, Terminal6x8, KIT_LABEL, N[i]);
        const uint8_t n = p.need[i];
        mtb_Kit_Bar(58, (int16_t)(y + 1), 70, 6, n / 100.0f, n >= 60 ? KIT_GREEN : n >= 30 ? KIT_GOLD : KIT_ORANGE, MTB_KIT_RGB(45, 45, 60));
    }
    char t[48];
    snprintf(t, sizeof(t), "%s", pet_Stage_Name(p.stage));
    mtb_Kit_Upper(t);
    mtb_Kit_Text(mtb_Kit_Text(146, TOP + 16, Terminal6x8, KIT_LABEL, "STAGE "), TOP + 16, Terminal6x8, KIT_TEXT, t);
    const uint32_t now = (uint32_t)time(nullptr);
    if (p.born && now > p.born){
        const uint32_t days = (now - p.born) / 86400u;
        snprintf(t, sizeof(t), "%lu DAY%s OLD", (unsigned long)days, days == 1 ? "" : "S");
        mtb_Kit_Text(146, TOP + 28, Terminal6x8, KIT_LABEL, t);
    }
    if (p.stage == PET_BABY || p.stage == PET_CHILD){
        const uint16_t need = p.stage == PET_BABY ? 40 : 150;
        mtb_Kit_Text(146, TOP + 42, Terminal4x6, KIT_LABEL, "GROWING");
        mtb_Kit_Bar(146, TOP + 50, 100, 5, p.care >= need ? 1.0f : p.care / (float)need, rgb(pet_Colour(p.colour)), MTB_KIT_RGB(45, 45, 60));
    } else if (p.stage == PET_GROWN) mtb_Kit_Text(146, TOP + 44, Terminal6x8, KIT_GOLD, "ALL GROWN UP!");
    icon(5, 152, TOP + 66, BLACK);
    snprintf(t, sizeof(t), "%u TREATS", p.treats);
    mtb_Kit_Text(160, TOP + 63, Terminal6x8, KIT_TEXT, t);
    mtb_Kit_Text(146, TOP + 77, Terminal4x6, KIT_LABEL, "EARN STARS IN THE KIDS APPS");
    mtb_Kit_Text(146, TOP + 84, Terminal4x6, KIT_LABEL, "FOR MORE TREATS");
    mtb_Kit_Text_Centre(128, PANEL_RES_Y - 8, Terminal4x6, KIT_LABEL, "PRESS TO GO BACK");
}

void pet_Draw(const Pet_View_t& v){
    switch (v.screen){
        case PET_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case PET_SCR_FEED: home(v, true); break;
        case PET_SCR_GAME: game(v); break;
        case PET_SCR_INFO: info(v); break;
        case PET_SCR_STOP:
            if (v.stop == KK_BEDTIME && v.pet->stage != PET_EGG){
                scene(v);
                mtb_Panel_Fill_Rect(0, MENU_Y, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK);
                mtb_Kit_Text_Centre(128, MENU_Y + 8, Terminal6x8, MTB_KIT_RGB(140, 160, 220), "BEDTIME! SLEEP WELL, SEE YOU TOMORROW");
            } else kk_Stop_Screen(*v.k, TOP, v.stop);
            break;
        default: home(v, false); break;
    }
}
