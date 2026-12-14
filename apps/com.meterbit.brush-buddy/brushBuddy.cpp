/**
 * Brush Buddy, ID {19,13} (KIDS, ages 3-10): a tooth-brushing timer. Buddy, a friendly monster, opens wide and shows
 * which part of the mouth to brush: the time (2 minutes, or 1 or 3) is split into top left, top right, bottom left and
 * bottom right, with a chime and a spoken cue at each change, a happy tune or soft ticks meanwhile, and a celebration
 * and a star at the end. Each child's mornings and evenings are kept for the week, with a streak of full days.
 * Stars are the child's in Kids Learning. Brushing is a routine, not play: its time doesn't count toward the daily
 * limit, and bedtime doesn't stop it (as Sleep Trainer).
 *
 * The knob: turn to choose, press to choose; while brushing press to pause, hold to stop; hold at the menu for who is
 * brushing.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "bru_App.h"
#include "bru_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

EXT_RAM_BSS_ATTR TaskHandle_t brushBuddy_Task_H = NULL;
static void brushBuddy_App_Task(void* dApplication);
static void bru_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *brushBuddy_App;
Mtb_Applications* brushBuddy_App_GetInstance() {
    if (!brushBuddy_App){
        brushBuddy_App = new Mtb_Applications_StatusBar(brushBuddy_App_Task, &brushBuddy_Task_H, "Brush Buddy", {19,13}, 8192);
        brushBuddy_App->mtb_App_Set_Mobile_UI(BRU_UI_MANIFEST, BRU_UI_API, nullptr, bru_Values);
    }
    return brushBuddy_App;
}
MTB_REGISTER_APP(brushBuddy_App, 19, 13)

#define BRU_TIME_KNOWN 1700000000u

EXT_RAM_BSS_ATTR static Bru_Settings_t settings;
EXT_RAM_BSS_ATTR static Bru_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, chartsReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t brushing = -1;           // the child brushing, for the phone

static void read_Settings(Bru_Settings_t& s){
    bru_Settings_Default(s);
    Bru_Settings_t* saved = (Bru_Settings_t*)heap_caps_calloc(1, sizeof(Bru_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(BRU_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == BRU_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    bru_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Bru_Settings_t* begin_Change(void){
    Bru_Settings_t* n = (Bru_Settings_t*)heap_caps_malloc(sizeof(Bru_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Bru_Settings_t* n){
    bru_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(BRU_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}
static void set_Byte(JsonDocument& c, const char* key, long lo, long hi, size_t offset){
    long v;
    if (!mtb_Kit_Json_Range(c[key], lo, hi, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Bru_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    ((uint8_t*)n)[offset] = (uint8_t)v;
    end_Change(n);
}
static void cmd_Minutes(JsonDocument& c){ set_Byte(c, "minutes", 1, 3, offsetof(Bru_Settings_t, minutes)); }        // 0
static void cmd_Cues(JsonDocument& c){ set_Byte(c, "cues", 0, 1, offsetof(Bru_Settings_t, cues)); }                  // 1
static void cmd_Backing(JsonDocument& c){ set_Byte(c, "backing", 0, BRU_MUSIC, offsetof(Bru_Settings_t, backing)); } // 2
static void cmd_Reset(JsonDocument&){                                                                                 // 3
    Bru_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->rec, 0, sizeof(n->rec));
    if (appOpen) chartsReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Sounds ---------------------------------------------------------------------------------------------------------------
#define C5 523.25f
#define D5 587.33f
#define E5 659.25f
#define F5 698.46f
#define G5 783.99f
#define A5 880.00f
#define B5 987.77f
#define C6 1046.50f
#define D6 1174.66f
#define E6 1318.51f
#define G6 1567.98f

// An original, bouncy brushing tune in two phrases that take turns.
static const Snd_Note_t TUNE_A[] = {
    {C5, 180}, {E5, 180}, {G5, 180}, {E5, 180}, {F5, 180}, {A5, 180}, {G5, 360},
    {E5, 180}, {G5, 180}, {C6, 180}, {G5, 180}, {A5, 180}, {G5, 180}, {E5, 360},
    {D5, 180}, {F5, 180}, {A5, 180}, {F5, 180}, {E5, 180}, {G5, 180}, {C6, 360},
    {B5, 180}, {A5, 180}, {G5, 180}, {F5, 180}, {E5, 180}, {D5, 180}, {C5, 360}, {0, 180},
};
static const Snd_Note_t TUNE_B[] = {
    {G5, 180}, {G5, 180}, {A5, 180}, {G5, 180}, {C6, 180}, {B5, 180}, {G5, 360},
    {F5, 180}, {F5, 180}, {G5, 180}, {F5, 180}, {A5, 180}, {G5, 180}, {E5, 360},
    {C5, 180}, {E5, 180}, {G5, 180}, {C6, 180}, {D6, 180}, {C6, 180}, {A5, 360},
    {G5, 180}, {E5, 180}, {F5, 180}, {D5, 180}, {E5, 180}, {D5, 180}, {C5, 360}, {0, 180},
};
static const Snd_Note_t TICK[] = {{1500, 12}};
static const Snd_Note_t NEXT[] = {{C6, 90}, {E6, 90}, {G6, 180}};

// Speech: one waiting at most, said once the sound before it is over ----------------------------------------------
static char sayText[160];
static bool sayWaiting = false;
static uint32_t sayAfter = 0, musicAfter = 0;

static void say(const Kk_Session_t& k, const char* text){
    if (!k.speak || !text || !text[0]) return;
    snprintf(sayText, sizeof(sayText), "%s", text);
    sayWaiting = true;
}
static void say_Pump(const Kk_Session_t& k, uint32_t ms){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    sayWaiting = false;
    kk_Say(k, sayText);
    // Speech begins a moment later and takes about 70 ms a letter; Pixlpal takes one request every 2 s.
    const uint32_t len = (uint32_t)strlen(sayText);
    sayAfter = ms + 2100;
    musicAfter = ms + 1200 + 70 * len;
}

// The app -------------------------------------------------------------------------------------------------------------
static void brushBuddy_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Minutes, cmd_Cues, cmd_Backing, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = chartsReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = musicAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    if (!k){ mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    brushing = (int8_t)k->child;

    Bru_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.screen = k->count > 1 ? BRU_SCR_PICK : BRU_SCR_MENU;
    v.pick = k->child;
    uint32_t lastSecond = 0, lastMs = millis(), phaseMs = 0, frameMs = 0, confettiStart = 0, doneMs = 0;
    uint32_t lastTickSecond = 0;
    uint8_t tune = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % BRU_CHILDREN; };
    auto update_Day = [&](uint32_t now){
        v.timeKnown = now > BRU_TIME_KNOWN;
        if (!v.timeKnown) return;
        const time_t t = (time_t)now;
        struct tm lt;
        localtime_r(&t, &lt);
        v.weekday = (uint8_t)lt.tm_wday;
        v.evening = bru_Evening((uint16_t)(lt.tm_hour * 60 + lt.tm_min));
        v.today = kk_Local_Day(now);
    };
    auto start_Brushing = [&](uint32_t ms){
        v.screen = BRU_SCR_BRUSH;
        v.phase = BRU_READY;
        v.countdown = 3;
        v.zone = 0;
        v.elapsedMs = 0;
        v.totalMs = settings.minutes * 60000u;
        phaseMs = ms;
        lastTickSecond = 0;
        tune = 0;
        char t[80];
        snprintf(t, sizeof(t), "Let's brush, %s! Start at the top left.", kk_Name(*k));
        say(*k, t);
        musicAfter = ms + 3000;
        redraw = true;
    };
    auto finish = [&](uint32_t ms, uint32_t now){
        snd_Stop();
        v.screen = BRU_SCR_DONE;
        v.stars = 0;
        v.fullDay = false;
        update_Day(now);
        if (v.timeKnown){
            bool full = false;
            v.stars = bru_Brushed(settings.rec[real_Child()], v.today, v.evening, full);
            v.fullDay = full;
            if (v.stars) kk_Add_Stars(*k, v.stars);
            dirty = true;
        }
        confettiStart = ms;
        doneMs = ms;
        kk_Sound(*k, KK_FANFARE);
        char t[96];
        if (v.fullDay) snprintf(t, sizeof(t), "Well done, %s! Sparkly clean teeth, morning and night!", kk_Name(*k));
        else snprintf(t, sizeof(t), "Well done, %s! Sparkly clean teeth!", kk_Name(*k));
        say(*k, t);
        sayAfter = ms + 1600;                   // after the fanfare
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        const uint32_t dt = ms - lastMs;
        lastMs = ms;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Bru_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = chartsReset;
            chartsReset = false;
            portEXIT_CRITICAL(&requestLock);
            // The charts kept here (a brush meanwhile) stay unless the phone cleared them; a brush going on keeps its time.
            if (!reset) memcpy(settings.rec, keep.rec, sizeof(settings.rec));
            if (v.screen == BRU_SCR_BRUSH) settings.minutes = keep.minutes;
            if (settings.backing != BRU_MUSIC && keep.backing == BRU_MUSIC) snd_Stop();
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            update_Day(now);
            if (v.timeKnown) kk_Tick(*k, false);          // stars saved; brushing time doesn't count
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case BRU_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); brushing = (int8_t)k->child; v.screen = BRU_SCR_MENU; redraw = true; dirty = true; }
                break;
            case BRU_SCR_MENU:
                if (t){ v.menu ^= 1; redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ if (v.menu == 0) start_Brushing(ms); else { v.screen = BRU_SCR_WEEK; redraw = true; } }
                if (hold && k->count > 1){ v.screen = BRU_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case BRU_SCR_BRUSH:
                if (hold){ snd_Stop(); sayWaiting = false; v.screen = BRU_SCR_MENU; redraw = true; break; }
                if (v.phase == BRU_READY){
                    const uint32_t since = ms - phaseMs;
                    const uint8_t c = (uint8_t)(since >= 3000 ? 0 : 3 - since / 1000);
                    if (c != v.countdown){ v.countdown = c; redraw = true; if (c) kk_Sound(*k, KK_CLICK); }
                    if (click || since >= 3000){
                        v.phase = BRU_BRUSHING;
                        v.countdown = 0;
                        if (k->sound) snd_Play(NEXT, 3, 0.35f, false);
                        redraw = true;
                    }
                    break;
                }
                if (click){
                    if (v.phase == BRU_PAUSED){ v.phase = BRU_BRUSHING; musicAfter = ms + 300; }
                    else { v.phase = BRU_PAUSED; snd_Stop(); }
                    kk_Sound(*k, KK_CLICK);
                    redraw = true;
                }
                if (v.phase == BRU_BRUSHING){
                    v.elapsedMs += dt > 200 ? 200 : dt;
                    const uint8_t z = bru_Zone(v.elapsedMs, v.totalMs);
                    if (z >= BRU_ZONES){ finish(ms, now); break; }
                    if (z != v.zone){
                        v.zone = z;
                        snd_Stop();
                        if (k->sound) snd_Play(NEXT, 3, 0.4f, false);
                        if (settings.cues){
                            char s[48];
                            snprintf(s, sizeof(s), z == BRU_ZONES - 1 ? "Last one: %s!" : "Now %s!", bru_Zone_Say(z));
                            say(*k, s);
                        }
                        musicAfter = ms + 900;
                        redraw = true;
                    }
                    // What plays meanwhile (only when the parent left sounds on in Kids Learning).
                    if (k->sound && !sayWaiting && (int32_t)(ms - musicAfter) >= 0){
                        if (settings.backing == BRU_MUSIC && !snd_Busy()){
                            if (tune & 1) snd_Play(TUNE_B, (int)(sizeof(TUNE_B) / sizeof(TUNE_B[0])), 0.22f, false);
                            else snd_Play(TUNE_A, (int)(sizeof(TUNE_A) / sizeof(TUNE_A[0])), 0.22f, false);
                            tune++;
                        } else if (settings.backing == BRU_TICKS){
                            const uint32_t sec = v.elapsedMs / 1000 + 1;
                            if (sec != lastTickSecond){ lastTickSecond = sec; snd_Play(TICK, 1, 0.15f, true); }
                        }
                    }
                }
                break;
            case BRU_SCR_DONE:
                if (click){ v.screen = BRU_SCR_WEEK; redraw = true; }
                if (hold || ms - doneMs > 60000){ v.screen = BRU_SCR_MENU; redraw = true; }
                break;
            default:   // BRU_SCR_WEEK
                if (click || hold){ v.screen = BRU_SCR_MENU; redraw = true; }
                break;
        }
        say_Pump(*k, ms);
        v.confettiMs = v.screen == BRU_SCR_DONE && confettiStart && ms - confettiStart < 3000 ? ms - confettiStart + 1 : 0;
        // Animation: Buddy blinks, scrubs, sparkles.
        if (ms - frameMs >= 50){
            frameMs = ms;
            v.frame++;
            if (v.screen == BRU_SCR_MENU || v.screen == BRU_SCR_BRUSH || v.screen == BRU_SCR_DONE) redraw = true;
        }

        if (redraw){ redraw = false; bru_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(BRU_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    brushing = -1;
    snd_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(BRU_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void bru_Values(JsonObject values){
    Bru_Settings_t* s = begin_Change();
    if (!s) return;
    values["minutes"] = s->minutes;
    values["cues"] = s->cues;
    values["backing"] = s->backing;
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    const uint32_t now = (uint32_t)time(nullptr);
    const bool known = now > BRU_TIME_KNOWN;
    const uint32_t today = known ? kk_Local_Day(now) : 0;
    char t[120];
    for (int c = 0; c < k.count; c++){
        const Bru_Record_t& r = s->rec[k.real[c] % BRU_CHILDREN];
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        if (!known){ o["value"] = "Waiting for the time (Pixlpal needs Wi-Fi once)"; o["state"] = "warn"; continue; }
        const bool am = bru_Done(r, today, 0, false), pm = bru_Done(r, today, 0, true);
        const uint16_t streak = bru_Streak(r, today);
        char st[32] = "";
        if (streak > 1) snprintf(st, sizeof(st), ", %u full days in a row", streak);
        snprintf(t, sizeof(t), "Today: morning %s, evening %s. %u of 14 this week%s", am ? "brushed" : "not yet", pm ? "brushed" : "not yet",
                 bru_Week_Count(r, today), st);
        o["value"] = t;
        o["state"] = brushing == c ? "ok" : (am && pm) ? "ok" : "info";
    }
    heap_caps_free(s);
}
