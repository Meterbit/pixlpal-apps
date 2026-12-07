// File Player: an example of the owner's files and playback (API 0.13, permission "userFiles").
// Turn the knob to pick a file in the card's "Music" folder (or its root); click to play it, click again to pause;
// hold to stop. Each song played is added to "played.txt" in the app's own folder, "sd/Pixlpal Apps/<id>/".
#include "pixlpal.h"

#define MAX_FILES 40
static char names[MAX_FILES][64];
static int count = 0, pick = 0, playing = -1;
static char folder[24] = "sd/Music";
static char list[4096];
static pxl_play_t st;

static int len(const char* s){ int n = 0; while (s[n]) n++; return n; }
static void put(char* d, int* i, const char* s, int max){ for (int j = 0; s[j] && *i < max - 1; j++) d[(*i)++] = s[j]; d[*i] = 0; }
static void num(char* d, int* i, int n, int max){
    char t[12]; int k = 0;
    if (n < 0) n = 0;
    do { t[k++] = (char)('0' + n % 10); n /= 10; } while (n && k < 11);
    while (k && *i < max - 1) d[(*i)++] = t[--k];
    d[*i] = 0;
}
static int ends_with(const char* s, const char* e){
    int a = len(s), b = len(e);
    if (a < b) return 0;
    for (int i = 0; i < b; i++){
        char c = s[a - b + i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != e[i]) return 0;
    }
    return 1;
}

// The audio files in folder, from pxl_user_list's lines "name\tbytes\ttime\tF".
static void scan(void){
    count = 0;
    int n = pxl_user_list(folder, 0, list, sizeof(list));
    if (n < 0 && folder[2] == '/'){ folder[2] = 0; n = pxl_user_list(folder, 0, list, sizeof(list)); }   // no Music: the root
    for (int i = 0; n > 0 && i < n && count < MAX_FILES; ){
        int e = i; while (e < n && list[e] != '\n') e++;
        int tab = i; while (tab < e && list[tab] != '\t') tab++;
        const char kind = list[e - 1];
        if (kind == 'F' && tab - i < 63){
            for (int k = 0; k < tab - i; k++) names[count][k] = list[i + k];
            names[count][tab - i] = 0;
            const char* s = names[count];
            if (ends_with(s, ".mp3") || ends_with(s, ".m4a") || ends_with(s, ".aac") || ends_with(s, ".flac") ||
                ends_with(s, ".ogg") || ends_with(s, ".opus") || ends_with(s, ".wav")) count++;
        }
        i = e + 1;
    }
}

static void play(int which){
    char path[128]; int i = 0;
    put(path, &i, folder, sizeof(path)); put(path, &i, "/", sizeof(path)); put(path, &i, names[which], sizeof(path));
    if (pxl_play_file(path) == 1){
        playing = which;
        char line[80]; int j = 0;
        put(line, &j, names[which], sizeof(line)); put(line, &j, "\n", sizeof(line));
        pxl_user_write("sd/played.txt", line, j, PXL_USER_APPEND);
    }
}

PXL_EXPORT("pxl_start") void pxl_start(void){ scan(); }

PXL_EXPORT("pxl_input") void pxl_input(int kind, int a, int b){
    (void)b;
    if (kind == PXL_IN_TURN && count){ pick = (pick + a + count) % count; }
    if (kind == PXL_IN_CLICK && count){ if (pick == playing && st.state >= PXL_PLAY_PLAYING && st.state <= PXL_PLAY_PAUSED) pxl_play_pause(); else play(pick); }
    if (kind == PXL_IN_HOLD){ pxl_play_stop(); playing = -1; }
}

PXL_EXPORT("pxl_frame") void pxl_frame(uint32_t ms, uint32_t dt){
    (void)ms; (void)dt;
    pxl_play_status(&st);
    pxl_fill(PXL_BLACK);
    if (!count){
        pxl_text(PXL_W / 2, 56, PXL_FONT_NORMAL, PXL_CENTRE, PXL_WHITE, PXL_CLEAR, "No music on the card");
        return;
    }
    for (int r = -2; r <= 2; r++){
        const int k = (pick + r + count * 3) % count;
        const int y = 40 + r * 12;
        if (r == 0) pxl_rect(0, y - 2, PXL_W, 12, PXL_RGB(30, 40, 70));
        pxl_text(6, y, PXL_FONT_NORMAL, PXL_LEFT, k == playing ? PXL_RGB(0, 220, 120) : PXL_WHITE, PXL_CLEAR, names[k]);
    }
    static const char* states[] = {"Stopped", "Connecting", "Playing", "Paused", "Ended", "Failed"};
    char line[96]; int i = 0;
    put(line, &i, states[st.state >= 0 && st.state <= 5 ? st.state : 0], sizeof(line));
    if (st.state == PXL_PLAY_PLAYING || st.state == PXL_PLAY_PAUSED){
        put(line, &i, "  ", sizeof(line)); num(line, &i, st.position / 60, sizeof(line)); put(line, &i, ":", sizeof(line));
        if (st.position % 60 < 10) put(line, &i, "0", sizeof(line));
        num(line, &i, st.position % 60, sizeof(line));
    }
    pxl_text(6, 92, PXL_FONT_NORMAL, PXL_LEFT, PXL_RGB(160, 160, 160), PXL_CLEAR, line);
    pxl_text(6, 106, PXL_FONT_SMALL, PXL_LEFT, PXL_RGB(255, 190, 80), PXL_CLEAR, st.title[0] ? st.title : "");
    pxl_text(6, 116, PXL_FONT_SMALL, PXL_LEFT, PXL_RGB(120, 160, 255), PXL_CLEAR, st.artist[0] ? st.artist : "");
}
