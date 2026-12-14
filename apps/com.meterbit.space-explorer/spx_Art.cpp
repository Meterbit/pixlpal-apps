// Space Explorer's pictures: the Sun, the planets, the Moon and the comet drawn as lit balls with their own bands,
// spots, caps and rings (original pixel art, made with shapes), the stars and the rocket.
#include "spx_App.h"
#include "mtb_kit_ui.h"
#include <math.h>

static uint16_t rgb(uint32_t c){ return MTB_KIT_RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF); }
static uint32_t mix(uint32_t a, uint32_t b, float t){
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    const int r = (int)(((a >> 16) & 0xFF) * (1 - t) + ((b >> 16) & 0xFF) * t);
    const int g = (int)(((a >> 8) & 0xFF) * (1 - t) + ((b >> 8) & 0xFF) * t);
    const int bl = (int)((a & 0xFF) * (1 - t) + (b & 0xFF) * t);
    return (uint32_t)(r << 16 | g << 8 | bl);
}
static uint16_t lit(uint32_t c, float f){
    int r = (int)(((c >> 16) & 0xFF) * f), g = (int)(((c >> 8) & 0xFF) * f), b = (int)((c & 0xFF) * f);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return MTB_KIT_RGB(r, g, b);
}

// The colour of a body's surface at height t (-1 top, +1 bottom).
static uint32_t surface(uint8_t body, float t){
    const float a = fabsf(t);
    switch (body){
        case SPX_MERCURY: return mix(0xA89C90, 0x8A8078, 0.5f + 0.5f * sinf(t * 7.0f));
        case SPX_VENUS: return mix(0xF2DA98, 0xD8B470, 0.5f + 0.5f * sinf(t * 5.0f + 0.6f));
        case SPX_EARTH: return a > 0.86f ? 0xF0F4FF : 0x2266D8;
        case SPX_MOON: return mix(0xC8C8C4, 0xB0B0AC, 0.5f + 0.5f * sinf(t * 4.0f));
        case SPX_MARS: return a > 0.88f && t < 0 ? 0xF4E8E0 : mix(0xD8643A, 0xB8502E, 0.5f + 0.5f * sinf(t * 6.0f));
        case SPX_JUPITER: {
            // Bands: cream zones and brown belts.
            const float s = sinf(t * 10.0f + 0.4f);
            const uint32_t band = s > 0.35f ? 0xF0DEC0 : s > -0.3f ? 0xD8A878 : 0xB07850;
            return a > 0.85f ? mix(band, 0x9A8470, 0.6f) : band;
        }
        case SPX_SATURN: return mix(0xF2DCA0, 0xD8B878, 0.5f + 0.5f * sinf(t * 8.0f));
        case SPX_URANUS: return mix(0xA8E4EC, 0x90D4E0, 0.5f + 0.5f * sinf(t * 3.0f));
        case SPX_NEPTUNE: return mix(0x4C7CF0, 0x3458D0, 0.5f + 0.5f * sinf(t * 5.0f + 1.0f));
        default: return 0xFFFFFF;
    }
}

// A lit ball: row by row, bright on the upper left, into shadow on the right.
static void ball(uint8_t body, int16_t cx, int16_t cy, int16_t r){
    for (int dy = -r; dy <= r; dy++){
        const float w = sqrtf((float)(r * r - dy * dy));
        if (w < 0.5f) continue;
        const float t = (float)dy / r;
        const uint32_t c = surface(body, t);
        const float up = 1.0f - 0.18f * (t + 1.0f) * 0.5f;     // a little darker lower down
        const int16_t x0 = (int16_t)lroundf(cx - w), x4 = (int16_t)lroundf(cx + w);
        const float span = (float)(x4 - x0);
        const int16_t x1 = (int16_t)(x0 + span * 0.22f), x2 = (int16_t)(x0 + span * 0.62f), x3 = (int16_t)(x0 + span * 0.86f);
        const int16_t y = (int16_t)(cy + dy);
        mtb_Panel_Draw_HLine(y, x0, x1, lit(c, 1.18f * up));
        if (x2 > x1) mtb_Panel_Draw_HLine(y, (int16_t)(x1 + 1), x2, lit(c, 1.0f * up));
        if (x3 > x2) mtb_Panel_Draw_HLine(y, (int16_t)(x2 + 1), x3, lit(c, 0.74f * up));
        if (x4 > x3) mtb_Panel_Draw_HLine(y, (int16_t)(x3 + 1), x4, lit(c, 0.46f * up));
    }
}

