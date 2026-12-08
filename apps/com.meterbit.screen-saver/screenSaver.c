// Screen Saver: moving pictures for when Pixlpal is just there. Six effects (a starfield, plasma, digital rain,
// fireworks, a bouncing clock and an aurora), one at a time or each in turn, with the time on top if wanted.
//
// Every frame is drawn into one 256 x 128 picture in the app's memory and sent with a single pxl_bitmap: thousands of
// pxl_pixel calls a frame would be far too slow. No C library: sines come from a table built at start.
//
// Knob: turn for the next or previous effect (cycling stops on the one chosen); click to show or hide the time.
// Phone page: the effect (or Cycle), how often Cycle changes, the speed, and the time on or off. Works offline.
#include "pixlpal.h"

#define W PXL_W
#define H PXL_H

enum { FX_STARS = 0, FX_PLASMA, FX_RAIN, FX_FIREWORKS, FX_CLOCK, FX_AURORA, FX_COUNT, FX_CYCLE = FX_COUNT };
static const char* const FX_NAMES[FX_COUNT + 1] = {"Starfield", "Plasma", "Digital Rain", "Fireworks", "Bouncing Clock",
                                                   "Aurora", "Cycle"};

static uint16_t fb[H][W];                   // the picture being drawn, sent whole each frame
static char inbox[PXL_INBOX_SIZE];

// Settings, saved -------------------------------------------------------------------------------------------------
#define SAVE_MAGIC 0x53435331u              // "SCS1"
typedef struct { uint32_t magic; uint8_t effect, speed, clock, cycleMin; } Save_t;
static Save_t S = {SAVE_MAGIC, FX_CYCLE, 3, 1, 5};

static int current = FX_STARS;              // the effect on screen (Cycle moves it on)
static uint32_t shownSince = 0;             // when it came on, for Cycle
static int started = 0;                     // pxl_start may run only to fetch the phone page: set up at the first frame

