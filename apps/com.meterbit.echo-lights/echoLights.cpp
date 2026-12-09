/**
 * Echo Lights, ID {19,9} (KIDS, ages 4-12): Pixlpal lights a sequence of pads, each singing its note, and the child
 * repeats it with the knob; each round adds one more. Four levels (3 slow pads to 6 quick ones) that follow how the
 * child does, and Free Play, where the pads are an instrument. Stars and play time are the child's in Kids Learning
 * (one daily limit and bedtime for every kids app).
 *
 * The knob: turn to choose or to move between pads; press to choose or tap a pad; hold to go back (from the menu: who
 * is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "ecl_App.h"
#include "ecl_Mobile_Ui.h"
#include <time.h>
#include <string.h>

EXT_RAM_BSS_ATTR TaskHandle_t echoLights_Task_H = NULL;
static void echoLights_App_Task(void* dApplication);
static void ecl_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *echoLights_App;
Mtb_Applications* echoLights_App_GetInstance() {
    if (!echoLights_App){
        echoLights_App = new Mtb_Applications_StatusBar(echoLights_App_Task, &echoLights_Task_H, "Echo Lights", {19,9}, 8192);
        echoLights_App->mtb_App_Set_Mobile_UI(ECL_UI_MANIFEST, ECL_UI_API, nullptr, ecl_Values);
    }
    return echoLights_App;
}
MTB_REGISTER_APP(echoLights_App, 19, 9)

EXT_RAM_BSS_ATTR static Ecl_Settings_t settings;
EXT_RAM_BSS_ATTR static Ecl_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Ecl_Settings_t& s){
    ecl_Settings_Default(s);
    Ecl_Settings_t* saved = (Ecl_Settings_t*)heap_caps_calloc(1, sizeof(Ecl_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(ECL_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == ECL_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    ecl_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Ecl_Settings_t* begin_Change(void){
    Ecl_Settings_t* n = (Ecl_Settings_t*)heap_caps_malloc(sizeof(Ecl_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Ecl_Settings_t* n){
    ecl_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(ECL_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-3, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= ECL_LEVELS && v != ECL_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Ecl_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    end_Change(n);
}

// 1 {"names": 0-2}
static void cmd_Names(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["names"], 0, ECL_NAMES_NOTES, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Ecl_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->names = (uint8_t)v;
    end_Change(n);
}

// 2 {} the best scores start again
static void cmd_Reset(JsonDocument&){
    Ecl_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->best, 0, sizeof(n->best));
    memset(n->games, 0, sizeof(n->games));
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// A pad's note (unless the parent turned sounds off in Kids Learning).
static void pad_Note(const Kk_Session_t& k, uint8_t pads, uint8_t pad, uint16_t ms){
    if (!k.sound) return;
    const Snd_Note_t note[1] = {{ecl_Note(pads, pad), ms}};
    snd_Play(note, 1, 0.4f, false);
}

// The app -------------------------------------------------------------------------------------------------------------
static void echoLights_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Names, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    uint8_t* seq = (uint8_t*)heap_caps_calloc(ECL_SEQ_MAX, 1, MALLOC_CAP_SPIRAM);
    if (!k || !seq){ heap_caps_free(k); heap_caps_free(seq); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    Ecl_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.screen = k->count > 1 ? ECL_SCR_PICK : ECL_SCR_MENU;
    v.pick = k->child;
    v.lit = -1;
    uint8_t showStep = 0;
    bool showOn = false;
    uint32_t phaseMs = 0, litUntil = 0, lastSecond = 0, confettiStart = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % ECL_CHILDREN; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != ECL_BY_AGE ? settings.startLevel : ecl_Level_For_Age(kk_Age(*k));
        return l;
    };
    auto set_Phase = [&](uint8_t phase, uint32_t ms){ v.phase = phase; phaseMs = ms; redraw = true; };
    auto start_Game = [&](uint32_t ms){
        v.level = level_Of();
        v.pads = ecl_Pads(v.level);
        v.length = ecl_Extend(seq, 0, v.pads, rng);
        v.input = 0;
        v.lit = -1;
        v.cursor = v.pads / 2;
        v.showCursor = false;
        v.tries = ecl_Tries(v.level);
        v.screen = ECL_SCR_GAME;
        set_Phase(ECL_READY, ms);
        kk_Say(*k, "Watch and listen!");
    };
    auto end_Game = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.score = (uint8_t)(v.length > 0 ? v.length - 1 : 0);     // the last round was the one missed
        uint8_t& best = settings.best[real][v.level];
        v.newBest = v.score > best;
        if (v.newBest) best = v.score;
        v.best = best;
        v.stars = ecl_Stars(v.score, v.newBest);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.games[real]++;
        const uint8_t next = ecl_Next_Level(v.level, v.score);
        v.levelUp = next > v.level;
        v.levelDown = next < v.level;
        settings.level[real] = next;
        v.level = next;
        dirty = true;
        v.screen = ECL_SCR_RESULT;
        v.lit = -1;
        confettiStart = v.newBest && v.score >= 3 ? ms : 0;
        kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.newBest ? KK_FANFARE : KK_SOFT);
        char t[48];
        if (v.score) snprintf(t, sizeof(t), "You remembered %u in a row!", v.score);
        else snprintf(t, sizeof(t), "Good try! Let's play again.");
        kk_Say(*k, t);
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Ecl_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            portEXIT_CRITICAL(&requestLock);
            // Levels and games played here meanwhile are kept unless the phone reset them.
            for (int i = 0; i < ECL_CHILDREN; i++){
                if (settings.level[i] != 0xFF) settings.level[i] = keep.level[i];
                if (settings.games[i]) settings.games[i] = keep.games[i];
            }
            dirty = redraw = true;
        }
        if (v.screen == ECL_SCR_MENU) v.level = level_Of();
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == ECL_SCR_GAME || v.screen == ECL_SCR_RESULT || v.screen == ECL_SCR_FREE;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = ECL_SCR_STOP; v.lit = -1; kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case ECL_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; v.screen = ECL_SCR_MENU; redraw = true; }
                break;
            case ECL_SCR_MENU:
                if (t){ v.menu ^= 1; redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = ECL_SCR_STOP; redraw = true; }
                    else if (v.menu == 0) start_Game(ms);
                    else {
                        v.level = level_Of();
                        v.pads = ecl_Pads(v.level) < 4 ? 4 : ecl_Pads(v.level);
                        v.cursor = 0;
                        v.showCursor = true;
                        v.lit = -1;
                        v.screen = ECL_SCR_FREE;
                        redraw = true;
                    }
                }
                if (hold && k->count > 1){ v.screen = ECL_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case ECL_SCR_GAME:
                if (hold){ snd_Stop(); v.screen = ECL_SCR_MENU; v.lit = -1; redraw = true; break; }
                switch (v.phase){
                    case ECL_READY:
                        if (ms - phaseMs >= (v.length == 1 ? 1400u : 700u)){ showStep = 0; showOn = false; v.showCursor = false; set_Phase(ECL_SHOW, ms); }
                        break;
                    case ECL_SHOW: {
                        // Each pad: lit with its note for a while, then a short dark pause.
                        const uint16_t on = ecl_On_Ms(v.level, v.length), gap = ecl_Gap_Ms(v.level, v.length);
                        if (!showOn && ms - phaseMs >= gap){
                            v.lit = (int8_t)seq[showStep];
                            pad_Note(*k, v.pads, seq[showStep], on);
                            showOn = true; phaseMs = ms; redraw = true;
                        } else if (showOn && ms - phaseMs >= on){
                            v.lit = -1; showOn = false; phaseMs = ms; redraw = true;
                            if (++showStep >= v.length){ v.input = 0; v.showCursor = true; set_Phase(ECL_TURN, ms); }
                        }
                        break;
                    }
                    case ECL_TURN:
                        if (litUntil && ms >= litUntil){ litUntil = 0; v.lit = -1; redraw = true; }
                        if (t){ v.cursor = (uint8_t)((v.cursor + v.pads * 4 + t) % v.pads); redraw = true; }
                        if (click){
                            v.lit = (int8_t)v.cursor;
                            litUntil = ms + 260;
                            redraw = true;
                            if (v.cursor == seq[v.input]){
                                pad_Note(*k, v.pads, v.cursor, 260);
                                if (++v.input >= v.length){ litUntil = 0; set_Phase(ECL_GOOD, ms); }
                            } else {
                                kk_Sound(*k, KK_OOPS);
                                if (v.tries) v.tries--;
                                litUntil = 0;
                                v.showCursor = false;
                                set_Phase(ECL_FAIL, ms);
                            }
                        }
                        break;
                    case ECL_GOOD:
                        // The last pad tapped stays lit a moment, then a cheer between rounds.
                        if (v.lit >= 0 && ms - phaseMs >= 300){ v.lit = -1; redraw = true; if (v.length % 5 == 0) kk_Sound(*k, KK_YAY); }
                        if (ms - phaseMs >= 900){
                            if (v.length >= ECL_SEQ_MAX){ v.length++; end_Game(ms); break; }     // remembered them all
                            v.length = ecl_Extend(seq, v.length, v.pads, rng);
                            v.showCursor = false;
                            set_Phase(ECL_READY, ms);
                        }
                        break;
                    default: {   // ECL_FAIL: the pad it should have been flashes three times
                        const uint32_t since = ms - phaseMs;
                        const int8_t want = (since / 250) % 2 == 1 ? (int8_t)seq[v.input] : -1;
                        if (since < 1700 && want != v.lit){ v.lit = want; redraw = true; }
                        if (since >= 1900){
                            // A try left: the same sequence again. None: the game ends.
                            if (v.tries){ v.input = 0; v.lit = -1; set_Phase(ECL_READY, ms); }
                            else end_Game(ms);
                        }
                        break;
                    }
                }
                break;
            case ECL_SCR_FREE:
                if (litUntil && ms >= litUntil){ litUntil = 0; v.lit = -1; redraw = true; }
                if (hold){ v.screen = ECL_SCR_MENU; v.lit = -1; redraw = true; break; }
                if (t){ v.cursor = (uint8_t)((v.cursor + v.pads * 4 + t) % v.pads); redraw = true; }
                if (click){ v.lit = (int8_t)v.cursor; litUntil = ms + 300; pad_Note(*k, v.pads, v.cursor, 300); redraw = true; }
                break;
            case ECL_SCR_RESULT:
                if (click){ start_Game(ms); }
                if (hold){ v.screen = ECL_SCR_MENU; redraw = true; }
                if (confettiStart && ms - confettiStart < 2500) redraw = true;
                break;
            case ECL_SCR_STOP:
                if (click || hold){ v.screen = ECL_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == ECL_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;

        if (redraw){ redraw = false; ecl_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(ECL_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    snd_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(ECL_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(seq);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void ecl_Values(JsonObject values){
    Ecl_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    values["names"] = s->names;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[96];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % ECL_CHILDREN;
        const uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != ECL_BY_AGE ? s->startLevel : ecl_Level_For_Age(k.ages[c]));
        if (s->games[real]){
            uint8_t top = 0, at = 0;
            for (int l = 0; l < ECL_LEVELS; l++) if (s->best[real][l] && l >= at){ at = (uint8_t)l; top = s->best[real][l]; }
            snprintf(t, sizeof(t), "Level %u (%s), best %u at %s, %u games", lv + 1, ecl_Level_Name(lv), top, ecl_Level_Name(at), s->games[real]);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, ecl_Level_Name(lv));
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
