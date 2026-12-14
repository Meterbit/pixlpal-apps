/**
 * Animal Quiz, ID {19,18} (KIDS, ages 3-8): 22 animals in original pixel art. Pixlpal asks (out loud when speaking is
 * on) and the child picks from three with the knob. Four activities, which are also the levels: Find It (the animal
 * named), Who Says (the animal that makes a noise: a little tune, then the noise said, as Pixlpal's notes can't make
 * animal noises), Name It (read the name) and Homes (where it lives). Rounds of 8; the level follows how the child does.
 * Stars and play time are the child's in Kids Learning (one daily limit and bedtime for every kids app).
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
#include "anq_App.h"
#include "anq_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

EXT_RAM_BSS_ATTR TaskHandle_t animalQuiz_Task_H = NULL;
static void animalQuiz_App_Task(void* dApplication);
static void anq_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *animalQuiz_App;
Mtb_Applications* animalQuiz_App_GetInstance() {
    if (!animalQuiz_App){
        animalQuiz_App = new Mtb_Applications_StatusBar(animalQuiz_App_Task, &animalQuiz_Task_H, "Animal Quiz", {19,18}, 8192);
        animalQuiz_App->mtb_App_Set_Mobile_UI(ANQ_UI_MANIFEST, ANQ_UI_API, nullptr, anq_Values);
    }
    return animalQuiz_App;
}
MTB_REGISTER_APP(animalQuiz_App, 19, 18)

EXT_RAM_BSS_ATTR static Anq_Settings_t settings;
EXT_RAM_BSS_ATTR static Anq_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Anq_Settings_t& s){
    anq_Settings_Default(s);
    Anq_Settings_t* saved = (Anq_Settings_t*)heap_caps_calloc(1, sizeof(Anq_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(ANQ_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == ANQ_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    anq_Settings_Clamp(s);
}

static uint8_t known_Count(uint32_t bits){ uint8_t n = 0; for (; bits; bits &= bits - 1) n++; return n; }

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Anq_Settings_t* begin_Change(void){
    Anq_Settings_t* n = (Anq_Settings_t*)heap_caps_malloc(sizeof(Anq_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Anq_Settings_t* n){
    anq_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(ANQ_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-3, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= ANQ_LEVELS && v != ANQ_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Anq_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    if (appOpen) progressReset = true;
    end_Change(n);
}

// 1 {"aFind" | "aSays" | "aName" | "aHome": 0/1}
static const char* const ACTIVITY_KEYS[ANQ_LEVELS] = {"aFind", "aSays", "aName", "aHome"};
static void cmd_Activity(JsonDocument& c){
    for (int i = 0; i < ANQ_LEVELS; i++){
        if (c[ACTIVITY_KEYS[i]].isNull()) continue;
        long v;
        if (!mtb_Kit_Json_Range(c[ACTIVITY_KEYS[i]], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
        Anq_Settings_t* n = begin_Change();
        if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
        const uint8_t a = v ? (uint8_t)(n->activities | (1u << i)) : (uint8_t)(n->activities & ~(1u << i));
        if (!(a & ANQ_ALL_ACTIVITIES)){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }     // one stays on
        n->activities = a;
        end_Change(n);
        return;
    }
    mtb_Ble_App_Cmd_Reject();
}

// 2 {} levels and progress start again
static void cmd_Reset(JsonDocument&){
    Anq_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    memset(n->rounds, 0, sizeof(n->rounds));
    memset(n->right, 0, sizeof(n->right));
    memset(n->asked, 0, sizeof(n->asked));
    memset(n->known, 0, sizeof(n->known));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = b.count >= 2 ? 2 : 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Speech: one waiting at most (with a little tune before it, for "who says"); sent once the one before has had time --
static char sayText[200];
static Snd_Note_t sayNotes[6];
static int sayNoteCount = 0;
static bool sayWaiting = false;
static uint32_t sayAfter = 0;

static void say(const Kk_Session_t& k, const char* text, const Snd_Note_t* notes = nullptr, int count = 0){
    if (!k.speak || !text || !text[0]){
        if (notes && count && k.sound) snd_Play(notes, count, 0.35f, false);      // the tune alone
        return;
    }
    strncpy(sayText, text, sizeof(sayText) - 1);
    sayText[sizeof(sayText) - 1] = 0;
    sayNoteCount = notes && k.sound ? (count > 6 ? 6 : count) : 0;
    if (sayNoteCount) memcpy(sayNotes, notes, sizeof(Snd_Note_t) * sayNoteCount);
    sayWaiting = true;
}
static void say_Quiet(void){ sayWaiting = false; snd_Stop(); }
static void say_Pump(uint32_t ms){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    if (snd_Say(sayText, "en-GB", sayNoteCount ? sayNotes : nullptr, sayNoteCount, 0.4f, false)){
        sayWaiting = false;
        // Speech begins a moment later and takes about 70 ms a letter; Pixlpal takes one request every 2 s.
        uint32_t tune = 0;
        for (int i = 0; i < sayNoteCount; i++) tune += sayNotes[i].ms;
        const uint32_t len = (uint32_t)strlen(sayText);
        const uint32_t gap = 1200 + 70 * len + tune;
        sayAfter = ms + (gap < 2100 ? 2100 : gap);
        sayNoteCount = 0;
    } else sayAfter = ms + 300;
}

// The little tune before "Who says...?": low and slow for big animals, quick and high for small ones.
static const Snd_Note_t* tune_For(uint8_t animal, int& count){
    static const Snd_Note_t BIG[] = {{147, 260}, {0, 60}, {110, 380}};
    static const Snd_Note_t MID[] = {{392, 130}, {523, 130}, {392, 130}, {659, 220}};
    static const Snd_Note_t SMALL[] = {{1319, 70}, {1568, 70}, {1760, 70}, {1568, 70}, {2093, 150}};
    switch (ANQ_ANIMALS[animal % ANQ_ANIMAL_COUNT].size){
        case 0: count = 3; return BIG;
        case 1: count = 4; return MID;
        default: count = 5; return SMALL;
    }
}

// The app -------------------------------------------------------------------------------------------------------------
static void animalQuiz_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Activity, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Anq_Question_t* q = (Anq_Question_t*)heap_caps_calloc(1, sizeof(Anq_Question_t), MALLOC_CAP_SPIRAM);
    if (!k || !q){ heap_caps_free(k); heap_caps_free(q); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    uint32_t used = 0;
    Anq_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.q = q;
    v.wrong = -1;
    v.screen = k->count > 1 ? ANQ_SCR_PICK : ANQ_SCR_MENU;
    v.pick = k->child;
    uint8_t tries = 0;                      // wrong picks on this question
    bool missed = false;                    // any wrong pick on this question
    uint32_t lastSecond = 0, confettiStart = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % ANQ_CHILDREN; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != ANQ_BY_AGE ? settings.startLevel : anq_Level_For_Age(kk_Age(*k));
        l = anq_Enabled_Level(l, settings.activities);
        return l;
    };
    auto child_Setup = [&](){ v.level = level_Of(); v.menu = v.level; v.met = known_Count(settings.known[real_Child()]); };
    child_Setup();
    auto ask = [&](){
        char t[120];
        anq_Prompt(*q, t, sizeof(t));
        if (q->kind == ANQ_SOUND){ int n = 0; const Snd_Note_t* tune = tune_For(q->animal, n); say(*k, t, tune, n); }
        else say(*k, t);
    };
    auto next_Question = [&](uint32_t ms){
        anq_Make(*q, v.activity, used, rng);
        v.number++;
        v.cursor = 1;
        v.wrong = -1;
        v.phase = ANQ_ASKING;
        v.phaseMs = ms;
        tries = 0;
        missed = false;
        ask();
        redraw = true;
    };
    auto start_Round = [&](uint32_t ms){
        v.activity = anq_Enabled_Level(v.menu, settings.activities);
        v.number = 0;
        v.right = 0;
        used = 0;
        memset(v.found, 0, sizeof(v.found));
        v.screen = ANQ_SCR_ASK;
        next_Question(ms);
    };
    auto end_Round = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.stars = anq_Stars(v.right);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.rounds[real]++;
        const uint8_t before = level_Of();
        v.levelUp = v.levelDown = false;
        // The level moves when the child plays it (playing another activity is practice).
        if (v.activity == before){
            const uint8_t next = anq_Next_Level(before, v.right, settings.activities);
            v.levelUp = next > before;
            v.levelDown = next < before;
            settings.level[real] = next;
        }
        v.level = level_Of();
        v.met = known_Count(settings.known[real]);
        dirty = true;
        v.screen = ANQ_SCR_RESULT;
        confettiStart = v.right >= 6 ? ms : 0;
        kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.right >= 6 ? KK_FANFARE : KK_SOFT);
        static const char* const NEXT[ANQ_LEVELS] = {"finding animals", "animal noises", "animal names", "where animals live"};
        char t[120];
        const char* how = v.right >= 7 ? "Amazing!" : v.right >= 5 ? "Well done!" : v.right >= 3 ? "Good work!" : "Good try!";
        if (v.levelUp) snprintf(t, sizeof(t), "You got %u out of 8. %s Next, let's try %s!", v.right, how, NEXT[v.level % ANQ_LEVELS]);
        else snprintf(t, sizeof(t), "You got %u out of 8. %s", v.right, how);
        say(*k, t);
        redraw = true;
    };
    auto choose = [&](uint8_t c, uint32_t ms){
        const uint8_t real = real_Child();
        char t[120];
        if (c == q->answer){
            v.phase = ANQ_RIGHT;
            v.phaseMs = ms;
            settings.asked[real]++;
            if (!missed){ v.right++; settings.right[real]++; settings.known[real] |= 1u << q->animal; }
            v.found[v.number - 1] = (uint8_t)(q->animal | (missed ? 0x80 : 0));
            kk_Sound(*k, KK_YAY);
            char a[96];
            anq_Answer_Text(*q, a, sizeof(a));
            snprintf(t, sizeof(t), "Yes! %s", a);
            say(*k, t);
        } else {
            missed = true;
            v.wrong = (int8_t)c;
            kk_Sound(*k, KK_OOPS);
            v.phaseMs = ms;
            if (++tries < 2){ v.phase = ANQ_WRONG; say(*k, "Try again."); }
            else {
                // The second miss: the answer is shown and said.
                settings.asked[real]++;
                v.phase = ANQ_SHOW;
                v.found[v.number - 1] = (uint8_t)(q->animal | 0x80);
                anq_Answer_Text(*q, t, sizeof(t));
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
            const Anq_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset;
            progressReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress made here meanwhile is kept, unless the phone reset it.
            if (!reset){
                memcpy(settings.level, keep.level, sizeof(settings.level));
                memcpy(settings.rounds, keep.rounds, sizeof(settings.rounds));
                memcpy(settings.right, keep.right, sizeof(settings.right));
                memcpy(settings.asked, keep.asked, sizeof(settings.asked));
                memcpy(settings.known, keep.known, sizeof(settings.known));
            }
            anq_Settings_Clamp(settings);
            if (v.screen == ANQ_SCR_MENU){
                v.level = level_Of();
                if (reset || !(settings.activities & (1u << v.menu))) v.menu = v.level;
                v.met = known_Count(settings.known[real_Child()]);
            }
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == ANQ_SCR_ASK || v.screen == ANQ_SCR_RESULT;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = ANQ_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }

        const int t = turns;
        if (t) turns = 0;
        const uint8_t clicks = clicksRequested;
        clicksRequested = 0;
        const bool click = clicks == 1, again = clicks >= 2;
        const bool hold = longPressRequested;
        longPressRequested = false;
        const int dir = t > 0 ? 1 : t < 0 ? -1 : 0;
        v.ms = ms;

        switch (v.screen){
            case ANQ_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); playing = (int8_t)k->child; child_Setup(); v.screen = ANQ_SCR_MENU; redraw = true; }
                break;
            case ANQ_SCR_MENU:
                if (dir){
                    // Only the activities that are on.
                    for (int i = 1; i <= ANQ_LEVELS; i++){
                        const uint8_t m = (uint8_t)((v.menu + ANQ_LEVELS * 2 + dir * i) % ANQ_LEVELS);
                        if (settings.activities & (1u << m)){ v.menu = m; break; }
                    }
                    redraw = true;
                    kk_Sound(*k, KK_CLICK);
                }
                if (click || again){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = ANQ_SCR_STOP; redraw = true; }
                    else start_Round(ms);
                }
                if (hold && k->count > 1){ v.screen = ANQ_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case ANQ_SCR_ASK:
                if (hold){ say_Quiet(); v.screen = ANQ_SCR_MENU; v.menu = v.activity; v.met = known_Count(settings.known[real_Child()]); redraw = true; break; }
                switch (v.phase){
                    case ANQ_ASKING:
                        if (dir){ v.cursor = (uint8_t)((v.cursor + 3 + dir) % 3); redraw = true; }
                        if (again) ask();
                        if (click) choose(v.cursor, ms);
                        break;
                    case ANQ_WRONG:
                        if (ms - v.phaseMs >= 1300){ v.phase = ANQ_ASKING; v.wrong = -1; redraw = true; }
                        break;
                    default: {     // right (the picture hops), or the answer shown (it flashes)
                        const bool show = v.phase == ANQ_SHOW;
                        const uint32_t wait = show ? 3600 : 2600;
                        const bool flash = show && (ms - v.phaseMs) / 300 % 2 == 0;
                        if (flash != v.flash){ v.flash = flash; redraw = true; }
                        if (!show && ms - v.phaseMs < 1300) redraw = true;
                        if (ms - v.phaseMs >= wait || (click && ms - v.phaseMs >= 600)){
                            if (v.number >= ANQ_ROUND) end_Round(ms);
                            else next_Question(ms);
                        }
                        break;
                    }
                }
                break;
            case ANQ_SCR_RESULT:
                if (click){ v.menu = v.activity == v.level || !(settings.activities & (1u << v.activity)) ? v.level : v.activity; start_Round(ms); }
                if (hold){ v.menu = v.level; v.screen = ANQ_SCR_MENU; redraw = true; }
                if (confettiStart && ms - confettiStart < 2500) redraw = true;
                break;
            case ANQ_SCR_STOP:
                if (click || hold){ v.screen = ANQ_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == ANQ_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;

        say_Pump(ms);
        if (redraw){ redraw = false; anq_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(ANQ_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    kk_End(*k);
    mtb_Write_Nvs_Struct(ANQ_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(q);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void anq_Values(JsonObject values){
    Anq_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    for (int i = 0; i < ANQ_LEVELS; i++) values[ACTIVITY_KEYS[i]] = (s->activities >> i) & 1;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[128];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % ANQ_CHILDREN;
        uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != ANQ_BY_AGE ? s->startLevel : anq_Level_For_Age(k.ages[c]));
        lv = anq_Enabled_Level(lv, s->activities);
        char name[12];
        snprintf(name, sizeof(name), "%s", anq_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (s->rounds[real]){
            const unsigned pc = s->asked[real] ? (unsigned)(s->right[real] * 100u / s->asked[real]) : 0;
            snprintf(t, sizeof(t), "Level %u (%s), %u%% right first time, knows %u of %u animals, %u rounds",
                     lv + 1, name, pc, known_Count(s->known[real]), ANQ_ANIMAL_COUNT, s->rounds[real]);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, name);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
