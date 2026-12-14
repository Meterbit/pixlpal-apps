// Voice Rocket's screens, 256 x 118 under the status bar.
#include "vrk_App.h"
#include "mtb_kit_ui.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define TOP MTB_KIT_TOP
#define HINT_Y 121
#define GROUND_Y 118

static const uint16_t HULL = MTB_KIT_RGB(225, 225, 235);
static const uint16_t TRIM = MTB_KIT_RGB(235, 50, 60);
static const uint16_t GLASS = MTB_KIT_RGB(80, 200, 255);
static const uint16_t CLOUD = MTB_KIT_RGB(165, 175, 200);

static void clear(void){ mtb_Panel_Fill_Rect(0, TOP, PANEL_RES_X - 1, PANEL_RES_Y - 1, BLACK); }
static void hint(const char* text){ mtb_Kit_Text_Centre(128, HINT_Y, Terminal4x6, KIT_LABEL, text); }
static uint32_t hash(uint32_t x){ x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }

// The rocket -------------------------------------------------------------------------------------------------------------
/** @brief The rocket standing up, centred on (cx, cy), its flame @p flame pixels long (0 none). */
static void rocket_Up(int16_t cx, int16_t cy, int flame, uint32_t ms){
    if (flame > 0){
        const int f = flame + (int)((ms / 60) % 3);
        mtb_Panel_Fill_Triangle((int16_t)(cx - 5), (int16_t)(cy + 11), (int16_t)(cx + 5), (int16_t)(cy + 11), cx, (int16_t)(cy + 11 + f), KIT_ORANGE);
        mtb_Panel_Fill_Triangle((int16_t)(cx - 3), (int16_t)(cy + 11), (int16_t)(cx + 3), (int16_t)(cy + 11), cx, (int16_t)(cy + 11 + f * 6 / 10), MTB_KIT_RGB(255, 230, 80));
    }
    mtb_Panel_Fill_Triangle((int16_t)(cx - 6), (int16_t)(cy + 1), (int16_t)(cx - 6), (int16_t)(cy + 11), (int16_t)(cx - 11), (int16_t)(cy + 12), TRIM);
    mtb_Panel_Fill_Triangle((int16_t)(cx + 6), (int16_t)(cy + 1), (int16_t)(cx + 6), (int16_t)(cy + 11), (int16_t)(cx + 11), (int16_t)(cy + 12), TRIM);
    mtb_Panel_Fill_Round_Rect((int16_t)(cx - 6), (int16_t)(cy - 10), (int16_t)(cx + 6), (int16_t)(cy + 11), 3, HULL);
    mtb_Panel_Fill_Triangle((int16_t)(cx - 6), (int16_t)(cy - 9), (int16_t)(cx + 6), (int16_t)(cy - 9), cx, (int16_t)(cy - 21), TRIM);
    mtb_Panel_Fill_Circle(cx, (int16_t)(cy - 2), 3, GLASS);
    mtb_Panel_Fill_Rect((int16_t)(cx - 6), (int16_t)(cy + 6), (int16_t)(cx + 6), (int16_t)(cy + 7), TRIM);
}

/** @brief The rocket flying to the right, centred on (cx, cy). */
static void rocket_Right(int16_t cx, int16_t cy, int flame, uint32_t ms){
    if (flame > 0){
        const int f = flame + (int)((ms / 60) % 3);
        mtb_Panel_Fill_Triangle((int16_t)(cx - 11), (int16_t)(cy - 4), (int16_t)(cx - 11), (int16_t)(cy + 4), (int16_t)(cx - 11 - f), cy, KIT_ORANGE);
        mtb_Panel_Fill_Triangle((int16_t)(cx - 11), (int16_t)(cy - 2), (int16_t)(cx - 11), (int16_t)(cy + 2), (int16_t)(cx - 11 - f * 6 / 10), cy, MTB_KIT_RGB(255, 230, 80));
    }
    mtb_Panel_Fill_Triangle((int16_t)(cx - 1), (int16_t)(cy - 5), (int16_t)(cx - 11), (int16_t)(cy - 5), (int16_t)(cx - 12), (int16_t)(cy - 10), TRIM);
    mtb_Panel_Fill_Triangle((int16_t)(cx - 1), (int16_t)(cy + 5), (int16_t)(cx - 11), (int16_t)(cy + 5), (int16_t)(cx - 12), (int16_t)(cy + 10), TRIM);
    mtb_Panel_Fill_Round_Rect((int16_t)(cx - 11), (int16_t)(cy - 5), (int16_t)(cx + 9), (int16_t)(cy + 5), 3, HULL);
    mtb_Panel_Fill_Triangle((int16_t)(cx + 8), (int16_t)(cy - 5), (int16_t)(cx + 8), (int16_t)(cy + 5), (int16_t)(cx + 19), cy, TRIM);
    mtb_Panel_Fill_Circle((int16_t)(cx + 2), cy, 3, GLASS);
    mtb_Panel_Fill_Rect((int16_t)(cx - 7), (int16_t)(cy - 5), (int16_t)(cx - 6), (int16_t)(cy + 5), TRIM);
}

