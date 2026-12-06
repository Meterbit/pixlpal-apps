// Workout & Focus Coach's screens.
#include "wfc_Ui.h"
#include "esp_attr.h"         // EXT_RAM_BSS_ATTR: buffers kept in PSRAM, leaving internal RAM for task stacks
#include "mtb_kit_ui.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>

static const uint16_t K_WORK = MTB_KIT_RGB(40, 230, 100);
static const uint16_t K_REST = MTB_KIT_RGB(70, 170, 255);
static const uint16_t K_WARM = MTB_KIT_RGB(255, 150, 40);
static const uint16_t K_SET = MTB_KIT_RGB(190, 120, 255);
static const uint16_t K_FOCUS = MTB_KIT_RGB(255, 90, 70);
static const uint16_t K_BREAK = MTB_KIT_RGB(60, 210, 190);

static uint16_t phase_Color(uint8_t type){
    switch (type){ case WFC_WORK: return K_WORK; case WFC_REST: return K_REST; case WFC_SET_REST: return K_SET; default: return K_WARM; }
}

static void ascii_Upper(char* dest, size_t size, const char* text){
    mtb_Kit_To_Ascii(dest, size, text ? text : "");
    mtb_Kit_Upper(dest);
}

static void text_Fit(int16_t x, int16_t y, const uint8_t* font, uint16_t color, const char* text, int16_t maxWidth, bool upper = false){
    char a[96], b[96];
    if (upper) ascii_Upper(a, sizeof(a), text); else mtb_Kit_To_Ascii(a, sizeof(a), text ? text : "");
    mtb_Kit_Fit(b, sizeof(b), font, a, maxWidth);
    mtb_Kit_Text(x, y, font, color, b, BLACK);
}

static void centre_Fit(int16_t cx, int16_t y, const uint8_t* font, uint16_t color, const char* text, int16_t maxWidth, bool upper = false){
    char a[96], b[96];
    if (upper) ascii_Upper(a, sizeof(a), text); else mtb_Kit_To_Ascii(a, sizeof(a), text ? text : "");
    mtb_Kit_Fit(b, sizeof(b), font, a, maxWidth);
    mtb_Kit_Text_Centre(cx, y, font, color, b, BLACK);
}

static void header(const char* left, uint16_t lc, const char* right, uint16_t rc){
    char a[64], b[64];
    int16_t rw = 0;
    if (right && right[0]){
        ascii_Upper(a, sizeof(a), right);
        rw = mtb_Kit_Text_Width(Terminal4x6, a);
        mtb_Kit_Text_Right(253, 12, Terminal4x6, rc, a, BLACK);
    }
    ascii_Upper(a, sizeof(a), left);
    mtb_Kit_Fit(b, sizeof(b), Terminal4x6, a, 246 - rw);
    mtb_Kit_Text(3, 12, Terminal4x6, lc, b, BLACK);
    mtb_Panel_Draw_HLine(19, 0, 255, KIT_LINE);
}

// Big seven-segment time: "SS" under a minute, else "M:SS" or "MM:SS". Returns the width drawn.
static int16_t big_Time(int16_t cx, int16_t y, int16_t h, uint32_t seconds, uint16_t color, bool showMinutes){
    const int16_t w = (int16_t)(h * 0.56f), t = (int16_t)(h / 9 > 3 ? h / 9 : 3), gap = (int16_t)(h / 7), colon = (int16_t)(t + gap);
    int digits[4], n = 0;
    const uint32_t m = seconds / 60, s = seconds % 60;
    const bool minutes = showMinutes || m > 0;
    if (minutes){
        if (m >= 10) digits[n++] = (int)(m / 10 % 10);
        digits[n++] = (int)(m % 10);
    }
    const int split = n;
    if (minutes || s >= 10) digits[n++] = (int)(s / 10);
    digits[n++] = (int)(s % 10);
    const int16_t total = (int16_t)(n * w + (n - 1) * gap + (minutes ? colon + gap : 0));
    int16_t x = (int16_t)(cx - total / 2);
    const uint16_t ghost = mtb_Kit_Dim(color, 18);
    for (int i = 0; i < n; i++){
        if (minutes && i == split){
            mtb_Panel_Fill_Rect(x, y + h / 3 - t / 2, x + t - 1, y + h / 3 + t / 2, color);
            mtb_Panel_Fill_Rect(x, y + 2 * h / 3 - t / 2, x + t - 1, y + 2 * h / 3 + t / 2, color);
            x = (int16_t)(x + colon + gap);
        }
        mtb_Kit_Segment_Digit(x, y, w, h, t, digits[i], color, ghost);
        x = (int16_t)(x + w + gap);
    }
    return total;
}

