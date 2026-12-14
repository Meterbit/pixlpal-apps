/**
 * Piano Lights, ID {19,21} (KIDS, ages 4-12): a light-up piano of two octaves, each key glowing in its own colour as it
 * plays. Free Play (piano, bells, robot or bird), Learn a Song (traditional tunes: the next note falls onto its key and
 * waits for the child) and Echo (Pixlpal plays a short tune, the child plays it back). Stars and play time are the
 * child's in Kids Learning (one daily limit and bedtime for every kids app).
 *
 * The knob: turn to move along the white keys (or to choose), press to play (or to choose), double press for a new
 * sound in Free Play or to hear the song in Learn a Song, hold to go back (from the menu: who is playing).
 * A USB keyboard: the letter rows are the piano (pno_Model.h), Enter / Space press, Esc / Backspace go back, the
 * arrows turn, Tab is the double press. A key held on the keyboard holds its note.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_usb_hid.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "pno_App.h"
#include "pno_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <math.h>

EXT_RAM_BSS_ATTR TaskHandle_t pianoLights_Task_H = NULL;
static void pianoLights_App_Task(void* dApplication);
static void pno_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *pianoLights_App;
Mtb_Applications* pianoLights_App_GetInstance() {
    if (!pianoLights_App){
        pianoLights_App = new Mtb_Applications_StatusBar(pianoLights_App_Task, &pianoLights_Task_H, "Piano Lights", {19,21}, 8192);
        pianoLights_App->mtb_App_Set_Mobile_UI(PNO_UI_MANIFEST, PNO_UI_API, nullptr, pno_Values);
    }
    return pianoLights_App;
}
MTB_REGISTER_APP(pianoLights_App, 19, 21)

EXT_RAM_BSS_ATTR static Pno_Settings_t settings;
EXT_RAM_BSS_ATTR static Pno_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, resetReceived = false, appOpen = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0, doubleRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Pno_Settings_t& s){
    pno_Settings_Default(s);
    Pno_Settings_t* saved = (Pno_Settings_t*)heap_caps_calloc(1, sizeof(Pno_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(PNO_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == PNO_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    pno_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Pno_Settings_t* begin_Change(void){
    Pno_Settings_t* n = (Pno_Settings_t*)heap_caps_malloc(sizeof(Pno_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Pno_Settings_t* n){
    pno_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(PNO_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}
static void set_Byte(JsonDocument& c, const char* key, long max, size_t offset){
    long v;
    if (!mtb_Kit_Json_Range(c[key], 0, max, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Pno_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    ((uint8_t*)n)[offset] = (uint8_t)v;
    end_Change(n);
}

// 0 {"labels": 0-3}   1 {"sound": 0-3}   2 {"easyKnob": 0|1}   3 {"slow": 0|1}
static void cmd_Labels(JsonDocument& c){ set_Byte(c, "labels", PNO_LABEL_NONE, offsetof(Pno_Settings_t, labels)); }
static void cmd_Sound(JsonDocument& c){ set_Byte(c, "sound", PNO_SOUNDS - 1, offsetof(Pno_Settings_t, sound)); }
static void cmd_Easy(JsonDocument& c){ set_Byte(c, "easyKnob", 1, offsetof(Pno_Settings_t, easyKnob)); }
static void cmd_Slow(JsonDocument& c){ set_Byte(c, "slow", 1, offsetof(Pno_Settings_t, slow)); }

// 4 {} song stars and echo bests start again (the stars in Kids Learning stay)
static void cmd_Reset(JsonDocument&){
    Pno_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->songStars, 0, sizeof(n->songStars));
    memset(n->echoBest, 0, sizeof(n->echoBest));
    memset(n->songsPlayed, 0, sizeof(n->songsPlayed));
    memset(n->echoGames, 0, sizeof(n->echoGames));
    if (appOpen) resetReceived = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 2) doubleRequested = 1;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// A USB keyboard's keys other than the piano's.
#define HID_ENTER 40
#define HID_ESC 41
#define HID_BACKSPACE 42
#define HID_TAB 43
#define HID_SPACE 44
#define HID_RIGHT 79
#define HID_LEFT 80
#define HID_DOWN 81
#define HID_UP 82
#define HID_KP_ENTER 88

#define HELD_MS 1500                    // a note from the keyboard sounds until its key is let go (at most this)
#define KNOB_MS 420                     // a note from the knob

// The app -------------------------------------------------------------------------------------------------------------
static void pianoLights_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Labels, cmd_Sound, cmd_Easy, cmd_Slow, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = resetReceived = false;
    longPressRequested = false;
    clicksRequested = doubleRequested = 0;
    turns = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Pno_Light_t* lights = (Pno_Light_t*)heap_caps_calloc(PNO_LIGHTS, sizeof(Pno_Light_t), MALLOC_CAP_SPIRAM);
    if (!k || !lights){ heap_caps_free(k); heap_caps_free(lights); mtb_Delete_This_App(THIS_APP); return; }
    for (int i = 0; i < PNO_LIGHTS; i++) lights[i].key = -1;
    kk_Begin(*k);
    mtb_Usb_Input_Open(false);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    Pno_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.lights = lights;
    v.screen = k->count > 1 ? PNO_SCR_PICK : PNO_SCR_MENU;
    v.pick = k->child;
    v.wrong = -1;
    v.lastKey = -1;
    v.demoKey = -1;
    v.sound = settings.sound;
    v.cursor = 7;                       // C5, the middle
    v.keyboard = mtb_Usb_Keyboard_Connected();

    uint32_t keyUntil[PNO_KEYS] = {};   // lit until (ms)
    uint32_t held = 0;                  // keys held down on the keyboard (bits)
    int8_t sounding = -1;               // the key whose note plays now
    bool knobUsed = false;
    uint32_t wrongUntil = 0, phaseMs = 0, lastSecond = 0, confettiStart = 0, lastDraw = 0, lastUsb = 0, doneAt = 0;
    bool redraw = true, dirty = false, cheered = false;
    // A tune Pixlpal plays itself (a song to hear, an echo phrase), lighting its keys.
    const uint8_t* tuneKeys = nullptr;
    const uint8_t* tuneHalves = nullptr;
    uint8_t tuneCount = 0, tuneAt = 0;
    uint32_t tuneNext = 0;
    bool tuneOn = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % PNO_CHILDREN; };
    auto half_Ms = [&]() -> uint16_t { return settings.slow ? 360 : 250; };
    auto note = [&](uint8_t key, int ms){
        sounding = (int8_t)key;
        if (!k->sound) return;
        float hz[24]; int dur[24];
        const int n = pno_Sound_Notes(v.sound, key, ms, hz, dur);
        Snd_Note_t notes[24];
        for (int i = 0; i < n; i++){ notes[i].f = hz[i]; notes[i].ms = dur[i]; }
        snd_Play(notes, n, 0.4f, false);
    };
    auto light_Key = [&](uint8_t key, uint32_t until){ keyUntil[key] = until; redraw = true; };
    auto rise = [&](uint8_t key, uint32_t ms, uint32_t end){
        int slot = 0;
        uint32_t oldest = 0xFFFFFFFFu;
        for (int i = 0; i < PNO_LIGHTS; i++){
            if (lights[i].key < 0 || (lights[i].end && ms - lights[i].end > 1600)){ slot = i; break; }
            if (lights[i].start < oldest){ oldest = lights[i].start; slot = i; }
        }
        lights[slot].key = (int8_t)key; lights[slot].start = ms; lights[slot].end = end;
    };
    auto tune_Start = [&](const uint8_t* keys, const uint8_t* halves, uint8_t count, uint32_t ms){
        tuneKeys = keys; tuneHalves = halves; tuneCount = count; tuneAt = 0; tuneNext = ms; tuneOn = true;
    };
    auto tune_Stop = [&](){ tuneOn = false; v.demoKey = -1; snd_Stop(); };
    auto start_Song = [&](uint8_t song, uint32_t ms){
        v.song = song; v.pos = 0; v.mistakes = 0; v.scroll = -8; v.demo = false;
        const Pno_Song_t& s = pno_Song(song);
        if (settings.easyKnob) v.cursor = pno_White_Index(s.keys[0]);
        v.screen = PNO_SCR_LEARN;
        knobUsed = false;
        doneAt = 0;
        phaseMs = ms;
        char t[64];
        snprintf(t, sizeof(t), "Let's play %s!", s.spoken);
        kk_Say(*k, t);
        redraw = true;
    };
    auto new_Phrase = [&](uint32_t ms){
        v.length = pno_Phrase(v.phrase, pno_Phrase_Length(v.copied), rng);
        v.input = 0; v.phase = PNO_ECHO_READY; phaseMs = ms; redraw = true;
    };
    auto start_Echo = [&](uint32_t ms){
        v.copied = 0; v.tries = pno_Echo_Tries();
        v.screen = PNO_SCR_ECHO;
        knobUsed = false;
        new_Phrase(ms);
        phaseMs = ms + 600;             // a moment longer the first time
        kk_Say(*k, "Listen, then play it back!");
    };
    auto end_Echo = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.newBest = v.copied > settings.echoBest[real];
        if (v.newBest) settings.echoBest[real] = v.copied;
        v.best = settings.echoBest[real];
        v.stars = pno_Echo_Stars(v.copied, v.newBest);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.echoGames[real]++;
        dirty = true;
        v.screen = PNO_SCR_ECHO_DONE;
        confettiStart = v.newBest && v.copied >= 3 ? ms : 0;
        kk_Sound(*k, v.newBest && v.copied >= 3 ? KK_FANFARE : KK_SOFT);
        char t[48];
        if (v.copied) snprintf(t, sizeof(t), "You copied %u tune%s!", v.copied, v.copied == 1 ? "" : "s");
        else snprintf(t, sizeof(t), "Good try! Let's play again.");
        kk_Say(*k, t);
        redraw = true;
    };
    auto finish_Song = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.songStars = pno_Song_Stars(v.mistakes);
        uint8_t& best = settings.songStars[real][v.song];
        v.firstTime = best == 0;
        if (v.songStars > best) best = v.songStars;
        v.stars = pno_Song_Reward(v.songStars, v.firstTime);
        kk_Add_Stars(*k, v.stars);
        settings.songsPlayed[real]++;
        dirty = true;
        v.screen = PNO_SCR_SONG_DONE;
        confettiStart = ms;
        kk_Sound(*k, KK_FANFARE);
        char t[64];
        snprintf(t, sizeof(t), "Well done! You played %s!", pno_Song(v.song).spoken);
        kk_Say(*k, t);
        redraw = true;
    };

    // A key played, from the keyboard (held until let go) or the knob.
    auto play = [&](uint8_t key, bool fromKeyboard, uint32_t ms){
        const int len = fromKeyboard ? HELD_MS : KNOB_MS;
        switch (v.screen){
            case PNO_SCR_FREE:
                note(key, len);
                light_Key(key, ms + (fromKeyboard ? HELD_MS : 300));
                rise(key, ms, fromKeyboard ? 0 : ms + 260);
                v.lastKey = (int8_t)key;
                break;
            case PNO_SCR_LEARN: {
                if (v.demo){ tune_Stop(); v.demo = false; v.scroll = 0; redraw = true; return; }
                if (doneAt) return;
                const Pno_Song_t& s = pno_Song(v.song);
                note(key, len);
                light_Key(key, ms + (fromKeyboard ? HELD_MS : 300));
                v.lastKey = (int8_t)key;
                if (key == s.keys[v.pos]){
                    if (++v.pos >= s.count) doneAt = ms + 900;
                    else if (settings.easyKnob) v.cursor = pno_White_Index(s.keys[v.pos]);
                } else {
                    if (v.mistakes < 255) v.mistakes++;
                    v.wrong = (int8_t)key; wrongUntil = ms + 280;
                }
                break;
            }
            case PNO_SCR_ECHO:
                if (v.phase != PNO_ECHO_TURN) return;
                if (key == v.phrase[v.input]){
                    note(key, len);
                    light_Key(key, ms + (fromKeyboard ? HELD_MS : 300));
                    if (++v.input >= v.length){ v.phase = PNO_ECHO_GOOD; phaseMs = ms; cheered = false; }
                } else {
                    snd_Stop();
                    kk_Sound(*k, KK_OOPS);
                    v.wrong = (int8_t)key; wrongUntil = ms + 500;
                    if (v.tries) v.tries--;
                    v.phase = PNO_ECHO_FAIL; phaseMs = ms;
                }
                break;
            default: return;
        }
        redraw = true;
    };
    auto let_Go = [&](uint8_t key, uint32_t ms){
        held &= ~(1u << key);
        if (keyUntil[key] > ms) keyUntil[key] = ms;
        for (int i = 0; i < PNO_LIGHTS; i++) if (lights[i].key == (int8_t)key && !lights[i].end) lights[i].end = ms;
        if (sounding == (int8_t)key){ snd_Stop(); sounding = -1; }
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        v.ms = ms;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Pno_Settings_t keep = settings;
            const bool reset = resetReceived;
            settings = received;
            settingsReceived = resetReceived = false;
            portEXIT_CRITICAL(&requestLock);
            // What the children did here meanwhile is kept unless the phone reset it.
            if (!reset){
                memcpy(settings.songStars, keep.songStars, sizeof(settings.songStars));
                memcpy(settings.echoBest, keep.echoBest, sizeof(settings.echoBest));
                memcpy(settings.songsPlayed, keep.songsPlayed, sizeof(settings.songsPlayed));
                memcpy(settings.echoGames, keep.echoGames, sizeof(settings.echoGames));
            }
            if (settings.sound != keep.sound) v.sound = settings.sound;
            dirty = redraw = true;
        }
        if (ms - lastUsb >= 500){
            lastUsb = ms;
            const bool kb = mtb_Usb_Keyboard_Connected();
            if (kb != v.keyboard){ v.keyboard = kb; redraw = true; if (!kb) held = 0; }
        }
        const bool playingNow = v.screen != PNO_SCR_PICK && v.screen != PNO_SCR_MENU && v.screen != PNO_SCR_STOP;
        if (now != lastSecond){
            lastSecond = now;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ tune_Stop(); held = 0; v.screen = PNO_SCR_STOP; kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }

        // The knob, then the keyboard: both become turns, presses, double presses, going back and notes.
        int t = turns;
        if (t) turns = 0;
        bool click = clicksRequested != 0;
        clicksRequested = 0;
        bool extra = doubleRequested != 0;
        doubleRequested = 0;
        bool hold = longPressRequested;
        longPressRequested = false;
        if (t || click || extra) knobUsed = true;
        Mtb_Usb_Input_t in;
        int events = 0;
        while (events++ < 24 && mtb_Usb_Input_Read(in, 0)){
            if (in.type == MTB_USB_KEY_DOWN){
                if (in.modifiers & (MTB_USB_MOD_CTRL | MTB_USB_MOD_ALT | MTB_USB_MOD_GUI)) continue;
                const int key = pno_Key_For_Hid(in.key, in.ascii);
                if (key >= 0){
                    const bool piano = v.screen == PNO_SCR_FREE || v.screen == PNO_SCR_LEARN || v.screen == PNO_SCR_ECHO;
                    if (piano){
                        if (held & (1u << key)) continue;          // a key's repeat
                        held |= 1u << key;
                        knobUsed = false;
                        play((uint8_t)key, true, ms);
                    }
                    continue;
                }
                switch (in.key){
                    case HID_ENTER: case HID_KP_ENTER: case HID_SPACE: click = true; break;
                    case HID_ESC: case HID_BACKSPACE: hold = true; break;
                    case HID_TAB: extra = true; break;
                    case HID_RIGHT: case HID_DOWN: t++; break;
                    case HID_LEFT: case HID_UP: t--; break;
                    default: break;
                }
            } else if (in.type == MTB_USB_KEY_UP){
                const int key = pno_Key_For_Hid(in.key, 0);
                if (key >= 0 && (held & (1u << key))) let_Go((uint8_t)key, ms);
            }
        }

        switch (v.screen){
            case PNO_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click || extra){ kk_Select(*k, v.pick); playing = (int8_t)k->child; v.screen = PNO_SCR_MENU; redraw = true; }
                break;
            case PNO_SCR_MENU:
                if (t){ v.menu = (uint8_t)((v.menu + 3 + (t > 0 ? 1 : -1)) % 3); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click || extra){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = PNO_SCR_STOP; redraw = true; }
                    else if (v.menu == 0){ v.screen = PNO_SCR_FREE; v.lastKey = -1; knobUsed = false; redraw = true; }
                    else if (v.menu == 1){ v.screen = PNO_SCR_SONGS; redraw = true; }
                    else start_Echo(ms);
                }
                if (hold && k->count > 1){ v.screen = PNO_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case PNO_SCR_SONGS:
                if (t){ v.song = (uint8_t)((v.song + PNO_SONGS * 4 + t) % PNO_SONGS); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click || extra) start_Song(v.song, ms);
                if (hold){ v.screen = PNO_SCR_MENU; redraw = true; }
                break;
            case PNO_SCR_FREE:
                if (hold){ snd_Stop(); held = 0; v.screen = PNO_SCR_MENU; redraw = true; break; }
                if (t){ v.cursor = (uint8_t)((v.cursor + PNO_WHITE * 4 + t) % PNO_WHITE); redraw = true; }
                if (click) play(pno_White_Key(v.cursor), false, ms);
                if (extra){
                    v.sound = (uint8_t)((v.sound + 1) % PNO_SOUNDS);
                    note(12, 500);
                    light_Key(12, ms + 400);
                    rise(12, ms, ms + 400);
                    v.lastKey = 12;
                    redraw = true;
                }
                break;
            case PNO_SCR_LEARN: {
                const Pno_Song_t& s = pno_Song(v.song);
                if (hold){ tune_Stop(); held = 0; v.demo = false; v.screen = PNO_SCR_SONGS; redraw = true; break; }
                if (t){ v.cursor = (uint8_t)((v.cursor + PNO_WHITE * 4 + t) % PNO_WHITE); redraw = true; }
                if (click) play(pno_White_Key(v.cursor), false, ms);
                if (extra && !doneAt){
                    // Hear the song first: it falls and plays by itself.
                    if (v.demo){ tune_Stop(); v.demo = false; v.scroll = 0; }
                    else { v.demo = true; v.pos = 0; v.mistakes = 0; v.scroll = 0; tune_Start(s.keys, s.halves, s.count, ms + 300); }
                    redraw = true;
                }
                if (doneAt && ms >= doneAt){ doneAt = 0; finish_Song(ms); break; }
                // The falling notes glide to the next one.
                int target = 0;
                const uint8_t at = v.demo ? (tuneAt ? tuneAt - 1 : 0) : v.pos;
                for (uint8_t i = 0; i < at && i < s.count; i++) target += s.halves[i];
                const float d = target - v.scroll;
                v.scroll = (d > -0.05f && d < 0.05f) ? (float)target : v.scroll + d * 0.25f;
                break;
            }
            case PNO_SCR_SONG_DONE:
                if (click || extra) start_Song((uint8_t)((v.song + 1) % PNO_SONGS), ms);
                if (hold){ v.screen = PNO_SCR_SONGS; redraw = true; }
                break;
            case PNO_SCR_ECHO:
                if (hold){ tune_Stop(); held = 0; v.screen = PNO_SCR_MENU; redraw = true; break; }
                if (t){ v.cursor = (uint8_t)((v.cursor + PNO_WHITE * 4 + t) % PNO_WHITE); redraw = true; }
                if (click) play(pno_White_Key(v.cursor), false, ms);
                switch (v.phase){
                    case PNO_ECHO_READY:
                        if ((int32_t)(ms - phaseMs) >= 800){
                            v.phase = PNO_ECHO_LISTEN; v.input = 0; phaseMs = ms; redraw = true;
                            tune_Start(v.phrase, nullptr, v.length, ms);
                        }
                        break;
                    case PNO_ECHO_LISTEN:
                        v.input = tuneAt;
                        if (!tuneOn){ v.phase = PNO_ECHO_TURN; v.input = 0; phaseMs = ms; redraw = true; }
                        break;
                    case PNO_ECHO_GOOD:
                        if (!cheered && ms - phaseMs >= 350){ cheered = true; kk_Sound(*k, KK_YAY); }
                        if (ms - phaseMs >= 1300){
                            v.copied++;
                            if (v.copied >= 20) end_Echo(ms);
                            else new_Phrase(ms);
                        }
                        break;
                    case PNO_ECHO_FAIL:
                        if (ms - phaseMs >= 1800){
                            if (v.tries){ v.input = 0; v.phase = PNO_ECHO_READY; phaseMs = ms; redraw = true; }
                            else end_Echo(ms);
                        }
                        break;
                    default: break;
                }
                break;
            case PNO_SCR_ECHO_DONE:
                if (click || extra) start_Echo(ms);
                if (hold){ v.screen = PNO_SCR_MENU; redraw = true; }
                break;
            case PNO_SCR_STOP:
                if (click || hold){ v.screen = PNO_SCR_MENU; redraw = true; }
                break;
        }

        // The tune Pixlpal plays: each note lights its key while it sounds.
        if (tuneOn && (int32_t)(ms - tuneNext) >= 0){
            if (tuneAt >= tuneCount){
                tuneOn = false; v.demoKey = -1;
                if (v.screen == PNO_SCR_LEARN && v.demo){ v.demo = false; v.pos = 0; v.scroll = -8; }
                redraw = true;
            } else {
                const uint8_t key = tuneKeys[tuneAt];
                const uint32_t len = (uint32_t)(tuneHalves ? tuneHalves[tuneAt] : 2) * half_Ms();
                note(key, (int)(len > 60 ? len - 40 : len));
                light_Key(key, ms + (len > 120 ? len - 70 : len));
                v.demoKey = (int8_t)key;
                tuneAt++;
                tuneNext = ms + len;
            }
        }

        // How brightly each key glows: lit, held, or fading out.
        for (uint8_t key = 0; key < PNO_KEYS; key++){
            uint8_t g = 0;
            if ((held & (1u << key)) || (int32_t)(keyUntil[key] - ms) > 0) g = 255;
            else if (keyUntil[key] && ms - keyUntil[key] < 220) g = (uint8_t)(255 - (ms - keyUntil[key]) * 255 / 220);
            if (v.screen == PNO_SCR_LEARN && !v.demo && !doneAt && !g && key == pno_Song(v.song).keys[v.pos]){
                g = (uint8_t)(70 + 60 * (1 + sinf(ms * 0.008f)) / 2);       // the key to play next, softly
            }
            v.glow[key] = g;
        }
        v.wrong = (int32_t)(wrongUntil - ms) > 0 ? v.wrong : -1;
        v.showCursor = !v.keyboard || knobUsed;
        v.confettiMs = (v.screen == PNO_SCR_SONG_DONE || v.screen == PNO_SCR_ECHO_DONE) && confettiStart && ms - confettiStart < 2600 ? ms - confettiStart + 1 : 0;

        // The piano screens move all the time; the others only when something changes.
        const bool moving = v.screen == PNO_SCR_FREE || v.screen == PNO_SCR_LEARN || v.screen == PNO_SCR_ECHO || v.confettiMs;
        if (redraw || (moving && ms - lastDraw >= 33)){ redraw = false; lastDraw = ms; pno_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(PNO_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    snd_Stop();
    mtb_Usb_Input_Close();
    kk_End(*k);
    mtb_Write_Nvs_Struct(PNO_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(lights);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void pno_Values(JsonObject values){
    Pno_Settings_t* s = begin_Change();
    if (!s) return;
    values["labels"] = s->labels;
    values["sound"] = s->sound;
    values["easyKnob"] = s->easyKnob;
    values["slow"] = s->slow;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[96];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % PNO_CHILDREN;
        int learned = 0, stars = 0;
        for (int i = 0; i < PNO_SONGS; i++){ if (s->songStars[real][i]) learned++; stars += s->songStars[real][i]; }
        if (s->songsPlayed[real] || s->echoGames[real]){
            snprintf(t, sizeof(t), "%d of %d songs played (%d of %d stars), Echo best %u", learned, PNO_SONGS, stars, PNO_SONGS * 3, s->echoBest[real]);
        } else snprintf(t, sizeof(t), "Not played yet");
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