static void cloud(int16_t x, int16_t y, int16_t r, uint16_t c){
    mtb_Panel_Fill_Circle(x, y, r, c);
    mtb_Panel_Fill_Circle((int16_t)(x - r), (int16_t)(y + r / 3), (int16_t)(r * 2 / 3), c);
    mtb_Panel_Fill_Circle((int16_t)(x + r), (int16_t)(y + r / 3), (int16_t)(r * 2 / 3), c);
    mtb_Panel_Fill_Rect((int16_t)(x - r), (int16_t)(y + 1), (int16_t)(x + r), (int16_t)(y + r * 2 / 3 + r / 3), c);
}

/** @brief The voice meter down the left: how loud now, with a mark for "loud enough" (@p mark, 0-1; <0 none). */
static void voice_Meter(float lift, float mark){
    const int16_t x0 = 2, x1 = 7, y0 = TOP + 14, y1 = GROUND_Y - 4;
    mtb_Panel_Draw_Rect((int16_t)(x0 - 1), (int16_t)(y0 - 1), (int16_t)(x1 + 1), (int16_t)(y1 + 1), KIT_LINE);
    const int16_t h = (int16_t)((y1 - y0) * lift);
    for (int16_t y = (int16_t)(y1 - h); y <= y1; y++){
        const float f = (float)(y1 - y) / (y1 - y0);
        const uint16_t c = f < 0.5f ? mtb_Kit_Blend(KIT_GREEN, KIT_GOLD, f * 2) : mtb_Kit_Blend(KIT_GOLD, KIT_RED, (f - 0.5f) * 2);
        mtb_Panel_Draw_HLine(y, x0, x1, c);
    }
    if (mark >= 0){
        const int16_t my = (int16_t)(y1 - (y1 - y0) * mark);
        mtb_Panel_Draw_HLine(my, (int16_t)(x0 - 1), (int16_t)(x1 + 2), KIT_TEXT);
    }
}

static void stars_Field(uint32_t seed, float shift, int16_t top, int16_t bottom, int count, uint8_t level, uint32_t ms){
    const int h = bottom - top;
    for (int i = 0; i < count; i++){
        const uint32_t r = hash(seed + i * 977u);
        const int16_t x = (int16_t)(r % 256);
        const int y = (int)((r >> 8) % h + shift) % h;
        const uint8_t tw = (uint8_t)(level * (0.6f + 0.4f * sinf(ms * 0.003f + i)));
        const uint16_t c = mtb_Kit_Dim(MTB_KIT_RGB(255, 255, 255), tw);
        mtb_Panel_Draw_PixelRGB565(x, (int16_t)(top + y), c);
        if (r & 0x10000) mtb_Panel_Draw_PixelRGB565((int16_t)(x + 1), (int16_t)(top + y), c);
    }
}

static void ground(int16_t y, uint32_t ms){
    mtb_Panel_Fill_Rect(0, y, 255, (int16_t)(y + 9), MTB_KIT_RGB(20, 90, 40));
    mtb_Panel_Draw_HLine(y, 0, 255, KIT_GREEN);
    (void)ms;
}

