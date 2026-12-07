// Mic Bands: an example of the microphones' sound (API 0.13, permission "micRaw"): a 32-band spectrum from
// pxl_mic_bands, the room's loudness from pxl_mic_level, and the loudest sample of each frame from pxl_mic_read.
#include "pixlpal.h"

#define BANDS 32
static uint8_t bands[BANDS];
static int16_t samples[1024];
static int level = 0, peak = 0;

static void put(char* d, int* i, const char* s, int max){ for (int j = 0; s[j] && *i < max - 1; j++) d[(*i)++] = s[j]; d[*i] = 0; }
static void num(char* d, int* i, int n, int max){
    char t[12]; int k = 0;
    if (n < 0) n = 0;
    do { t[k++] = (char)('0' + n % 10); n /= 10; } while (n && k < 11);
    while (k && *i < max - 1) d[(*i)++] = t[--k];
    d[*i] = 0;
}

PXL_EXPORT("pxl_frame") void pxl_frame(uint32_t ms, uint32_t dt){
    (void)ms; (void)dt;
    // Every sample since the last frame (about 290 of them): read them all, or they pile up for a second and are lost.
    int n, loudest = 0;
    while ((n = pxl_mic_read(samples, 1024)) > 0)
        for (int i = 0; i < n; i++){ int v = samples[i] < 0 ? -samples[i] : samples[i]; if (v > loudest) loudest = v; }
    peak = loudest > peak ? loudest : peak - (peak >> 4);
    const int got = pxl_mic_bands(bands, BANDS);
    const int l = pxl_mic_level();
    if (l >= 0) level = l;

    pxl_fill(PXL_BLACK);
    if (got == PXL_MIC_NOT_ALLOWED || got == PXL_MIC_UNAVAILABLE){
        pxl_text(PXL_W / 2, 56, PXL_FONT_NORMAL, PXL_CENTRE, PXL_WHITE, PXL_CLEAR,
                 got == PXL_MIC_NOT_ALLOWED ? "Needs the micRaw permission" : "The microphones are busy");
        return;
    }
    const int w = PXL_W / BANDS;
    for (int b = 0; b < BANDS; b++){
        const int h = got > 0 ? bands[b] * 96 / 255 : 0;
        const uint16_t c = pxl_blend(PXL_RGB(0, 200, 120), PXL_RGB(255, 60, 40), bands[b] / 255.0f);
        pxl_rect(b * w + 1, 110 - h, w - 2, h, c);
    }
    char line[48]; int i = 0;
    num(line, &i, level / 10, sizeof(line)); put(line, &i, " dB   peak ", sizeof(line)); num(line, &i, peak, sizeof(line));
    pxl_text(4, 116, PXL_FONT_SMALL, PXL_LEFT, PXL_RGB(160, 160, 160), PXL_CLEAR, line);
}
