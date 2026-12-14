/**
 * Story Spinner, ID {19,15} (KIDS, ages 3-10): three slot-machine reels, who, where and what, each with a little
 * picture, spin and stop on the start of a story ("Once upon a time, a sleepy dragon under the sea found a golden
 * key."), which Pixlpal reads aloud. Then story time: a minute or more for the child to tell the rest, and a star.
 * Simpler words for little ones, longer ones for bigger children. Stars and play time are the child's in Kids Learning
 * (one daily limit and bedtime for every kids app).
 *
 * The knob: press to spin; turn to choose one reel (or all three), and press to spin only that; hold for who is
 * playing (with one child: clear the reels).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "sty_App.h"
#include "sty_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

#define STY_TIME_KNOWN 1700000000u

EXT_RAM_BSS_ATTR TaskHandle_t storySpinner_Task_H = NULL;
static void storySpinner_App_Task(void* dApplication);
static void sty_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *storySpinner_App;
Mtb_Applications* storySpinner_App_GetInstance() {
    if (!storySpinner_App){
        storySpinner_App = new Mtb_Applications_StatusBar(storySpinner_App_Task, &storySpinner_Task_H, "Story Spinner", {19,15}, 8192);
        storySpinner_App->mtb_App_Set_Mobile_UI(STY_UI_MANIFEST, STY_UI_API, nullptr, sty_Values);
    }
    return storySpinner_App;
}
MTB_REGISTER_APP(storySpinner_App, 19, 15)

EXT_RAM_BSS_ATTR static Sty_Settings_t settings;
EXT_RAM_BSS_ATTR static Sty_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Sty_Settings_t& s){
    sty_Settings_Default(s);
    Sty_Settings_t* saved = (Sty_Settings_t*)heap_caps_calloc(1, sizeof(Sty_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(STY_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == STY_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    sty_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Sty_Settings_t* begin_Change(void){
    Sty_Settings_t* n = (Sty_Settings_t*)heap_caps_malloc(sizeof(Sty_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Sty_Settings_t* n){
    sty_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(STY_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}
static void set_Byte(JsonDocument& c, const char* key, long lo, long hi, size_t offset){
    long v;
    if (!mtb_Kit_Json_Range(c[key], lo, hi, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Sty_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    ((uint8_t*)n)[offset] = (uint8_t)v;
    end_Change(n);
}
// 0 {"band": 0, 1 or 255}
static void cmd_Band(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["band"], 0, 255, v) || (v > STY_BIG && v != STY_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    set_Byte(c, "band", 0, 255, offsetof(Sty_Settings_t, band));
}
static void cmd_Speak(JsonDocument& c){ set_Byte(c, "speak", 0, 1, offsetof(Sty_Settings_t, speak)); }                     // 1
static void cmd_Minutes(JsonDocument& c){ set_Byte(c, "storyMinutes", 0, 3, offsetof(Sty_Settings_t, storyMinutes)); }    // 2

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Sounds and speech ---------------------------------------------------------------------------------------------------
static const Snd_Note_t TICK[] = {{1400, 8}};
static const Snd_Note_t CLUNK[] = {{392, 50}, {523, 70}};
static const Snd_Note_t TA_DA[] = {{523, 90}, {659, 90}, {784, 90}, {1047, 220}};

static char sayText[220];
static bool sayWaiting = false;
static uint32_t sayAfter = 0, saidUntil = 0;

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
    const uint32_t gap = 1200 + 70 * (uint32_t)strlen(sayText);
    sayAfter = ms + (gap < 2100 ? 2100 : gap);
    saidUntil = ms + gap;
}

// The app -------------------------------------------------------------------------------------------------------------
static void storySpinner_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Band, cmd_Speak, cmd_Minutes);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = saidUntil = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Sty_View_t* vp = (Sty_View_t*)heap_caps_calloc(1, sizeof(Sty_View_t), MALLOC_CAP_SPIRAM);
    if (!k || !vp){ heap_caps_free(k); heap_caps_free(vp); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    Sty_View_t& v = *vp;
    v.s = &settings;
    v.k = k;
    v.screen = k->count > 1 ? STY_SCR_PICK : STY_SCR_SPIN;
    v.pick = k->child;
    uint32_t spinStart[STY_REELS] = {0}, spinMs[STY_REELS] = {0};
    uint16_t steps[STY_REELS] = {0};
    uint8_t shown[STY_REELS] = {0};
    uint32_t lastSecond = 0, frameMs = 0, lastMs = millis(), tickMs = 0, confettiStart = 0, tellAfter = 0;
    uint8_t starter = 0;
    bool redraw = true, dirty = false, waitingToTell = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % STY_CHILDREN; };
    auto spinning = [&]() -> bool { return v.spinning[0] || v.spinning[1] || v.spinning[2]; };
    auto spin = [&](uint32_t ms, int only /* -1 all */){
        snd_Stop();
        sayWaiting = false;
        v.telling = waitingToTell = false;
        for (uint8_t r = 0; r < STY_REELS; r++){
            if (only >= 0 && r != only) continue;
            if (!v.spun) v.items[r] = (uint8_t)(esp_random() % STY_ITEMS);
            uint8_t target = (uint8_t)(esp_random() % (STY_ITEMS - 1));
            if (target >= v.items[r]) target++;                     // never the same again
            v.from[r] = v.items[r];
            steps[r] = sty_Spin_Steps(v.items[r], target, (uint8_t)(2 + (only >= 0 ? 1 : r)));
            v.items[r] = target;
            v.pos[r] = 0;
            v.spinning[r] = true;
            spinStart[r] = ms;
            spinMs[r] = only >= 0 ? 1600 : 1300 + r * 550;
            shown[r] = v.from[r];
        }
        v.spun = true;
        starter = (uint8_t)(esp_random() % 3);
        settings.spun[real_Child()]++;
        dirty = true;
        redraw = true;
    };
    auto landed = [&](uint32_t ms){
        // All stopped: the story, read aloud, then story time.
        const uint8_t band = sty_Band(settings, kk_Age(*k));
        sty_Story(v.story, sizeof(v.story), v.items, band, starter);
        kk_Sound(*k, KK_YAY);
        sayAfter = ms + 500;
        saidUntil = ms + 500;
        if (settings.speak){
            char t[220];
            if (settings.storyMinutes && strlen(v.story) < 160) snprintf(t, sizeof(t), "%s Now you tell the story!", v.story);
            else snprintf(t, sizeof(t), "%s", v.story);
            say(*k, t);
        }
        if (settings.storyMinutes){ waitingToTell = true; tellAfter = ms + 1500; }
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        const uint32_t dt = ms - lastMs;
        lastMs = ms;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Sty_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            portEXIT_CRITICAL(&requestLock);
            memcpy(settings.spun, keep.spun, sizeof(settings.spun));
            memcpy(settings.told, keep.told, sizeof(settings.told));
            if (v.spun && !spinning()) sty_Story(v.story, sizeof(v.story), v.items, sty_Band(settings, kk_Age(*k)), starter);
            if (!settings.storyMinutes){ v.telling = waitingToTell = false; }
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == STY_SCR_SPIN || v.screen == STY_SCR_TOLD;
            if (now > STY_TIME_KNOWN) kk_Tick(*k, playingNow);
            if (playingNow && now > STY_TIME_KNOWN){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ snd_Stop(); sayWaiting = false; v.telling = waitingToTell = false; v.screen = STY_SCR_STOP; kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case STY_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; v.screen = STY_SCR_SPIN; v.spun = false; v.sel = 0; redraw = true; }
                break;
            case STY_SCR_SPIN:
                if (t){ v.sel = (uint8_t)((v.sel + (STY_REELS + 1) * 4 + t) % (STY_REELS + 1)); kk_Sound(*k, KK_CLICK); redraw = true; }
                if (click && !spinning()){
                    v.stop = now > STY_TIME_KNOWN ? kk_Stop(*k, kk_Local_Minute(now)) : (uint8_t)KK_GO;
                    if (v.stop != KK_GO){ v.screen = STY_SCR_STOP; redraw = true; break; }
                    spin(ms, v.sel && v.spun ? v.sel - 1 : -1);
                }
                if (hold && !spinning()){
                    snd_Stop();
                    sayWaiting = false;
                    v.telling = waitingToTell = false;
                    if (k->count > 1){ v.screen = STY_SCR_PICK; v.pick = k->child; }
                    else { v.spun = false; v.sel = 0; }
                    redraw = true;
                }
                // The reels turning, a tick as each picture passes, a clunk as each one stops.
                if (spinning()){
                    bool tick = false;
                    for (uint8_t r = 0; r < STY_REELS; r++){
                        if (!v.spinning[r]) continue;
                        const uint32_t e = ms - spinStart[r];
                        v.pos[r] = sty_Spin_Position(e, spinMs[r], steps[r]);
                        const uint8_t item = (uint8_t)((v.from[r] + v.pos[r] / 256) % STY_ITEMS);
                        if (item != shown[r]){ shown[r] = item; tick = true; }
                        if (e >= spinMs[r]){ v.spinning[r] = false; if (k->sound) snd_Play(CLUNK, 2, 0.35f, false); tick = false; }
                    }
                    if (tick && k->sound && ms - tickMs >= 45 && !snd_Busy()){ tickMs = ms; snd_Play(TICK, 1, 0.2f, true); }
                    if (!spinning()) landed(ms);
                    redraw = true;
                }
                // Story time: after the story is read, the child tells the rest.
                if (waitingToTell && !sayWaiting && (int32_t)(ms - tellAfter) >= 0 && (int32_t)(ms - saidUntil) >= 0){
                    waitingToTell = false;
                    v.telling = true;
                    v.tellTotalMs = v.tellLeftMs = settings.storyMinutes * 60000u;
                    redraw = true;
                }
                if (v.telling){
                    const uint32_t before = v.tellLeftMs / 1000;
                    v.tellLeftMs = v.tellLeftMs > dt ? v.tellLeftMs - dt : 0;
                    if (v.tellLeftMs / 1000 != before) redraw = true;
                    if (!v.tellLeftMs){
                        v.telling = false;
                        settings.told[real_Child()]++;
                        kk_Add_Stars(*k, 1);
                        dirty = true;
                        v.screen = STY_SCR_TOLD;
                        confettiStart = ms;
                        if (k->sound) snd_Play(TA_DA, 4, 0.4f, false);
                        char s[80];
                        snprintf(s, sizeof(s), "What a story! Well done, %s.", kk_Name(*k));
                        say(*k, s);
                        sayAfter = ms + 900;
                        redraw = true;
                    }
                }
                break;
            case STY_SCR_TOLD:
                if (click || hold){ v.screen = STY_SCR_SPIN; v.sel = 0; redraw = true; }
                break;
            default:   // STY_SCR_STOP
                if (click || hold){ v.screen = STY_SCR_SPIN; redraw = true; }
                break;
        }
        say_Pump(*k, ms);
        v.confettiMs = v.screen == STY_SCR_TOLD && confettiStart && ms - confettiStart < 3000 ? ms - confettiStart + 1 : 0;
        if (ms - frameMs >= 50){
            frameMs = ms;
            v.frame++;
            if ((v.screen == STY_SCR_SPIN && !v.spun) || v.screen == STY_SCR_TOLD) redraw = true;
            if (v.screen == STY_SCR_SPIN && spinning()) redraw = true;
        }

        if (redraw){ redraw = false; sty_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(STY_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    snd_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(STY_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(vp);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void sty_Values(JsonObject values){
    Sty_Settings_t* s = begin_Change();
    if (!s) return;
    values["band"] = s->band;
    values["speak"] = s->speak;
    values["storyMinutes"] = s->storyMinutes;
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[96];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % STY_CHILDREN;
        const uint8_t band = sty_Band(*s, k.ages[c]);
        if (s->spun[real]) snprintf(t, sizeof(t), "%u stories spun, %u told (%s words)", s->spun[real], s->told[real], band == STY_BIG ? "bigger" : "little ones'");
        else snprintf(t, sizeof(t), "No stories yet (%s words)", band == STY_BIG ? "bigger" : "little ones'");
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