// The menu ---------------------------------------------------------------------------------------------------------------
static void menu(const Vrk_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "VOICE ROCKET", KIT_GOLD);
    static const char* const NAMES[3] = {"LAUNCH", "FLY", "QUIET"};
    const uint16_t colors[3] = {KIT_ORANGE, KIT_CYAN, MTB_KIT_RGB(170, 120, 255)};
    for (int i = 0; i < 3; i++){
        const int16_t x = (int16_t)(6 + i * 84), y = TOP + 14, w = 76, h = 80;
        const bool sel = v.menu == i;
        const uint16_t c = colors[i];
        if (sel) mtb_Panel_Fill_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, mtb_Kit_Dim(c, 60));
        mtb_Panel_Draw_Round_Rect(x, y, (int16_t)(x + w), (int16_t)(y + h), 8, sel ? c : mtb_Kit_Dim(c, 110));
        const int16_t cx = (int16_t)(x + w / 2);
        if (i == 0){
            kk_Star((int16_t)(x + 14), (int16_t)(y + 12), 3, KIT_GOLD);
            kk_Star((int16_t)(x + 60), (int16_t)(y + 20), 2, KIT_GOLD);
            rocket_Up(cx, (int16_t)(y + 30), 10, v.ms);
        } else if (i == 1){
            cloud((int16_t)(x + 56), (int16_t)(y + 14), 6, CLOUD);
            cloud((int16_t)(x + 22), (int16_t)(y + 46), 5, CLOUD);
            kk_Star((int16_t)(x + 62), (int16_t)(y + 36), 4, KIT_GOLD);
            rocket_Right((int16_t)(cx - 6), (int16_t)(y + 30), 8, v.ms);
        } else {
            mtb_Panel_Fill_Circle((int16_t)(x + 58), (int16_t)(y + 14), 7, MTB_KIT_RGB(255, 230, 140));
            mtb_Panel_Fill_Circle((int16_t)(x + 62), (int16_t)(y + 11), 6, sel ? mtb_Kit_Dim(c, 60) : BLACK);
            mtb_Panel_Fill_Rect((int16_t)(x + 10), (int16_t)(y + 50), (int16_t)(x + w - 10), (int16_t)(y + 52), KIT_GREEN);
            rocket_Up((int16_t)(cx - 8), (int16_t)(y + 37), 0, v.ms);
        }
        mtb_Kit_Text_Centre(cx, (int16_t)(y + 62), Terminal8x12, sel ? KIT_TEXT : KIT_LABEL, NAMES[i], sel ? mtb_Kit_Dim(c, 60) : BLACK);
    }
    hint("SING, HUM OR SHOUT TO FLY. ONLY HOW LOUD IS USED");
}

// Measuring the room ------------------------------------------------------------------------------------------------------
static void calibrate(const Vrk_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "VOICE ROCKET", KIT_GOLD);
    // A big ear: listening.
    const int16_t cx = 128, cy = TOP + 34;
    const int ring = (int)((v.ms / 300) % 3);
    for (int i = 0; i < 3; i++){
        const uint16_t c = i == ring ? KIT_CYAN : mtb_Kit_Dim(KIT_CYAN, 70);
        mtb_Panel_Draw_Circle(cx, cy, (int16_t)(8 + i * 6), c);
    }
    mtb_Panel_Fill_Circle(cx, cy, 5, KIT_CYAN);
    mtb_Panel_Fill_Rect((int16_t)(cx - 40), (int16_t)(cy - 22), (int16_t)(cx - 1), (int16_t)(cy + 22), BLACK);    // half rings: sound waves
    mtb_Kit_Text_Centre(128, TOP + 62, Terminal8x12, KIT_GOLD, "SHHH! LISTENING TO THE ROOM");
    mtb_Kit_Bar(48, TOP + 82, 160, 6, v.calibrate, KIT_CYAN);
    hint("STAY QUIET FOR A MOMENT");
}

// Launch -----------------------------------------------------------------------------------------------------------------
static uint16_t sky(float a){
    // Night blue near the ground, through purple, to black space.
    const float f = a / VRK_SPACE;
    if (f < 0.5f) return mtb_Kit_Blend(MTB_KIT_RGB(10, 36, 80), MTB_KIT_RGB(22, 12, 55), f * 2);
    return mtb_Kit_Blend(MTB_KIT_RGB(22, 12, 55), BLACK, (f - 0.5f) * 2 > 1 ? 1 : (f - 0.5f) * 2);
}

