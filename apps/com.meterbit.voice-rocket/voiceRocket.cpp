/**
 * Voice Rocket, ID {19,22} (KIDS, ages 4-12): the louder the child sings, hums or shouts, the higher a pixel rocket
 * flies. Launch (about 3 seconds of noise lifts it off, then it climbs through the sky to space), Fly (steer between
 * clouds by voice, catching stars) and the Quiet Challenge (keep it on its pad by being quiet, with a breathing
 * circle). Each game first listens to the room for a moment, so the rocket follows the child and not the room.
 * Only the loudness (pxl_mic_level, permission "micLevel") is used: nothing is recorded or sent. Stars and play time
 * are the child's in Kids Learning (one daily limit and bedtime for every kids app).
 *
 * The knob: turn to choose, press to start, hold to go back (from the menu: who is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_audio_meter.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "vrk_App.h"
#include "vrk_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <math.h>

EXT_RAM_BSS_ATTR TaskHandle_t voiceRocket_Task_H = NULL;
static void voiceRocket_App_Task(void* dApplication);
static void vrk_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *voiceRocket_App;
Mtb_Applications* voiceRocket_App_GetInstance() {
    if (!voiceRocket_App){
        voiceRocket_App = new Mtb_Applications_StatusBar(voiceRocket_App_Task, &voiceRocket_Task_H, "Voice Rocket", {19,22}, 8192);
        voiceRocket_App->mtb_App_Set_Mobile_UI(VRK_UI_MANIFEST, VRK_UI_API, nullptr, vrk_Values);
    }
    return voiceRocket_App;
}
MTB_REGISTER_APP(voiceRocket_App, 19, 22)

EXT_RAM_BSS_ATTR static Vrk_Settings_t settings;
EXT_RAM_BSS_ATTR static Vrk_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, resetReceived = false, appOpen = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

#define CALIBRATE_MS 2500
#define CALIBRATE_SAMPLES 48
#define DEAF_MS 700                             // the microphone hears our own sounds: ignore it this long after one

static void read_Settings(Vrk_Settings_t& s){
    vrk_Settings_Default(s);
    Vrk_Settings_t* saved = (Vrk_Settings_t*)heap_caps_calloc(1, sizeof(Vrk_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(VRK_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == VRK_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    vrk_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Vrk_Settings_t* begin_Change(void){
    Vrk_Settings_t* n = (Vrk_Settings_t*)heap_caps_malloc(sizeof(Vrk_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Vrk_Settings_t* n){
    vrk_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(VRK_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"voice": 0-2}
static void cmd_Voice(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["voice"], 0, VRK_VOICE_LOUD, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Vrk_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->voice = (uint8_t)v;
    end_Change(n);
}
// 1 {"quietSeconds": 10, 20, 30 or 60}
static void cmd_Quiet(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["quietSeconds"], 10, 60, v) || (v != 10 && v != 20 && v != 30 && v != 60)){ mtb_Ble_App_Cmd_Reject(); return; }
    Vrk_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->quietSeconds = (uint8_t)v;
    end_Change(n);
}
// 2 {"speed": 0-2, or 255 by age}
static void cmd_Speed(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["speed"], 0, 255, v) || (v >= VRK_SPEEDS && v != VRK_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Vrk_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->speed = (uint8_t)v;
    end_Change(n);
}
// 3 {} the bests start again (the stars in Kids Learning stay)
static void cmd_Reset(JsonDocument&){
    Vrk_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->launches, 0, sizeof(n->launches));
    memset(n->bestLaunch, 0, sizeof(n->bestLaunch));
    memset(n->flyBest, 0, sizeof(n->flyBest));
    memset(n->flyGames, 0, sizeof(n->flyGames));
    memset(n->quietWins, 0, sizeof(n->quietWins));
    if (appOpen) resetReceived = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// The app -------------------------------------------------------------------------------------------------------------
static void voiceRocket_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Voice, cmd_Quiet, cmd_Speed, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = resetReceived = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Vrk_Gate_t* gates = (Vrk_Gate_t*)heap_caps_calloc(VRK_GATES, sizeof(Vrk_Gate_t), MALLOC_CAP_SPIRAM);
    float* samples = (float*)heap_caps_calloc(CALIBRATE_SAMPLES, sizeof(float), MALLOC_CAP_SPIRAM);
    if (!k || !gates || !samples){ heap_caps_free(k); heap_caps_free(gates); heap_caps_free(samples); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    Vrk_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.gates = gates;
    v.screen = k->count > 1 ? VRK_SCR_PICK : VRK_SCR_MENU;
    v.pick = k->child;

    bool micStarted = false, micOk = false, heard = false;
    float db = 0, quietDb = 40.0f;
    int sampleCount = 0;
    uint32_t phaseMs = 0, lastSample = 0, deafUntil = 0, lastSecond = 0, lastMs = millis(), lastDraw = 0, confettiStart = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % VRK_CHILDREN; };
    auto sound = [&](uint8_t s, uint32_t ms){ kk_Sound(*k, s); deafUntil = ms + DEAF_MS; };
    auto speed_Of = [&]() -> uint8_t { return settings.speed != VRK_BY_AGE ? settings.speed : vrk_Speed_For_Age(kk_Age(*k)); };

    // Every game starts by listening to the room.
    auto start_Game = [&](uint8_t mode, uint32_t ms){
        v.mode = mode;
        if (!micStarted){ micStarted = true; micOk = mtb_Audio_Meter_Start(); }
        if (!micOk){ v.screen = VRK_SCR_NO_MIC; redraw = true; return; }
        sampleCount = 0;
        heard = false;
        v.calibrate = 0;
        v.lift = 0;
        v.screen = VRK_SCR_CALIBRATE;
        phaseMs = ms;
        redraw = true;
    };
    auto begin_Play = [&](uint32_t ms){
        v.fuel = 0; v.flying = false; v.altitude = 0; v.flightMs = 0;
        v.quietMs = 0; v.hover = 0; v.noisy = false;
        v.travelled = 0; v.passed = 0; v.caught = 0; v.bumps = 0; v.blinkUntil = 0;
        v.rocketY = VRK_FLY_BOTTOM - 8;
        if (v.mode == VRK_FLY){
            const uint8_t sp = speed_Of();
            const int gap = vrk_Gap(sp);
            int centre = VRK_FLY_BOTTOM - gap / 2;
            for (int i = 0; i < VRK_GATES; i++){
                centre = vrk_Next_Gap(centre, VRK_FLY_TOP, VRK_FLY_BOTTOM, gap, rng);
                gates[i].x = 270.0f + i * VRK_GATE_EVERY;
                gates[i].centre = (int16_t)centre;
                gates[i].gap = (int16_t)gap;
                gates[i].star = true;
                gates[i].caught = gates[i].bumped = false;
            }
            v.gateCount = VRK_GATES;
            v.screen = VRK_SCR_FLY;
        } else v.screen = v.mode == VRK_LAUNCH ? VRK_SCR_LAUNCH : VRK_SCR_QUIET;
        phaseMs = ms;
        redraw = true;
    };
    auto finish = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.newBest = false;
        if (v.mode == VRK_LAUNCH){
            const uint16_t tenths = (uint16_t)(v.flightMs / 100 > 65000 ? 65000 : v.flightMs / 100);
            uint16_t& best = settings.bestLaunch[real];
            v.newBest = best == 0 || tenths < best;
            if (v.newBest) best = tenths;
            v.best = best;
            v.stars = vrk_Launch_Stars(v.newBest && settings.launches[real] > 0);
            settings.launches[real]++;
            kk_Say(*k, "You reached space!");
        } else if (v.mode == VRK_FLY){
            uint8_t& best = settings.flyBest[real];
            v.newBest = v.caught > best;
            if (v.newBest) best = v.caught;
            v.best = best;
            v.stars = vrk_Fly_Stars(v.caught, v.newBest);
            settings.flyGames[real]++;
            char t[48];
            snprintf(t, sizeof(t), "You caught %u star%s!", v.caught, v.caught == 1 ? "" : "s");
            kk_Say(*k, t);
        } else {
            v.stars = vrk_Quiet_Stars(settings.quietSeconds);
            settings.quietWins[real]++;
            kk_Say(*k, "So calm! Well done.");
        }
        if (v.stars) kk_Add_Stars(*k, v.stars);
        dirty = true;
        v.screen = VRK_SCR_RESULT;
        confettiStart = v.mode == VRK_QUIET ? 0 : ms;
        sound(v.mode == VRK_QUIET ? KK_YAY : KK_FANFARE, ms);
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        uint32_t dt = ms - lastMs;
        if (dt > 100) dt = 100;                         // after a pause, don't jump
        lastMs = ms;
        v.ms = ms;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Vrk_Settings_t keep = settings;
            const bool reset = resetReceived;
            settings = received;
            settingsReceived = resetReceived = false;
            portEXIT_CRITICAL(&requestLock);
            // What the children did here meanwhile is kept unless the phone reset it.
            if (!reset){
                memcpy(settings.launches, keep.launches, sizeof(settings.launches));
                memcpy(settings.bestLaunch, keep.bestLaunch, sizeof(settings.bestLaunch));
                memcpy(settings.flyBest, keep.flyBest, sizeof(settings.flyBest));
                memcpy(settings.flyGames, keep.flyGames, sizeof(settings.flyGames));
                memcpy(settings.quietWins, keep.quietWins, sizeof(settings.quietWins));
            }
            dirty = redraw = true;
        }
        const bool playingNow = v.screen >= VRK_SCR_CALIBRATE && v.screen <= VRK_SCR_RESULT;
        if (now != lastSecond){
            lastSecond = now;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = VRK_SCR_STOP; sound(KK_SOFT, ms); redraw = true; }
            }
        }

        // The voice: the room's loudness, as a lift of 0-1 over the quiet measured.
        if (micStarted && micOk){
            float d;
            if (mtb_Audio_Meter_Read(&d)){ db = d; heard = true; }
            const bool listening = v.screen >= VRK_SCR_LAUNCH && v.screen <= VRK_SCR_QUIET;
            const float target = listening && (int32_t)(ms - deafUntil) >= 0 ? vrk_Lift(db, quietDb, settings.voice) : 0;
            v.lift = vrk_Smooth(v.lift, target, dt);
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case VRK_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; v.screen = VRK_SCR_MENU; redraw = true; }
                break;
            case VRK_SCR_MENU:
                if (t){ v.menu = (uint8_t)((v.menu + 3 + (t > 0 ? 1 : -1)) % 3); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = VRK_SCR_STOP; redraw = true; }
                    else start_Game(v.menu, ms);
                }
                if (hold && k->count > 1){ v.screen = VRK_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case VRK_SCR_CALIBRATE:
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; break; }
                if (heard && ms - lastSample >= 50 && sampleCount < CALIBRATE_SAMPLES && ms - phaseMs >= 300){
                    lastSample = ms;
                    samples[sampleCount++] = db;
                }
                v.calibrate = (float)(ms - phaseMs) / CALIBRATE_MS;
                if (v.calibrate > 1) v.calibrate = 1;
                if (ms - phaseMs >= CALIBRATE_MS){
                    if (sampleCount >= 5){ quietDb = vrk_Quiet_Level(samples, sampleCount); begin_Play(ms); }
                    else if (ms - phaseMs >= CALIBRATE_MS + 1500){ v.screen = VRK_SCR_NO_MIC; redraw = true; }
                }
                break;
            case VRK_SCR_LAUNCH:
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; break; }
                if (!v.flying){
                    v.fuel = vrk_Fuel(v.fuel, v.lift, dt);
                    if (v.fuel >= 1.0f){ v.flying = true; v.flightMs = 0; sound(KK_LEVEL_UP, ms); }
                } else {
                    v.flightMs += dt;
                    v.altitude += vrk_Climb(v.lift) * dt / 1000.0f;
                    if (v.altitude >= VRK_SPACE){ v.altitude = VRK_SPACE; finish(ms); }
                }
                break;
            case VRK_SCR_FLY: {
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; break; }
                const float move = vrk_Scroll(speed_Of()) * dt / 1000.0f;
                v.travelled += move;
                // Louder is higher; the rocket glides to where the voice puts it.
                const float lo = VRK_FLY_BOTTOM - 8, hi = VRK_FLY_TOP + 8;
                const float want = lo - v.lift * (lo - hi);
                v.rocketY += (want - v.rocketY) * (1.0f - expf(-(float)dt / 140.0f));
                for (int i = 0; i < VRK_GATES; i++){
                    Vrk_Gate_t& g = gates[i];
                    const float before = g.x;
                    g.x -= move;
                    const float sx = g.x + VRK_GATE_W / 2.0f;
                    if (g.star && !g.caught && fabsf(sx - VRK_ROCKET_X) < 12 && fabsf(v.rocketY - g.centre) < 11){
                        g.caught = true; v.caught++;
                        sound(KK_CLICK, ms);
                    }
                    // A bump: the rocket blinks, the cloud fades. No harm done.
                    const bool over = g.x < VRK_ROCKET_X + 18 && g.x + VRK_GATE_W > VRK_ROCKET_X - 11;
                    if (over && !g.bumped && ms >= v.blinkUntil &&
                        (v.rocketY - 5 < g.centre - g.gap / 2 || v.rocketY + 5 > g.centre + g.gap / 2)){
                        g.bumped = true; v.bumps++; v.blinkUntil = ms + 1000;
                        sound(KK_OOPS, ms);
                    }
                    if (before + VRK_GATE_W >= VRK_ROCKET_X - 11 && g.x + VRK_GATE_W < VRK_ROCKET_X - 11) v.passed++;
                }
                if (gates[VRK_GATES - 1].x < -40) finish(ms);
                break;
            }
            case VRK_SCR_QUIET: {
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; break; }
                v.noisy = v.lift > vrk_Quiet_Limit();
                const float want = v.noisy ? v.lift * 30.0f : 0;
                v.hover += (want - v.hover) * (1.0f - expf(-(float)dt / 300.0f));
                if (!v.noisy) v.quietMs += dt;
                if (v.quietMs >= settings.quietSeconds * 1000.0f) finish(ms);
                break;
            }
            case VRK_SCR_RESULT:
                if (click) start_Game(v.mode, ms);
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; }
                break;
            case VRK_SCR_NO_MIC:
                if (click){ micStarted = false; start_Game(v.mode, ms); }
                if (hold){ v.screen = VRK_SCR_MENU; redraw = true; }
                break;
            case VRK_SCR_STOP:
                if (click || hold){ v.screen = VRK_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = v.screen == VRK_SCR_RESULT && confettiStart && ms - confettiStart < 2600 ? ms - confettiStart + 1 : 0;

        const bool moving = v.screen != VRK_SCR_PICK && v.screen != VRK_SCR_STOP && v.screen != VRK_SCR_NO_MIC &&
                            (v.screen != VRK_SCR_RESULT || v.confettiMs);
        const uint32_t every = v.screen == VRK_SCR_MENU ? 80 : 33;
        if (redraw || (moving && ms - lastDraw >= every)){ redraw = false; lastDraw = ms; vrk_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(VRK_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    snd_Stop();
    mtb_Audio_Meter_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(VRK_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(gates);
    heap_caps_free(samples);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void vrk_Values(JsonObject values){
    Vrk_Settings_t* s = begin_Change();
    if (!s) return;
    values["voice"] = s->voice;
    values["quietSeconds"] = s->quietSeconds;
    values["speed"] = s->speed;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[110];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % VRK_CHILDREN;
        if (s->launches[real] || s->flyGames[real] || s->quietWins[real]){
            char launch[32] = "no trip to space yet";
            if (s->bestLaunch[real]) snprintf(launch, sizeof(launch), "space in %u.%u s at best", s->bestLaunch[real] / 10, s->bestLaunch[real] % 10);
            snprintf(t, sizeof(t), "%s, best flight %u stars, %u quiet challenges done", launch, s->flyBest[real], s->quietWins[real]);
        } else snprintf(t, sizeof(t), "Not played yet");
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