static void flame(int16_t cx, int16_t cy, uint16_t c){
    mtb_Panel_Fill_Circle(cx, cy + 2, 3, c);
    mtb_Panel_Fill_Triangle(cx - 3, cy + 2, cx + 3, cy + 2, cx, cy - 5, c);
    mtb_Panel_Fill_Circle(cx, cy + 3, 1, BLACK);
}

// Home ------------------------------------------------------------------------------------------------------------------
int wfc_Home_List(const Wfc_Settings_t& s, uint8_t* list, int max){
    int n = 0;
    for (uint8_t i = 0; i < WFC_ACTIVITIES && n < max; i++){
        if (i >= WFC_PRESETS && i < WFC_PLANS && !wfc_Custom_Used(s.custom[i - WFC_PRESETS])) continue;
        list[n++] = i;
    }
    return n;
}

static void home(const Wfc_View_t& v){
    const Wfc_Settings_t& s = *v.settings;
    header("Workout & focus", KIT_GOLD, "turn to choose, click to start", KIT_DIM);
    uint8_t list[WFC_ACTIVITIES];
    const int n = wfc_Home_List(s, list, WFC_ACTIVITIES);
    int sel = 0;
    for (int i = 0; i < n; i++) if (list[i] == v.selected) sel = i;
    const int rows = 8;
    int first = sel - rows + 1 < 0 ? 0 : sel - rows + 1;
    for (int r = 0; r < rows && first + r < n; r++){
        const uint8_t a = list[first + r];
        const int16_t y = (int16_t)(23 + r * 11);
        const bool on = a == v.selected;
        if (on) mtb_Panel_Fill_Rect(0, y - 2, 124, y + 8, mtb_Kit_Dim(a == WFC_FOCUS ? K_FOCUS : K_WORK, 60));
        const uint16_t c = on ? KIT_TEXT : KIT_LABEL;
        char name[32];
        ascii_Upper(name, sizeof(name), wfc_Activity_Name(s, a));
        char fit[32];
        mtb_Kit_Fit(fit, sizeof(fit), Terminal6x8, name, 116);
        mtb_Kit_Text(5, y, Terminal6x8, c, fit, on ? mtb_Kit_Dim(a == WFC_FOCUS ? K_FOCUS : K_WORK, 60) : BLACK);
    }
    mtb_Panel_Draw_VLine(127, 21, 112, KIT_LINE);

    // What it is.
    char t[64], a[24], b[24];
    const int16_t x = 133;
    if (v.selected == WFC_FOCUS){
        text_Fit(x, 23, Terminal8x12, K_FOCUS, "Focus", 120);
        snprintf(t, sizeof(t), "%u MIN FOCUS, %u MIN BREAK", s.focusMin, s.shortMin);
        text_Fit(x, 40, Terminal4x6, KIT_TEXT, t, 120);
        snprintf(t, sizeof(t), "LONG BREAK %u MIN EVERY %u", s.longMin, s.longEvery);
        text_Fit(x, 49, Terminal4x6, KIT_LABEL, t, 120);
        snprintf(t, sizeof(t), "SOUND: %s", wfc_Ambient_Name(s.ambient));
        text_Fit(x, 58, Terminal4x6, KIT_LABEL, t, 120, true);
        const Wfc_Day_t* d = wfc_Log_Find(*v.log, v.today);
        snprintf(t, sizeof(t), "TODAY %u OF %u SESSIONS", d ? d->sessions : 0, s.goal);
        text_Fit(x, 72, Terminal4x6, d && d->sessions >= s.goal ? KIT_GREEN : KIT_GOLD, t, 120);
        if (s.task[0]) text_Fit(x, 81, Terminal4x6, KIT_TEXT, s.task, 120, true);
    } else {
        Wfc_Plan_t p;
        static EXT_RAM_BSS_ATTR Wfc_Phase_t ph[WFC_PHASES_MAX];
        if (wfc_Plan(s, v.selected, p)){
            const int count = wfc_Phases(p, ph, WFC_PHASES_MAX);
            text_Fit(x, 23, Terminal8x12, K_WORK, p.name, 120);
            wfc_Clock(a, sizeof(a), wfc_Total_Seconds(ph, count));
            snprintf(t, sizeof(t), "%s IN ALL", a);
            text_Fit(x, 40, Terminal4x6, KIT_TEXT, t, 120);
            snprintf(a, sizeof(a), "%us", p.work);
            snprintf(b, sizeof(b), "%us", p.rest);
            if (p.style == WFC_STRETCH) snprintf(t, sizeof(t), "HOLD %s, SWITCH %s", a, b);
            else if (p.rest) snprintf(t, sizeof(t), "%s WORK, %s REST", a, b);
            else snprintf(t, sizeof(t), "%s EACH, NO REST", a);
            text_Fit(x, 49, Terminal4x6, KIT_LABEL, t, 120, true);
            if (p.sets > 1) snprintf(t, sizeof(t), "%u ROUNDS X %u SETS", p.rounds, p.sets);
            else snprintf(t, sizeof(t), "%u ROUNDS", p.rounds);
            text_Fit(x, 58, Terminal4x6, KIT_LABEL, t, 120);
            // The first exercises.
            for (int i = 0; i < 4 && i < p.exCount; i++) text_Fit(x, (int16_t)(70 + i * 9), Terminal4x6, KIT_TEXT, p.ex[i], 120, true);
            if (p.exCount > 4){ snprintf(t, sizeof(t), "+%d MORE", p.exCount - 4); text_Fit(x, 106, Terminal4x6, KIT_DIM, t, 120); }
        }
    }
    // The streaks.
    const uint16_t move = wfc_Streak(v.log->lastWorkoutDay, v.log->workoutStreak, v.today);
    const uint16_t focus = wfc_Streak(v.log->lastFocusDay, v.log->focusStreak, v.today);
    mtb_Panel_Draw_HLine(114, 0, 255, KIT_LINE);
    flame(8, 120, move ? K_WARM : KIT_DIM);
    snprintf(t, sizeof(t), "MOVE %u DAY%s", move, move == 1 ? "" : "S");
    mtb_Kit_Text(15, 118, Terminal4x6, move ? KIT_TEXT : KIT_DIM, t, BLACK);
    flame(98, 120, focus ? K_FOCUS : KIT_DIM);
    snprintf(t, sizeof(t), "FOCUS %u DAY%s", focus, focus == 1 ? "" : "S");
    mtb_Kit_Text(105, 118, Terminal4x6, focus ? KIT_TEXT : KIT_DIM, t, BLACK);
    mtb_Kit_Text_Right(253, 118, Terminal4x6, KIT_DIM, "HOLD: WEEK", BLACK);
}