static void launch(const Vrk_View_t& v){
    const float a = v.altitude;
    mtb_Panel_Fill_Rect(0, TOP, 255, 127, sky(a));
    const float px = 0.45f;                                         // pixels for each unit of height
    const int16_t rocketY = v.flying ? 74 : 92;
    // Stars show as the sky darkens; they slide down as the rocket climbs.
    if (a > 350) stars_Field(11, a * 0.15f, TOP + 12, 127, 50, (uint8_t)(a > 800 ? 255 : (a - 350) * 255 / 450), v.ms);
    // Clouds between 150 and 600 units up.
    for (int i = 0; i < 12; i++){
        const uint32_t r = hash(500 + i);
        const float ca = 150.0f + i * 40.0f;
        const int16_t y = (int16_t)(rocketY - (ca - a) * px * 3.0f);
        const int16_t cr = (int16_t)(5 + r % 5);
        if (y - cr < TOP || y > 140) continue;             // never over the status bar
        cloud((int16_t)(20 + r % 216), y, cr, mtb_Kit_Dim(CLOUD, (uint8_t)(150 + r % 100)));
    }
    // The ground and the pad, until they fall away.
    const int16_t gy = (int16_t)(rocketY + 23 + a * px * 3.0f);
    if (gy < 128){
        mtb_Panel_Fill_Rect(0, gy, 255, 127, MTB_KIT_RGB(20, 90, 40));
        mtb_Panel_Draw_HLine(gy, 0, 255, KIT_GREEN);
        mtb_Panel_Fill_Rect(110, (int16_t)(gy - 3), 146, (int16_t)(gy - 1), KIT_LABEL);
        mtb_Panel_Fill_Rect(150, (int16_t)(gy - 34), 152, (int16_t)(gy - 1), KIT_DIM);         // the tower
        for (int i = 0; i < 4; i++) mtb_Panel_Draw_HLine((int16_t)(gy - 8 - i * 8), 146, 152, KIT_DIM);
    }
    if (a > 900){                                                   // a planet waits in space (its top hides under the header)
        const int16_t py = (int16_t)(TOP + 30 - (VRK_SPACE - a) * 0.5f);
        if (py - 16 >= TOP){
        mtb_Panel_Fill_Circle(206, py, 16, MTB_KIT_RGB(200, 110, 255));
        mtb_Panel_Draw_HLine(py, 182, 230, MTB_KIT_RGB(255, 200, 120));
        }
    }
    // The rocket shakes while it fills up.
    int16_t shake = 0;
    if (!v.flying && v.lift > 0.22f) shake = (int16_t)(((v.ms / 40) % 3) - 1);
    const int flame = v.flying ? 8 + (int)(v.lift * 16) : (v.lift > 0.22f ? 3 + (int)(v.fuel * 6) : 0);
    rocket_Up((int16_t)(128 + shake), rocketY, flame, v.ms);
    if (!v.flying && v.lift > 0.22f){                               // smoke puffs
        for (int i = 0; i < 4; i++){
            const int t = (int)((v.ms / 90 + i * 5) % 20);
            const int16_t sx = (int16_t)(128 + (i % 2 ? 1 : -1) * (8 + t * 2));
            mtb_Panel_Fill_Circle(sx, (int16_t)(rocketY + 20 - t / 3), (int16_t)(2 + t / 6), mtb_Kit_Dim(KIT_LABEL, (uint8_t)(200 - t * 8)));
        }
    }
    mtb_Panel_Fill_Rect(0, TOP, 255, TOP + 11, sky(a));             // the header's band, over clouds passing under it
    kk_Header(*v.k, TOP, v.flying ? vrk_Layer_Name(a) : "LAUNCH", v.flying ? KIT_CYAN : KIT_ORANGE);
    voice_Meter(v.lift, v.flying ? -1 : 0.22f);
    if (!v.flying){
        // The fuel gauge, and what to do.
        mtb_Kit_Text(14, TOP + 14, Terminal6x8, KIT_GOLD, "MAKE A BIG NOISE!");
        mtb_Kit_Text(14, TOP + 26, Terminal4x6, KIT_LABEL, "SING, SHOUT OR ROAR");
        mtb_Kit_Text(14, TOP + 34, Terminal4x6, KIT_LABEL, "TO FILL THE ROCKET UP");
        mtb_Kit_Text_Right(251, TOP + 14, Terminal6x8, KIT_ORANGE, "POWER");
        const int16_t bx = 232, by0 = TOP + 26, by1 = TOP + 96;
        mtb_Panel_Draw_Rect(bx, by0, (int16_t)(bx + 14), by1, KIT_LABEL);
        const int16_t fh = (int16_t)((by1 - by0 - 3) * v.fuel);
        if (fh > 0) mtb_Panel_Fill_Rect((int16_t)(bx + 2), (int16_t)(by1 - 1 - fh), (int16_t)(bx + 12), (int16_t)(by1 - 2), v.fuel > 0.8f ? KIT_GREEN : KIT_ORANGE);
    } else {
        // How high: a bar down the right, space at the top.
        const int16_t bx = 248, by0 = TOP + 14, by1 = 124;
        mtb_Panel_Fill_Rect(bx, by0, (int16_t)(bx + 3), by1, KIT_LINE);
        const int16_t my = (int16_t)(by1 - (by1 - by0) * a / VRK_SPACE);
        mtb_Panel_Fill_Rect(bx, my, (int16_t)(bx + 3), by1, KIT_CYAN);
        kk_Star((int16_t)(bx + 1), (int16_t)(by0 + 2), 3, KIT_GOLD);
        char t[24];
        snprintf(t, sizeof(t), "%.1f S", v.flightMs / 1000.0f);
        mtb_Kit_Text(14, TOP + 14, Terminal6x8, KIT_LABEL, t, sky(a));
    }
}