// Small helpers ---------------------------------------------------------------------------------------------------
static uint32_t rng = 0x2545F491u;
static uint32_t rnd(void){ rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int rnd_in(int lo, int hi){ return lo + (int)(rnd() % (uint32_t)(hi - lo + 1)); }

// sin over 256 steps per turn, -127..127.
static int8_t SIN[256];
static void build_Sin(void){
    // A rotating vector: exact enough for pictures, and needs no C library.
    float s = 0.0f, c = 1.0f;
    const float ds = 0.024541229f, dc = 0.999698819f;     // sin and cos of 2*pi/256
    for (int i = 0; i < 256; i++){
        SIN[i] = (int8_t)(s * 127.0f);
        const float ns = s * dc + c * ds, nc = c * dc - s * ds;
        s = ns; c = nc;
    }
}
static int isin(int a){ return SIN[a & 255]; }
static int icos(int a){ return SIN[(a + 64) & 255]; }

static uint16_t rgb(int r, int g, int b){
    if (r < 0) r = 0; if (r > 255) r = 255;
    if (g < 0) g = 0; if (g > 255) g = 255;
    if (b < 0) b = 0; if (b > 255) b = 255;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
// A colour round the wheel, h 0..255, at full brightness v 0..255.
static uint16_t hue(int h, int v){
    h &= 255;
    const int sector = h / 43, f = (h - sector * 43) * 6;
    int r, g, b;
    switch (sector){
        case 0: r = 255; g = f; b = 0; break;
        case 1: r = 255 - f; g = 255; b = 0; break;
        case 2: r = 0; g = 255; b = f; break;
        case 3: r = 0; g = 255 - f; b = 255; break;
        case 4: r = f; g = 0; b = 255; break;
        default: r = 255; g = 0; b = 255 - f; break;
    }
    return rgb(r * v / 255, g * v / 255, b * v / 255);
}
// Adds a colour to a pixel, each channel capped.
static void add_px(int x, int y, uint16_t c){
    if ((unsigned)x >= W || (unsigned)y >= H) return;
    const uint16_t o = fb[y][x];
    int r = (o >> 11) + (c >> 11), g = ((o >> 5) & 63) + ((c >> 5) & 63), b = (o & 31) + (c & 31);
    if (r > 31) r = 31; if (g > 63) g = 63; if (b > 31) b = 31;
    fb[y][x] = (uint16_t)((r << 11) | (g << 5) | b);
}
static void put_px(int x, int y, uint16_t c){ if ((unsigned)x < W && (unsigned)y < H) fb[y][x] = c; }
static void fill_rect(int x, int y, int w, int h, uint16_t c){
    if (x < 0){ w += x; x = 0; } if (y < 0){ h += y; y = 0; }
    if (x + w > W) w = W - x; if (y + h > H) h = H - y;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) fb[y + j][x + i] = c;
}
static void clear(void){
    uint32_t* p = (uint32_t*)fb;
    for (int i = 0; i < W * H / 2; i++) p[i] = 0;
}
// Every channel at about 3/4: what is left behind fades over a few frames (trails).
static void fade(void){
    uint32_t* p = (uint32_t*)fb;
    for (int i = 0; i < W * H / 2; i++){ const uint32_t c = p[i]; p[i] = ((c >> 1) & 0x7BEF7BEFu) + ((c >> 2) & 0x39E739E7u); }
}

// Every channel at about 7/8: longer trails (fireworks).
static void fade_Slow(void){
    uint32_t* p = (uint32_t*)fb;
    for (int i = 0; i < W * H / 2; i++){
        const uint32_t c = p[i];
        p[i] = ((c >> 1) & 0x7BEF7BEFu) + ((c >> 2) & 0x39E739E7u) + ((c >> 3) & 0x18E318E3u);
    }
}

static int speed_Mul(void){ return S.speed < 1 ? 1 : S.speed > 5 ? 5 : S.speed; }   // 1 slow .. 5 fast

// Starfield: flying through stars --------------------------------------------------------------------------------
#define STARS 220
typedef struct { int16_t x, y; int16_t z; } Star_t;          // z: 1..1024, far is large
static Star_t stars[STARS];
static void star_New(Star_t* s, int far){
    s->x = (int16_t)rnd_in(-1600, 1600);
    s->y = (int16_t)rnd_in(-800, 800);
    s->z = (int16_t)(far ? 1024 : rnd_in(64, 1024));
}
static void stars_Init(void){ for (int i = 0; i < STARS; i++) star_New(&stars[i], 0); }
static void stars_Frame(uint32_t dt){
    fade();
    const int step = (int)dt * speed_Mul() / 4 + 1;
    for (int i = 0; i < STARS; i++){
        Star_t* s = &stars[i];
        s->z -= (int16_t)step;
        if (s->z <= 8){ star_New(s, 1); continue; }
        const int sx = W / 2 + s->x * 64 / s->z, sy = H / 2 + s->y * 64 / s->z;
        if ((unsigned)sx >= W || (unsigned)sy >= H){ star_New(s, 1); continue; }
        const int v = 255 - s->z / 4;
        const uint16_t c = rgb(v, v, v + 20);
        put_px(sx, sy, c);
        if (s->z < 200){ put_px(sx + 1, sy, c); put_px(sx, sy + 1, c); put_px(sx + 1, sy + 1, c); }
    }
}

// Plasma: flowing colour, worked out on 2 x 2 blocks --------------------------------------------------------------
static uint16_t palette[256];
static uint32_t plasmaT = 0;
static void plasma_Init(void){ for (int i = 0; i < 256; i++) palette[i] = hue(i, 220); plasmaT = rnd() & 0xFFFF; }
static void plasma_Frame(uint32_t dt){
    plasmaT += dt * (uint32_t)speed_Mul();
    const int t1 = (int)(plasmaT >> 4), t2 = (int)(plasmaT >> 5), t3 = (int)(plasmaT / 23), shift = (int)(plasmaT >> 6);
    for (int by = 0; by < H / 2; by++){
        const int ry = isin(by * 4 + t2) + isin(by * 3 - t1);
        for (int bx = 0; bx < W / 2; bx++){
            const int v = isin(bx * 3 + t1) + ry + isin((bx + by) * 2 + t3) + isin(bx - by * 2 - t2);
            const uint16_t c = palette[(v / 4 + shift) & 255];
            uint16_t* r0 = &fb[by * 2][bx * 2];
            r0[0] = c; r0[1] = c; r0[W] = c; r0[W + 1] = c;
        }
    }
}

// Digital rain: falling glyphs in columns -------------------------------------------------------------------------
#define RAIN_COLS 42                        // 6-pixel columns
#define RAIN_ROWS 16                        // 8-pixel rows
#define GLYPHS 40
static uint8_t glyph[GLYPHS][7];            // 5 x 7, bit 0 the leftmost pixel
static uint8_t cellGlyph[RAIN_ROWS][RAIN_COLS];
typedef struct { int32_t head; int16_t speed, len; } Drop_t;   // head in 1/256 rows
static Drop_t drops[RAIN_COLS];
static void drop_New(Drop_t* d, int start){
    d->speed = (int16_t)rnd_in(40, 140);
    d->len = (int16_t)rnd_in(5, 14);
    d->head = start ? -(int32_t)rnd_in(0, RAIN_ROWS * 2) * 256 : -256;
}
static void rain_Init(void){
    for (int g = 0; g < GLYPHS; g++){
        // Made-up symbols: a random pattern kept fairly full and not too noisy.
        for (int r = 0; r < 7; r++){ uint8_t b = (uint8_t)(rnd() & 31); if (r == 0 || r == 6) b |= (uint8_t)(rnd() & 14); glyph[g][r] = b; }
        glyph[g][rnd_in(1, 5)] |= 0x0E;
    }
    for (int r = 0; r < RAIN_ROWS; r++) for (int c = 0; c < RAIN_COLS; c++) cellGlyph[r][c] = (uint8_t)(rnd() % GLYPHS);
    for (int c = 0; c < RAIN_COLS; c++) drop_New(&drops[c], 1);
}
static void draw_Glyph(int g, int x, int y, uint16_t col){
    for (int r = 0; r < 7; r++){
        const uint8_t b = glyph[g][r];
        for (int i = 0; i < 5; i++) if (b & (1 << i)) put_px(x + i, y + r, col);
    }
}
static void rain_Frame(uint32_t dt){
    clear();
    for (int k = 0; k < 6; k++) cellGlyph[rnd() % RAIN_ROWS][rnd() % RAIN_COLS] = (uint8_t)(rnd() % GLYPHS);
    for (int c = 0; c < RAIN_COLS; c++){
        Drop_t* d = &drops[c];
        d->head += (int32_t)(d->speed * (int)dt * speed_Mul() / 40);
        const int headRow = d->head / 256;
        if (headRow - d->len > RAIN_ROWS){ drop_New(d, 0); continue; }
        for (int i = 0; i <= d->len; i++){
            const int row = headRow - i;
            if (row < 0 || row >= RAIN_ROWS) continue;
            uint16_t col;
            if (i == 0) col = rgb(200, 255, 200);
            else { const int v = 230 - i * 200 / d->len; col = rgb(0, v, v / 5); }
            draw_Glyph(cellGlyph[row][c], c * 6 + 1, row * 8, col);
        }
    }
}

// Fireworks: rockets that burst into falling sparks -------------------------------------------------------------
#define SPARKS 360
typedef struct { int32_t x, y, vx, vy; int16_t life; uint8_t hue; uint8_t rocket; } Spark_t;   // x, y in 1/256 px
static Spark_t sparks[SPARKS];
static uint32_t nextRocket = 0;
static void fw_Init(void){ for (int i = 0; i < SPARKS; i++) sparks[i].life = 0; nextRocket = 0; }
static Spark_t* spark_Free(void){ for (int i = 0; i < SPARKS; i++) if (sparks[i].life <= 0) return &sparks[i]; return 0; }
static void fw_Launch(void){
    Spark_t* s = spark_Free();
    if (!s) return;
    // Gravity 2 a step: from 240-320 up it climbs about 55-100 pixels in 120-160 steps, then bursts.
    s->x = rnd_in(30, W - 30) * 256; s->y = (H - 1) * 256;
    s->vx = rnd_in(-25, 25); s->vy = -rnd_in(240, 320);
    s->life = 400; s->hue = (uint8_t)rnd(); s->rocket = 1;
}
static void fw_Burst(const Spark_t* r){
    // Sparks slow by 1/64 a step, so they spread about 64 x their speed: 70-130 -> 18-32 pixels.
    const int n = rnd_in(40, 70), power = rnd_in(70, 130);
    for (int i = 0; i < n; i++){
        Spark_t* s = spark_Free();
        if (!s) return;
        const int a = i * 256 / n + rnd_in(0, 4), p = power * rnd_in(60, 100) / 100;
        s->x = r->x; s->y = r->y;
        s->vx = icos(a) * p / 127; s->vy = isin(a) * p / 127;
        s->life = (int16_t)rnd_in(90, 150); s->hue = (uint8_t)(r->hue + rnd_in(-12, 12)); s->rocket = 0;
    }
}
static void fw_Frame(uint32_t ms, uint32_t dt){
    fade_Slow();
    const int m = speed_Mul();
    if (ms >= nextRocket){ fw_Launch(); nextRocket = ms + (uint32_t)rnd_in(500, 1600) * 3 / (uint32_t)(m + 1); }
    const int steps = (int)dt * m / 20 + 1;                  // fixed small steps, so the paths look the same at any speed
    for (int st = 0; st < steps; st++){
        for (int i = 0; i < SPARKS; i++){
            Spark_t* s = &sparks[i];
            if (s->life <= 0) continue;
            s->x += s->vx; s->y += s->vy;
            s->vy += s->rocket ? 2 : 1;                       // gravity
            if (!s->rocket){ s->vx -= s->vx / 64; s->vy -= s->vy / 64; }
            s->life--;
            if (s->rocket && (s->vy >= 0 || s->life <= 0)){ s->life = 0; fw_Burst(s); continue; }
            const int px = s->x / 256, py = s->y / 256;
            if (s->rocket) add_px(px, py, rgb(255, 210, 150));
            else add_px(px, py, hue(s->hue, s->life > 60 ? 255 : s->life * 4));
        }
    }
}

// Bouncing clock: big digits drifting round the screen ----------------------------------------------------------
#define DIG_W 20
#define DIG_H 34
#define SEG 4
static int32_t cx = 40 * 256, cy = 30 * 256, cvx = 70, cvy = 45;
static uint8_t clockHue = 120;
// Segments a..g of 0-9.
static const uint8_t SEGMENTS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static void draw_Digit(int d, int x, int y, uint16_t c){
    const uint8_t m = SEGMENTS[d % 10];
    const int half = DIG_H / 2;
    if (m & 0x01) fill_rect(x + SEG, y, DIG_W - 2 * SEG, SEG, c);                       // a
    if (m & 0x02) fill_rect(x + DIG_W - SEG, y + SEG, SEG, half - SEG, c);              // b
    if (m & 0x04) fill_rect(x + DIG_W - SEG, y + half, SEG, half - SEG, c);             // c
    if (m & 0x08) fill_rect(x + SEG, y + DIG_H - SEG, DIG_W - 2 * SEG, SEG, c);         // d
    if (m & 0x10) fill_rect(x, y + half, SEG, half - SEG, c);                           // e
    if (m & 0x20) fill_rect(x, y + SEG, SEG, half - SEG, c);                            // f
    if (m & 0x40) fill_rect(x + SEG, y + half - SEG / 2, DIG_W - 2 * SEG, SEG, c);      // g
}
#define CLOCK_W (4 * DIG_W + 3 * 6 + 8)
static void clock_Init(void){ cx = rnd_in(0, W - CLOCK_W) * 256; cy = rnd_in(0, H - DIG_H) * 256; }
static void clock_Frame(uint32_t ms, uint32_t dt){
    clear();
    const int m = speed_Mul();
    cx += cvx * (int)dt * m / 64; cy += cvy * (int)dt * m / 64;
    int bounced = 0;
    if (cx < 0){ cx = 0; cvx = -cvx; bounced = 1; }
    if (cx > (W - CLOCK_W) * 256){ cx = (W - CLOCK_W) * 256; cvx = -cvx; bounced = 1; }
    if (cy < 0){ cy = 0; cvy = -cvy; bounced = 1; }
    if (cy > (H - DIG_H) * 256){ cy = (H - DIG_H) * 256; cvy = -cvy; bounced = 1; }
    if (bounced) clockHue = (uint8_t)(clockHue + 37);
    pxl_time_t t;
    int hh = 0, mm = 0;
    const int valid = pxl_time(&t);
    if (valid){ hh = pxl_clock_24h() ? t.hour : (t.hour + 11) % 12 + 1; mm = t.minute; }
    const uint16_t c = hue(clockHue, 255), dim = hue(clockHue, 20);
    int x = cx / 256;
    const int y = cy / 256;
    for (int i = 0; i < 4; i++){
        const int d = i == 0 ? hh / 10 : i == 1 ? hh % 10 : i == 2 ? mm / 10 : mm % 10;
        if (!valid){ fill_rect(x + SEG, y + DIG_H / 2 - SEG / 2, DIG_W - 2 * SEG, SEG, c); }   // "--:--"
        else { draw_Digit(8, x, y, dim); draw_Digit(d, x, y, c); }
        x += DIG_W + 6;
        if (i == 1){
            if ((ms / 500) & 1){ fill_rect(x, y + 9, SEG, SEG, c); fill_rect(x, y + DIG_H - 13, SEG, SEG, c); }
            x += 8;
        }
    }
}

// Aurora: soft ribbons of light ------------------------------------------------------------------------------------
static uint32_t auroraT = 0;
#define AURORA_LEVELS 96
static uint16_t auroraCol[3][AURORA_LEVELS];             // each ribbon's colour at each brightness
static const uint8_t AURORA_HUES[3] = {90, 120, 200};     // green, teal, violet
static void aurora_Init(void){
    auroraT = rnd() & 0xFFFF;
    for (int r = 0; r < 3; r++) for (int l = 0; l < AURORA_LEVELS; l++) auroraCol[r][l] = hue(AURORA_HUES[r], l * 255 / AURORA_LEVELS);
}
static void aurora_Frame(uint32_t dt){
    // A night sky, a little lighter at the bottom.
    for (int y = 0; y < H; y++){ const uint16_t c = rgb(0, y / 10, 6 + y / 6); for (int x = 0; x < W; x++) fb[y][x] = c; }
    auroraT += dt * (uint32_t)speed_Mul();
    const int t = (int)(auroraT >> 4);
    static const int8_t BASE[3] = {44, 60, 78};
    for (int r = 0; r < 3; r++){
        const uint16_t* col = auroraCol[r];
        for (int x = 0; x < W; x++){
            const int centre = BASE[r] + isin(x * 2 + t * (r + 1) + r * 70) / 7 + isin(x / 2 - t + r * 40) / 9;
            const int height = 12 + (isin(x * 3 - t * 2 + r * 30) + 127) / 14;
            const int top = (90 + (isin(x + t * 3 + r * 90) + 127) / 2) / 3;     // the brightest level, at the centre
            // Brightness rises from nothing at the top to `top` at the centre, then falls off three times as fast.
            int level = 0;
            const int up = (top << 8) / height, down = (top << 8) / (height / 3 + 1);
            for (int k = -height; k <= height / 3; k++){
                const int y = centre + k;
                const int l = level >> 8;
                if ((unsigned)y < H && l > 0) add_px(x, y, col[l < AURORA_LEVELS ? l : AURORA_LEVELS - 1]);
                level += k < 0 ? up : -down;
                if (level < 0) level = 0;
            }
        }
    }
}

// The time on top ------------------------------------------------------------------------------------------------
static void draw_Time_Overlay(void){
    pxl_time_t t;
    char s[6] = "--:--";
    if (pxl_time(&t)){
        const int h = pxl_clock_24h() ? t.hour : (t.hour + 11) % 12 + 1;
        s[0] = (char)('0' + h / 10); s[1] = (char)('0' + h % 10);
        s[3] = (char)('0' + t.minute / 10); s[4] = (char)('0' + t.minute % 10);
    }
    // On a black box, so the time reads over every effect (bright rain and fireworks included).
    const int w = pxl_text_width(PXL_FONT_NORMAL, s);
    pxl_rect(W - w - 6, H - 12, w + 6, 12, PXL_RGB(0, 0, 0));
    pxl_text(W - 3, H - 10, PXL_FONT_NORMAL, PXL_RIGHT, PXL_RGB(200, 200, 200), PXL_CLEAR, s);
}

// Choosing effects -----------------------------------------------------------------------------------------------
static void start_Effect(int fx, uint32_t ms){
    current = fx;
    shownSince = ms;
    clear();
    switch (fx){
        case FX_STARS: stars_Init(); break;
        case FX_PLASMA: plasma_Init(); break;
        case FX_RAIN: rain_Init(); break;
        case FX_FIREWORKS: fw_Init(); break;
        case FX_CLOCK: clock_Init(); break;
        default: aurora_Init(); break;
    }
}

// Phone page -----------------------------------------------------------------------------------------------------
static const char UI_MANIFEST[] =
    "{\"name\": \"Screen Saver\", \"author\": \"Meterbit Cyb\", \"version\": \"1.0.0\","
    " \"about\": \"Moving pictures for when Pixlpal is just there: a starfield, plasma, digital rain, fireworks, a"
    " bouncing clock and an aurora, one at a time or each in turn.\"}";
static const char UI_WIDGETS[] = "{\"widgets\": ["
    "{\"type\": \"statusPanel\", \"title\": \"On Pixlpal\", \"source\": \"now\"},"
    "{\"type\": \"radioGroup\", \"title\": \"Effect\", \"default\": 6, \"options\": ["
        "{\"label\": \"Each in turn\", \"value\": 6},"
        "{\"label\": \"Starfield\", \"value\": 0},"
        "{\"label\": \"Plasma\", \"value\": 1},"
        "{\"label\": \"Digital Rain\", \"value\": 2},"
        "{\"label\": \"Fireworks\", \"value\": 3},"
        "{\"label\": \"Bouncing Clock\", \"value\": 4},"
        "{\"label\": \"Aurora\", \"value\": 5}],"
        " \"command\": {\"app_command\": 1, \"args\": [\"effect\"]}},"
    "{\"type\": \"slider\", \"title\": \"Change Every\", \"min\": 1, \"max\": 30, \"default\": 5, \"suffix\": \" min\","
        " \"visibleWhen\": {\"arg\": \"effect\", \"equals\": 6},"
        " \"command\": {\"app_command\": 2, \"args\": [\"cycleMin\"]}},"
    "{\"type\": \"slider\", \"title\": \"Speed\", \"min\": 1, \"max\": 5, \"default\": 3,"
        " \"command\": {\"app_command\": 3, \"args\": [\"speed\"]}},"
    "{\"type\": \"switch\", \"title\": \"Show the Time\", \"default\": true,"
        " \"command\": {\"app_command\": 4, \"args\": [\"clock\"]}},"
    "{\"type\": \"richTextBlock\", \"title\": \"On Pixlpal\", \"blocks\": ["
        "{\"type\": \"bullet\", \"text\": \"Turn the knob for the next or previous effect.\"},"
        "{\"type\": \"bullet\", \"text\": \"Click to show or hide the time.\"}]}"
    "]}";

static void append(char* out, int* k, int size, const char* s){ while (*s && *k < size - 1) out[(*k)++] = *s++; out[*k] = 0; }
static void append_int(char* out, int* k, int size, int n){
    char t[12]; int i = 0;
    if (n == 0) t[i++] = '0';
    while (n > 0 && i < 11){ t[i++] = (char)('0' + n % 10); n /= 10; }
    while (i > 0 && *k < size - 1) out[(*k)++] = t[--i];
    out[*k] = 0;
}
static void send_Values(void){
    char v[400];
    int k = 0;
    append(v, &k, sizeof(v), "{\"effect\": "); append_int(v, &k, sizeof(v), S.effect);
    append(v, &k, sizeof(v), ", \"cycleMin\": "); append_int(v, &k, sizeof(v), S.cycleMin);
    append(v, &k, sizeof(v), ", \"speed\": "); append_int(v, &k, sizeof(v), S.speed);
    append(v, &k, sizeof(v), ", \"clock\": "); append_int(v, &k, sizeof(v), S.clock);
    append(v, &k, sizeof(v), ", \"now\": [{\"label\": \"Showing\", \"value\": \"");
    append(v, &k, sizeof(v), FX_NAMES[current]);
    append(v, &k, sizeof(v), S.effect == FX_CYCLE ? " (each in turn)" : "");
    append(v, &k, sizeof(v), "\", \"state\": \"ok\"}]}");
    pxl_phone_values(v);
}
static void save(void){ pxl_save_write(&S, sizeof(S)); }

// Pixlpal's calls ------------------------------------------------------------------------------------------------
PXL_EXPORT("pxl_inbox") char* pxl_inbox(void){ return inbox; }

PXL_EXPORT("pxl_start") void pxl_start(void){
    Save_t saved;
    if (pxl_save_read(&saved, sizeof(saved)) == (int)sizeof(saved) && saved.magic == SAVE_MAGIC) S = saved;
    if (S.effect > FX_CYCLE) S.effect = FX_CYCLE;
    if (S.speed < 1 || S.speed > 5) S.speed = 3;
    if (S.cycleMin < 1 || S.cycleMin > 30) S.cycleMin = 5;
    pxl_phone_ui(UI_MANIFEST, UI_WIDGETS);
    send_Values();
}

PXL_EXPORT("pxl_command") int pxl_command(int command, int length){
    (void)length;
    switch (command){
        case 1: {
            const int e = pxl_json_int(inbox, "effect", S.effect);
            if (e < 0 || e > FX_CYCLE) return -1;
            S.effect = (uint8_t)e;
            if (e != FX_CYCLE && started) start_Effect(e, pxl_millis());
            break;
        }
        case 2: { const int m = pxl_json_int(inbox, "cycleMin", S.cycleMin); if (m < 1 || m > 30) return -1; S.cycleMin = (uint8_t)m; break; }
        case 3: { const int s = pxl_json_int(inbox, "speed", S.speed); if (s < 1 || s > 5) return -1; S.speed = (uint8_t)s; break; }
        case 4: S.clock = pxl_json_int(inbox, "clock", S.clock) ? 1 : 0; break;
        default: return -1;
    }
    save();
    send_Values();
    return 0;
}

PXL_EXPORT("pxl_input") void pxl_input(int kind, int a, int b){
    (void)b;
    if (!started) return;
    if (kind == PXL_IN_TURN){
        const int next = (current + (a > 0 ? 1 : FX_COUNT - 1)) % FX_COUNT;
        S.effect = (uint8_t)next;                 // a chosen effect stays: cycling stops
        start_Effect(next, pxl_millis());
        save();
        send_Values();
    } else if (kind == PXL_IN_CLICK){
        S.clock = S.clock ? 0 : 1;
        save();
        send_Values();
    }
}

PXL_EXPORT("pxl_frame") void pxl_frame(uint32_t ms, uint32_t dt){
    if (!started){
        started = 1;
        rng ^= pxl_random() | 1;
        build_Sin();
        start_Effect(S.effect == FX_CYCLE ? (int)(pxl_random() % FX_COUNT) : S.effect, ms);
        send_Values();
    }
    if (dt > 100) dt = 100;                       // after a pause, don't jump
    if (S.effect == FX_CYCLE && ms - shownSince >= (uint32_t)S.cycleMin * 60000u){
        start_Effect((current + 1) % FX_COUNT, ms);
        send_Values();
    }
    switch (current){
        case FX_STARS: stars_Frame(dt); break;
        case FX_PLASMA: plasma_Frame(dt); break;
        case FX_RAIN: rain_Frame(dt); break;
        case FX_FIREWORKS: fw_Frame(ms, dt); break;
        case FX_CLOCK: clock_Frame(ms, dt); break;
        default: aurora_Frame(dt); break;
    }
    pxl_bitmap(0, 0, W, H, &fb[0][0]);
    if (S.clock && current != FX_CLOCK) draw_Time_Overlay();
}

PXL_EXPORT("pxl_stop") void pxl_stop(void){ save(); }
