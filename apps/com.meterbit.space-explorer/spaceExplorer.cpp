/**
 * Space Explorer, ID {19,20} (KIDS, ages 5-12): the Sun, the eight planets, the Moon and Halley's Comet, drawn in
 * colour. Explore flies from one to the next with the knob, each with its size next to Earth, its day, year, moons and
 * how hot or cold it is, and two fun facts, read out when speaking is on. The Quiz asks in rounds of 8 at three
 * levels that follow how the child does. A Rocket Trip counts down, blasts off and flies to a place the child chooses,
 * then tells how long real spacecraft took to get there. Stars and play time are the child's in Kids Learning (one
 * daily limit and bedtime for every kids app).
 *
 * Speech: one thing said at a time, as Phonics Pals: what is to be said waits until the last has had time to finish,
 * and something newer replaces what is still waiting.
 *
 * The knob: turn to choose (or fly to the next place), press to pick (Explore: more facts), press twice to hear it
 * again, hold to go back (from the menu: who is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "spx_App.h"
#include "spx_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

#define SPX_FRAME_MS    40              // screens that move are drawn this often

EXT_RAM_BSS_ATTR TaskHandle_t spaceExplorer_Task_H = NULL;
static void spaceExplorer_App_Task(void* dApplication);
static void spx_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *spaceExplorer_App;
Mtb_Applications* spaceExplorer_App_GetInstance() {
    if (!spaceExplorer_App){
        spaceExplorer_App = new Mtb_Applications_StatusBar(spaceExplorer_App_Task, &spaceExplorer_Task_H, "Space Explorer", {19,20}, 8192);
        spaceExplorer_App->mtb_App_Set_Mobile_UI(SPX_UI_MANIFEST, SPX_UI_API, nullptr, spx_Values);
    }
    return spaceExplorer_App;
}
MTB_REGISTER_APP(spaceExplorer_App, 19, 20)

EXT_RAM_BSS_ATTR static Spx_Settings_t settings;
EXT_RAM_BSS_ATTR static Spx_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Spx_Settings_t& s){
    spx_Settings_Default(s);
    Spx_Settings_t* saved = (Spx_Settings_t*)heap_caps_calloc(1, sizeof(Spx_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(SPX_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == SPX_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    spx_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Spx_Settings_t* begin_Change(void){
    Spx_Settings_t* n = (Spx_Settings_t*)heap_caps_malloc(sizeof(Spx_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Spx_Settings_t* n){
    spx_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(SPX_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-2, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= SPX_LEVELS && v != SPX_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Spx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    end_Change(n);
}

// 1 {"countdown": 3, 5 or 10}
static void cmd_Countdown(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["countdown"], 3, 10, v) || (v != 3 && v != 5 && v != 10)){ mtb_Ble_App_Cmd_Reject(); return; }
    Spx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->countdown = (uint8_t)v;
    end_Change(n);
}

// 2 {} levels, progress and trips start again
static void cmd_Reset(JsonDocument&){
    Spx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    memset(n->rounds, 0, sizeof(n->rounds));
    memset(n->right, 0, sizeof(n->right));
    memset(n->asked, 0, sizeof(n->asked));
    memset(n->visited, 0, sizeof(n->visited));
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
static void say_Pump(uint32_t ms){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    if (snd_Say(sayText, "en", nullptr, 0, 0.4f, false)){
        sayWaiting = false;
        // Speech begins a moment later and takes about 70 ms a letter; Pixlpal takes one request every 2 s.
        const uint32_t len = (uint32_t)strlen(sayText);
        const uint32_t gap = 1200 + 70 * len;
        sayAfter = ms + (gap < 2100 ? 2100 : gap);
    } else sayAfter = ms + 300;
}

// The countdown's beeps (unless the parent turned sounds off).
static void beep(const Kk_Session_t& k, bool last){
    if (!k.sound) return;
    static const Snd_Note_t TICK[] = {{880, 110}};
    static const Snd_Note_t GO[] = {{523, 90}, {784, 90}, {1047, 120}, {1568, 380}};
    if (last) snd_Play(GO, 4, 0.45f, true);
    else snd_Play(TICK, 1, 0.35f, true);
}

// The app -------------------------------------------------------------------------------------------------------------
static void spaceExplorer_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Countdown, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Spx_Question_t* q = (Spx_Question_t*)heap_caps_calloc(1, sizeof(Spx_Question_t), MALLOC_CAP_SPIRAM);
    if (!k || !q){ heap_caps_free(k); heap_caps_free(q); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    uint64_t used = 0;
    uint8_t trips[SPX_BODIES];
    const int tripCount = spx_Trips(trips, SPX_BODIES);
    int tripIndex = 0;
    for (int i = 0; i < tripCount; i++) if (trips[i] == SPX_MOON) tripIndex = i;
    Spx_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.q = q;
    v.wrong = -1;
    v.body = SPX_EARTH;
    v.screen = k->count > 1 ? SPX_SCR_PICK : SPX_SCR_MENU;
    v.pick = k->child;
    uint8_t tries = 0;
    bool missed = false;
    const char* praise = nullptr;
    uint32_t phaseMs = 0, lastSecond = 0, confettiStart = 0, flyStart = 0, tripStart = 0, sayAt = 0, drawnMs = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % SPX_CHILDREN; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != SPX_BY_AGE ? settings.startLevel : spx_Level_For_Age(kk_Age(*k));
        return l;
    };
    v.real = real_Child();
    v.level = level_Of();
    // Explore: what is said about a body (its name, where it is and its first fun fact), or a fun fact.
    auto say_Body = [&](){
        const Spx_Info_t& in = SPX_INFO[v.body];
        char t[200];
        if (v.page == 0) snprintf(t, sizeof(t), "%s. %s", in.spoken, in.fun[0]);
        else snprintf(t, sizeof(t), "%s", in.fun[(v.page - 1) % SPX_FUN]);
        say(*k, t);
    };
    auto ask = [&](bool withPraise){
        char t[200], p[160];
        spx_Prompt(*q, p, sizeof(p));
        if (withPraise && praise) snprintf(t, sizeof(t), "%s %s", praise, p);
        else snprintf(t, sizeof(t), "%s", p);
        say(*k, t);
    };
    auto next_Question = [&](uint32_t ms){
        spx_Make(*q, v.level, used, rng);
        v.number++;
        v.cursor = 1;
        v.wrong = -1;
        v.phase = SPX_ASKING;
        tries = 0;
        missed = false;
        phaseMs = ms;
        ask(true);
        praise = nullptr;
        redraw = true;
    };
    auto start_Round = [&](uint32_t ms){
        v.level = level_Of();
        v.number = 0;
        v.right = 0;
        used = 0;
        praise = nullptr;
        v.screen = SPX_SCR_ASK;
        next_Question(ms);
    };
    auto end_Round = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.stars = spx_Stars(v.right);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.rounds[real]++;
        const uint8_t before = level_Of();
        const uint8_t next = spx_Next_Level(before, v.right);
        v.levelUp = next > before;
        v.levelDown = next < before;
        settings.level[real] = next;
        v.level = next;
        dirty = true;
        v.screen = SPX_SCR_RESULT;
        confettiStart = v.right >= 6 ? ms : 0;
        kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.right >= 6 ? KK_FANFARE : KK_SOFT);
        char t[96];
        const char* how = v.right >= 7 ? "Out of this world!" : v.right >= 5 ? "Well done!" : v.right >= 3 ? "Good work!" : "Good try!";
        if (v.levelUp) snprintf(t, sizeof(t), "You got %u out of 8. %s You are now a %s!", v.right, how,
                                v.level == SPX_ASTRONAUT ? "space astronaut" : "space commander");
        else snprintf(t, sizeof(t), "You got %u out of 8. %s", v.right, how);
        say(*k, t);
        redraw = true;
    };
    auto choose = [&](uint8_t c, uint32_t ms){
        const uint8_t real = real_Child();
        char t[200], a[180];
        if (c == q->answer){
            v.phase = SPX_RIGHT;
            phaseMs = ms;
            settings.asked[real]++;
            if (!missed){ v.right++; settings.right[real]++; }
            kk_Sound(*k, KK_YAY);
            spx_Answer_Text(*q, a, sizeof(a));
            snprintf(t, sizeof(t), "Yes! %s", a);
            say(*k, t);
        } else {
            missed = true;
            v.wrong = (int8_t)c;
            kk_Sound(*k, KK_OOPS);
            phaseMs = ms;
            if (++tries < 2){ v.phase = SPX_WRONG; say(*k, "Try again."); }
            else {
                settings.asked[real]++;
                v.phase = SPX_SHOW;
                spx_Answer_Text(*q, a, sizeof(a));
                say(*k, a);
            }
        }
        dirty = true;
        redraw = true;
    };
    auto trip_Choose = [&](){
        v.screen = SPX_SCR_TRIP;
        v.trip = SPX_TRIP_CHOOSE;
        v.body = trips[tripIndex];
        v.newPlace = false;
        confettiStart = 0;
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        v.ms = ms;
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Spx_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset;
            progressReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress made here meanwhile is kept, unless the phone reset it.
            if (!reset) for (int i = 0; i < SPX_CHILDREN; i++){
                if (settings.level[i] != 0xFF) settings.level[i] = keep.level[i];
                settings.rounds[i] = keep.rounds[i];
                settings.right[i] = keep.right[i];
                settings.asked[i] = keep.asked[i];
                settings.visited[i] = keep.visited[i];
            }
            spx_Settings_Clamp(settings);
            dirty = redraw = true;
        }
        if (v.screen == SPX_SCR_MENU){
            const uint8_t l = level_Of();
            if (l != v.level){ v.level = l; redraw = true; }
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == SPX_SCR_EXPLORE || v.screen == SPX_SCR_ASK || v.screen == SPX_SCR_RESULT ||
                                    v.screen == SPX_SCR_TRIP;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = SPX_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }
        const bool speak = k->speak != 0;
        if (speak != v.speak){ v.speak = speak; redraw = true; }

        const int t = turns;
        if (t) turns = 0;
        const uint8_t clicks = clicksRequested;
        clicksRequested = 0;
        const bool click = clicks == 1, again = clicks >= 2;
        const bool hold = longPressRequested;
        longPressRequested = false;
        const int dir = t > 0 ? 1 : t < 0 ? -1 : 0;

        switch (v.screen){
            case SPX_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    kk_Select(*k, v.pick);
                    playing = (int8_t)k->child;
                    v.real = real_Child();
                    v.level = level_Of();
                    v.screen = SPX_SCR_MENU;
                    redraw = true;
                }
                break;
            case SPX_SCR_MENU:
                if (dir){ v.menu = (uint8_t)((v.menu + SPX_MENU_COUNT + dir) % SPX_MENU_COUNT); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click || again){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = SPX_SCR_STOP; redraw = true; }
                    else if (v.menu == SPX_MENU_QUIZ) start_Round(ms);
                    else if (v.menu == SPX_MENU_EXPLORE){
                        v.screen = SPX_SCR_EXPLORE;
                        v.body = SPX_EARTH;
                        v.page = 0;
                        flyStart = 0;
                        sayAt = ms + 300;
                        redraw = true;
                    } else { trip_Choose(); say(*k, "Where shall we fly to?"); }
                }
                if (hold && k->count > 1){ v.screen = SPX_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case SPX_SCR_EXPLORE:
                if (hold){ say_Quiet(); v.screen = SPX_SCR_MENU; redraw = true; break; }
                if (dir){
                    v.from = v.body;
                    v.body = (uint8_t)((v.body + SPX_BODIES + dir) % SPX_BODIES);
                    v.direction = (int8_t)dir;
                    v.page = 0;
                    flyStart = ms;
                    sayWaiting = false;
                    sayAt = ms + SPX_FLY_MS + 500;     // said once the knob rests
                    kk_Sound(*k, KK_CLICK);
                    redraw = true;
                }
                if (click){ v.page = (uint8_t)((v.page + 1) % (SPX_FUN + 1)); sayWaiting = false; sayAt = v.page ? ms : 0; redraw = true; }
                if (again){ sayAt = ms; sayAfter = 0; }
                if (sayAt && ms >= sayAt){ sayAt = 0; say_Body(); }
                break;
            case SPX_SCR_ASK:
                if (hold){ say_Quiet(); v.screen = SPX_SCR_MENU; v.menu = SPX_MENU_QUIZ; redraw = true; break; }
                switch (v.phase){
                    case SPX_ASKING:
                        if (dir){ v.cursor = (uint8_t)((v.cursor + 3 + dir) % 3); redraw = true; kk_Sound(*k, KK_CLICK); }
                        if (again) ask(false);
                        if (click) choose(v.cursor, ms);
                        break;
                    case SPX_WRONG:
                        if (ms - phaseMs >= 1300){ v.phase = SPX_ASKING; v.wrong = -1; redraw = true; }
                        break;
                    case SPX_RIGHT:
                    case SPX_SHOW: {
                        const bool show = v.phase == SPX_SHOW;
                        const uint32_t wait = q->kind == SPX_Q_PICK ? 5000 : show ? 3600 : 2600;
                        const bool flash = show && (ms - phaseMs) / 300 % 2 == 0;
                        if (flash != v.flash){ v.flash = flash; redraw = true; }
                        if (ms - phaseMs >= wait || (click && ms - phaseMs >= 600)){
                            if (v.number >= SPX_ROUND) end_Round(ms);
                            else next_Question(ms);
                        }
                        break;
                    }
                }
                break;
            case SPX_SCR_RESULT:
                if (click) start_Round(ms);
                if (hold){ v.screen = SPX_SCR_MENU; v.menu = SPX_MENU_QUIZ; redraw = true; }
                break;
            case SPX_SCR_TRIP:
                switch (v.trip){
                    case SPX_TRIP_CHOOSE:
                        if (hold){ say_Quiet(); v.screen = SPX_SCR_MENU; v.menu = SPX_MENU_TRIP; redraw = true; break; }
                        if (dir){
                            tripIndex = (tripIndex + tripCount + dir) % tripCount;
                            v.body = trips[tripIndex];
                            kk_Sound(*k, KK_CLICK);
                            sayWaiting = false;
                            sayAt = ms + 600;
                            redraw = true;
                        }
                        if (sayAt && ms >= sayAt){ sayAt = 0; say(*k, SPX_INFO[v.body].spoken); }
                        if (click || again){
                            v.trip = SPX_TRIP_COUNT;
                            v.count = settings.countdown;
                            tripStart = ms;
                            sayAt = 0;
                            say_Quiet();
                            beep(*k, false);
                            redraw = true;
                        }
                        break;
                    case SPX_TRIP_COUNT: {
                        if (hold){ trip_Choose(); break; }
                        const uint32_t gone = (ms - tripStart) / 1000;
                        const uint8_t n = gone >= settings.countdown ? 0 : (uint8_t)(settings.countdown - gone);
                        if (n != v.count){
                            v.count = n;
                            if (n == 0){ v.trip = SPX_TRIP_LIFT; tripStart = ms; beep(*k, true); say(*k, "Blast off!"); }
                            else beep(*k, false);
                            redraw = true;
                        }
                        break;
                    }
                    case SPX_TRIP_LIFT:
                        if (hold){ trip_Choose(); break; }
                        if (ms - tripStart >= SPX_LIFT_MS){ v.trip = SPX_TRIP_FLY; tripStart = ms; redraw = true; }
                        break;
                    case SPX_TRIP_FLY:
                        if (hold){ trip_Choose(); break; }
                        if (ms - tripStart >= SPX_CRUISE_MS){
                            const uint8_t real = real_Child();
                            v.trip = SPX_TRIP_ARRIVE;
                            tripStart = ms;
                            v.newPlace = !((settings.visited[real] >> v.body) & 1);
                            if (v.newPlace){
                                settings.visited[real] |= (uint16_t)(1u << v.body);
                                kk_Add_Stars(*k, 2);
                                dirty = true;
                                confettiStart = ms;
                            } else confettiStart = 0;
                            kk_Sound(*k, v.newPlace ? KK_FANFARE : KK_YAY);
                            say(*k, SPX_INFO[v.body].trip);
                            redraw = true;
                        }
                        break;
                    default:    // arrived
                        if (hold){ say_Quiet(); v.screen = SPX_SCR_MENU; v.menu = SPX_MENU_TRIP; redraw = true; break; }
                        if (click){ say_Quiet(); trip_Choose(); }
                        if (again) say(*k, SPX_INFO[v.body].trip);
                        break;
                }
                break;
            case SPX_SCR_STOP:
                if (click || hold){ v.screen = SPX_SCR_MENU; redraw = true; }
                break;
        }
        const bool celebrating = (v.screen == SPX_SCR_RESULT || (v.screen == SPX_SCR_TRIP && v.trip == SPX_TRIP_ARRIVE)) &&
                                 confettiStart && ms - confettiStart < 2500;
        v.confettiMs = celebrating ? ms - confettiStart + 1 : 0;
        v.flyMs = flyStart && ms - flyStart < SPX_FLY_MS ? ms - flyStart + 1 : 0;
        if (flyStart && !v.flyMs){ flyStart = 0; redraw = true; }
        v.tripMs = ms - tripStart;
        if (v.screen == SPX_SCR_TRIP && v.trip == SPX_TRIP_LIFT && v.tripMs > SPX_LIFT_MS) v.tripMs = SPX_LIFT_MS;
        if (v.screen == SPX_SCR_TRIP && v.trip == SPX_TRIP_FLY && v.tripMs > SPX_CRUISE_MS) v.tripMs = SPX_CRUISE_MS;
        // The sky twinkles and the planets turn: screens with them are drawn often, the rest when they change.
        const bool moving = v.screen != SPX_SCR_PICK && v.screen != SPX_SCR_STOP;
        if (moving && ms - drawnMs >= (v.flyMs || v.screen == SPX_SCR_TRIP ? 20u : SPX_FRAME_MS)) redraw = true;

        say_Pump(ms);
        if (redraw){ redraw = false; drawnMs = ms; spx_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(SPX_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    kk_End(*k);
    mtb_Write_Nvs_Struct(SPX_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(q);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void spx_Values(JsonObject values){
    Spx_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    values["countdown"] = s->countdown;
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[128];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % SPX_CHILDREN;
        const uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != SPX_BY_AGE ? s->startLevel : spx_Level_For_Age(k.ages[c]));
        char name[12];
        snprintf(name, sizeof(name), "%s", spx_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        const int visited = spx_Visited(*s, real);
        int n;
        if (s->rounds[real]){
            const unsigned pc = s->asked[real] ? (unsigned)(s->right[real] * 100u / s->asked[real]) : 0;
            n = snprintf(t, sizeof(t), "Level %u (%s), %u%% right first time, %u rounds", lv + 1, name, pc, s->rounds[real]);
        } else n = snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, name);
        if (visited && n > 0 && n < (int)sizeof(t)) snprintf(t + n, sizeof(t) - n, ", %d of %d places visited by rocket", visited, SPX_BODIES - 1);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