// Fly --------------------------------------------------------------------------------------------------------------------
static void column(int16_t x, int16_t y0, int16_t y1, bool topSide, uint16_t c){
    if (y1 < y0) return;
    mtb_Panel_Fill_Rect(x, y0, (int16_t)(x + VRK_GATE_W - 1), y1, c);
    // Puffy edge on the gap's side.
    const int16_t ey = topSide ? y1 : y0;
    for (int i = 0; i < 3; i++) mtb_Panel_Fill_Circle((int16_t)(x + 4 + i * 7), (int16_t)(ey + (topSide ? 1 : -1) * (i == 1 ? 2 : 0)), 6, c);
    mtb_Panel_Fill_Circle(x, (int16_t)(ey + (topSide ? -6 : 6)), 4, c);
    mtb_Panel_Fill_Circle((int16_t)(x + VRK_GATE_W - 1), (int16_t)(ey + (topSide ? -9 : 9)), 4, c);
}

static void fly(const Vrk_View_t& v){
    clear();
    char t[24];
    snprintf(t, sizeof(t), "FLY  %u / %u", v.passed, VRK_GATES);
    kk_Header(*v.k, TOP, t, KIT_CYAN);
    // Distant stars drift past slowly.
    for (int i = 0; i < 40; i++){
        const uint32_t r = hash(900 + i);
        const int16_t x = (int16_t)(((int)(r % 512) - (int)(v.travelled * 0.3f)) % 256 + 256) % 256;
        const int16_t y = (int16_t)(VRK_FLY_TOP + (r >> 9) % (VRK_FLY_BOTTOM - VRK_FLY_TOP));
        mtb_Panel_Draw_PixelRGB565(x, y, mtb_Kit_Dim(MTB_KIT_RGB(255, 255, 255), (uint8_t)(70 + (r >> 20) % 90)));
    }
    for (int i = 0; v.gates && i < v.gateCount; i++){
        const Vrk_Gate_t& g = v.gates[i];
        const int16_t x = (int16_t)lroundf(g.x);
        if (x > 256 || x + VRK_GATE_W < 0) continue;
        const uint16_t c = g.bumped ? mtb_Kit_Dim(CLOUD, 120) : CLOUD;
        column(x, VRK_FLY_TOP, (int16_t)(g.centre - g.gap / 2), true, c);
        column(x, (int16_t)(g.centre + g.gap / 2), VRK_FLY_BOTTOM, false, c);
        if (g.star && !g.caught) kk_Star((int16_t)(x + VRK_GATE_W / 2), g.centre, 6, KIT_GOLD);
    }
    ground(GROUND_Y, v.ms);
    const bool show = v.ms >= v.blinkUntil || (v.ms / 120) % 2 == 0;
    if (show) rocket_Right(VRK_ROCKET_X, (int16_t)lroundf(v.rocketY), 4 + (int)(v.lift * 12), v.ms);
    voice_Meter(v.lift, -1);
    // Stars caught, top left.
    kk_Star(18, TOP + 17, 5, KIT_GOLD);
    snprintf(t, sizeof(t), "%u", v.caught);
    mtb_Kit_Text(26, TOP + 13, Terminal6x8, KIT_GOLD, t, BLACK);
    mtb_Kit_Text_Centre(128, GROUND_Y + 2, Terminal4x6, MTB_KIT_RGB(200, 255, 200), "LOUDER TO GO UP, QUIETER TO COME DOWN", MTB_KIT_RGB(20, 90, 40));
}