// A spot on a spinning ball: at latitude @p lat and longitude @p lon (radians), turned by @p spin. Hidden round the back.
static void spot(int16_t cx, int16_t cy, int16_t r, float lat, float lon, float spin, float size, uint32_t colour){
    const float l = lon + spin;
    const float z = cosf(lat) * cosf(l);
    if (z < 0.2f) return;
    const float x = cosf(lat) * sinf(l);
    const int16_t px = (int16_t)lroundf(cx + x * r * 0.92f), py = (int16_t)lroundf(cy - sinf(lat) * r * 0.92f);
    int16_t s = (int16_t)lroundf(size * r * (0.45f + 0.55f * z));
    if (s < 1) s = 1;
    // In shadow on the right, as the ball is.
    const float light = x < -0.3f ? 1.15f : x < 0.25f ? 1.0f : x < 0.6f ? 0.74f : 0.5f;
    mtb_Panel_Fill_Circle(px, py, s, lit(colour, light));
}

// An ellipse's half (the back: the top, or the front: the bottom), for rings.
static void ring_Half(int16_t cx, int16_t cy, float a, float b, float tilt, bool front, uint32_t colour){
    const int steps = (int)(a * 6.5f) + 16;
    const float ct = cosf(tilt), st = sinf(tilt);
    for (int i = 0; i < steps; i++){
        const float u = 6.2831853f * i / steps;
        const float ex = a * cosf(u), ey = b * sinf(u);
        if ((ey > 0) != front) continue;
        const float x = ex * ct - ey * st, y = ex * st + ey * ct;
        const float light = x < 0 ? 1.1f : 0.8f;
        mtb_Panel_Draw_PixelRGB565((int16_t)lroundf(cx + x), (int16_t)lroundf(cy + y), lit(colour, light));
    }
}

static void saturn_Rings(int16_t cx, int16_t cy, int16_t r, bool front){
    // Many close ellipses make solid bands: the bright B ring, the Cassini gap, the fainter A ring outside it.
    for (float a = 1.28f; a <= 1.86f; a += 0.035f){
        if (a > 1.60f && a < 1.67f) continue;                   // the gap
        const uint32_t c = a < 1.38f ? 0xA89870 : a < 1.60f ? 0xF0DCA8 : 0xC8B488;
        ring_Half(cx, cy, r * a, r * a * 0.30f, -0.18f, front, c);
    }
}

static void sun(int16_t cx, int16_t cy, int16_t r, uint32_t ms){
    // Rays that turn slowly and flicker.
    const float turn = ms / 4000.0f;
    for (int i = 0; i < 16; i++){
        const float a = turn + i * 0.3926991f;
        const float len = r * (0.22f + 0.10f * sinf(ms / 260.0f + i * 1.7f));
        const int16_t x0 = (int16_t)(cx + cosf(a) * (r + 2)), y0 = (int16_t)(cy + sinf(a) * (r + 2));
        const int16_t x1 = (int16_t)(cx + cosf(a) * (r + 2 + len)), y1 = (int16_t)(cy + sinf(a) * (r + 2 + len));
        mtb_Panel_Draw_Line(x0, y0, x1, y1, i & 1 ? MTB_KIT_RGB(255, 120, 20) : MTB_KIT_RGB(255, 190, 40));
    }
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r + 2), MTB_KIT_RGB(200, 70, 10));
    mtb_Panel_Fill_Circle(cx, cy, r, MTB_KIT_RGB(255, 150, 20));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.82f), MTB_KIT_RGB(255, 190, 40));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.6f), MTB_KIT_RGB(255, 220, 90));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.35f), MTB_KIT_RGB(255, 245, 170));
    // A few darker sunspots.
    mtb_Panel_Fill_Circle((int16_t)(cx + r * 0.35f), (int16_t)(cy - r * 0.2f), (int16_t)(r * 0.07f + 1), MTB_KIT_RGB(200, 110, 20));
    mtb_Panel_Fill_Circle((int16_t)(cx - r * 0.3f), (int16_t)(cy + r * 0.45f), (int16_t)(r * 0.05f + 1), MTB_KIT_RGB(210, 120, 20));
}