// A workout --------------------------------------------------------------------------------------------------------------
static void workout(const Wfc_View_t& v){
    const Wfc_Plan_t& p = *v.plan;
    const Wfc_Phase_t& ph = v.phases[v.index];
    const uint16_t pc = phase_Color(ph.type);
    char t[64];
    if (ph.round){
        if (p.sets > 1) snprintf(t, sizeof(t), "ROUND %u/%u  SET %u/%u", ph.round, p.rounds, ph.set, p.sets);
        else snprintf(t, sizeof(t), "ROUND %u/%u", ph.round, p.rounds);
    } else t[0] = '\0';
    header(v.paused ? "Paused: click to go on" : p.name, v.paused ? KIT_GOLD : KIT_LABEL, t, KIT_TEXT);
    char name[24];
    ascii_Upper(name, sizeof(name), wfc_Phase_Name(ph.type, p.style));
    mtb_Kit_Text(4, 23, Terminal8x12, pc, name, BLACK);
    const uint32_t left = (v.leftMs + 999) / 1000;
    const uint16_t dc = v.paused && v.blink ? mtb_Kit_Dim(pc, 70) : (left <= 3 && ph.type == WFC_WORK ? KIT_TEXT : pc);
    big_Time(70, 38, 54, left, dc, left >= 60);

    // What now, and what next.
    const int16_t x = 146;
    const char* now = nullptr;
    const char* next = nullptr;
    const char* label = "NOW";
    if (ph.type == WFC_WORK){
        now = p.ex[ph.ex % (p.exCount ? p.exCount : 1)];
        for (int i = v.index + 1; i < v.count; i++) if (v.phases[i].type == WFC_WORK){ next = p.ex[v.phases[i].ex % (p.exCount ? p.exCount : 1)]; break; }
        if (!p.exCount) now = "Go!";
    } else if (ph.type == WFC_REST || ph.type == WFC_SET_REST){
        label = "NEXT";
        now = p.exCount ? p.ex[ph.ex % p.exCount] : "";
    } else if (ph.type == WFC_WARMUP){
        label = "FIRST";
        now = p.exCount ? p.ex[0] : "";
    } else now = "Breathe and stretch";
    mtb_Kit_Text(x, 23, Terminal4x6, KIT_DIM, label, BLACK);
    if (now && now[0]){
        char a[64], lines[3][32];
        mtb_Kit_To_Ascii(a, sizeof(a), now);
        mtb_Kit_Upper(a);
        const int n = mtb_Kit_Wrap(a, Terminal8x12, 106, &lines[0][0], sizeof(lines[0]), 3);
        for (int i = 0; i < n; i++) mtb_Kit_Text(x, (int16_t)(32 + i * 14), Terminal8x12, KIT_TEXT, lines[i], BLACK);
    }
    if (next && next[0]){
        snprintf(t, sizeof(t), "THEN %s", next);
        text_Fit(x, 80, Terminal4x6, KIT_LABEL, t, 108, true);
    }

    // Progress: this phase, and the whole workout.
    const float f = ph.seconds ? 1.0f - (float)v.leftMs / (ph.seconds * 1000.0f) : 1.0f;
    mtb_Kit_Bar(4, 97, 248, 6, f < 0 ? 0 : f > 1 ? 1 : f, pc);
    char a[16];
    wfc_Clock(a, sizeof(a), v.totalLeft);
    snprintf(t, sizeof(t), "%s LEFT", a);
    mtb_Kit_Text(4, 108, Terminal4x6, KIT_LABEL, t, BLACK);
    mtb_Kit_Text_Right(252, 108, Terminal4x6, KIT_DIM, v.paused ? "HOLD: STOP" : "2 CLICKS: SKIP  HOLD: STOP", BLACK);
    const float total = v.totalSeconds ? 1.0f - (float)v.totalLeft / v.totalSeconds : 0;
    mtb_Kit_Bar(4, 118, 248, 3, total < 0 ? 0 : total > 1 ? 1 : total, KIT_DIM);
}

