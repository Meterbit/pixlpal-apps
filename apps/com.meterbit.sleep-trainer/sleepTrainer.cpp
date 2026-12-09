/**
 * Sleep Trainer, ID {19,10} (KIDS, ages 2-7): an "OK to wake" clock for the bedroom. At night a dim red or amber scene
 * (a moon, stars and Dozy asleep) with the panel turned down; a sunrise when it is nearly time; then a bright sun, a
 * chime and "Good morning" with the child's name, and a star for staying in bed. In the day, a friendly clock with the
 * time to bedtime or the nap. Bedtime can start with a lullaby and a calm sound for a while.
 *
 * The knob: press in the morning for the star; at night, a dim reminder that it is still sleeping time. Turning does
 * nothing (so a child can't brighten the panel). Hold: a screen for parents with tonight's settings.
 * The time this app is open doesn't count against Kids Learning's daily limit, and bedtime doesn't stop it.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_device_prefs.h"
#include "snd_Sound.h"
#include "snd_Mix.h"
#include "esp_heap_caps.h"
#include "slt_App.h"
#include "slt_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

EXT_RAM_BSS_ATTR TaskHandle_t sleepTrainer_Task_H = NULL;
static void sleepTrainer_App_Task(void* dApplication);
static void slt_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *sleepTrainer_App;
Mtb_Applications* sleepTrainer_App_GetInstance() {
    if (!sleepTrainer_App){
        sleepTrainer_App = new Mtb_Applications_FullScreen(sleepTrainer_App_Task, &sleepTrainer_Task_H, "Sleep Trainer", {19,10}, 8192);
        sleepTrainer_App->mtb_App_Set_Mobile_UI(SLT_UI_MANIFEST, SLT_UI_API, nullptr, slt_Values);
    }
    return sleepTrainer_App;
}
MTB_REGISTER_APP(sleepTrainer_App, 19, 10)

#define SLT_TIME_KNOWN 1700000000u
#define SLT_TEST_MS    20000u

EXT_RAM_BSS_ATTR static Slt_Settings_t settings;
EXT_RAM_BSS_ATTR static Slt_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, clickRequested = false;
static volatile bool testRequested = false, lullabyRequested = false;
static volatile int turns = 0;

static void read_Settings(Slt_Settings_t& s){
    slt_Settings_Default(s);
    Slt_Settings_t* saved = (Slt_Settings_t*)heap_caps_calloc(1, sizeof(Slt_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(SLT_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == SLT_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    slt_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Slt_Settings_t* begin_Change(void){
    Slt_Settings_t* n = (Slt_Settings_t*)heap_caps_malloc(sizeof(Slt_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Slt_Settings_t* n){
    slt_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(SLT_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// A bed and a wake time: {"<bedKey>": "19:30", "<wakeKey>": "07:00"}.
static void set_Times(JsonDocument& c, const char* bedKey, const char* wakeKey, bool weekend){
    const int bed = slt_Parse_Time(c[bedKey] | ""), wake = slt_Parse_Time(c[wakeKey] | "");
    if (bed < 16 * 60 || wake < 4 * 60 || wake >= 12 * 60){ mtb_Ble_App_Cmd_Reject(); return; }
    Slt_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    if (weekend){ n->bedWeekend = (uint16_t)bed; n->wakeWeekend = (uint16_t)wake; }
    else { n->bedSchool = (uint16_t)bed; n->wakeSchool = (uint16_t)wake; }
    end_Change(n);
}
// A one-number setting {"<key>": lo..hi}.
static void set_Byte(JsonDocument& c, const char* key, long lo, long hi, size_t offset){
    long v;
    if (!mtb_Kit_Json_Range(c[key], lo, hi, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Slt_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    ((uint8_t*)n)[offset] = (uint8_t)v;
    end_Change(n);
}
#define SLT_AT(f) offsetof(Slt_Settings_t, f)

static void cmd_School(JsonDocument& c){ set_Times(c, "bedSchool", "wakeSchool", false); }        // 0
static void cmd_Weekend(JsonDocument& c){ set_Times(c, "bedWeekend", "wakeWeekend", true); }      // 1
static void cmd_Nap(JsonDocument& c){ set_Byte(c, "nap", 0, 1, SLT_AT(napOn)); }                  // 2
static void cmd_Nap_Start(JsonDocument& c){                                                       // 3 {"napStart": "13:00"}
    const int m = slt_Parse_Time(c["napStart"] | "");
    if (m < 9 * 60 || m > 17 * 60){ mtb_Ble_App_Cmd_Reject(); return; }
    Slt_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->napStart = (uint16_t)m;
    end_Change(n);
}
static void cmd_Nap_Minutes(JsonDocument& c){ set_Byte(c, "napMinutes", 15, 180, SLT_AT(napMinutes)); }   // 4
static void cmd_Window(JsonDocument& c){ set_Byte(c, "window", 0, 60, SLT_AT(window)); }                   // 5
static void cmd_Light(JsonDocument& c){ set_Byte(c, "light", 0, 2, SLT_AT(light)); }                       // 6
static void cmd_Light_Level(JsonDocument& c){ set_Byte(c, "lightLevel", 1, 10, SLT_AT(lightLevel)); }      // 7
static void cmd_Brightness(JsonDocument& c){ set_Byte(c, "nightBrightness", 0, 50, SLT_AT(nightBrightness)); } // 8
static void cmd_Lullaby(JsonDocument& c){ set_Byte(c, "lullaby", 0, 1, SLT_AT(lullaby)); }                 // 9
static void cmd_Ambient(JsonDocument& c){ set_Byte(c, "ambient", 0, SND_AMBIENTS - 1, SLT_AT(ambient)); }  // 10
static void cmd_Ambient_Level(JsonDocument& c){ set_Byte(c, "ambientLevel", 1, 10, SLT_AT(ambientLevel)); } // 11
static void cmd_Sound_Minutes(JsonDocument& c){ set_Byte(c, "soundMinutes", 0, 120, SLT_AT(soundMinutes)); } // 12
static void cmd_Speak(JsonDocument& c){ set_Byte(c, "speak", 0, 1, SLT_AT(speak)); }                       // 13
static void cmd_Chime(JsonDocument& c){ set_Byte(c, "chime", 0, 1, SLT_AT(chime)); }                       // 14
static void cmd_Test(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } testRequested = true; }       // 15
static void cmd_Play_Lullaby(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } lullabyRequested = true; } // 16
static void cmd_Choose_Child(JsonDocument&){                                                       // 17
    Slt_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->child = 0xFF;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clickRequested = true;
}
// Only the child picker uses turns: elsewhere they do nothing (the default would change the brightness).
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

// Brahms' Lullaby (Wiegenlied, 1868: public domain), once, slowly.
static const Snd_Note_t LULLABY[] = {
    {E5, 300}, {E5, 300}, {G5, 1200},  {E5, 300}, {E5, 300}, {G5, 1200},
    {E5, 300}, {G5, 300}, {C6, 600}, {B5, 900}, {A5, 300}, {A5, 600}, {G5, 600},
    {D5, 300}, {E5, 300}, {F5, 600}, {D5, 600}, {D5, 300}, {E5, 300}, {F5, 1200},
    {D5, 300}, {F5, 300}, {B5, 300}, {A5, 300}, {G5, 600}, {B5, 600}, {C6, 1500}, {0, 900},
    {C5, 300}, {C5, 300}, {C6, 1200}, {A5, 300}, {F5, 300}, {G5, 1200},
    {E5, 300}, {C5, 300}, {F5, 600}, {G5, 600}, {A5, 600}, {G5, 1200},
    {C5, 300}, {C5, 300}, {C6, 1200}, {A5, 300}, {F5, 300}, {G5, 1200},
    {E5, 300}, {C5, 300}, {F5, 300}, {E5, 300}, {D5, 300}, {C5, 1800},
};
// The morning: an original music-box tune, rising like the sun.
static const Snd_Note_t CHIME[] = {
    {C6, 220}, {E6, 220}, {G6, 440}, {E6, 220}, {D6, 220}, {C6, 440}, {0, 160},
    {G5, 220}, {C6, 220}, {E6, 220}, {D6, 220}, {C6, 220}, {A5, 220}, {G5, 440}, {0, 160},
    {E5, 220}, {G5, 220}, {C6, 220}, {E6, 220}, {G6, 660}, {E6, 220}, {C6, 880},
};

static void play_Lullaby(void){ snd_Mix_Melody(LULLABY, (int)(sizeof(LULLABY) / sizeof(LULLABY[0])), 3, true); }
static void play_Chime(void){ snd_Mix_Melody(CHIME, (int)(sizeof(CHIME) / sizeof(CHIME[0])), 4, false); }

// Brightness: the panel turned down at night. The owner's level is saved first (with "dimmed", so that a restart
// meanwhile puts it back), and put back in the day and when the app closes.
static uint8_t panelSet = 0;                    // the level this app last set, 0 none
static void panel_Level(uint8_t want /*0 the owner's*/){
    if (!want){
        if (settings.dimmed){
            pxl_set_brightness(settings.ownerBrightness ? settings.ownerBrightness : 50);
            settings.dimmed = 0;
            mtb_Write_Nvs_Struct(SLT_NVS_KEY, &settings, sizeof(settings));
        }
        panelSet = 0;
        return;
    }
    if (!settings.dimmed){
        const int owner = pxl_brightness();
        settings.ownerBrightness = (uint8_t)(owner < 1 ? 50 : owner > 100 ? 100 : owner);
        if (want >= settings.ownerBrightness){ panelSet = 0; return; }       // already dimmer than that
        settings.dimmed = 1;
        mtb_Write_Nvs_Struct(SLT_NVS_KEY, &settings, sizeof(settings));
    }
    if (want > settings.ownerBrightness) want = settings.ownerBrightness;
    if (want != panelSet){ pxl_set_brightness(want); panelSet = want; }
}

