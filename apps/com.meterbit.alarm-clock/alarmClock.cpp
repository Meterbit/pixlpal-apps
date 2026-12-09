/**
 * Alarm Clock, ID {0,5}: a bedside alarm clock that stays open all night. Up to eight alarms, each with its time, days,
 * label, sound (melodies and focus sounds from the mixer, a classic beep, or a radio stream), volume and a fade-up;
 * the time and date spoken when it rings; snooze and stop with the knob; dim red digits at night.
 *
 * The knob: at the clock, turn or press for the alarm list (turn to choose, press for on/off, hold to go back), hold to
 * skip the next alarm (asked first). Ringing: press or turn to snooze, hold to stop. Snoozing: hold to stop.
 *
 * When each alarm is due is alm_Model.cpp (tested on a PC); the screens are alm_Ui.cpp.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_device_prefs.h"
#include "snd_Mix.h"
#include "pixlpal.h"
#include "esp_heap_caps.h"
#include "alm_App.h"
#include "alm_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

#define ALM_CLOCK_VALID_AFTER   1700000000L
#define ALM_UI_SIZE             24576
#define ALM_TEST_MS             30000u
#define ALM_RADIO_WAIT_MS       20000u
#define ALM_SPEECH_WAIT_MS      10000u
#define ALM_MENU_IDLE_MS        20000u
#define ALM_RING_VOLUME_FLOOR   12          // the device volume (0-21) an alarm rings at least at

EXT_RAM_BSS_ATTR TaskHandle_t alarmClock_Task_H = NULL;
static void alarmClock_App_Task(void* dApplication);
static void alm_Values(JsonObject values);

EXT_RAM_BSS_ATTR static char almUi[ALM_UI_SIZE];

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *alarmClock_App;
Mtb_Applications* alarmClock_App_GetInstance() {
    if (!alarmClock_App){
        alarmClock_App = new Mtb_Applications_FullScreen(alarmClock_App_Task, &alarmClock_Task_H, "Alarm Clock", {0,5}, 8192);
        if (!alm_Build_Ui(almUi, sizeof(almUi))) snprintf(almUi, sizeof(almUi), "{\"widgets\":[]}");
        alarmClock_App->mtb_App_Set_Mobile_UI(ALM_UI_MANIFEST, almUi, nullptr, alm_Values);
    }
    return alarmClock_App;
}
MTB_REGISTER_APP(alarmClock_App, 0, 5)

EXT_RAM_BSS_ATTR static Alm_Settings_t settings;
static volatile bool appOpen = false, changed = false, longPressRequested = false, clickRequested = false;
static volatile int turns = 0;
static volatile int8_t testRequested = -1;
// What the phone's status shows while the app is open.
static volatile int8_t ringingNow = -1;
static volatile bool snoozingNow = false;

static void read_Settings(Alm_Settings_t& s){
    alm_Settings_Default(s);
    Alm_Settings_t* saved = (Alm_Settings_t*)heap_caps_calloc(1, sizeof(Alm_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(ALM_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == ALM_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    alm_Settings_Clamp(s);
}
static void save_Settings(void){ mtb_Write_Nvs_Struct(ALM_NVS_KEY, &settings, sizeof(settings)); }

// Phone commands. Pixlpal runs them between the app's frames, so while it is open they change its settings directly.
static Alm_Settings_t* begin_Change(void){
    if (appOpen) return &settings;
    Alm_Settings_t* n = (Alm_Settings_t*)heap_caps_malloc(sizeof(Alm_Settings_t), MALLOC_CAP_SPIRAM);
    if (n) read_Settings(*n);
    return n;
}
static void end_Change(Alm_Settings_t* n){
    alm_Settings_Clamp(*n);
    if (n == &settings){ changed = true; return; }
    mtb_Write_Nvs_Struct(ALM_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}
static void cancel_Change(Alm_Settings_t* n){ if (n && n != &settings) heap_caps_free(n); }

// 0: one or more fields of one alarm, "time3": "06:45" and so on.
static void cmd_Alarm(JsonDocument& c){
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    bool any = false, bad = false;
    char key[16];
    for (int i = 0; i < ALM_COUNT && !bad; i++){
        Alm_Alarm_t& a = n->alarms[i];
        long v;
        snprintf(key, sizeof(key), "on%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 0, 1, v)){ a.on = (uint8_t)v; if (v) a.used = 1; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "time%d", i);
        if (!c[key].isNull()){ const int m = alm_Parse_Time(c[key].as<const char*>()); if (m >= 0){ a.minute = (uint16_t)m; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "days%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 0, ALM_DAYS_MODES - 1, v)){ a.days = (uint8_t)v; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "chosen%d", i);
        if (!c[key].isNull()){ const uint8_t d = alm_Parse_Days(c[key].as<const char*>()); if (d){ a.chosen = d; a.days = ALM_CHOSEN; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "label%d", i);
        if (!c[key].isNull()){
            const char* t = c[key].as<const char*>();
            if (!t) bad = true;
            else { char ascii[ALM_LABEL_LEN]; mtb_Kit_To_Ascii(ascii, sizeof(ascii), t); strncpy(a.label, ascii, ALM_LABEL_LEN - 1); a.label[ALM_LABEL_LEN - 1] = 0; any = true; }
        }
        snprintf(key, sizeof(key), "sound%d", i);
        if (!c[key].isNull()){
            if (!mtb_Kit_Json_Range(c[key], 0, ALM_SOUNDS - 1, v)) bad = true;
            else { a.sound = (uint8_t)v; any = true; }
        }
        snprintf(key, sizeof(key), "url%d", i);
        if (!c[key].isNull()){
            const char* u = c[key].as<const char*>();
            if (!u || !alm_Url_Ok(u)) bad = true;
            else { strncpy(a.url, u, ALM_URL_LEN - 1); a.url[ALM_URL_LEN - 1] = 0; a.sound = ALM_SND_RADIO; any = true; }
        }
        snprintf(key, sizeof(key), "volume%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 1, 10, v)){ a.volume = (uint8_t)v; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "fade%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 0, 5, v)){ a.fade = (uint8_t)v; any = true; } else bad = true; }
    }
    if (bad || !any){ cancel_Change(n); mtb_Ble_App_Cmd_Reject(); return; }
    end_Change(n);
}

// 1 {}: the first free alarm, set to 07:00 on weekdays and on.
static void cmd_Add(JsonDocument&){
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    for (int i = 0; i < ALM_COUNT; i++) if (!n->alarms[i].used){
        alm_Alarm_Default(n->alarms[i]);
        n->alarms[i].used = n->alarms[i].on = 1;
        n->lastRung[i] = 0;
        end_Change(n);
        return;
    }
    cancel_Change(n);
    mtb_Ble_App_Cmd_Reject();       // all eight are in use
}

// 2 {"slot": N}
static void cmd_Delete(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["slot"], 0, ALM_COUNT - 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    alm_Alarm_Default(n->alarms[v]);
    n->lastRung[v] = 0;
    if (n->snoozeUntil && n->snoozeAlarm == v) n->snoozeUntil = 0;
    end_Change(n);
}

// 3 {"snoozeMin": 1-30} and/or {"autoStopMin": 1-60}
static void cmd_Ringing(JsonDocument& c){
    long s = -1, a = -1;
    if (!c["snoozeMin"].isNull() && !mtb_Kit_Json_Range(c["snoozeMin"], 1, 30, s)){ mtb_Ble_App_Cmd_Reject(); return; }
    if (!c["autoStopMin"].isNull() && !mtb_Kit_Json_Range(c["autoStopMin"], 1, 60, a)){ mtb_Ble_App_Cmd_Reject(); return; }
    if (s < 0 && a < 0){ mtb_Ble_App_Cmd_Reject(); return; }
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    if (s >= 0) n->snoozeMin = (uint8_t)s;
    if (a >= 0) n->autoStopMin = (uint8_t)a;
    end_Change(n);
}

// 4 {"night": 1|0} / {"nightFrom", "nightTo"} / {"nightLevel": 1-3}
static void cmd_Night(JsonDocument& c){
    long on = -1, level = -1;
    int from = -1, to = -1;
    if (!c["night"].isNull() && !mtb_Kit_Json_Range(c["night"], 0, 1, on)){ mtb_Ble_App_Cmd_Reject(); return; }
    if (!c["nightLevel"].isNull() && !mtb_Kit_Json_Range(c["nightLevel"], 1, 3, level)){ mtb_Ble_App_Cmd_Reject(); return; }
    if (!c["nightFrom"].isNull() || !c["nightTo"].isNull()){
        from = alm_Parse_Time(c["nightFrom"].as<const char*>());
        to = alm_Parse_Time(c["nightTo"].as<const char*>());
        if (from < 0 || to < 0){ mtb_Ble_App_Cmd_Reject(); return; }
    }
    if (on < 0 && level < 0 && from < 0){ mtb_Ble_App_Cmd_Reject(); return; }
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    if (on >= 0) n->night = (uint8_t)on;
    if (level >= 0) n->nightLevel = (uint8_t)level;
    if (from >= 0){ n->nightFrom = (uint16_t)from; n->nightTo = (uint16_t)to; }
    end_Change(n);
}

// 5 {"speak": 1|0}
static void cmd_Speak(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["speak"], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->speak = (uint8_t)v;
    end_Change(n);
}

// 6 {"slot": N}: ring it now for 30 s (only with the app open).
static void cmd_Test(JsonDocument& c){
    long v;
    if (!appOpen || !mtb_Kit_Json_Range(c["slot"], 0, ALM_COUNT - 1, v) || !settings.alarms[v].used){ mtb_Ble_App_Cmd_Reject(); return; }
    testRequested = (int8_t)v;
}

// 7 {"skip": 1|0}: skip the next alarm, or ring it after all.
static void cmd_Skip(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["skip"], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    const time_t now = time(nullptr);
    if (v && now < ALM_CLOCK_VALID_AFTER){ mtb_Ble_App_Cmd_Reject(); return; }
    Alm_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    if (!v) n->skipAt = 0;
    else {
        struct tm lt;
        localtime_r(&now, &lt);
        uint32_t away, at;
        if (alm_Next(*n, (uint16_t)(lt.tm_hour * 60 + lt.tm_min), (uint8_t)lt.tm_wday, (uint32_t)(now / 60), &away, &at, true) < 0){
            cancel_Change(n); mtb_Ble_App_Cmd_Reject(); return;
        }
        n->skipAt = at;
    }
    end_Change(n);
}

// The knob ----------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clickRequested = true;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// The sounds ---------------------------------------------------------------------------------------------------------
// Original tunes, made for this app. A rest (0 Hz) ends each, so the loop breathes.
static const Snd_Note_t TUNE_SUNRISE[] = {
    {523, 260}, {659, 260}, {784, 260}, {1047, 620}, {0, 240}, {587, 260}, {740, 260}, {880, 260}, {1175, 620}, {0, 240},
    {659, 260}, {831, 260}, {988, 260}, {1319, 900}, {0, 1300}};
static const Snd_Note_t TUNE_MEADOW[] = {
    {1319, 110}, {1568, 110}, {1760, 240}, {0, 120}, {1568, 110}, {1319, 110}, {1175, 340}, {0, 260}, {1047, 170}, {1175, 170},
    {1319, 170}, {1568, 420}, {0, 200}, {2093, 90}, {1760, 90}, {2093, 90}, {1760, 90}, {0, 1100}};
static const Snd_Note_t TUNE_MUSIC_BOX[] = {
    {784, 320}, {659, 320}, {523, 320}, {659, 320}, {784, 320}, {1047, 640}, {988, 320}, {880, 320}, {784, 640}, {0, 320},
    {880, 320}, {784, 320}, {659, 320}, {587, 320}, {523, 960}, {0, 900}};
static const Snd_Note_t TUNE_BEEP[] = {{2000, 110}, {0, 90}, {2000, 110}, {0, 90}, {2000, 110}, {0, 90}, {2000, 110}, {0, 700}};
static const Snd_Note_t TUNE_CHIME[] = {{1047, 420}, {784, 420}, {659, 900}, {0, 200}};

struct Ring_t {
    int8_t idx = -1;
    bool test = false;
    uint32_t startMs = 0;
    uint8_t sound = 0;              // what plays: the alarm's sound, or Sunrise when the radio failed
    bool fallback = false;
    bool spoken = true;             // the words said (or not wanted)
    uint8_t loops = 0;              // melodies queued
    uint8_t ambientLevel = 0;
    uint32_t nextChimeMs = 0;
    // The radio.
    bool radioWaiting = false;      // for the words to end before the stream takes the speakers
    bool radioStarted = false;
    uint32_t radioStartMs = 0, radioCheckMs = 0;
    int deviceVolume = -1;          // what this app set
};
static Ring_t ring;
static int ownerVolume = -1;        // the owner's device volume, put back after ringing

static void set_Device_Volume(int v){
    if (v < 0) v = 0;
    if (v > 21) v = 21;
    if (ownerVolume < 0) ownerVolume = pxl_volume();
    if (v != ring.deviceVolume){ pxl_set_volume(v); ring.deviceVolume = v; }
}
static void restore_Device_Volume(void){
    if (ownerVolume >= 0 && ring.deviceVolume >= 0 && pxl_volume() == ring.deviceVolume) pxl_set_volume(ownerVolume);
    ownerVolume = -1;
    ring.deviceVolume = -1;
}

static void stop_Sounds(void){
    if (ring.radioStarted) pxl_play_stop();
    snd_Mix_Hush();
    snd_Mix_Ambient(SND_AMB_OFF, 0);
    restore_Device_Volume();
}

static void say_Time(const Alm_Alarm_t& a){
    const time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    char t[160];
    alm_Speech((uint16_t)(lt.tm_hour * 60 + lt.tm_min), mtb_Clock_24h(), (uint8_t)lt.tm_wday, (uint8_t)lt.tm_mday, (uint8_t)(lt.tm_mon + 1),
               a.label, t, sizeof(t));
    snd_Mix_Say(t, "en");
}

static void start_Radio(const Alm_Alarm_t& a, uint32_t ms){
    ring.radioWaiting = false;
    const int r = pxl_play_url(a.url);
    if (r < 0){ ring.fallback = true; ring.sound = ALM_SND_SUNRISE; return; }
    ring.radioStarted = true;
    ring.radioStartMs = ring.radioCheckMs = ms;
}

static void start_Ring(int8_t idx, bool test, uint32_t ms){
    stop_Sounds();
    ring = Ring_t();
    ring.idx = idx;
    ring.test = test;
    ring.startMs = ms;
    const Alm_Alarm_t& a = settings.alarms[idx];
    ring.sound = a.sound;
    ring.spoken = !settings.speak;
    if (ring.sound == ALM_SND_RADIO && !alm_Url_Ok(a.url)){ ring.sound = ALM_SND_SUNRISE; ring.fallback = true; }
    ringingNow = idx;
    snoozingNow = false;
    if (ring.sound == ALM_SND_RADIO){
        set_Device_Volume(alm_Volume_At(a, 0) * 21 / 10);
        if (!ring.spoken){ say_Time(a); ring.spoken = true; ring.radioWaiting = true; }
        else start_Radio(a, ms);
    } else {
        // The mixer sets each sound's loudness; the device volume only makes sure it can be heard.
        const int owner = pxl_volume();
        set_Device_Volume(owner < ALM_RING_VOLUME_FLOOR ? ALM_RING_VOLUME_FLOOR : owner);
    }
}

// Keeps the alarm's sound going, rising over its fade.
static void tick_Ring(uint32_t ms){
    const Alm_Alarm_t& a = settings.alarms[ring.idx];
    const uint32_t secs = (ms - ring.startMs) / 1000;
    const uint8_t vol = alm_Volume_At(a, secs);
    if (ring.sound == ALM_SND_RADIO){
        if (ring.radioWaiting){
            if (!snd_Mix_Speaking() || ms - ring.startMs >= ALM_SPEECH_WAIT_MS){ snd_Mix_Hush(); start_Radio(a, ms); }
            return;
        }
        set_Device_Volume(vol * 21 / 10 < 2 ? 2 : vol * 21 / 10);
        if (ms - ring.radioCheckMs >= 1000){
            ring.radioCheckMs = ms;
            pxl_play_t p;
            const int state = pxl_play_status(&p);
            const bool failed = state == PXL_PLAY_FAILED || state == PXL_PLAY_ENDED || state == PXL_PLAY_STOPPED
                             || (state != PXL_PLAY_PLAYING && ms - ring.radioStartMs >= ALM_RADIO_WAIT_MS);
            if (failed){
                pxl_play_stop();
                ring.radioStarted = false;
                ring.fallback = true;
                ring.sound = ALM_SND_SUNRISE;
                const int owner = ownerVolume >= 0 ? ownerVolume : pxl_volume();
                set_Device_Volume(owner < ALM_RING_VOLUME_FLOOR ? ALM_RING_VOLUME_FLOOR : owner);
            }
        }
        return;
    }
    if (ring.sound == ALM_SND_OCEAN || ring.sound == ALM_SND_RAIN){
        if (vol != ring.ambientLevel){ snd_Mix_Ambient(ring.sound == ALM_SND_OCEAN ? SND_AMB_OCEAN : SND_AMB_RAIN, vol); ring.ambientLevel = vol; }
        if (!ring.spoken && secs >= 4 && !snd_Mix_Speaking()){ say_Time(a); ring.spoken = true; ring.nextChimeMs = ms + 15000; }
        // Once fully up, a soft chime now and then, as a focus sound alone may not wake anyone.
        if (secs >= (uint32_t)a.fade * 60 && ms >= ring.nextChimeMs && !snd_Mix_Melody_Busy() && !snd_Mix_Speaking()){
            snd_Mix_Melody(TUNE_CHIME, sizeof(TUNE_CHIME) / sizeof(TUNE_CHIME[0]), vol, true);
            ring.nextChimeMs = ms + 30000;
        }
        return;
    }
    if (snd_Mix_Melody_Busy() || snd_Mix_Speaking()) return;
    if (!ring.spoken && ring.loops >= 1){ say_Time(a); ring.spoken = true; return; }
    const Snd_Note_t* tune = TUNE_SUNRISE;
    int count = sizeof(TUNE_SUNRISE) / sizeof(TUNE_SUNRISE[0]);
    bool soft = true;
    switch (ring.sound){
        case ALM_SND_MEADOW: tune = TUNE_MEADOW; count = sizeof(TUNE_MEADOW) / sizeof(TUNE_MEADOW[0]); soft = false; break;
        case ALM_SND_MUSIC_BOX: tune = TUNE_MUSIC_BOX; count = sizeof(TUNE_MUSIC_BOX) / sizeof(TUNE_MUSIC_BOX[0]); break;
        case ALM_SND_BEEP: tune = TUNE_BEEP; count = sizeof(TUNE_BEEP) / sizeof(TUNE_BEEP[0]); soft = false; break;
        default: break;
    }
    snd_Mix_Melody(tune, count, vol, soft);
    if (ring.loops < 255) ring.loops++;
}

static void end_Ring(void){
    stop_Sounds();
    ring = Ring_t();
    ringingNow = -1;
}

// The app -------------------------------------------------------------------------------------------------------------
static void alarmClock_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Alarm, cmd_Add, cmd_Delete, cmd_Ringing, cmd_Night, cmd_Speak, cmd_Test, cmd_Skip);
    read_Settings(settings);
    appOpen = true;
    changed = longPressRequested = clickRequested = false;
    turns = 0;
    testRequested = -1;
    ringingNow = -1;
    snoozingNow = false;
    ring = Ring_t();
    ownerVolume = -1;
    THIS_APP->mtb_App_Init();

    Alm_View_t v = {};
    v.s = &settings;
    v.screen = ALM_SCR_WAIT;
    v.next = v.missed = v.ringing = -1;
    uint32_t lastSecond = 0, lastInputMs = millis(), lastDrawMs = 0;
    bool redraw = true, dirty = false, timeKnown = false;
    int rows[ALM_COUNT];
    int rowCount = 0;

    auto list_Rows = [&](){ rowCount = 0; for (int i = 0; i < ALM_COUNT; i++) if (settings.alarms[i].used) rows[rowCount++] = i; };
    auto snooze = [&](uint32_t now){
        if (!ring.test){
            settings.snoozeUntil = now + (uint32_t)settings.snoozeMin * 60u;
            settings.snoozeAlarm = (uint8_t)ring.idx;
            dirty = true;
            v.ringing = ring.idx;
            v.screen = ALM_SCR_SNOOZE;
            snoozingNow = true;
        } else v.screen = ALM_SCR_CLOCK;
        end_Ring();
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const time_t nowT = time(nullptr);
        const uint32_t now = (uint32_t)nowT;
        if (changed){ changed = false; dirty = redraw = true; THIS_APP->mtb_App_Push_Mobile_Values(); }

        // The knob.
        const int t = turns;
        turns = 0;
        const bool click = clickRequested, hold = longPressRequested;
        clickRequested = longPressRequested = false;
        const bool input = t || click || hold;
        if (input) lastInputMs = ms;

        timeKnown = nowT >= ALM_CLOCK_VALID_AFTER;
        if (!timeKnown){
            testRequested = -1;
            if (v.screen != ALM_SCR_WAIT){ v.screen = ALM_SCR_WAIT; redraw = true; }
            if (ring.idx >= 0) end_Ring();
        } else {
            struct tm lt;
            localtime_r(&nowT, &lt);
            const uint16_t minute = (uint16_t)(lt.tm_hour * 60 + lt.tm_min);
            const uint8_t weekday = (uint8_t)lt.tm_wday;
            const uint32_t stamp = now / 60;
            if (v.screen == ALM_SCR_WAIT){
                v.screen = ALM_SCR_CLOCK;
                // A snooze from before the app closed: ring on if it is still due, else it was missed.
                if (settings.snoozeUntil && now > settings.snoozeUntil + (uint32_t)settings.autoStopMin * 60u){
                    v.missed = (int8_t)settings.snoozeAlarm;
                    v.missedMinute = settings.alarms[settings.snoozeAlarm % ALM_COUNT].minute;
                    settings.snoozeUntil = 0;
                    dirty = true;
                } else if (settings.snoozeUntil){ v.screen = ALM_SCR_SNOOZE; v.ringing = (int8_t)settings.snoozeAlarm; snoozingNow = true; }
                redraw = true;
            }

            if (now != lastSecond){
                lastSecond = now;
                v.minute = minute; v.second = (uint8_t)lt.tm_sec; v.weekday = weekday;
                v.day = (uint8_t)lt.tm_mday; v.month = (uint8_t)(lt.tm_mon + 1);
                v.h24 = mtb_Clock_24h();
                v.night = settings.night && alm_In_Window(settings.nightFrom, settings.nightTo, minute);
                uint32_t at = 0;
                v.next = (int8_t)alm_Next(settings, minute, weekday, stamp, &v.nextAway, &at);
                v.skipping = settings.skipAt != 0;
                if (v.skipping){
                    const time_t st = (time_t)settings.skipAt * 60;
                    struct tm sl;
                    localtime_r(&st, &sl);
                    v.skipMinute = (uint16_t)(sl.tm_hour * 60 + sl.tm_min);
                    v.skipWeekday = (uint8_t)sl.tm_wday;
                    if (settings.skipAt < stamp){ settings.skipAt = 0; dirty = true; }   // long past (the app was closed)
                }
                if (v.screen == ALM_SCR_SNOOZE) v.snoozeLeft = settings.snoozeUntil > now ? settings.snoozeUntil - now : 0;
                redraw = true;

                // Is an alarm due? A snoozed one first, then this minute's. One due while another rings counts as rung.
                {
                    const bool busy = ring.idx >= 0 && !ring.test;
                    int8_t due = -1;
                    if (!busy && settings.snoozeUntil && now >= settings.snoozeUntil){
                        due = settings.alarms[settings.snoozeAlarm % ALM_COUNT].used ? (int8_t)settings.snoozeAlarm : -1;
                        settings.snoozeUntil = 0;
                        snoozingNow = false;
                        dirty = true;
                    }
                    bool skipped = false;
                    const int d = alm_Take_Due(settings, minute, weekday, stamp, &skipped);
                    if (d >= 0 || skipped) dirty = true;
                    if (due < 0) due = (int8_t)d;
                    if (due >= 0 && !busy){
                        if (ring.test) end_Ring();
                        if (dirty){ save_Settings(); dirty = false; }   // rung, before any sound: a restart won't ring it twice
                        start_Ring(due, false, ms);
                        v.ringing = due;
                        v.missed = -1;
                        v.radioFallback = false;
                        v.screen = ALM_SCR_RING;
                    }
                }
            }

            // A test from the phone.
            if (testRequested >= 0){
                const int8_t i = testRequested;
                testRequested = -1;
                if (ring.idx < 0 && settings.alarms[i].used){
                    start_Ring(i, true, ms);
                    v.ringing = i;
                    v.radioFallback = false;
                    v.screen = ALM_SCR_RING;
                    redraw = true;
                }
            }

            // The ringing alarm deleted from the phone: stop it.
            if (ring.idx >= 0 && !settings.alarms[ring.idx].used){ end_Ring(); v.screen = ALM_SCR_CLOCK; redraw = true; }
            if (v.screen == ALM_SCR_SNOOZE && !settings.snoozeUntil){ v.screen = ALM_SCR_CLOCK; snoozingNow = false; redraw = true; }

            switch (v.screen){
                case ALM_SCR_RING: {
                    tick_Ring(ms);
                    v.radioFallback = ring.fallback;
                    v.animMs = ms - ring.startMs;
                    const uint32_t limit = ring.test ? ALM_TEST_MS : (uint32_t)settings.autoStopMin * 60000u;
                    if (ms - ring.startMs >= limit){
                        if (!ring.test){ v.missed = ring.idx; v.missedMinute = settings.alarms[ring.idx].minute; }
                        end_Ring();
                        v.screen = ALM_SCR_CLOCK;
                        redraw = true;
                    } else if (ms - ring.startMs >= 600 && (click || t)) snooze(now);
                    else if (hold){ end_Ring(); v.screen = ALM_SCR_CLOCK; redraw = true; }
                    break;
                }
                case ALM_SCR_SNOOZE:
                    if (hold){ settings.snoozeUntil = 0; snoozingNow = false; dirty = true; v.screen = ALM_SCR_CLOCK; redraw = true; }
                    break;
                case ALM_SCR_CLOCK:
                    if (input && v.missed >= 0){ v.missed = -1; redraw = true; break; }   // the first touch just clears it
                    if (t || click){ list_Rows(); v.cursor = 0; v.screen = ALM_SCR_LIST; redraw = true; }
                    else if (hold){ v.undoSkip = settings.skipAt != 0; v.screen = ALM_SCR_SKIP; redraw = true; }
                    break;
                case ALM_SCR_LIST:
                    list_Rows();
                    if (t && rowCount){ v.cursor = (uint8_t)((v.cursor + rowCount * 8 + t) % rowCount); redraw = true; }
                    if (v.cursor >= rowCount) v.cursor = 0;
                    if (click && rowCount){
                        Alm_Alarm_t& a = settings.alarms[rows[v.cursor]];
                        a.on ^= 1;
                        if (!a.on && settings.snoozeUntil && settings.snoozeAlarm == rows[v.cursor]) settings.snoozeUntil = 0;
                        dirty = redraw = true;
                        snd_Mix_Tone(a.on ? TUNE_CHIME : TUNE_CHIME + 2, 1, 3);
                    }
                    if (hold || ms - lastInputMs >= ALM_MENU_IDLE_MS){ v.screen = ALM_SCR_CLOCK; redraw = true; }
                    break;
                case ALM_SCR_SKIP:
                    if (click){
                        if (v.undoSkip) settings.skipAt = 0;
                        else {
                            uint32_t away, at;
                            if (alm_Next(settings, minute, weekday, stamp, &away, &at, true) >= 0) settings.skipAt = at;
                        }
                        dirty = true;
                        v.screen = ALM_SCR_CLOCK;
                        lastSecond = 0;         // the next alarm again at once
                        redraw = true;
                    } else if (t || hold || ms - lastInputMs >= ALM_MENU_IDLE_MS){ v.screen = ALM_SCR_CLOCK; redraw = true; }
                    break;
                default: break;
            }
        }

        // The bells swing: draw ringing about 25 times a second.
        if (v.screen == ALM_SCR_RING && ms - lastDrawMs >= 40) redraw = true;
        if (redraw){ redraw = false; lastDrawMs = ms; alm_Draw(v); }
        if (dirty){ dirty = false; save_Settings(); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(v.screen == ALM_SCR_RING ? 20 : 50);
    }
    appOpen = false;
    end_Ring();
    ringingNow = -1;
    snoozingNow = false;
    save_Settings();
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows ------------------------------------------------------------------------------------------------
static void alm_Values(JsonObject values){
    Alm_Settings_t* s = appOpen ? &settings : (Alm_Settings_t*)heap_caps_malloc(sizeof(Alm_Settings_t), MALLOC_CAP_SPIRAM);
    if (!s) return;
    if (!appOpen) read_Settings(*s);
    const bool h24 = mtb_Clock_24h();
    char key[16], t[96], a[16], u[24], d[40];
    int used = 0, on = 0;
    for (int i = 0; i < ALM_COUNT; i++){
        const Alm_Alarm_t& al = s->alarms[i];
        if (al.used){ used++; if (al.on) on++; }
        snprintf(key, sizeof(key), "used%d", i);   values[key] = al.used ? 1 : 0;
        snprintf(key, sizeof(key), "on%d", i);     values[key] = al.on ? 1 : 0;
        mtb_Kit_Clock_Text(a, sizeof(a), al.minute);
        snprintf(key, sizeof(key), "time%d", i);   values[key] = a;
        snprintf(key, sizeof(key), "days%d", i);   values[key] = al.days;
        Alm_Alarm_t c = al; c.days = ALM_CHOSEN;
        alm_Days_Text(c, d, sizeof(d));
        snprintf(key, sizeof(key), "chosen%d", i); values[key] = d;
        snprintf(key, sizeof(key), "label%d", i);  values[key] = al.label;
        snprintf(key, sizeof(key), "sound%d", i);  values[key] = al.sound;
        snprintf(key, sizeof(key), "url%d", i);    values[key] = al.url;
        snprintf(key, sizeof(key), "volume%d", i); values[key] = al.volume;
        snprintf(key, sizeof(key), "fade%d", i);   values[key] = al.fade;
    }
    values["full"] = used >= ALM_COUNT ? 1 : 0;
    values["any"] = on ? 1 : 0;
    values["skip"] = s->skipAt ? 1 : 0;
    values["snoozeMin"] = s->snoozeMin;
    values["autoStopMin"] = s->autoStopMin;
    values["speak"] = s->speak;
    values["night"] = s->night;
    values["nightLevel"] = s->nightLevel;
    mtb_Kit_Clock_Text(a, sizeof(a), s->nightFrom); values["nightFrom"] = a;
    mtb_Kit_Clock_Text(a, sizeof(a), s->nightTo);   values["nightTo"] = a;

    // The status: now, then each alarm.
    JsonArray rows = values["status"].to<JsonArray>();
    const time_t now = time(nullptr);
    JsonObject r = rows.add<JsonObject>();
    r["label"] = "Now";
    if (now < ALM_CLOCK_VALID_AFTER){ r["value"] = "Waiting for the time: alarms ring once Pixlpal knows it"; r["state"] = "warn"; }
    else if (ringingNow >= 0){
        snprintf(t, sizeof(t), "Ringing: %s", s->alarms[ringingNow].label[0] ? s->alarms[ringingNow].label : "alarm");
        r["value"] = t; r["state"] = "warn";
    } else if (s->snoozeUntil > (uint32_t)now){
        alm_Until_Text((s->snoozeUntil - (uint32_t)now + 59) / 60, u, sizeof(u));
        snprintf(t, sizeof(t), "Snoozing: rings again in %s", u);
        r["value"] = t; r["state"] = "info";
    } else {
        struct tm lt;
        localtime_r(&now, &lt);
        uint32_t away = 0, at = 0;
        const int n = alm_Next(*s, (uint16_t)(lt.tm_hour * 60 + lt.tm_min), (uint8_t)lt.tm_wday, (uint32_t)(now / 60), &away, &at);
        if (n >= 0){
            alm_Time_Text(s->alarms[n].minute, h24, a, sizeof(a));
            alm_Until_Text(away, u, sizeof(u));
            snprintf(t, sizeof(t), "Next %s, in %s%s", a, u, s->skipAt ? " (one skipped)" : "");
            r["value"] = t; r["state"] = appOpen ? "ok" : "warn";
        } else { r["value"] = used ? "No alarms on" : "No alarms yet: add one below"; r["state"] = "off"; }
        if (!appOpen && n >= 0){ snprintf(t + strlen(t), sizeof(t) - strlen(t), ". Open Alarm Clock on Pixlpal to ring"); r["value"] = t; }
    }
    for (int i = 0; i < ALM_COUNT; i++){
        const Alm_Alarm_t& al = s->alarms[i];
        if (!al.used) continue;
        JsonObject o = rows.add<JsonObject>();
        alm_Time_Text(al.minute, h24, a, sizeof(a));
        alm_Days_Text(al, d, sizeof(d));
        snprintf(t, sizeof(t), "%s, %s", a, d);
        o["label"] = t;
        snprintf(t, sizeof(t), "%s%s%s", al.label[0] ? al.label : "", al.label[0] ? ": " : "", alm_Sound_Name(al.sound));
        o["value"] = t;
        o["state"] = al.on ? "ok" : "off";
    }
    if (s != &settings) heap_caps_free(s);
}