// The Quiet Challenge -----------------------------------------------------------------------------------------------------
static void quiet(const Vrk_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "QUIET CHALLENGE", MTB_KIT_RGB(170, 120, 255));
    stars_Field(31, 0, TOP + 12, GROUND_Y - 4, 45, 200, v.ms);
    mtb_Panel_Fill_Circle(214, TOP + 30, 12, MTB_KIT_RGB(255, 230, 140));
    mtb_Panel_Fill_Circle(220, TOP + 25, 11, BLACK);
    ground(GROUND_Y, v.ms);
    mtb_Panel_Fill_Rect(112, GROUND_Y - 3, 144, GROUND_Y - 1, KIT_LABEL);
    const int16_t wob = v.noisy ? (int16_t)(((v.ms / 50) % 3) - 1) : 0;
    rocket_Up((int16_t)(128 + wob), (int16_t)(GROUND_Y - 16 - v.hover), v.hover > 2 ? 4 + (int)(v.lift * 10) : 0, v.ms);
    // A breathing circle: in for 4 seconds, out for 4.
    const float ph = fmodf(v.ms / 4000.0f, 2.0f);
    const float b = ph < 1 ? ph : 2 - ph;
    const int16_t r = (int16_t)(6 + 12 * (0.5f - 0.5f * cosf(b * 3.14159f)));
    mtb_Panel_Fill_Circle(48, TOP + 52, r, MTB_KIT_RGB(70, 60, 160));
    mtb_Panel_Draw_Circle(48, TOP + 52, 19, mtb_Kit_Dim(MTB_KIT_RGB(170, 120, 255), 140));
    mtb_Kit_Text_Centre(48, TOP + 78, Terminal6x8, MTB_KIT_RGB(170, 150, 255), ph < 1 ? "BREATHE IN" : "BREATHE OUT");
    // The seconds of quiet still to go.
    const int total = v.s ? v.s->quietSeconds : 20;
    int left = total - (int)(v.quietMs / 1000.0f);
    if (left < 0) left = 0;
    char t[8];
    snprintf(t, sizeof(t), "%d", left);
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, 3, t);
    mtb_Kit_Big_Text((int16_t)(214 - w / 2), TOP + 50, Terminal8x12, 3, v.noisy ? KIT_ORANGE : KIT_TEXT, t);
    mtb_Kit_Text_Centre(214, TOP + 88, Terminal4x6, KIT_LABEL, "SECONDS");
    mtb_Kit_Bar(40, TOP + 16, 176, 4, v.quietMs / (total * 1000.0f), MTB_KIT_RGB(170, 120, 255));
    mtb_Kit_Text_Centre(128, TOP + 24, Terminal6x8, v.noisy ? KIT_ORANGE : KIT_LABEL, v.noisy ? "SHHH... SETTLE DOWN" : "KEEP THE ROCKET LANDED");
    voice_Meter(v.lift, vrk_Quiet_Limit());
}