// Local time ------------------------------------------------------------------------------------------------------------
static bool local_Now(uint8_t& weekday, uint16_t& minute){
    const time_t now = time(nullptr);
    if ((uint32_t)now < SLT_TIME_KNOWN) return false;
    struct tm lt;
    localtime_r(&now, &lt);
    weekday = (uint8_t)lt.tm_wday;
    minute = (uint16_t)(lt.tm_hour * 60 + lt.tm_min);
    return true;
}
// Minutes since this sleep began (bedtime or the nap's start).
static int since_Sleep(const Slt_Settings_t& s, uint8_t weekday, uint16_t minute, bool nap){
    if (nap) return minute - s.napStart;
    if (minute < 12 * 60) return minute + 1440 - slt_Bed(s, (uint8_t)((weekday + 6) % 7));
    return minute - slt_Bed(s, weekday);
}

// The app -------------------------------------------------------------------------------------------------------------
static void sleepTrainer_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_School, cmd_Weekend, cmd_Nap, cmd_Nap_Start, cmd_Nap_Minutes, cmd_Window,
                                       cmd_Light, cmd_Light_Level, cmd_Brightness, cmd_Lullaby, cmd_Ambient, cmd_Ambient_Level);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(12, cmd_Sound_Minutes);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(13, cmd_Speak);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(14, cmd_Chime);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(15, cmd_Test);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(16, cmd_Play_Lullaby);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(17, cmd_Choose_Child);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = testRequested = lullabyRequested = false;
    longPressRequested = clickRequested = false;
    turns = 0;
    panelSet = 0;
    panel_Level(0);                     // Pixlpal restarted while dimmed: the owner's brightness back first
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    if (!k){ mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;

    Slt_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.h24 = mtb_Clock_24h();
    // The child who sleeps here: chosen once (by their place in Kids Learning) and remembered.
    auto find_Child = [&]() -> bool {
        if (k->count <= 1){ kk_Select(*k, 0); return true; }
        for (uint8_t c = 0; c < k->count; c++) if (k->real[c] == settings.child){ kk_Select(*k, c); return true; }
        return false;
    };
    v.screen = find_Child() ? SLT_SCR_MAIN : SLT_SCR_PICK;
    v.pick = 0;

    uint8_t lastPhase = 0xFF;
    bool lastNap = false;
    uint32_t lastSecond = 0, testUntil = 0, noteUntil = 0, infoUntil = 0, confettiStart = 0, soundUntil = 0, frameMs = 0;
    bool ambientOn = false, sayPending = false, redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % SLT_CHILDREN; };
    auto ambient_Off = [&](){ if (ambientOn){ snd_Mix_Ambient(SND_AMB_OFF, 0); ambientOn = false; } soundUntil = 0; };
    auto bedtime_Sounds = [&](uint32_t ms, bool lullaby){
        if (lullaby && settings.lullaby) play_Lullaby();
        if (settings.ambient){
            snd_Mix_Ambient(settings.ambient, settings.ambientLevel);
            ambientOn = true;
            soundUntil = settings.soundMinutes ? ms + settings.soundMinutes * 60000u : 0;
        }
    };
    auto good_Morning = [&](){
        if (settings.chime) play_Chime();
        sayPending = settings.speak != 0;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Slt_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            portEXIT_CRITICAL(&requestLock);
            // What this app keeps for itself stays as it is here.
            memcpy(settings.starDay, keep.starDay, sizeof(settings.starDay));
            memcpy(settings.stayed, keep.stayed, sizeof(settings.stayed));
            settings.ownerBrightness = keep.ownerBrightness;
            settings.dimmed = keep.dimmed;
            if (settings.child == 0xFF && keep.child != 0xFF && k->count > 1){ v.screen = SLT_SCR_PICK; v.pick = k->child; }
            else settings.child = keep.child;
            if (ambientOn){ if (settings.ambient) snd_Mix_Ambient(settings.ambient, settings.ambientLevel); else ambient_Off(); }
            dirty = redraw = true;
        }
        if (testRequested){
            testRequested = false;
            testUntil = ms + SLT_TEST_MS;
            v.test = true;
            v.starToday = false;
            confettiStart = 0;
            if (v.screen != SLT_SCR_PICK) v.screen = SLT_SCR_MAIN;
            good_Morning();
            redraw = true;
        }
        if (lullabyRequested){ lullabyRequested = false; play_Lullaby(); }
        if (v.test && ms >= testUntil){ v.test = false; v.starToday = false; confettiStart = 0; redraw = true; lastSecond = 0; }

        // Each second: where in the day it is, and what changes with it.
        if (now != lastSecond){
            lastSecond = now;
            uint8_t wd; uint16_t minute;
            v.timeKnown = local_Now(wd, minute);
            if (v.timeKnown){
                kk_Tick(*k, false);
                v.weekday = wd;
                const bool minuteChanged = minute != v.minute;
                v.minute = minute;
                v.now = slt_Now(settings, wd, minute);
                const uint8_t phase = v.now.phase;
                if (!v.test){
                    const uint32_t day = kk_Local_Day(now);
                    const bool starNow = k->count && slt_Stayed_Today(settings, real_Child(), day) && phase == SLT_WAKE;
                    if (starNow != v.starToday){ v.starToday = starNow; redraw = true; }
                }
                if (phase != lastPhase || v.now.nap != lastNap){
                    const bool opening = lastPhase == 0xFF;
                    if (phase == SLT_SLEEP){
                        // Bedtime: the lullaby and a calm sound (also when the app is opened in the first half hour).
                        const int since = since_Sleep(settings, wd, minute, v.now.nap);
                        if (!opening || since < 30) bedtime_Sounds(ms, true);
                    } else if (phase == SLT_NEARLY){
                        ambient_Off();
                    } else if (phase == SLT_WAKE){
                        ambient_Off();
                        if (!opening && !v.test && (lastPhase == SLT_SLEEP || lastPhase == SLT_NEARLY)) good_Morning();
                    } else ambient_Off();
                    lastPhase = phase;
                    lastNap = v.now.nap;
                    redraw = true;
                }
                if (soundUntil && ms >= soundUntil) ambient_Off();
                // The panel: turned down for sleeping, rising with the sunrise, the owner's in the day.
                uint8_t want = 0;
                if (!v.test && settings.nightBrightness && v.screen != SLT_SCR_PICK){
                    if (phase == SLT_SLEEP) want = settings.nightBrightness;
                    else if (phase == SLT_NEARLY){
                        const uint8_t owner = settings.dimmed ? settings.ownerBrightness : (uint8_t)pxl_brightness();
                        const int lo = settings.nightBrightness, hi = owner > lo ? owner : lo;
                        want = (uint8_t)(lo + (hi - lo) * v.now.progress / 255);
                        if (want >= hi) want = 0;
                    }
                }
                panel_Level(want);
                if (minuteChanged || phase == SLT_NEARLY) redraw = true;
            } else if (lastPhase != 0xFF){ lastPhase = 0xFF; panel_Level(0); ambient_Off(); redraw = true; }
            else redraw = true;
        }
        if (sayPending && !snd_Mix_Melody_Busy()){
            sayPending = false;
            char t[64];
            snprintf(t, sizeof(t), v.now.nap && !v.test ? "Nap time is over, %s!" : "Good morning %s, it's time to get up!", kk_Name(*k));
            kk_Say(*k, t);
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clickRequested;
        clickRequested = false;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case SLT_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    kk_Select(*k, v.pick);
                    settings.child = k->real[k->child];
                    v.screen = SLT_SCR_MAIN;
                    lastSecond = 0;
                    dirty = redraw = true;
                }
                break;
            case SLT_SCR_MAIN: {
                if (hold){ v.screen = SLT_SCR_INFO; infoUntil = ms + 30000; redraw = true; break; }
                if (!click) break;
                const bool wake = v.test || (v.timeKnown && v.now.phase == SLT_WAKE);
                if (wake && !v.starToday){
                    // The star for staying in bed (once a morning; a test from the phone shows it without giving it).
                    if (!v.test){
                        if (slt_Stayed(settings, real_Child(), kk_Local_Day(now))){ kk_Add_Stars(*k, 1); dirty = true; }
                    }
                    v.starToday = true;
                    confettiStart = ms;
                    snd_Mix_Hush();
                    kk_Sound(*k, KK_FANFARE);
                    char s[48];
                    snprintf(s, sizeof(s), "Well done, %s! Here's your star.", kk_Name(*k));
                    kk_Say(*k, s);
                    redraw = true;
                } else if (!wake && v.timeKnown && (v.now.phase == SLT_SLEEP || v.now.phase == SLT_NEARLY)){
                    v.note = true; noteUntil = ms + 6000; redraw = true;
                }
                break;
            }
            default:   // SLT_SCR_INFO
                if (click || hold || ms >= infoUntil){ v.screen = SLT_SCR_MAIN; redraw = true; }
                break;
        }
        if (v.note && ms >= noteUntil){ v.note = false; redraw = true; }
        v.confettiMs = confettiStart && ms - confettiStart < 3000 ? ms - confettiStart + 1 : 0;
        if (confettiStart && !v.confettiMs){ confettiStart = 0; redraw = true; }
        // Slow movement: the stars and z's at night, the sun's rays and the star in the morning.
        if (ms - frameMs >= 250){
            frameMs = ms;
            v.frame++;
            if (v.screen == SLT_SCR_MAIN && v.timeKnown && v.now.phase != SLT_DAY) redraw = true;
        }
        if (v.confettiMs) redraw = true;

        if (redraw){ redraw = false; slt_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(SLT_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(20);
    }
    appOpen = false;
    snd_Mix_Stop();
    snd_Stop();
    kk_End(*k);
    panel_Level(0);
    mtb_Write_Nvs_Struct(SLT_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void put_Time(JsonObject values, const char* key, uint16_t minute){
    char t[8];
    snprintf(t, sizeof(t), "%02u:%02u", minute / 60, minute % 60);
    values[key] = t;
}

static void slt_Values(JsonObject values){
    Slt_Settings_t* s = begin_Change();
    if (!s) return;
    put_Time(values, "bedSchool", s->bedSchool);
    put_Time(values, "wakeSchool", s->wakeSchool);
    put_Time(values, "bedWeekend", s->bedWeekend);
    put_Time(values, "wakeWeekend", s->wakeWeekend);
    put_Time(values, "napStart", s->napStart);
    values["nap"] = s->napOn;
    values["napMinutes"] = s->napMinutes;
    values["window"] = s->window;
    values["light"] = s->light;
    values["lightLevel"] = s->lightLevel;
    values["nightBrightness"] = s->nightBrightness;
    values["lullaby"] = s->lullaby;
    values["ambient"] = s->ambient;
    values["ambientLevel"] = s->ambientLevel;
    values["soundMinutes"] = s->soundMinutes;
    values["speak"] = s->speak;
    values["chime"] = s->chime;

    JsonArray rows = values["status"].to<JsonArray>();
    char t[96], a[16];
    const bool h24 = mtb_Clock_24h();
    uint8_t wd; uint16_t minute;
    if (local_Now(wd, minute)){
        const Slt_Now_t n = slt_Now(*s, wd, minute);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = "Now";
        switch (n.phase){
            case SLT_SLEEP: slt_Time_Text(a, sizeof(a), n.wakeAt, h24); snprintf(t, sizeof(t), "%s until %s", n.nap ? "Nap" : "Sleeping time", a); break;
            case SLT_NEARLY: slt_Time_Text(a, sizeof(a), n.wakeAt, h24); snprintf(t, sizeof(t), "Nearly time: the sunrise until %s", a); break;
            case SLT_WAKE: snprintf(t, sizeof(t), "%s", n.nap ? "Nap's over" : "Good morning"); break;
            default:
                if (n.minutes >= 60) snprintf(t, sizeof(t), "Day: %s in %d h %d min", n.nextIsNap ? "nap" : "bedtime", n.minutes / 60, n.minutes % 60);
                else snprintf(t, sizeof(t), "Day: %s in %d min", n.nextIsNap ? "nap" : "bedtime", n.minutes);
                break;
        }
        o["value"] = t;
        o["state"] = appOpen ? "ok" : "info";
        // The next morning's wake time: tonight's (after noon) or this morning's still to come.
        const uint8_t night = (uint8_t)(minute < 12 * 60 && minute < slt_Wake(*s, (uint8_t)((wd + 6) % 7)) ? (wd + 6) % 7 : wd);
        uint16_t bed = slt_Bed(*s, night);
        char b[16];
        slt_Time_Text(a, sizeof(a), slt_Wake(*s, night), h24);
        slt_Time_Text(b, sizeof(b), bed, h24);
        snprintf(t, sizeof(t), "Bed %s, OK to wake at %s (%s night)", b, a, slt_Weekend_Night(night) ? "weekend" : "school");
        JsonObject w = rows.add<JsonObject>();
        w["label"] = "Next";
        w["value"] = t;
        w["state"] = "info";
    } else {
        JsonObject o = rows.add<JsonObject>();
        o["label"] = "Now";
        o["value"] = "Waiting for the time (Pixlpal needs Wi-Fi once)";
        o["state"] = "warn";
    }
    // Mornings stayed in bed this week, each child (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    const uint32_t today = kk_Local_Day((uint32_t)time(nullptr));
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % SLT_CHILDREN;
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        const uint8_t n = slt_Stayed_Week(*s, real, today);
        snprintf(t, sizeof(t), "%u of 7 mornings stayed in bed this week%s", n, k.count > 1 && s->child == k.real[c] ? " (sleeps here)" : "");
        o["value"] = t;
        o["state"] = n >= 5 ? "ok" : "info";
    }
    heap_caps_free(s);
}