static void comet(int16_t cx, int16_t cy, int16_t r, uint32_t ms){
    // The tail points away from the Sun (to the right here), and shimmers.
    const float wave = sinf(ms / 300.0f);
    const int16_t len = (int16_t)(r * 3.4f);
    mtb_Panel_Fill_Triangle(cx, (int16_t)(cy - r * 0.6f), cx, (int16_t)(cy + r * 0.6f), (int16_t)(cx + len), (int16_t)(cy - r * 0.9f + wave * 2), MTB_KIT_RGB(30, 60, 110));
    mtb_Panel_Fill_Triangle(cx, (int16_t)(cy - r * 0.45f), cx, (int16_t)(cy + r * 0.45f), (int16_t)(cx + len * 0.8f), (int16_t)(cy - r * 0.5f + wave), MTB_KIT_RGB(60, 120, 190));
    mtb_Panel_Fill_Triangle(cx, (int16_t)(cy - r * 0.25f), cx, (int16_t)(cy + r * 0.25f), (int16_t)(cx + len * 0.55f), (int16_t)(cy - r * 0.2f), MTB_KIT_RGB(150, 200, 245));
    // A thin dust tail, curving off.
    mtb_Panel_Fill_Triangle(cx, cy, (int16_t)(cx + 2), (int16_t)(cy + 3), (int16_t)(cx + len * 0.9f), (int16_t)(cy + r * 0.9f), MTB_KIT_RGB(120, 110, 80));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.5f), MTB_KIT_RGB(120, 180, 230));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.32f), MTB_KIT_RGB(220, 240, 255));
    mtb_Panel_Fill_Circle(cx, cy, (int16_t)(r * 0.15f + 1), MTB_KIT_RGB(255, 255, 255));
}

