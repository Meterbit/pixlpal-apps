// Stream Player: an example of playback from the internet (API 0.13). It plays a SomaFM channel from a host in its
// "net" list. Turn the knob for the volume; click to start or stop.
#include "pixlpal.h"

static const char* URL = "https://ice1.somafm.com/groovesalad-128-mp3";
static pxl_play_t st;
static int asked = 0;

static void put(char* d, int* i, const char* s, int max){ for (int j = 0; s[j] && *i < max - 1; j++) d[(*i)++] = s[j]; d[*i] = 0; }
static void num(char* d, int* i, int n, int max){
    char t[12]; int k = 0;
    if (n < 0) n = 0;
    do { t[k++] = (char)('0' + n % 10); n /= 10; } while (n && k < 11);
    while (k && *i < max - 1) d[(*i)++] = t[--k];
    d[*i] = 0;
}

PXL_EXPORT("pxl_input") void pxl_input(int kind, int a, int b){
    (void)b;
    if (kind == PXL_IN_TURN) pxl_set_volume(pxl_volume() + a);
    if (kind == PXL_IN_CLICK){
        if (st.state == PXL_PLAY_STOPPED || st.state >= PXL_PLAY_ENDED) asked = pxl_play_url(URL);
        else pxl_play_stop();
    }
}

PXL_EXPORT("pxl_frame") void pxl_frame(uint32_t ms, uint32_t dt){
    (void)ms; (void)dt;
    pxl_play_status(&st);
    pxl_fill(PXL_BLACK);
    static const char* states[] = {"Click to play", "Connecting", "Playing", "Paused", "Ended", "Failed"};
    const char* s = asked < 0 ? (asked == PXL_PLAY_OFFLINE ? "Offline" : "Not allowed") : states[st.state >= 0 && st.state <= 5 ? st.state : 0];
    pxl_text(PXL_W / 2, 20, PXL_FONT_LARGE, PXL_CENTRE, PXL_WHITE, PXL_CLEAR, "Groove Salad");
    pxl_text(PXL_W / 2, 44, PXL_FONT_NORMAL, PXL_CENTRE, PXL_RGB(0, 200, 255), PXL_CLEAR, s);
    pxl_text(PXL_W / 2, 64, PXL_FONT_SMALL, PXL_CENTRE, PXL_RGB(255, 190, 80), PXL_CLEAR, st.title);
    char line[32]; int i = 0;
    put(line, &i, "Volume ", sizeof(line)); num(line, &i, pxl_volume(), sizeof(line));
    if (st.bitrate){ put(line, &i, "   ", sizeof(line)); num(line, &i, st.bitrate / 1000, sizeof(line)); put(line, &i, " kbps", sizeof(line)); }
    pxl_text(PXL_W / 2, 100, PXL_FONT_NORMAL, PXL_CENTRE, PXL_RGB(160, 160, 160), PXL_CLEAR, line);
}