// Focus ------------------------------------------------------------------------------------------------------------------
static const char* const TIPS[] = {"Stand up and stretch", "Drink some water", "Look at something far away", "Walk around the room",
                                  "Roll your shoulders", "Breathe slowly: in for 4, out for 6", "Rest your eyes"};

static void focus(const Wfc_View_t& v){
    const Wfc_Settings_t& s = *v.settings;
    const bool working = v.focusPhase == WFC_F_FOCUS;
    const uint16_t pc = working ? K_FOCUS : K_BREAK;
    char t[64], a[24];
    if (working) snprintf(t, sizeof(t), "Focus %u of %u", v.inCycle + 1, s.longEvery);
    else snprintf(t, sizeof(t), "%s", v.focusPhase == WFC_F_LONG ? "Long break" : "Short break");
    const bool sound = s.ambient != WFC_AMB_OFF && (working || s.ambientInBreaks);
    header(v.paused ? "Paused: click to go on" : t, v.paused ? KIT_GOLD : pc, sound ? wfc_Ambient_Name(s.ambient) : "", KIT_LABEL);
    const uint32_t left = (v.focusLeftMs + 999) / 1000;
    big_Time(128, 25, 48, left, v.paused && v.blink ? mtb_Kit_Dim(pc, 70) : pc, true);
    if (v.waiting) centre_Fit(128, 80, Terminal6x8, KIT_GOLD, working ? "Click to start focusing" : "Click to start the break", 250);
    else if (working) centre_Fit(128, 80, Terminal6x8, KIT_TEXT, s.task[0] ? s.task : "One thing at a time", 250);
    else centre_Fit(128, 80, Terminal6x8, KIT_TEXT, TIPS[(v.today + v.inCycle) % (sizeof(TIPS) / sizeof(TIPS[0]))], 250);

    // Today's sessions toward the goal.
    const Wfc_Day_t* d = wfc_Log_Find(*v.log, v.today);
    const int done = d ? d->sessions : 0;
    const int goal = s.goal;
    const int16_t step = (int16_t)(goal > 12 ? 9 : 12), x0 = (int16_t)(128 - (goal - 1) * step / 2);
    for (int i = 0; i < goal; i++){
        const int16_t x = (int16_t)(x0 + i * step);
        if (i < done) mtb_Panel_Fill_Circle(x, 95, 3, KIT_GOLD);
        else if (i == done && working && !v.waiting) mtb_Panel_Draw_Circle(x, 95, 3, v.blink ? KIT_GOLD : KIT_DIM);
        else mtb_Panel_Draw_Circle(x, 95, 3, KIT_LINE);
    }
    snprintf(t, sizeof(t), "%d OF %d TODAY, %u MIN", done, goal, d ? d->focusMin : 0);
    mtb_Kit_Text(4, 105, Terminal4x6, done >= goal ? KIT_GREEN : KIT_LABEL, t, BLACK);
    const uint16_t streak = wfc_Streak(v.log->lastFocusDay, v.log->focusStreak, v.today);
    if (streak){
        snprintf(a, sizeof(a), "%u DAY STREAK", streak);
        mtb_Kit_Text_Right(252, 105, Terminal4x6, KIT_TEXT, a, BLACK);
        flame((int16_t)(252 - mtb_Kit_Text_Width(Terminal4x6, a) - 6), 107, K_FOCUS);
    }
    const float f = v.focusSeconds ? 1.0f - (float)v.focusLeftMs / (v.focusSeconds * 1000.0f) : 0;
    mtb_Kit_Bar(4, 116, 248, 4, f < 0 ? 0 : f > 1 ? 1 : f, pc);
}