// The result -------------------------------------------------------------------------------------------------------------
static void result(const Vrk_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "VOICE ROCKET", KIT_GOLD);
    char t[48], s[24] = "";
    const char* big;
    if (v.mode == VRK_LAUNCH) big = "YOU REACHED SPACE!";
    else if (v.mode == VRK_FLY) big = v.caught ? "GREAT FLYING!" : "GOOD TRY!";
    else big = "SO CALM!";
    const int scale = strlen(big) > 14 ? 1 : 2;
    const int16_t w = mtb_Kit_Big_Text_Width(Terminal8x12, scale, big);
    mtb_Kit_Big_Text((int16_t)(128 - w / 2), (int16_t)(TOP + (scale == 1 ? 20 : 14)), Terminal8x12, scale, KIT_GOLD, big);
    if (v.mode == VRK_LAUNCH){
        rocket_Up(28, TOP + 60, 10, v.ms);
        mtb_Panel_Fill_Circle(226, TOP + 58, 14, MTB_KIT_RGB(200, 110, 255));
        mtb_Panel_Draw_HLine(TOP + 58, 205, 247, MTB_KIT_RGB(255, 200, 120));
        snprintf(t, sizeof(t), "IN %.1f SECONDS", v.flightMs / 1000.0f);
        mtb_Kit_Text_Centre(128, TOP + 46, Terminal8x12, KIT_TEXT, t);
        if (v.newBest) snprintf(t, sizeof(t), "YOUR QUICKEST YET!");
        else snprintf(t, sizeof(t), "QUICKEST %.1f S", v.best / 10.0f);
        mtb_Kit_Text_Centre(128, TOP + 64, Terminal6x8, v.newBest ? KIT_GREEN : KIT_LABEL, t);
    } else if (v.mode == VRK_FLY){
        snprintf(t, sizeof(t), "%u", v.caught);
        const int16_t w2 = mtb_Kit_Big_Text_Width(Terminal8x12, 3, t);
        kk_Star((int16_t)(128 - w2 / 2 - 16), TOP + 55, 10, KIT_GOLD);
        mtb_Kit_Big_Text((int16_t)(128 - w2 / 2 + 4), TOP + 38, Terminal8x12, 3, KIT_TEXT, t);
        snprintf(t, sizeof(t), "STARS CAUGHT OF %u", VRK_GATES);
        mtb_Kit_Text_Centre(128, TOP + 76, Terminal6x8, KIT_LABEL, t);
    } else {
        rocket_Up(128, TOP + 58, 0, v.ms);
        mtb_Panel_Fill_Rect(108, TOP + 71, 148, TOP + 73, KIT_LABEL);
        snprintf(t, sizeof(t), "%u SECONDS OF QUIET", v.s ? v.s->quietSeconds : 20);
        mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_TEXT, t);
    }
    if (v.stars) snprintf(s, sizeof(s), "+%u STAR%s", v.stars, v.stars == 1 ? "" : "S");
    if (v.mode == VRK_FLY && v.newBest) snprintf(t, sizeof(t), "NEW BEST!   %s", s);
    else snprintf(t, sizeof(t), "%s", s);
    mtb_Kit_Text_Centre(128, TOP + 94, Terminal6x8, v.newBest ? KIT_GREEN : KIT_GOLD, t);
    hint("PRESS TO PLAY AGAIN, HOLD FOR THE MENU");
    if (v.confettiMs) kk_Confetti(v.confettiMs, v.mode * 7919u + v.stars, TOP);
}

static void no_Mic(const Vrk_View_t& v){
    clear();
    kk_Header(*v.k, TOP, "VOICE ROCKET", KIT_GOLD);
    rocket_Up(128, TOP + 34, 0, v.ms);
    kk_Words("THE MICROPHONE ISN'T READY", 128, TOP + 60, 240, Terminal8x12, KIT_ORANGE, 2);
    mtb_Kit_Text_Centre(128, TOP + 80, Terminal6x8, KIT_LABEL, "ASK A GROWN-UP TO HELP");
    hint("PRESS TO TRY AGAIN, HOLD FOR THE MENU");
}

void vrk_Draw(const Vrk_View_t& v){
    switch (v.screen){
        case VRK_SCR_PICK: kk_Pick_Screen(*v.k, TOP, v.pick); break;
        case VRK_SCR_CALIBRATE: calibrate(v); break;
        case VRK_SCR_LAUNCH: launch(v); break;
        case VRK_SCR_FLY: fly(v); break;
        case VRK_SCR_QUIET: quiet(v); break;
        case VRK_SCR_RESULT: result(v); break;
        case VRK_SCR_NO_MIC: no_Mic(v); break;
        case VRK_SCR_STOP: kk_Stop_Screen(*v.k, TOP, v.stop); break;
        default: menu(v); break;
    }
}
