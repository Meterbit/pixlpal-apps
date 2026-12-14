/**
 * Number Garden, ID {19,17} (KIDS, ages 3-8): counting and first sums. Pixlpal asks (out loud when speaking is on) and
 * the child picks the answer from three with the knob. Five activities, which are also the levels: Count, More (most and
 * fewest), Add within 10, Take Away within 10 and Add to 20. Rounds of 8; the level follows how the child does. Every
 * right answer makes the child's own garden grow (a seed planted, a plant grown), and growing plants grow once more each
 * new day the child plays; a garden in full bloom earns extra stars and a fresh one. Stars and play time are the
 * child's in Kids Learning (one daily limit and bedtime for every kids app).
 *
 * Speech: one thing said at a time. What is to be said waits until the last has had time to finish (Pixlpal takes one
 * request every 2 s); something newer replaces what is still waiting, so nothing piles up.
 *
 * The knob: turn to choose, press to pick, press twice to hear the question again, hold to go back.
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "ngd_App.h"
#include "ngd_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

EXT_RAM_BSS_ATTR TaskHandle_t numberGarden_Task_H = NULL;
static void numberGarden_App_Task(void* dApplication);
static void ngd_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *numberGarden_App;
Mtb_Applications* numberGarden_App_GetInstance() {
    if (!numberGarden_App){
        numberGarden_App = new Mtb_Applications_StatusBar(numberGarden_App_Task, &numberGarden_Task_H, "Number Garden", {19,17}, 8192);
        numberGarden_App->mtb_App_Set_Mobile_UI(NGD_UI_MANIFEST, NGD_UI_API, nullptr, ngd_Values);
    }
    return numberGarden_App;
}
MTB_REGISTER_APP(numberGarden_App, 19, 17)

EXT_RAM_BSS_ATTR static Ngd_Settings_t settings;
EXT_RAM_BSS_ATTR static Ngd_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false, gardenReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Ngd_Settings_t& s){
    ngd_Settings_Default(s);
    Ngd_Settings_t* saved = (Ngd_Settings_t*)heap_caps_calloc(1, sizeof(Ngd_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(NGD_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == NGD_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    ngd_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Ngd_Settings_t* begin_Change(void){
    Ngd_Settings_t* n = (Ngd_Settings_t*)heap_caps_malloc(sizeof(Ngd_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Ngd_Settings_t* n){
    ngd_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(NGD_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-4, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= NGD_LEVELS && v != NGD_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Ngd_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    if (appOpen) progressReset = true;
    end_Change(n);
}

// 1 {"aCount" | "aMore" | "aAdd" | "aTake" | "aAdd20": 0/1}
static const char* const ACTIVITY_KEYS[NGD_LEVELS] = {"aCount", "aMore", "aAdd", "aTake", "aAdd20"};
static void cmd_Activity(JsonDocument& c){
    for (int i = 0; i < NGD_LEVELS; i++){
        if (c[ACTIVITY_KEYS[i]].isNull()) continue;
        long v;
        if (!mtb_Kit_Json_Range(c[ACTIVITY_KEYS[i]], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
        Ngd_Settings_t* n = begin_Change();
        if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
        const uint8_t a = v ? (uint8_t)(n->activities | (1u << i)) : (uint8_t)(n->activities & ~(1u << i));
        if (!(a & NGD_ALL_ACTIVITIES)){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }     // one stays on
        n->activities = a;
        end_Change(n);
        return;
    }
    mtb_Ble_App_Cmd_Reject();
}

// 2 {} levels and scores start again (the gardens are kept)
static void cmd_Reset(JsonDocument&){
    Ngd_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    memset(n->rounds, 0, sizeof(n->rounds));
    memset(n->right, 0, sizeof(n->right));
    memset(n->asked, 0, sizeof(n->asked));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// 3 {} every garden starts again
static void cmd_Gardens(JsonDocument&){
    Ngd_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    for (int c = 0; c < NGD_CHILDREN; c++){ const uint32_t day = n->garden[c].day; memset(&n->garden[c], 0, sizeof(n->garden[c])); n->garden[c].day = day; }
    if (appOpen) gardenReset = true;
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
static void say_Pump(uint32_t ms){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    if (snd_Say(sayText, "en-GB", nullptr, 0, 0.4f, false)){
        sayWaiting = false;
        // Speech begins a moment later and takes about 70 ms a letter; Pixlpal takes one request every 2 s.
        const uint32_t len = (uint32_t)strlen(sayText);
        const uint32_t gap = 1200 + 70 * len;
        sayAfter = ms + (gap < 2100 ? 2100 : gap);
    } else sayAfter = ms + 300;
}

// The app -------------------------------------------------------------------------------------------------------------
static void numberGarden_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Activity, cmd_Reset, cmd_Gardens);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = gardenReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Ngd_Question_t* q = (Ngd_Question_t*)heap_caps_calloc(2, sizeof(Ngd_Question_t), MALLOC_CAP_SPIRAM);
    if (!k || !q){ heap_caps_free(k); heap_caps_free(q); mtb_Delete_This_App(THIS_APP); return; }
    Ngd_Question_t* last = q + 1;
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    Ngd_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.q = q;
    v.wrong = -1;
    v.screen = k->count > 1 ? NGD_SCR_PICK : NGD_SCR_MENU;
    v.pick = k->child;
    uint8_t tries = 0;                      // wrong picks on this question
    bool missed = false;                    // any wrong pick on this question
    bool dayChecked = false;                // the garden grown for today (once the clock is known)
    uint32_t phaseMs = 0, markStart = 0, lastSecond = 0, lastAnim = 0, confettiStart = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % NGD_CHILDREN; };
    auto garden_Of = [&]() -> Ngd_Garden_t& { return settings.garden[real_Child()]; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != NGD_BY_AGE ? settings.startLevel : ngd_Level_For_Age(kk_Age(*k));
        l = ngd_Enabled_Level(l, settings.activities);
        return l;
    };
    auto child_Setup = [&](){
        v.garden = &garden_Of();
        v.level = level_Of();
        v.menu = v.level;
        v.grewOvernight = 0;
        dayChecked = false;
    };
    child_Setup();
    auto ask = [&](){
        char t[120];
        ngd_Prompt(*q, t, sizeof(t));
        say(*k, t);
    };
    auto next_Question = [&](uint32_t ms){
        *last = *q;
        ngd_Make(*q, v.activity, v.number ? last : nullptr, rng);
        v.number++;
        v.cursor = 1;
        v.wrong = -1;
        v.phase = NGD_ASKING;
        tries = 0;
        missed = false;
        phaseMs = ms;
        ask();
        redraw = true;
    };
    auto start_Round = [&](uint32_t ms){
        Ngd_Garden_t& g = garden_Of();
        if (ngd_Complete(g)){ ngd_Fresh(g); dirty = true; }       // a full garden was celebrated: a new one
        v.activity = ngd_Enabled_Level(v.menu, settings.activities);
        v.number = 0;
        v.right = 0;
        v.grown = 0;
        memset(v.marks, 0, sizeof(v.marks));
        markStart = 0;
        v.screen = NGD_SCR_ASK;
        next_Question(ms);
    };
    auto end_Round = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.stars = ngd_Stars(v.right);
        v.complete = ngd_Complete(garden_Of());
        if (v.complete) v.stars = (uint16_t)(v.stars + NGD_GARDEN_STARS);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.rounds[real]++;
        const uint8_t before = level_Of();
        v.levelUp = v.levelDown = false;
        // The level moves when the child plays it (playing another activity is practice).
        if (v.activity == before){
            const uint8_t next = ngd_Next_Level(before, v.right, settings.activities);
            v.levelUp = next > before;
            v.levelDown = next < before;
            settings.level[real] = next;
        }
        v.level = level_Of();
        dirty = true;
        v.screen = NGD_SCR_RESULT;
        confettiStart = v.right >= 6 || v.complete ? ms : 0;
        kk_Sound(*k, v.complete || v.levelUp ? KK_LEVEL_UP : v.right >= 6 ? KK_FANFARE : KK_SOFT);
        char t[120];
        const char* how = v.right >= 7 ? "Amazing!" : v.right >= 5 ? "Well done!" : v.right >= 3 ? "Good work!" : "Good try!";
        if (v.complete) snprintf(t, sizeof(t), "You got %u out of 8. Wow, your garden is in full bloom!", v.right);
        else if (v.levelUp){
            static const char* const NEXT[NGD_LEVELS] = {"counting", "most and fewest", "adding", "taking away", "adding to 20"};
            snprintf(t, sizeof(t), "You got %u out of 8. %s Next, let's try %s!", v.right, how, NEXT[v.level % NGD_LEVELS]);
        }
        else snprintf(t, sizeof(t), "You got %u out of 8. %s%s", v.right, how, v.grown ? " Look, your garden grew!" : "");
        say(*k, t);
        redraw = true;
    };
    auto choose = [&](uint8_t c, uint32_t ms){
        const uint8_t real = real_Child();
        char t[96];
        if (c == q->answer){
            v.phase = NGD_RIGHT;
            phaseMs = ms;
            settings.asked[real]++;
            if (!missed){ v.right++; settings.right[real]++; }
            v.marks[v.number - 1] = missed ? NGD_MARK_MISSED : NGD_MARK_RIGHT;
            markStart = ms;
            const int spot = ngd_Water(garden_Of(), rng);
            if (spot >= 0) v.grown |= 1u << spot;
            kk_Sound(*k, KK_YAY);
            char a[80];
            ngd_Answer_Text(*q, a, sizeof(a));
            snprintf(t, sizeof(t), "Yes! %s", a);
            say(*k, t);
        } else {
            missed = true;
            v.wrong = (int8_t)c;
            kk_Sound(*k, KK_OOPS);
            phaseMs = ms;
            if (++tries < 2){ v.phase = NGD_WRONG; say(*k, "Try again."); }
            else {
                // The second miss: the answer is shown and said.
                settings.asked[real]++;
                v.phase = NGD_SHOW;
                v.marks[v.number - 1] = NGD_MARK_MISSED;
                markStart = ms;
                ngd_Answer_Text(*q, t, sizeof(t));
                say(*k, t);
            }
        }
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Ngd_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset, newGardens = gardenReset;
            progressReset = gardenReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress and gardens grown here meanwhile are kept, unless the phone reset them.
            if (!reset){
                memcpy(settings.level, keep.level, sizeof(settings.level));
                memcpy(settings.rounds, keep.rounds, sizeof(settings.rounds));
                memcpy(settings.right, keep.right, sizeof(settings.right));
                memcpy(settings.asked, keep.asked, sizeof(settings.asked));
            }
            if (!newGardens) memcpy(settings.garden, keep.garden, sizeof(settings.garden));
            ngd_Settings_Clamp(settings);
            if (v.screen == NGD_SCR_MENU){ v.level = level_Of(); if (reset || !(settings.activities & (1u << v.menu))) v.menu = v.level; }
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == NGD_SCR_ASK || v.screen == NGD_SCR_RESULT;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = NGD_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }
        // A new day: the child's growing plants grow once (when the child is known and the clock is set).
        if (!dayChecked && v.screen != NGD_SCR_PICK && now > 1700000000u){
            dayChecked = true;
            const uint8_t grew = ngd_New_Day(garden_Of(), kk_Local_Day(now));
            if (grew){ v.grewOvernight = grew; say(*k, "Look! Your garden grew overnight!"); redraw = true; }
            dirty = true;
        }

        int t = turns;
        if (t) turns = 0;
        const uint8_t clicks = clicksRequested;
        clicksRequested = 0;
        const bool click = clicks == 1, again = clicks >= 2;
        const bool hold = longPressRequested;
        longPressRequested = false;
        const int dir = t > 0 ? 1 : t < 0 ? -1 : 0;
        v.ms = ms;

        switch (v.screen){
            case NGD_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; child_Setup(); v.screen = NGD_SCR_MENU; redraw = true; }
                break;
            case NGD_SCR_MENU:
                if (dir){
                    // Only the activities that are on.
                    for (int i = 1; i <= NGD_LEVELS; i++){
                        const uint8_t m = (uint8_t)((v.menu + NGD_LEVELS * 2 + dir * i) % NGD_LEVELS);
                        if (settings.activities & (1u << m)){ v.menu = m; break; }
                    }
                    v.grewOvernight = 0;
                    redraw = true;
                    kk_Sound(*k, KK_CLICK);
                }
                if (click || again){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = NGD_SCR_STOP; redraw = true; }
                    else start_Round(ms);
                }
                if (hold && k->count > 1){ v.screen = NGD_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case NGD_SCR_ASK:
                if (hold){ say_Quiet(); v.screen = NGD_SCR_MENU; v.menu = v.activity; v.grewOvernight = 0; redraw = true; break; }
                if (markStart && ms - markStart < 650){ v.markMs = ms - markStart; redraw = true; }
                else v.markMs = 10000;
                switch (v.phase){
                    case NGD_ASKING:
                        if (dir){ v.cursor = (uint8_t)((v.cursor + 3 + dir) % 3); redraw = true; }
                        if (again) ask();
                        if (click) choose(v.cursor, ms);
                        break;
                    case NGD_WRONG:
                        if (ms - phaseMs >= 1300){ v.phase = NGD_ASKING; v.wrong = -1; redraw = true; }
                        break;
                    default: {     // right, or the answer shown
                        const bool show = v.phase == NGD_SHOW;
                        const uint32_t wait = show ? 3600 : 2600;
                        const bool flash = show && (ms - phaseMs) / 300 % 2 == 0;
                        if (flash != v.flash){ v.flash = flash; redraw = true; }
                        if (ms - phaseMs >= wait || (click && ms - phaseMs >= 600)){
                            if (v.number >= NGD_ROUND) end_Round(ms);
                            else next_Question(ms);
                        }
                        break;
                    }
                }
                break;
            case NGD_SCR_RESULT:
                if (click){ v.menu = v.activity == v.level || !(settings.activities & (1u << v.activity)) ? v.level : v.activity; start_Round(ms); }
                if (hold){ v.menu = v.level; v.grewOvernight = 0; v.screen = NGD_SCR_MENU; redraw = true; }
                break;
            case NGD_SCR_STOP:
                if (click || hold){ v.screen = NGD_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == NGD_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;
        // The garden is alive (the sun turns, a bee flies, what grew twinkles): about 8 frames a second.
        if ((v.screen == NGD_SCR_MENU || v.screen == NGD_SCR_RESULT) && ms - lastAnim >= 120){ lastAnim = ms; redraw = true; }

        say_Pump(ms);
        if (redraw){ redraw = false; ngd_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(NGD_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    kk_End(*k);
    mtb_Write_Nvs_Struct(NGD_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(q);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void ngd_Values(JsonObject values){
    Ngd_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    for (int i = 0; i < NGD_LEVELS; i++) values[ACTIVITY_KEYS[i]] = (s->activities >> i) & 1;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[128];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % NGD_CHILDREN;
        uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != NGD_BY_AGE ? s->startLevel : ngd_Level_For_Age(k.ages[c]));
        lv = ngd_Enabled_Level(lv, s->activities);
        char name[12];
        snprintf(name, sizeof(name), "%s", ngd_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        const Ngd_Garden_t& g = s->garden[real];
        if (s->rounds[real]){
            const unsigned pc = s->asked[real] ? (unsigned)(s->right[real] * 100u / s->asked[real]) : 0;
            snprintf(t, sizeof(t), "Level %u (%s), %u%% right first time, %u rounds; garden: %u of %u in bloom, %u flowers grown",
                     lv + 1, name, pc, s->rounds[real], ngd_Blooms(g), NGD_SPOTS, g.bloomed);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, name);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
