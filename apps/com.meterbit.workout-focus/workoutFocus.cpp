/**
 * Workout & Focus Coach, ID {14,1} (HEALTH): interval workouts (Tabata, HIIT, the 7-minute workout, EMOM, stretching,
 * and three of the user's own) with a big countdown, beeps on the last three seconds and spoken cues ("Squats! Go!",
 * "10 seconds. Last round!") in five languages; and focus sessions (Pomodoro) with a focus sound made on Pixlpal (rain,
 * a café, noise, the sea, a fireplace), a daily goal and streaks.
 *
 * The knob. Choosing: turn, click to start, hold for the week. In a workout or focus: click, pause or go on; two
 * clicks, skip to the next part; hold, stop; turn, brightness (in focus with a sound: its volume).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "esp_heap_caps.h"
#include "wfc_App.h"
#include "wfc_Ui.h"
#include "wfc_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdlib.h>

EXT_RAM_BSS_ATTR TaskHandle_t workoutFocus_Task_H = NULL;
static void workoutFocus_App_Task(void* dApplication);
static void wfc_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *workoutFocus_App;
Mtb_Applications* workoutFocus_App_GetInstance() {
    if (!workoutFocus_App){
        workoutFocus_App = new Mtb_Applications_StatusBar(workoutFocus_App_Task, &workoutFocus_Task_H, "Workout & Focus", {14,1}, 8192);
        workoutFocus_App->mtb_App_Set_Mobile_UI(WFC_UI_MANIFEST, WFC_UI_API, nullptr, wfc_Values);
    }
    return workoutFocus_App;
}
MTB_REGISTER_APP(workoutFocus_App, 14, 1)

// What the phone's status shows, written by the app task.
struct Now_t {
    uint8_t screen;
    bool paused, waiting;
    char title[32];
    char detail[96];
};

EXT_RAM_BSS_ATTR static Wfc_Settings_t settings;
EXT_RAM_BSS_ATTR static Wfc_Settings_t received;
EXT_RAM_BSS_ATTR static Wfc_Log_t wfcLog;
EXT_RAM_BSS_ATTR static Now_t nowShown;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, resetRequested = false;
static volatile int8_t startRequested = -1;
static volatile bool pauseRequested = false, skipRequested = false, stopRequested = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;

static bool read_Settings(Wfc_Settings_t& s){
    wfc_Settings_Default(s);
    Wfc_Settings_t* saved = (Wfc_Settings_t*)heap_caps_calloc(1, sizeof(Wfc_Settings_t), MALLOC_CAP_SPIRAM);
    bool ok = false;
    if (saved){
        mtb_Read_Nvs_Struct(WFC_NVS_KEY, saved, sizeof(*saved));
        ok = saved->magic == WFC_SETTINGS_MAGIC;
        if (ok) s = *saved;
        heap_caps_free(saved);
    }
    wfc_Settings_Clamp(s);
    return ok;
}

static uint32_t local_Day(uint32_t now){
    const time_t tt = (time_t)now;
    struct tm lt;
    localtime_r(&tt, &lt);
    return (uint32_t)mtb_Kit_Days_From_Civil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

// Phone commands (the BLE task) -----------------------------------------------------------------------------------------------
static Wfc_Settings_t* begin_Change(void){
    Wfc_Settings_t* next = (Wfc_Settings_t*)heap_caps_malloc(sizeof(Wfc_Settings_t), MALLOC_CAP_SPIRAM);
    if (next == nullptr) return nullptr;
    portENTER_CRITICAL(&requestLock);
    *next = settingsReceived ? received : settings;
    portEXIT_CRITICAL(&requestLock);
    return next;
}

static void end_Change(Wfc_Settings_t* next){
    wfc_Settings_Clamp(*next);
    portENTER_CRITICAL(&requestLock);
    received = *next;
    settingsReceived = true;
    portEXIT_CRITICAL(&requestLock);
    heap_caps_free(next);
}

static void cmd_Start(JsonDocument& c){
    if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; }
    long a = -1;
    if (!c["activity"].isNull() && !mtb_Kit_Json_Range(c["activity"], 0, WFC_ACTIVITIES - 1, a)){ mtb_Ble_App_Cmd_Reject(); return; }
    if (a < 0){ portENTER_CRITICAL(&requestLock); a = settingsReceived ? received.activity : settings.activity; portEXIT_CRITICAL(&requestLock); }
    startRequested = (int8_t)a;
}
static void cmd_Pause(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } pauseRequested = true; }
static void cmd_Skip(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } skipRequested = true; }
static void cmd_Stop(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } stopRequested = true; }

static void cmd_Number(JsonDocument& c){
    struct K_t { const char* key; long lo, hi; };
    static const K_t K[] = {{"activity", 0, WFC_ACTIVITIES - 1}, {"editSlot", 0, WFC_CUSTOM - 1}, {"voice", 0, 1}, {"language", 0, WFC_LANGUAGES - 1},
        {"beeps", 0, 1}, {"tenSeconds", 0, 1}, {"volume", 1, 10}, {"focusMin", 5, 120}, {"shortMin", 1, 30}, {"longMin", 5, 60},
        {"longEvery", 2, 8}, {"goal", 1, 16}, {"autoStart", 0, 1}, {"ambient", 0, WFC_AMBIENTS - 1}, {"ambientLevel", 1, 10},
        {"ambientInBreaks", 0, 1}, {"endVoice", 0, 1}, {"cWarmup", 0, 600}, {"cWork", 5, 600}, {"cRest", 0, 600}, {"cRounds", 1, 30},
        {"cSets", 1, 10}, {"cSetRest", 0, 600}, {"cCooldown", 0, 600}, {"cStyle", 0, 1}};
    for (const K_t& k : K){
        if (c[k.key].isNull()) continue;
        long v;
        if (!mtb_Kit_Json_Range(c[k.key], k.lo, k.hi, v)) break;
        Wfc_Settings_t* n = begin_Change();
        if (!n) break;
        Wfc_Plan_t& p = n->custom[n->editSlot];
        const char* key = k.key;
        if (!strcmp(key, "activity")){
            // A custom workout without exercises cannot be chosen yet.
            if (v >= WFC_PRESETS && v < WFC_PLANS && !wfc_Custom_Used(n->custom[v - WFC_PRESETS])){ heap_caps_free(n); break; }
            n->activity = (uint8_t)v;
        }
        else if (!strcmp(key, "editSlot")) n->editSlot = (uint8_t)v;
        else if (!strcmp(key, "voice")) n->voice = (uint8_t)v;
        else if (!strcmp(key, "language")) n->language = (uint8_t)v;
        else if (!strcmp(key, "beeps")) n->beeps = (uint8_t)v;
        else if (!strcmp(key, "tenSeconds")) n->tenSeconds = (uint8_t)v;
        else if (!strcmp(key, "volume")) n->volume = (uint8_t)v;
        else if (!strcmp(key, "focusMin")) n->focusMin = (uint8_t)v;
        else if (!strcmp(key, "shortMin")) n->shortMin = (uint8_t)v;
        else if (!strcmp(key, "longMin")) n->longMin = (uint8_t)v;
        else if (!strcmp(key, "longEvery")) n->longEvery = (uint8_t)v;
        else if (!strcmp(key, "goal")) n->goal = (uint8_t)v;
        else if (!strcmp(key, "autoStart")) n->autoStart = (uint8_t)v;
        else if (!strcmp(key, "ambient")) n->ambient = (uint8_t)v;
        else if (!strcmp(key, "ambientLevel")) n->ambientLevel = (uint8_t)v;
        else if (!strcmp(key, "ambientInBreaks")) n->ambientInBreaks = (uint8_t)v;
        else if (!strcmp(key, "endVoice")) n->endVoice = (uint8_t)v;
        else if (!strcmp(key, "cWarmup")) p.warmup = (uint16_t)v;
        else if (!strcmp(key, "cWork")) p.work = (uint16_t)v;
        else if (!strcmp(key, "cRest")) p.rest = (uint16_t)v;
        else if (!strcmp(key, "cRounds")) p.rounds = (uint8_t)v;
        else if (!strcmp(key, "cSets")) p.sets = (uint8_t)v;
        else if (!strcmp(key, "cSetRest")) p.setRest = (uint16_t)v;
        else if (!strcmp(key, "cCooldown")) p.cooldown = (uint16_t)v;
        else if (!strcmp(key, "cStyle")) p.style = (uint8_t)v;
        end_Change(n);
        return;
    }
    mtb_Ble_App_Cmd_Reject();
}

// Text from the phone: trimmed, no control characters. False if too long.
static bool clean(const char* in, char* out, size_t size){
    if (!in) return false;
    while (*in == ' ') in++;
    size_t n = strlen(in);
    while (n && (in[n - 1] == ' ' || in[n - 1] == '\n' || in[n - 1] == '\r')) n--;
    if (n >= size) return false;
    for (size_t i = 0; i < n; i++) if ((unsigned char)in[i] < ' ') return false;
    memcpy(out, in, n);
    out[n] = '\0';
    return true;
}

static void cmd_Text(JsonDocument& c){
    Wfc_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    Wfc_Plan_t& p = n->custom[n->editSlot];
    char t[420];
    bool ok = false;
    if (!c["cName"].isNull()){ ok = clean(c["cName"] | "", t, sizeof(p.name)) && t[0]; if (ok) strcpy(p.name, t); }
    else if (!c["cExercises"].isNull()){
        ok = clean(c["cExercises"] | "", t, sizeof(t));
        // Empty takes the workout out of use; else at least one name.
        if (ok && !t[0]){ p.exCount = 0; memset(p.ex, 0, sizeof(p.ex)); if (n->activity == WFC_PRESETS + n->editSlot) n->activity = 1; }
        else ok = ok && wfc_Parse_Exercises(t, p);
    }
    else if (!c["task"].isNull()){ ok = clean(c["task"] | "", t, sizeof(n->task)); if (ok) strcpy(n->task, t); }
    if (!ok){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }
    end_Change(n);
}

static void cmd_Reset(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } resetRequested = true; }

// The knob ------------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1 && b.count <= 2) clicksRequested = (uint8_t)b.count;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// The app -------------------------------------------------------------------------------------------------------------------
struct Run_t {
    uint8_t screen;
    bool paused;
    // A workout.
    Wfc_Plan_t plan;
    Wfc_Phase_t* phases;
    int count, index;
    uint32_t endMs, pausedLeft, totalSeconds;
    uint32_t activeMs;                  // time spent going (not paused)
    uint32_t lastMs;
    int lastTick;
    bool saidTen, saidHalf;
    // Focus.
    uint8_t fPhase, inCycle;
    bool waiting;
    uint32_t fSeconds;
    uint32_t focusMs;                   // of the current focus part, going
    uint32_t doneUntil;
};

static void say_Cue(uint8_t cue, const char* text, int number){
    if (!settings.voice) return;
    char words[200];
    wfc_Cue(words, sizeof(words), settings.language, cue, text, number);
    wfc_Audio_Say(words, wfc_Language_Code(settings.language));
}

static bool last_Work(const Run_t& r, int index){
    for (int i = index + 1; i < r.count; i++) if (r.phases[i].type == WFC_WORK) return false;
    return true;
}

static const char* ex_Name(const Run_t& r, uint8_t ex){ return r.plan.exCount ? r.plan.ex[ex % r.plan.exCount] : ""; }

// The cue and tone for the phase that starts.
static void phase_Start(Run_t& r){
    const Wfc_Phase_t& p = r.phases[r.index];
    r.saidTen = r.saidHalf = false;
    r.lastTick = -1;
    const bool stretch = r.plan.style == WFC_STRETCH;
    switch (p.type){
        case WFC_WARMUP: wfc_Audio_Tone(WFC_TONE_REST, settings.volume); say_Cue(WFC_CUE_WARMUP, nullptr, 0); break;
        case WFC_WORK:
            wfc_Audio_Tone(WFC_TONE_GO, settings.volume);
            say_Cue(stretch ? WFC_CUE_HOLD : last_Work(r, r.index) && r.plan.rounds * r.plan.sets > 1 ? WFC_CUE_LAST : WFC_CUE_GO, ex_Name(r, p.ex), 0);
            break;
        case WFC_REST: wfc_Audio_Tone(WFC_TONE_REST, settings.volume); say_Cue(stretch ? WFC_CUE_SWITCH_NEXT : WFC_CUE_REST_NEXT, ex_Name(r, p.ex), 0); break;
        case WFC_SET_REST: wfc_Audio_Tone(WFC_TONE_REST, settings.volume); say_Cue(WFC_CUE_SET_DONE, nullptr, p.set); break;
        case WFC_COOLDOWN: wfc_Audio_Tone(WFC_TONE_REST, settings.volume); say_Cue(WFC_CUE_COOLDOWN, nullptr, 0); break;
    }
}

static uint32_t total_Left(const Run_t& r, uint32_t leftMs){
    uint32_t s = (leftMs + 999) / 1000;
    for (int i = r.index + 1; i < r.count; i++) s += r.phases[i].seconds;
    return s;
}

static void focus_Ambient(const Run_t& r){
    const bool on = r.screen == WFC_SCR_FOCUS && !r.paused && !r.waiting && (r.fPhase == WFC_F_FOCUS || settings.ambientInBreaks);
    wfc_Audio_Ambient(on ? settings.ambient : (uint8_t)WFC_AMB_OFF, settings.ambientLevel);
}

static uint32_t focus_Seconds(uint8_t phase){
    return 60u * (phase == WFC_F_FOCUS ? settings.focusMin : phase == WFC_F_SHORT ? settings.shortMin : settings.longMin);
}

static void set_Now(const Run_t& r, uint32_t ms){
    Now_t n = {};
    n.screen = r.screen;
    n.paused = r.paused;
    n.waiting = r.waiting;
    char clock[16];
    if (r.screen == WFC_SCR_WORKOUT && r.count){
        const Wfc_Phase_t& p = r.phases[r.index];
        const uint32_t left = r.paused ? r.pausedLeft : (r.endMs > ms ? r.endMs - ms : 0);
        wfc_Clock(clock, sizeof(clock), (left + 999) / 1000);
        snprintf(n.title, sizeof(n.title), "%s", r.plan.name);
        const char* ex = p.type == WFC_WORK || p.type == WFC_REST || p.type == WFC_SET_REST ? ex_Name(r, p.ex) : "";
        int k = snprintf(n.detail, sizeof(n.detail), "%s%s%s%s: %s left", wfc_Phase_Name(p.type, r.plan.style), ex[0] ? (p.type == WFC_WORK ? ", " : ", next ") : "",
                         ex, r.paused ? " (paused)" : "", clock);
        if (p.round && k > 0 && (size_t)k < sizeof(n.detail)) snprintf(n.detail + k, sizeof(n.detail) - k, ". Round %u of %u", p.round, r.plan.rounds);
    } else if (r.screen == WFC_SCR_FOCUS){
        const uint32_t left = r.waiting ? r.fSeconds * 1000 : r.paused ? r.pausedLeft : (r.endMs > ms ? r.endMs - ms : 0);
        wfc_Clock(clock, sizeof(clock), (left + 999) / 1000);
        snprintf(n.title, sizeof(n.title), "%s", r.fPhase == WFC_F_FOCUS ? "Focus" : r.fPhase == WFC_F_SHORT ? "Short break" : "Long break");
        snprintf(n.detail, sizeof(n.detail), "%s%s left%s", r.waiting ? "Waiting for a click on Pixlpal: " : "", clock, r.paused ? " (paused)" : "");
    }
    portENTER_CRITICAL(&requestLock);
    nowShown = n;
    portEXIT_CRITICAL(&requestLock);
}

static void workoutFocus_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Start, cmd_Pause, cmd_Skip, cmd_Stop, cmd_Number, cmd_Text, cmd_Reset);
    THIS_APP->mtb_App_Init();

    if (!read_Settings(settings)) mtb_Write_Nvs_Struct(WFC_NVS_KEY, &settings, sizeof(settings));
    memset(&wfcLog, 0, sizeof(wfcLog));
    mtb_Read_Nvs_Struct(WFC_LOG_KEY, &wfcLog, sizeof(wfcLog));
    if (wfcLog.magic != WFC_SETTINGS_MAGIC) wfc_Log_Clear(wfcLog);
    settingsReceived = false;
    resetRequested = false;
    startRequested = -1;
    pauseRequested = false;
    skipRequested = false;
    stopRequested = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    Run_t* r = (Run_t*)heap_caps_calloc(1, sizeof(Run_t), MALLOC_CAP_SPIRAM);
    Wfc_View_t* v = (Wfc_View_t*)heap_caps_calloc(1, sizeof(Wfc_View_t), MALLOC_CAP_SPIRAM);
    if (r) r->phases = (Wfc_Phase_t*)heap_caps_calloc(WFC_PHASES_MAX, sizeof(Wfc_Phase_t), MALLOC_CAP_SPIRAM);
    if (!r || !v || !r->phases || !wfc_Audio_Start()){
        if (r) heap_caps_free(r->phases);
        heap_caps_free(r); heap_caps_free(v);
        mtb_Delete_This_App(THIS_APP);
        return;
    }
    appOpen = true;
    r->screen = WFC_SCR_HOME;
    uint8_t selected = settings.activity;
    bool redraw = true, phoneDirty = true, logDirty = false, settingsDirty = false;
    uint32_t phoneMs = 0, blinkMs = 0, lastSecond = 0;
    bool blink = false;

    auto stop_All = [&](){ wfc_Audio_Hush(); wfc_Audio_Ambient(WFC_AMB_OFF, 0); };

    // Starting something: a workout's timeline, or focus.
    auto start = [&](uint8_t activity, uint32_t ms){
        stop_All();
        r->paused = false;
        if (activity == WFC_FOCUS){
            r->screen = WFC_SCR_FOCUS;
            r->fPhase = WFC_F_FOCUS;
            r->inCycle = 0;
            r->waiting = false;
            r->fSeconds = focus_Seconds(WFC_F_FOCUS);
            r->endMs = ms + r->fSeconds * 1000;
            r->focusMs = 0;
            r->lastMs = ms;
            wfc_Audio_Tone(WFC_TONE_CHIME, settings.volume);
            if (settings.endVoice) say_Cue(WFC_CUE_FOCUS, settings.task, 0);
            return;
        }
        if (!wfc_Plan(settings, activity, r->plan)) return;
        r->count = wfc_Phases(r->plan, r->phases, WFC_PHASES_MAX);
        if (!r->count) return;
        r->screen = WFC_SCR_WORKOUT;
        r->index = 0;
        r->totalSeconds = wfc_Total_Seconds(r->phases, r->count);
        r->endMs = ms + r->phases[0].seconds * 1000u;
        r->activeMs = 0;
        r->lastMs = ms;
        phase_Start(*r);
    };

    // The end of a workout (finished or stopped): the log, and the screen that says so.
    auto end_Workout = [&](bool finished, uint32_t ms, uint32_t today){
        const uint32_t seconds = r->activeMs / 1000;
        const bool counts = finished || seconds * 10 >= r->totalSeconds * 6;       // most of it done counts for the streak
        if (today && seconds >= 30){ wfc_Log_Workout(wfcLog, today, seconds, counts); logDirty = true; }
        char a[16];
        wfc_Clock(a, sizeof(a), seconds);
        snprintf(v->doneTitle, sizeof(v->doneTitle), finished ? "Workout done!" : "Stopped");
        // The work intervals done: all of them, or those before the one stopped in.
        int exercises = 0;
        for (int i = 0; i < (finished ? r->count : r->index); i++) if (r->phases[i].type == WFC_WORK) exercises++;
        snprintf(v->doneLine1, sizeof(v->doneLine1), "%s, %d interval%s", a, exercises, exercises == 1 ? "" : "s");
        snprintf(v->doneLine2, sizeof(v->doneLine2), "%s", r->plan.name);
        if (finished){ wfc_Audio_Tone(WFC_TONE_DONE, settings.volume); say_Cue(WFC_CUE_DONE, nullptr, 0); }
        else stop_All();
        r->screen = WFC_SCR_DONE;
        r->doneUntil = ms + 120000;
    };

    // Focus: stopping counts the minutes done (a session only if finished).
    auto end_Focus_Part = [&](bool finished, uint32_t ms, uint32_t today){
        const uint32_t minutes = r->focusMs / 60000;
        if (r->fPhase == WFC_F_FOCUS && today && (minutes || finished)){
            wfc_Log_Focus(wfcLog, today, finished ? r->fSeconds / 60 : minutes, finished);
            logDirty = true;
        }
        r->focusMs = 0;
        (void)ms;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        const uint32_t today = now > 1700000000u ? local_Day(now) : 0;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            settings = received;
            settingsReceived = false;
            portEXIT_CRITICAL(&requestLock);
            settingsDirty = redraw = phoneDirty = true;
            selected = settings.activity;
            if (r->screen == WFC_SCR_FOCUS) focus_Ambient(*r);
        }
        if (resetRequested){ resetRequested = false; wfc_Log_Clear(wfcLog); logDirty = redraw = phoneDirty = true; }
        // Time going on (for the log), only while not paused or waiting.
        const uint32_t step = ms - r->lastMs;
        r->lastMs = ms;
        if (!r->paused){
            if (r->screen == WFC_SCR_WORKOUT) r->activeMs += step;
            if (r->screen == WFC_SCR_FOCUS && !r->waiting && r->fPhase == WFC_F_FOCUS) r->focusMs += step;
        }

        // The knob and the phone, as actions.
        uint8_t clicks = clicksRequested;
        if (clicks) clicksRequested = 0;
        bool hold = longPressRequested;
        longPressRequested = false;
        bool pause = pauseRequested || clicks == 1, skip = skipRequested || clicks == 2, stop = stopRequested || hold;
        pauseRequested = false;
        skipRequested = false;
        stopRequested = false;
        const int8_t startWanted = startRequested;
        if (startWanted >= 0){ startRequested = -1; start((uint8_t)startWanted, ms); pause = skip = stop = false; redraw = phoneDirty = true; }
        const int t = turns;
        if (t) turns = 0;

        switch (r->screen){
            case WFC_SCR_HOME: {
                if (t){
                    uint8_t list[WFC_ACTIVITIES];
                    const int n = wfc_Home_List(settings, list, WFC_ACTIVITIES);
                    int i = 0;
                    for (int k = 0; k < n; k++) if (list[k] == selected) i = k;
                    i = ((i + t) % n + n) % n;
                    selected = list[i];
                    redraw = true;
                }
                if (clicks == 1){ start(selected, ms); if (settings.activity != selected){ settings.activity = selected; settingsDirty = true; } redraw = phoneDirty = true; }
                else if (hold){ r->screen = WFC_SCR_WEEK; redraw = true; }
                break;
            }
            case WFC_SCR_WEEK:
            case WFC_SCR_DONE:
                if (clicks || hold || (r->screen == WFC_SCR_DONE && (int32_t)(ms - r->doneUntil) >= 0)){ r->screen = WFC_SCR_HOME; redraw = phoneDirty = true; }
                if (t) mtb_Brightness_Control(t > 0 ? ROT_CLOCKWISE : ROT_COUNTERCLOCKWISE);
                break;
            case WFC_SCR_WORKOUT: {
                if (t) mtb_Brightness_Control(t > 0 ? ROT_CLOCKWISE : ROT_COUNTERCLOCKWISE);
                if (stop){ end_Workout(false, ms, today); redraw = phoneDirty = true; break; }
                if (pause){
                    if (r->paused){ r->endMs = ms + r->pausedLeft; r->paused = false; }
                    else { r->pausedLeft = r->endMs > ms ? r->endMs - ms : 0; r->paused = true; wfc_Audio_Hush(); }
                    redraw = phoneDirty = true;
                }
                if (r->paused) break;
                const Wfc_Phase_t& p = r->phases[r->index];
                const int32_t leftMs = (int32_t)(r->endMs - ms);
                // Cues inside a work phase: halfway, then 10 seconds (said early: speech takes a moment to arrive).
                if (p.type == WFC_WORK && settings.tenSeconds){
                    if (!r->saidHalf && p.seconds >= 40 && leftMs <= (int32_t)p.seconds * 500 && leftMs > 14000){ r->saidHalf = true; say_Cue(WFC_CUE_HALF, nullptr, 0); }
                    if (!r->saidTen && p.seconds >= 20 && leftMs <= 12000 && leftMs > 8000){
                        r->saidTen = true;
                        say_Cue(last_Work(*r, r->index) && r->plan.rounds * r->plan.sets > 1 ? WFC_CUE_TEN_LAST : WFC_CUE_TEN, nullptr, 0);
                    }
                }
                // 3, 2, 1.
                const int sec = leftMs > 0 ? (leftMs + 999) / 1000 : 0;
                if (settings.beeps && sec >= 1 && sec <= 3 && sec != r->lastTick){ r->lastTick = sec; if (!wfc_Audio_Speaking()) wfc_Audio_Tone(WFC_TONE_TICK, settings.volume); }
                if (leftMs <= 0 || skip){
                    if (skip) wfc_Audio_Hush();
                    if (r->index + 1 >= r->count){ end_Workout(true, ms, today); redraw = phoneDirty = true; break; }
                    r->index++;
                    // From the planned end (no drift), or from now after a skip.
                    r->endMs = (skip ? ms : r->endMs) + r->phases[r->index].seconds * 1000u;
                    phase_Start(*r);
                    redraw = phoneDirty = true;
                }
                break;
            }
            case WFC_SCR_FOCUS: {
                if (t){
                    if (settings.ambient != WFC_AMB_OFF && !r->paused && !r->waiting){
                        const int lv = settings.ambientLevel + t;
                        settings.ambientLevel = (uint8_t)(lv < 1 ? 1 : lv > 10 ? 10 : lv);
                        settingsDirty = phoneDirty = true;
                        focus_Ambient(*r);
                    } else mtb_Brightness_Control(t > 0 ? ROT_CLOCKWISE : ROT_COUNTERCLOCKWISE);
                }
                if (stop){
                    end_Focus_Part(false, ms, today);
                    stop_All();
                    r->screen = WFC_SCR_HOME;
                    redraw = phoneDirty = true;
                    break;
                }
                if (r->waiting){
                    if (pause || skip){
                        r->waiting = false;
                        r->endMs = ms + r->fSeconds * 1000;
                        if (r->fPhase == WFC_F_FOCUS && settings.endVoice) say_Cue(WFC_CUE_FOCUS, settings.task, 0);
                        focus_Ambient(*r);
                        redraw = phoneDirty = true;
                    }
                    break;
                }
                if (pause){
                    if (r->paused){ r->endMs = ms + r->pausedLeft; r->paused = false; }
                    else { r->pausedLeft = r->endMs > ms ? r->endMs - ms : 0; r->paused = true; }
                    focus_Ambient(*r);
                    redraw = phoneDirty = true;
                }
                if (r->paused) break;
                if ((int32_t)(r->endMs - ms) <= 0 || skip){
                    // The part is over: the next one, with a chime (and words).
                    const bool finished = !skip;
                    const uint8_t was = r->fPhase;
                    end_Focus_Part(finished, ms, today);
                    if (was == WFC_F_FOCUS){
                        r->inCycle++;
                        const Wfc_Day_t* d = today ? wfc_Log_Find(wfcLog, today) : nullptr;
                        const bool goal = finished && d && d->sessions == settings.goal;
                        r->fPhase = r->inCycle >= settings.longEvery ? WFC_F_LONG : WFC_F_SHORT;
                        if (r->fPhase == WFC_F_LONG) r->inCycle = 0;
                        wfc_Audio_Tone(goal ? WFC_TONE_GOAL : WFC_TONE_CHIME, settings.volume);
                        if (settings.endVoice) say_Cue(goal ? WFC_CUE_GOAL : r->fPhase == WFC_F_LONG ? WFC_CUE_LONG : WFC_CUE_SHORT, nullptr, 0);
                    } else {
                        r->fPhase = WFC_F_FOCUS;
                        wfc_Audio_Tone(WFC_TONE_CHIME, settings.volume);
                        if (settings.endVoice && settings.autoStart) say_Cue(WFC_CUE_BACK, nullptr, 0);
                    }
                    r->fSeconds = focus_Seconds(r->fPhase);
                    r->waiting = !settings.autoStart;
                    r->endMs = ms + r->fSeconds * 1000;
                    focus_Ambient(*r);
                    redraw = phoneDirty = true;
                }
                break;
            }
        }

        // Each second (twice for the blink): the countdown.
        if (ms - blinkMs >= 500){ blinkMs = ms; blink = !blink; if (r->screen == WFC_SCR_WORKOUT || r->screen == WFC_SCR_FOCUS) redraw = true; }
        if (now != lastSecond){ lastSecond = now; if (r->screen != WFC_SCR_HOME || now % 30 == 0) redraw = true; if (r->screen == WFC_SCR_WORKOUT || r->screen == WFC_SCR_FOCUS) phoneDirty = true; }

        if (redraw){
            redraw = false;
            v->settings = &settings;
            v->log = &wfcLog;
            v->now = now;
            v->today = today;
            v->screen = r->screen;
            v->paused = r->paused;
            v->blink = blink;
            v->selected = selected;
            v->plan = &r->plan;
            v->phases = r->phases;
            v->count = r->count;
            v->index = r->index;
            const uint32_t left = r->paused ? r->pausedLeft : (r->endMs > ms ? r->endMs - ms : 0);
            v->leftMs = left;
            v->totalLeft = r->screen == WFC_SCR_WORKOUT ? total_Left(*r, left) : 0;
            v->totalSeconds = r->totalSeconds;
            v->focusPhase = r->fPhase;
            v->inCycle = r->inCycle;
            v->focusLeftMs = r->waiting ? r->fSeconds * 1000 : left;
            v->focusSeconds = r->fSeconds;
            v->waiting = r->waiting;
            wfc_Draw(*v);
        }
        if (settingsDirty){ settingsDirty = false; mtb_Write_Nvs_Struct(WFC_NVS_KEY, &settings, sizeof(settings)); }
        if (logDirty){ logDirty = false; mtb_Write_Nvs_Struct(WFC_LOG_KEY, &wfcLog, sizeof(wfcLog)); phoneDirty = true; }
        if (phoneDirty && ms - phoneMs > 1000){ phoneDirty = false; phoneMs = ms; set_Now(*r, ms); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(20);
    }
    // Leaving in the middle: what was done still counts.
    const uint32_t ms = millis(), now = (uint32_t)time(nullptr);
    const uint32_t today = now > 1700000000u ? local_Day(now) : 0;
    if (r->screen == WFC_SCR_WORKOUT) end_Workout(false, ms, today);
    else if (r->screen == WFC_SCR_FOCUS) end_Focus_Part(false, ms, today);
    if (logDirty) mtb_Write_Nvs_Struct(WFC_LOG_KEY, &wfcLog, sizeof(wfcLog));
    if (settingsDirty) mtb_Write_Nvs_Struct(WFC_NVS_KEY, &settings, sizeof(settings));
    appOpen = false;
    wfc_Audio_Stop();
    heap_caps_free(r->phases);
    heap_caps_free(r);
    heap_caps_free(v);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------------
static void wfc_Values(JsonObject values){
    Wfc_Settings_t* s = (Wfc_Settings_t*)heap_caps_malloc(sizeof(Wfc_Settings_t), MALLOC_CAP_SPIRAM);
    Wfc_Log_t* log = (Wfc_Log_t*)heap_caps_calloc(1, sizeof(Wfc_Log_t), MALLOC_CAP_SPIRAM);
    if (!s || !log){ heap_caps_free(s); heap_caps_free(log); return; }
    Now_t n = {};
    const bool open = appOpen;
    if (open){
        portENTER_CRITICAL(&requestLock);
        *s = settingsReceived ? received : settings;
        *log = wfcLog;
        n = nowShown;
        portEXIT_CRITICAL(&requestLock);
    } else {
        read_Settings(*s);
        mtb_Read_Nvs_Struct(WFC_LOG_KEY, log, sizeof(Wfc_Log_t));
        if (log->magic != WFC_SETTINGS_MAGIC) wfc_Log_Clear(*log);
    }
    static const char* const KEYS[] = {"voice", "language", "beeps", "tenSeconds", "volume", "focusMin", "shortMin", "longMin", "longEvery",
                                       "goal", "autoStart", "ambient", "ambientLevel", "ambientInBreaks", "endVoice"};
    const uint8_t vals[] = {s->voice, s->language, s->beeps, s->tenSeconds, s->volume, s->focusMin, s->shortMin, s->longMin, s->longEvery,
                            s->goal, s->autoStart, s->ambient, s->ambientLevel, s->ambientInBreaks, s->endVoice};
    for (size_t i = 0; i < sizeof(vals); i++) values[KEYS[i]] = vals[i];
    values["activity"] = s->activity;
    values["editSlot"] = s->editSlot;
    values["task"] = s->task;
    const Wfc_Plan_t& p = s->custom[s->editSlot];
    values["cName"] = p.name;
    char t[420];
    wfc_Join_Exercises(p, t, sizeof(t));
    values["cExercises"] = t;
    values["cUsed"] = wfc_Custom_Used(p) ? 1 : 0;
    values["cWarmup"] = p.warmup;
    values["cWork"] = p.work;
    values["cRest"] = p.rest;
    values["cRounds"] = p.rounds;
    values["cSets"] = p.sets;
    values["cSetRest"] = p.setRest;
    values["cCooldown"] = p.cooldown;
    values["cStyle"] = p.style;
    values["running"] = open && (n.screen == WFC_SCR_WORKOUT || n.screen == WFC_SCR_FOCUS) ? 1 : 0;
    // Each custom workout's name for the pickers.
    for (int i = 0; i < WFC_CUSTOM; i++){
        char key[12];
        snprintf(key, sizeof(key), "custom%d", i + 1);
        values[key] = wfc_Custom_Used(s->custom[i]) ? s->custom[i].name : "";
    }

    // Now.
    JsonArray rows = values["now"].to<JsonArray>();
    JsonObject o = rows.add<JsonObject>();
    if (!open){ o["label"] = "Pixlpal"; o["value"] = "Open Workout & Focus on Pixlpal to start from here"; o["state"] = "info"; }
    else if (n.screen == WFC_SCR_WORKOUT || n.screen == WFC_SCR_FOCUS){
        o["label"] = n.title;
        o["value"] = n.detail;
        o["state"] = n.paused || n.waiting ? "warn" : "ok";
    } else {
        o["label"] = "Ready";
        o["value"] = wfc_Activity_Name(*s, s->activity);
        o["state"] = "info";
    }
    // Today and the streaks.
    const uint32_t now = (uint32_t)time(nullptr);
    const uint32_t today = now > 1700000000u ? local_Day(now) : 0;
    const Wfc_Day_t* d = today ? wfc_Log_Find(*log, today) : nullptr;
    JsonArray day = values["today"].to<JsonArray>();
    o = day.add<JsonObject>();
    o["label"] = "Workouts today";
    snprintf(t, sizeof(t), "%u (%u min)", d ? d->workouts : 0, d ? d->workoutMin : 0);
    o["value"] = t;
    o["state"] = d && d->workouts ? "ok" : "info";
    o = day.add<JsonObject>();
    o["label"] = "Focus today";
    snprintf(t, sizeof(t), "%u of %u sessions, %u min", d ? d->sessions : 0, s->goal, d ? d->focusMin : 0);
    o["value"] = t;
    o["state"] = d && d->sessions >= s->goal ? "ok" : "info";
    const uint16_t move = wfc_Streak(log->lastWorkoutDay, log->workoutStreak, today), focus = wfc_Streak(log->lastFocusDay, log->focusStreak, today);
    o = day.add<JsonObject>();
    o["label"] = "Move streak";
    snprintf(t, sizeof(t), "%u day%s (best %u)", move, move == 1 ? "" : "s", log->bestWorkoutStreak);
    o["value"] = t;
    o["state"] = move ? "ok" : "off";
    o = day.add<JsonObject>();
    o["label"] = "Focus streak";
    snprintf(t, sizeof(t), "%u day%s (best %u)", focus, focus == 1 ? "" : "s", log->bestFocusStreak);
    o["value"] = t;
    o["state"] = focus ? "ok" : "off";
    // The week.
    JsonArray wk = values["week"].to<JsonArray>();
    for (int i = 6; i >= 0 && today; i--){
        const uint32_t dayNo = today - (uint32_t)i;
        const Wfc_Day_t* e = wfc_Log_Find(*log, dayNo);
        const time_t tt = (time_t)(now - (uint32_t)i * 86400u);
        struct tm lt;
        localtime_r(&tt, &lt);
        char label[24];
        strftime(label, sizeof(label), "%a %d %b", &lt);
        o = wk.add<JsonObject>();
        o["label"] = label;
        snprintf(t, sizeof(t), "%u min moving, %u min focus%s", e ? e->workoutMin : 0, e ? e->focusMin : 0, e && e->sessions >= s->goal ? " (goal)" : "");
        o["value"] = t;
        o["state"] = e && (e->workouts || e->sessions) ? "ok" : "off";
    }
    heap_caps_free(s);
    heap_caps_free(log);
}