// Done, and the week -------------------------------------------------------------------------------------------------------
static void star(int16_t cx, int16_t cy, int16_t r, uint16_t c){
    int16_t x[10], y[10];
    for (int i = 0; i < 10; i++){
        const float a = -1.5707963f + i * 0.6283185f;
        const float rr = i % 2 ? r * 0.42f : (float)r;
        x[i] = (int16_t)lroundf(cx + rr * cosf(a));
        y[i] = (int16_t)lroundf(cy + rr * sinf(a));
    }
    for (int i = 0; i < 10; i++) mtb_Panel_Fill_Triangle(cx, cy, x[i], y[i], x[(i + 1) % 10], y[(i + 1) % 10], c);
}

static void done_Screen(const Wfc_View_t& v){
    header("Workout & focus", KIT_GOLD, "click to close", KIT_DIM);
    star(34, 50, 14, KIT_GOLD);
    star(222, 50, 14, KIT_GOLD);
    centre_Fit(128, 32, Terminal8x12, K_WORK, v.doneTitle, 160, true);
    centre_Fit(128, 54, Terminal8x12, KIT_TEXT, v.doneLine1, 200);
    centre_Fit(128, 76, Terminal6x8, KIT_LABEL, v.doneLine2, 240);
    const uint16_t move = wfc_Streak(v.log->lastWorkoutDay, v.log->workoutStreak, v.today);
    if (move){
        char t[40];
        snprintf(t, sizeof(t), "%u DAY%s IN A ROW", move, move == 1 ? "" : "S");
        flame(98, 101, K_WARM);
        mtb_Kit_Text(106, 98, Terminal6x8, K_WARM, t, BLACK);
    }
}

