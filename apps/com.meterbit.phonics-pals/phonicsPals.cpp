/**
 * Phonics Pals, ID {19,12} (KIDS, ages 3-7): Pixlpal says a letter or a word and the child finds it with the knob.
 * Four activities, which are also the levels: Letters, Sounds (what a picture's word starts with), Spell (three-letter
 * words, a letter at a time) and Read (pictures for words, and sight words). Rounds of 8; the level follows how the
 * child does. Stars and play time are the child's in Kids Learning (one daily limit and bedtime for every kids app).
 *
 * Speech: one thing said at a time. What is to be said waits until the last has had time to finish (Pixlpal's speech
 * starts a moment after it is asked for, and is limited to one request every 2 s); something newer replaces what is
 * still waiting, so nothing piles up. With speaking off in Kids Learning the letters and words are shown instead.
 *
 * The knob: turn to choose, press to pick, press twice to hear the question again, hold to go back. A USB keyboard:
 * arrows, Enter, Esc, Space to hear again, or type the letter.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_usb_hid.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "phn_App.h"
#include "phn_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

EXT_RAM_BSS_ATTR TaskHandle_t phonicsPals_Task_H = NULL;
static void phonicsPals_App_Task(void* dApplication);
static void phn_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *phonicsPals_App;
Mtb_Applications* phonicsPals_App_GetInstance() {
    if (!phonicsPals_App){
        phonicsPals_App = new Mtb_Applications_StatusBar(phonicsPals_App_Task, &phonicsPals_Task_H, "Phonics Pals", {19,12}, 8192);
        phonicsPals_App->mtb_App_Set_Mobile_UI(PHN_UI_MANIFEST, PHN_UI_API, nullptr, phn_Values);
    }
    return phonicsPals_App;
}
MTB_REGISTER_APP(phonicsPals_App, 19, 12)

EXT_RAM_BSS_ATTR static Phn_Settings_t settings;
EXT_RAM_BSS_ATTR static Phn_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Phn_Settings_t& s){
    phn_Settings_Default(s);
    Phn_Settings_t* saved = (Phn_Settings_t*)heap_caps_calloc(1, sizeof(Phn_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(PHN_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == PHN_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    phn_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Phn_Settings_t* begin_Change(void){
    Phn_Settings_t* n = (Phn_Settings_t*)heap_caps_malloc(sizeof(Phn_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Phn_Settings_t* n){
    phn_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(PHN_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-3, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= PHN_LEVELS && v != PHN_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Phn_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    end_Change(n);
}

// 1 {"letterCase": 0-2}
static void cmd_Case(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["letterCase"], 0, PHN_CASE_AUTO, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Phn_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->letterCase = (uint8_t)v;
    end_Change(n);
}

// 2 {"aLetters" | "aSounds" | "aSpell" | "aRead": 0/1}
static const char* const ACTIVITY_KEYS[PHN_LEVELS] = {"aLetters", "aSounds", "aSpell", "aRead"};
static void cmd_Activity(JsonDocument& c){
    for (int i = 0; i < PHN_LEVELS; i++){
        if (c[ACTIVITY_KEYS[i]].isNull()) continue;
        long v;
        if (!mtb_Kit_Json_Range(c[ACTIVITY_KEYS[i]], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
        Phn_Settings_t* n = begin_Change();
        if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
        const uint8_t a = v ? (uint8_t)(n->activities | (1u << i)) : (uint8_t)(n->activities & ~(1u << i));
        if (!(a & PHN_ALL_ACTIVITIES)){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }     // one stays on
        n->activities = a;
        end_Change(n);
        return;
    }
    mtb_Ble_App_Cmd_Reject();
}

// 3 {"voice": 0 UK, 1 US}
static void cmd_Voice(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["voice"], 0, PHN_VOICE_US, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Phn_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->voice = (uint8_t)v;
    end_Change(n);
}

// 4 {} levels and progress start again
static void cmd_Reset(JsonDocument&){
    Phn_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    n->smallReady = 0;
    memset(n->rounds, 0, sizeof(n->rounds));
    memset(n->right, 0, sizeof(n->right));
    memset(n->asked, 0, sizeof(n->asked));
    memset(n->letters, 0, sizeof(n->letters));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = b.count >= 2 ? 2 : 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Speech: one waiting at most; sent once the one before has had time to be said ------------------------------------
static char sayText[200];
static bool sayWaiting = false;
static uint32_t sayAfter = 0;

static void say(const Kk_Session_t& k, const char* text){
    if (!k.speak || !text || !text[0]) return;
    strncpy(sayText, text, sizeof(sayText) - 1);
    sayText[sizeof(sayText) - 1] = 0;
    sayWaiting = true;
}
static void say_Quiet(void){ sayWaiting = false; snd_Stop(); }
static void say_Pump(uint32_t ms, uint8_t voice){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    if (snd_Say(sayText, voice == PHN_VOICE_US ? "en-US" : "en-GB", nullptr, 0, 0.4f, false)){
        sayWaiting = false;
        // Speech begins a moment later and takes about 70 ms a letter; Pixlpal takes one request every 2 s.
        const uint32_t len = (uint32_t)strlen(sayText);
        const uint32_t gap = 1200 + 70 * len;
        sayAfter = ms + (gap < 2100 ? 2100 : gap);
    } else sayAfter = ms + 300;
}

// The app -------------------------------------------------------------------------------------------------------------
static void phonicsPals_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Case, cmd_Activity, cmd_Voice, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Phn_Question_t* q = (Phn_Question_t*)heap_caps_calloc(1, sizeof(Phn_Question_t), MALLOC_CAP_SPIRAM);
    if (!k || !q){ heap_caps_free(k); heap_caps_free(q); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    mtb_Usb_Input_Open(false);              // a keyboard can answer too
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    uint32_t used[PHN_SIGHT + 1] = {};
    Phn_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.q = q;
    v.wrong = -1;
    v.screen = k->count > 1 ? PHN_SCR_PICK : PHN_SCR_MENU;
    v.pick = k->child;
    uint8_t tries = 0;                      // wrong picks on this question (or this letter of a spelling)
    bool missed = false;                    // any wrong pick on this question
    const char* praise = nullptr;           // said before the next question
    uint32_t phaseMs = 0, lastSecond = 0, confettiStart = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % PHN_CHILDREN; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != PHN_BY_AGE ? settings.startLevel : phn_Level_For_Age(kk_Age(*k));
        l = phn_Enabled_Level(l, settings.activities);
        return l;
    };
    v.level = level_Of();
    v.menu = v.level;
    auto ask = [&](bool withPraise){
        char t[200], p[160];
        phn_Prompt(*q, p, sizeof(p));
        if (withPraise && praise) snprintf(t, sizeof(t), "%s %s", praise, p);
        else snprintf(t, sizeof(t), "%s", p);
        say(*k, t);
    };
    auto next_Question = [&](uint32_t ms){
        const uint8_t kind = phn_Kind_For(v.activity, rng);
        const bool small = phn_Use_Small(settings, real_Child(), v.activity, kind, rng);
        phn_Make(*q, kind, small, used[kind], rng);
        v.number++;
        v.cursor = 1;
        v.wrong = -1;
        v.phase = PHN_ASKING;
        tries = 0;
        missed = false;
        phaseMs = ms;
        ask(true);
        praise = nullptr;
        redraw = true;
    };
    auto start_Round = [&](uint32_t ms){
        v.activity = phn_Enabled_Level(v.menu, settings.activities);
        v.number = 0;
        v.right = 0;
        memset(used, 0, sizeof(used));
        praise = nullptr;
        v.screen = PHN_SCR_ASK;
        next_Question(ms);
    };
    auto end_Round = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.stars = phn_Stars(v.right);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.rounds[real]++;
        const uint8_t before = level_Of();
        v.levelUp = v.levelDown = false;
        // The level moves when the child plays it (playing another activity is practice).
        if (v.activity == before){
            const uint8_t next = phn_Next_Level(before, v.right, settings.activities);
            v.levelUp = next > before;
            v.levelDown = next < before;
            settings.level[real] = next;
        }
        if (v.activity == PHN_LV_LETTERS && v.right >= 7) settings.smallReady |= (uint8_t)(1u << real);
        v.level = level_Of();
        dirty = true;
        v.screen = PHN_SCR_RESULT;
        confettiStart = v.right >= 6 ? ms : 0;
        kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.right >= 6 ? KK_FANFARE : KK_SOFT);
        char t[96];
        const char* how = v.right >= 7 ? "Amazing!" : v.right >= 5 ? "Well done!" : v.right >= 3 ? "Good work!" : "Good try!";
        if (v.levelUp) snprintf(t, sizeof(t), "You got %u out of 8. %s Next, let's try %s!", v.right, how,
                                v.level == PHN_LV_SOUNDS ? "sounds" : v.level == PHN_LV_SPELL ? "spelling" : "reading");
        else snprintf(t, sizeof(t), "You got %u out of 8. %s", v.right, how);
        say(*k, t);
        redraw = true;
    };
    // A pick: right, a letter of a spelling, or wrong.
    auto choose = [&](uint8_t c, uint32_t ms){
        const uint8_t real = real_Child();
        if (c == phn_Answer(*q)){
            if (q->kind == PHN_SPELL && q->step < 2){
                char l[4] = {(char)toupper((unsigned char)q->target[q->step]), '.', 0, 0};
                q->step++;
                tries = 0;
                v.cursor = 1;
                v.wrong = -1;
                kk_Sound(*k, KK_CLICK);
                say(*k, l);
                redraw = true;
                return;
            }
            if (q->kind == PHN_SPELL) q->step = 3;
            v.phase = PHN_RIGHT;
            phaseMs = ms;
            settings.asked[real]++;
            if (!missed){
                v.right++;
                settings.right[real]++;
                if (q->kind == PHN_LETTER || q->kind == PHN_SOUND) settings.letters[real] |= phn_Letter_Bit(q->target[0]);
            }
            kk_Sound(*k, KK_YAY);
            static const char* const yes[4] = {"Great!", "Yes!", "Well done!", "Super!"};
            praise = yes[v.number % 4];
            // Words are said once found (reading is the test, so not before).
            if (q->kind == PHN_SPELL || q->kind == PHN_READ || q->kind == PHN_SOUND){
                char t[96];
                phn_Answer_Text(*q, t, sizeof(t));
                say(*k, t);
                praise = nullptr;
            }
        } else {
            missed = true;
            v.wrong = (int8_t)c;
            kk_Sound(*k, KK_OOPS);
            phaseMs = ms;
            if (++tries < 2){ v.phase = PHN_WRONG; say(*k, "Try again."); }
            else {
                // The second miss: the answer is shown and said.
                settings.asked[real]++;
                v.phase = PHN_SHOW;
                char t[96];
                phn_Answer_Text(*q, t, sizeof(t));
                if (q->kind == PHN_SPELL){ q->step = 3; }
                say(*k, t);
            }
        }
        dirty = true;
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Phn_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset;
            progressReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress made here meanwhile is kept, unless the phone reset it.
            if (!reset) for (int i = 0; i < PHN_CHILDREN; i++){
                if (settings.level[i] != 0xFF) settings.level[i] = keep.level[i];
                settings.rounds[i] = keep.rounds[i];
                settings.right[i] = keep.right[i];
                settings.asked[i] = keep.asked[i];
                settings.letters[i] = keep.letters[i];
            }
            if (!reset) settings.smallReady = keep.smallReady;
            phn_Settings_Clamp(settings);
            dirty = redraw = true;
        }
        if (v.screen == PHN_SCR_MENU){
            const uint8_t l = level_Of();
            if (l != v.level){ v.level = l; redraw = true; }
            if (!(settings.activities & (1u << v.menu))){ v.menu = v.level; redraw = true; }
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == PHN_SCR_ASK || v.screen == PHN_SCR_RESULT;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = PHN_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }
        const bool speak = k->speak != 0;
        if (speak != v.speak){ v.speak = speak; redraw = true; }

        // Input: the knob, then the keyboard.
        int t = turns;
        if (t) turns = 0;
        const uint8_t clicks = clicksRequested;
        clicksRequested = 0;
        bool click = clicks == 1, again = clicks >= 2;
        bool hold = longPressRequested;
        longPressRequested = false;
        char typed = 0;
        Mtb_Usb_Input_t in;
        while (mtb_Usb_Input_Read(in, 0)){
            if (in.type != MTB_USB_KEY_DOWN) continue;
            switch (in.key){
                case 0x4F: case 0x51: t++; break;           // right, down
                case 0x50: case 0x52: t--; break;           // left, up
                case 0x28: case 0x58: click = true; break;  // Enter
                case 0x29: hold = true; break;              // Esc
                case 0x2C: again = true; break;             // Space
                default: if (isalpha((unsigned char)in.ascii)) typed = (char)tolower((unsigned char)in.ascii); break;
            }
        }
        const int dir = t > 0 ? 1 : t < 0 ? -1 : 0;

        switch (v.screen){
            case PHN_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; v.level = level_Of(); v.menu = v.level; v.screen = PHN_SCR_MENU; redraw = true; }
                break;
            case PHN_SCR_MENU:
                if (dir){
                    // Only the activities that are on.
                    for (int i = 1; i <= PHN_LEVELS; i++){
                        const uint8_t m = (uint8_t)((v.menu + PHN_LEVELS + dir * i) % PHN_LEVELS);
                        if (settings.activities & (1u << m)){ v.menu = m; break; }
                    }
                    redraw = true;
                    kk_Sound(*k, KK_CLICK);
                }
                if (click || again){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = PHN_SCR_STOP; redraw = true; }
                    else start_Round(ms);
                }
                if (hold && k->count > 1){ v.screen = PHN_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case PHN_SCR_ASK:
                if (hold){ say_Quiet(); v.screen = PHN_SCR_MENU; v.menu = v.activity; redraw = true; break; }
                switch (v.phase){
                    case PHN_ASKING: {
                        if (dir){ v.cursor = (uint8_t)((v.cursor + 3 + dir) % 3); redraw = true; }
                        if (again) ask(false);
                        // A letter typed picks the choice that is that letter.
                        if (typed && (q->kind == PHN_LETTER || q->kind == PHN_SOUND || q->kind == PHN_SPELL)){
                            for (uint8_t c = 0; c < 3; c++){
                                const char l = q->kind == PHN_SPELL ? q->stepChoice[q->step][c] : q->choice[c][0];
                                if (tolower((unsigned char)l) == typed){ v.cursor = c; click = true; break; }
                            }
                        }
                        if (click) choose(v.cursor, ms);
                        break;
                    }
                    case PHN_WRONG:
                        if (ms - phaseMs >= 1300){ v.phase = PHN_ASKING; v.wrong = -1; redraw = true; }
                        break;
                    case PHN_RIGHT:
                    case PHN_SHOW: {
                        const bool show = v.phase == PHN_SHOW;
                        // Time to hear the word before the next question; a press goes on sooner.
                        const uint32_t wait = show ? 3600 : (q->kind == PHN_LETTER || q->kind == PHN_SIGHT) ? 1300 : 2600;
                        const bool flash = show && (ms - phaseMs) / 300 % 2 == 0;
                        if (flash != v.flash){ v.flash = flash; redraw = true; }
                        if (ms - phaseMs >= wait || (click && ms - phaseMs >= 600)){
                            if (v.number >= PHN_ROUND) end_Round(ms);
                            else next_Question(ms);
                        }
                        break;
                    }
                }
                break;
            case PHN_SCR_RESULT:
                if (click){ v.menu = v.activity == v.level || !(settings.activities & (1u << v.activity)) ? v.level : v.activity; start_Round(ms); }
                if (hold){ v.menu = v.level; v.screen = PHN_SCR_MENU; redraw = true; }
                if (confettiStart && ms - confettiStart < 2500) redraw = true;
                break;
            case PHN_SCR_STOP:
                if (click || hold){ v.screen = PHN_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == PHN_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;

        say_Pump(ms, settings.voice);
        if (redraw){ redraw = false; phn_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(PHN_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    mtb_Usb_Input_Close();
    kk_End(*k);
    mtb_Write_Nvs_Struct(PHN_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(q);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void phn_Values(JsonObject values){
    Phn_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    values["letterCase"] = s->letterCase;
    values["voice"] = s->voice;
    for (int i = 0; i < PHN_LEVELS; i++) values[ACTIVITY_KEYS[i]] = (s->activities >> i) & 1;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[112];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % PHN_CHILDREN;
        uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != PHN_BY_AGE ? s->startLevel : phn_Level_For_Age(k.ages[c]));
        lv = phn_Enabled_Level(lv, s->activities);
        char name[12];
        snprintf(name, sizeof(name), "%s", phn_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (s->rounds[real]){
            int known = 0;
            for (uint32_t b = s->letters[real]; b; b &= b - 1) known++;
            const unsigned pc = s->asked[real] ? (unsigned)(s->right[real] * 100u / s->asked[real]) : 0;
            snprintf(t, sizeof(t), "Level %u (%s), %u%% right first time, %d of 26 letters found, %u rounds", lv + 1, name, pc, known, s->rounds[real]);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, name);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