void spx_Draw_Body(uint8_t body, int16_t cx, int16_t cy, int16_t r, uint32_t ms){
    if (body == SPX_SUN){ sun(cx, cy, r, ms); return; }
    if (body == SPX_COMET){ comet((int16_t)(cx - r * 1.3f), cy, r, ms); return; }
    if (body == SPX_SATURN) saturn_Rings(cx, cy, r, false);
    if (body == SPX_URANUS) ring_Half(cx, cy, r * 1.5f, r * 0.30f, 1.45f, false, 0x7AA0A8);
    ball(body, cx, cy, r);
    const float spin = ms / 2600.0f;
    switch (body){
        case SPX_MERCURY:
            spot(cx, cy, r, 0.4f, 0.3f, spin * 0.3f, 0.14f, 0x6E665E);
            spot(cx, cy, r, -0.3f, 1.4f, spin * 0.3f, 0.10f, 0x6E665E);
            spot(cx, cy, r, 0.1f, 2.6f, spin * 0.3f, 0.16f, 0x766E66);
            spot(cx, cy, r, -0.5f, 3.8f, spin * 0.3f, 0.12f, 0x6E665E);
            spot(cx, cy, r, 0.6f, 5.0f, spin * 0.3f, 0.09f, 0x6E665E);
            break;
        case SPX_VENUS:
            spot(cx, cy, r, 0.2f, 1.0f, spin * 0.2f, 0.22f, 0xFAE6B4);
            spot(cx, cy, r, -0.35f, 3.5f, spin * 0.2f, 0.25f, 0xFAE6B4);
            break;
        case SPX_EARTH: {
            // Land, then clouds.
            static const float LAND[][4] = {
                {0.55f, 0.0f, 0.30f, 0}, {0.35f, 0.3f, 0.28f, 0}, {0.05f, 0.45f, 0.22f, 0}, {-0.3f, 0.6f, 0.22f, 0},
                {-0.6f, 0.75f, 0.14f, 0}, {0.5f, 2.0f, 0.32f, 0}, {0.25f, 2.35f, 0.26f, 0}, {-0.1f, 2.2f, 0.2f, 0},
                {-0.35f, 2.4f, 0.16f, 0}, {0.6f, 3.4f, 0.28f, 0}, {0.45f, 4.0f, 0.3f, 0}, {0.2f, 4.4f, 0.2f, 0},
                {-0.45f, 4.6f, 0.2f, 0}, {-0.4f, 5.0f, 0.12f, 0},
            };
            for (const auto& l : LAND) spot(cx, cy, r, l[0], l[1], spin, l[2], (l[1] > 1.9f && l[1] < 2.3f && l[0] > 0) ? 0xC8A860 : 0x3CB450);
            spot(cx, cy, r, 0.1f, 1.2f, spin * 1.3f, 0.12f, 0xF4F8FF);
            spot(cx, cy, r, -0.4f, 3.0f, spin * 1.3f, 0.14f, 0xF4F8FF);
            spot(cx, cy, r, 0.35f, 4.9f, spin * 1.3f, 0.11f, 0xF4F8FF);
            break;
        }
        case SPX_MOON:
            spot(cx, cy, r, 0.35f, -0.3f, 0, 0.22f, 0x8C8C88);
            spot(cx, cy, r, 0.1f, 0.25f, 0, 0.18f, 0x8C8C88);
            spot(cx, cy, r, -0.25f, -0.1f, 0, 0.14f, 0x949490);
            spot(cx, cy, r, -0.55f, 0.35f, 0, 0.07f, 0xE6E6E2);
            spot(cx, cy, r, 0.5f, 0.6f, 0, 0.08f, 0x9C9C98);
            break;
        case SPX_MARS:
            spot(cx, cy, r, 0.2f, 0.4f, spin, 0.22f, 0x8E3C24);
            spot(cx, cy, r, -0.2f, 1.9f, spin, 0.18f, 0x8E3C24);
            spot(cx, cy, r, 0.0f, 3.4f, spin, 0.26f, 0x8E3C24);
            spot(cx, cy, r, 0.3f, 5.0f, spin, 0.14f, 0xA04628);
            break;
        case SPX_JUPITER:
            // The Great Red Spot, south of the middle, turning with the planet.
            spot(cx, cy, r, -0.38f, 0.6f, spin * 1.6f, 0.17f, 0xF0E0D0);
            spot(cx, cy, r, -0.38f, 0.6f, spin * 1.6f, 0.13f, 0xC8502E);
            spot(cx, cy, r, 0.15f, 3.2f, spin * 1.6f, 0.06f, 0xFFF4E0);
            break;
        case SPX_NEPTUNE:
            spot(cx, cy, r, -0.3f, 0.8f, spin * 1.2f, 0.12f, 0x1C2C90);
            spot(cx, cy, r, -0.2f, 0.9f, spin * 1.2f, 0.06f, 0xB4C8FF);
            spot(cx, cy, r, 0.45f, 3.4f, spin * 1.2f, 0.05f, 0xD8E4FF);
            break;
        default: break;
    }
    if (body == SPX_SATURN) saturn_Rings(cx, cy, r, true);
    if (body == SPX_URANUS) ring_Half(cx, cy, r * 1.5f, r * 0.30f, 1.45f, true, 0x7AA0A8);
}

// Stars --------------------------------------------------------------------------------------------------------------
void spx_Stars(int16_t top, uint32_t ms, float speed, float offset){
    uint32_t s = 0x9E3779B9u;
    for (int i = 0; i < 70; i++){
        s = s * 1664525u + 1013904223u;
        const float x0 = (float)(s % 256);
        s = s * 1664525u + 1013904223u;
        const int16_t y = (int16_t)(top + (s % (uint32_t)(PANEL_RES_Y - top)));
        const float depth = 0.3f + (float)((s >> 8) % 70) / 100.0f;
        float x = x0 - offset * depth;
        x = fmodf(x, 256.0f);
        if (x < 0) x += 256.0f;
        // Twinkling: each star brightens and dims at its own pace.
        const int tw = (int)(((s >> 12) % 100) + ms / (90 + (s >> 20) % 60)) % 24;
        const int level = 60 + (int)(140 * depth) + (tw < 3 ? 50 : 0);
        const uint16_t c = MTB_KIT_RGB(level > 255 ? 255 : level, level > 255 ? 255 : level, (level + 30) > 255 ? 255 : level + 30);
        if (speed > 0.05f){
            const int16_t len = (int16_t)(speed * depth * 18.0f);
            mtb_Panel_Draw_HLine(y, (int16_t)x, (int16_t)(x + len), c);
        } else mtb_Panel_Draw_PixelRGB565((int16_t)x, y, c);
    }
}