static void week(const Wfc_View_t& v){
    header("This week", KIT_GOLD, "minutes: move and focus", KIT_LABEL);
    uint16_t moveMin[7], focusMin[7], top = 10;
    for (int i = 0; i < 7; i++){
        const Wfc_Day_t* d = wfc_Log_Find(*v.log, v.today - 6 + (uint32_t)i);
        moveMin[i] = d ? d->workoutMin : 0;
        focusMin[i] = d ? d->focusMin : 0;
        if (moveMin[i] > top) top = moveMin[i];
        if (focusMin[i] > top) top = focusMin[i];
    }
    static const char* const DAYS[] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    const int16_t base = 96, height = 66;
    for (int i = 0; i < 7; i++){
        const int16_t x = (int16_t)(10 + i * 35);
        const int16_t hm = (int16_t)(moveMin[i] * height / top), hf = (int16_t)(focusMin[i] * height / top);
        if (hm) mtb_Panel_Fill_Rect(x, base - hm, x + 10, base, K_WORK);
        if (hf) mtb_Panel_Fill_Rect(x + 13, base - hf, x + 23, base, K_FOCUS);
        const time_t tt = (time_t)(v.now - (6 - i) * 86400u);
        struct tm lt;
        localtime_r(&tt, &lt);
        mtb_Kit_Text(x + 7, base + 3, Terminal4x6, i == 6 ? KIT_TEXT : KIT_LABEL, DAYS[lt.tm_wday], BLACK);
    }
    mtb_Panel_Draw_HLine(base + 1, 4, 251, KIT_LINE);
    char t[64];
    const Wfc_Log_t& g = *v.log;
    snprintf(t, sizeof(t), "BEST: MOVE %u DAYS, FOCUS %u DAYS", g.bestWorkoutStreak, g.bestFocusStreak);
    mtb_Kit_Text(4, 108, Terminal4x6, KIT_LABEL, t, BLACK);
    snprintf(t, sizeof(t), "ALL TIME: %lu WORKOUTS, %lu H FOCUS", (unsigned long)g.totalWorkouts, (unsigned long)(g.totalFocusMin / 60));
    mtb_Kit_Text(4, 117, Terminal4x6, KIT_DIM, t, BLACK);
    mtb_Panel_Fill_Rect(190, 24, 195, 29, K_WORK);
    mtb_Kit_Text(198, 24, Terminal4x6, KIT_LABEL, "MOVE", BLACK);
    mtb_Panel_Fill_Rect(220, 24, 225, 29, K_FOCUS);
    mtb_Kit_Text(228, 24, Terminal4x6, KIT_LABEL, "FOCUS", BLACK);
}

void wfc_Draw(const Wfc_View_t& v){
    mtb_Panel_Begin_Update();
    mtb_Panel_Fill_Rect(0, MTB_KIT_TOP, 255, 127, BLACK);
    switch (v.screen){
        case WFC_SCR_WORKOUT: workout(v); break;
        case WFC_SCR_FOCUS: focus(v); break;
        case WFC_SCR_DONE: done_Screen(v); break;
        case WFC_SCR_WEEK: week(v); break;
        default: home(v); break;
    }
    mtb_Panel_End_Update();
}