// The rocket ----------------------------------------------------------------------------------------------------------
// It flies off the top of the screen: nothing of it is drawn above the app's area (the status bar is Pixlpal's), so
// parts above it are left out or cut short.
static const int16_t CLIP = MTB_KIT_TOP;
static void tri(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint16_t c){
    if (y0 < CLIP || y1 < CLIP || y2 < CLIP) return;
    mtb_Panel_Fill_Triangle(x0, y0, x1, y1, x2, y2, c);
}
static void box(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c){
    if (y1 < CLIP) return;
    mtb_Panel_Fill_Rect(x0, y0 < CLIP ? CLIP : y0, x1, y1, c);
}
static void dot(int16_t x, int16_t y, int16_t r, uint16_t c){
    if (y - r < CLIP) return;
    mtb_Panel_Fill_Circle(x, y, r, c);
}

void spx_Rocket(int16_t x, int16_t y, bool up, float flame, uint32_t ms){
    const uint16_t white = MTB_KIT_RGB(235, 235, 245), grey = MTB_KIT_RGB(150, 155, 170), red = MTB_KIT_RGB(230, 50, 50);
    const uint16_t window = MTB_KIT_RGB(80, 180, 255);
    const float flick = 0.75f + 0.25f * sinf(ms / 40.0f) * sinf(ms / 23.0f);
    const int16_t fl = (int16_t)(flame * flick * 16.0f);
    if (up){
        // Nose at (x, y), pointing up; 9 wide, 34 long.
        tri(x, y, (int16_t)(x - 5), (int16_t)(y + 9), (int16_t)(x + 5), (int16_t)(y + 9), red);
        box((int16_t)(x - 5), (int16_t)(y + 9), (int16_t)(x + 5), (int16_t)(y + 30), white);
        box((int16_t)(x + 2), (int16_t)(y + 9), (int16_t)(x + 5), (int16_t)(y + 30), grey);
        dot(x, (int16_t)(y + 16), 2, window);
        box((int16_t)(x - 5), (int16_t)(y + 23), (int16_t)(x + 5), (int16_t)(y + 24), red);
        tri((int16_t)(x - 5), (int16_t)(y + 21), (int16_t)(x - 10), (int16_t)(y + 32), (int16_t)(x - 5), (int16_t)(y + 30), red);
        tri((int16_t)(x + 5), (int16_t)(y + 21), (int16_t)(x + 10), (int16_t)(y + 32), (int16_t)(x + 5), (int16_t)(y + 30), red);
        if (fl > 0){
            tri((int16_t)(x - 4), (int16_t)(y + 31), (int16_t)(x + 4), (int16_t)(y + 31), x, (int16_t)(y + 31 + fl), MTB_KIT_RGB(255, 120, 0));
            tri((int16_t)(x - 2), (int16_t)(y + 31), (int16_t)(x + 2), (int16_t)(y + 31), x, (int16_t)(y + 31 + fl * 2 / 3), MTB_KIT_RGB(255, 230, 80));
        }
    } else {
        // Nose at (x, y), pointing right.
        tri(x, y, (int16_t)(x - 9), (int16_t)(y - 5), (int16_t)(x - 9), (int16_t)(y + 5), red);
        box((int16_t)(x - 30), (int16_t)(y - 5), (int16_t)(x - 9), (int16_t)(y + 5), white);
        box((int16_t)(x - 30), (int16_t)(y + 2), (int16_t)(x - 9), (int16_t)(y + 5), grey);
        dot((int16_t)(x - 16), y, 2, window);
        box((int16_t)(x - 24), (int16_t)(y - 5), (int16_t)(x - 23), (int16_t)(y + 5), red);
        tri((int16_t)(x - 21), (int16_t)(y - 5), (int16_t)(x - 32), (int16_t)(y - 10), (int16_t)(x - 30), (int16_t)(y - 5), red);
        tri((int16_t)(x - 21), (int16_t)(y + 5), (int16_t)(x - 32), (int16_t)(y + 10), (int16_t)(x - 30), (int16_t)(y + 5), red);
        if (fl > 0){
            tri((int16_t)(x - 31), (int16_t)(y - 4), (int16_t)(x - 31), (int16_t)(y + 4), (int16_t)(x - 31 - fl), y, MTB_KIT_RGB(255, 120, 0));
            tri((int16_t)(x - 31), (int16_t)(y - 2), (int16_t)(x - 31), (int16_t)(y + 2), (int16_t)(x - 31 - fl * 2 / 3), y, MTB_KIT_RGB(255, 230, 80));
        }
    }
}
