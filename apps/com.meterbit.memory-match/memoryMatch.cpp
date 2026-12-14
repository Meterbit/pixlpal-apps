/**
 * Memory Match, ID {19,16} (KIDS, ages 3-10): the pairs game. Cards lie face down; the child turns two at a time with
 * the knob, and a pair that matches stays up (Pixlpal says what it is). Five levels, from 3 pairs to 12, that follow how
 * the child does; fewer tries earn more stars. Four picture sets (animals, fruit, vehicles, shapes), and two children
 * can play together, taking turns. Stars and play time are the child's in Kids Learning (one daily limit and bedtime
 * for every kids app).
 *
 * Speech: one thing said at a time. What is to be said waits until the last has had time to finish (Pixlpal takes one
 * request every 2 s); something newer replaces what is still waiting, so nothing piles up.
 *
 * The knob: turn to choose or to move between the cards; press to choose or turn a card over; hold to go back (from the
 * menu: who is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "mem_App.h"
#include "mem_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

EXT_RAM_BSS_ATTR TaskHandle_t memoryMatch_Task_H = NULL;
static void memoryMatch_App_Task(void* dApplication);
static void mem_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *memoryMatch_App;
Mtb_Applications* memoryMatch_App_GetInstance() {
    if (!memoryMatch_App){
        memoryMatch_App = new Mtb_Applications_StatusBar(memoryMatch_App_Task, &memoryMatch_Task_H, "Memory Match", {19,16}, 8192);
        memoryMatch_App->mtb_App_Set_Mobile_UI(MEM_UI_MANIFEST, MEM_UI_API, nullptr, mem_Values);
    }
    return memoryMatch_App;
}
MTB_REGISTER_APP(memoryMatch_App, 19, 16)

EXT_RAM_BSS_ATTR static Mem_Settings_t settings;
EXT_RAM_BSS_ATTR static Mem_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Mem_Settings_t& s){
    mem_Settings_Default(s);
    Mem_Settings_t* saved = (Mem_Settings_t*)heap_caps_calloc(1, sizeof(Mem_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(MEM_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == MEM_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    mem_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Mem_Settings_t* begin_Change(void){
    Mem_Settings_t* n = (Mem_Settings_t*)heap_caps_malloc(sizeof(Mem_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Mem_Settings_t* n){
    mem_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(MEM_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-4, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= MEM_LEVELS && v != MEM_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Mem_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    memset(n->goodRun, 0, sizeof(n->goodRun));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// 1 {"peek": 0-2}
static void cmd_Peek(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["peek"], 0, MEM_PEEK_ALWAYS, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Mem_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->peek = (uint8_t)v;
    end_Change(n);
}

// 2 {"tAnimals" | "tFruit" | "tVehicles" | "tShapes": 0/1}
static const char* const THEME_KEYS[MEM_THEMES] = {"tAnimals", "tFruit", "tVehicles", "tShapes"};
static void cmd_Theme(JsonDocument& c){
    for (int i = 0; i < MEM_THEMES; i++){
        if (c[THEME_KEYS[i]].isNull()) continue;
        long v;
        if (!mtb_Kit_Json_Range(c[THEME_KEYS[i]], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
        Mem_Settings_t* n = begin_Change();
        if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
        const uint8_t t = v ? (uint8_t)(n->themes | (1u << i)) : (uint8_t)(n->themes & ~(1u << i));
        if (!(t & MEM_ALL_THEMES)){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }     // one stays on
        n->themes = t;
        end_Change(n);
        return;
    }
    mtb_Ble_App_Cmd_Reject();
}

// 3 {"twoPlayer": 0/1}
static void cmd_Two(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["twoPlayer"], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Mem_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->twoPlayer = (uint8_t)v;
    end_Change(n);
}

// 4 {} levels and best scores start again
static void cmd_Reset(JsonDocument&){
    Mem_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    memset(n->goodRun, 0, sizeof(n->goodRun));
    memset(n->best, 0, sizeof(n->best));
    memset(n->games, 0, sizeof(n->games));
    memset(n->pairs, 0, sizeof(n->pairs));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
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

// A card turning, a pair that doesn't match (soft, so a miss never feels like a telling-off).
static void flip_Sound(const Kk_Session_t& k){
    if (!k.sound) return;
    static const Snd_Note_t FLIP[] = {{1175, 30}, {1568, 30}};
    snd_Play(FLIP, 2, 0.2f, false);
}
static void miss_Sound(const Kk_Session_t& k){
    if (!k.sound) return;
    static const Snd_Note_t MISS[] = {{523, 110}, {440, 170}};
    snd_Play(MISS, 2, 0.22f, false);
}

static void name_Of(const Kk_Session_t& k, uint8_t child, char* out, size_t n){
    snprintf(out, n, "%s", child < k.count ? k.names[child] : "");
}

// The app -------------------------------------------------------------------------------------------------------------
enum After_t : uint8_t { AFTER_NONE = 0, AFTER_CHECK, AFTER_HIDE, AFTER_PEEK };
#define FLIP_MS 240

static void memoryMatch_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Peek, cmd_Theme, cmd_Two, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Mem_Game_t* g = (Mem_Game_t*)heap_caps_calloc(1, sizeof(Mem_Game_t), MALLOC_CAP_SPIRAM);
    if (!k || !g){ heap_caps_free(k); heap_caps_free(g); mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    Mem_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.g = g;
    v.screen = k->count > 1 ? MEM_SCR_PICK : MEM_SCR_MENU;
    v.pick = k->child;
    v.matchA = v.matchB = MEM_NONE;
    v.flipCard[0] = v.flipCard[1] = MEM_NONE;
    uint8_t after = AFTER_NONE;
    uint32_t phaseMs = 0, flipMs = 0, lastSecond = 0, confettiStart = 0;
    bool redraw = true, dirty = false, flipping = false, peekFlip = false;

    auto real_Of = [&](uint8_t child) -> uint8_t { return k->real[child < k->count ? child : 0] % MEM_CHILDREN; };
    auto real_Child = [&]() -> uint8_t { return real_Of(k->child); };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != MEM_BY_AGE ? settings.startLevel : mem_Level_For_Age(kk_Age(*k));
        return l;
    };
    auto other_Child = [&](uint8_t from) -> uint8_t {
        for (uint8_t i = 1; i < k->count; i++){ const uint8_t c = (uint8_t)((from + i) % k->count); if (c != k->child) return c; }
        return from;
    };
    auto menu_Setup = [&](){
        v.level = level_Of();
        v.twoTile = settings.twoPlayer && k->count >= 2;
        v.names[0] = k->child;
        v.names[1] = other_Child(k->child);
        if (v.menu == MEM_MENU_TWO && !v.twoTile) v.menu = MEM_THEMES - 1;
        if (v.menu < MEM_THEMES) v.menu = mem_Enabled_Theme(v.menu, settings.themes);
    };
    v.menu = settings.theme[real_Child()];
    menu_Setup();

    auto start_Flip = [&](uint8_t a, uint8_t b, bool up, uint8_t then, uint32_t ms){
        v.flipCard[0] = a; v.flipCard[1] = b; v.flipUp = up; v.flipT = 0;
        flipping = true; flipMs = ms; after = then; redraw = true;
    };
    auto set_Phase = [&](uint8_t phase, uint32_t ms){ v.phase = phase; phaseMs = ms; redraw = true; };
    auto start_Game = [&](uint8_t theme, uint8_t players, uint32_t ms){
        uint8_t lv = level_Of();
        if (players == 2){
            // Two players: the younger child's grid by age (6 to 10 pairs), so both can enjoy it.
            const uint8_t a = mem_Level_For_Age(k->ages[v.names[0] % KK_CHILDREN]), b = mem_Level_For_Age(k->ages[v.names[1] % KK_CHILDREN]);
            lv = a < b ? a : b;
            if (lv < 1) lv = 1;
            if (lv > 3) lv = 3;
        }
        mem_Deal(*g, lv, theme, players, rng);
        v.cursor = 0;
        v.matchA = v.matchB = MEM_NONE;
        v.flipCard[0] = v.flipCard[1] = MEM_NONE;
        flipping = peekFlip = false;
        after = AFTER_NONE;
        v.screen = MEM_SCR_GAME;
        char t[80], a[20];
        if (players == 2){ name_Of(*k, v.names[0], a, sizeof(a)); snprintf(t, sizeof(t), "%s, you go first!", a); }
        else snprintf(t, sizeof(t), "Find the pairs!");
        if (mem_Peeks(settings.peek, lv)){ set_Phase(MEM_PEEK, ms); say(*k, players == 2 ? t : "Look closely!"); }
        else { set_Phase(MEM_PLAY, ms); say(*k, t); }
    };
    auto end_Game = [&](uint32_t ms){
        v.screen = MEM_SCR_RESULT;
        v.levelUp = v.levelDown = v.newBest = false;
        v.stars = 0;
        v.starsP[0] = v.starsP[1] = 0;
        char t[96];
        if (g->players == 2){
            const int win = g->score[0] > g->score[1] ? 0 : g->score[1] > g->score[0] ? 1 : -1;
            for (int p = 0; p < 2; p++){
                v.starsP[p] = (uint16_t)((g->score[p] + 1) / 2 + (win == p ? 2 : win < 0 ? 1 : 0));
                const uint8_t real = real_Of(v.names[p]);
                settings.games[real]++;
                settings.pairs[real] = (uint16_t)(settings.pairs[real] + g->score[p]);
            }
            // Stars for each: the partner's go to the partner (Kids Learning's active child changes for a moment).
            const uint8_t me = k->child;
            if (v.starsP[0]) kk_Add_Stars(*k, v.starsP[0]);
            if (v.starsP[1] && v.names[1] < k->count){ kk_Select(*k, v.names[1]); kk_Add_Stars(*k, v.starsP[1]); kk_Select(*k, me); }
            playing = (int8_t)k->child;
            char a[20];
            if (win < 0) snprintf(t, sizeof(t), "It's a tie! Well played, both of you!");
            else { name_Of(*k, v.names[win], a, sizeof(a)); snprintf(t, sizeof(t), "%s wins! Well played, both of you!", a); }
            confettiStart = ms;
            kk_Sound(*k, KK_FANFARE);
        } else {
            const uint8_t real = real_Child();
            v.rating = mem_Rating(g->pairs, g->tries);
            v.stars = mem_Stars(g->pairs, g->tries);
            if (v.stars) kk_Add_Stars(*k, v.stars);
            uint16_t& best = settings.best[real][g->level];
            v.newBest = !best || g->tries < best;
            if (v.newBest) best = g->tries;
            v.best = best;
            settings.games[real]++;
            settings.pairs[real] = (uint16_t)(settings.pairs[real] + g->found);
            const uint8_t next = mem_Next_Level(g->level, g->pairs, g->tries, settings.goodRun[real]);
            v.levelUp = next > g->level;
            v.levelDown = next < g->level;
            settings.level[real] = next;
            v.level = next;
            confettiStart = v.rating >= 2 || v.newBest ? ms : 0;
            kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.rating >= 2 ? KK_FANFARE : KK_SOFT);
            const char* how = v.rating == 3 ? "Amazing memory!" : v.rating == 2 ? "Well done!" : "Good work!";
            if (v.levelUp) snprintf(t, sizeof(t), "%s You found all the pairs in %u tries. Next time, %u pairs!", how, g->tries, mem_Pairs(next));
            else snprintf(t, sizeof(t), "%s You found all the pairs in %u tries.", how, g->tries);
        }
        say(*k, t);
        dirty = true;
        redraw = true;
    };

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Mem_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset;
            progressReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress made here meanwhile is kept, unless the phone reset it.
            if (!reset){
                memcpy(settings.level, keep.level, sizeof(settings.level));
                memcpy(settings.goodRun, keep.goodRun, sizeof(settings.goodRun));
                memcpy(settings.best, keep.best, sizeof(settings.best));
                memcpy(settings.games, keep.games, sizeof(settings.games));
                memcpy(settings.pairs, keep.pairs, sizeof(settings.pairs));
            }
            memcpy(settings.theme, keep.theme, sizeof(settings.theme));
            mem_Settings_Clamp(settings);
            if (v.screen == MEM_SCR_MENU) menu_Setup();
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == MEM_SCR_GAME || v.screen == MEM_SCR_RESULT;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = MEM_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
            }
        }

        const int t = turns;
        if (t) turns = 0;
        const int dir = t > 0 ? 1 : t < 0 ? -1 : 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;
        v.ms = ms;

        switch (v.screen){
            case MEM_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    kk_Select(*k, v.pick);
                    playing = (int8_t)k->child;
                    v.menu = settings.theme[real_Child()];
                    v.screen = MEM_SCR_MENU;
                    menu_Setup();
                    redraw = true;
                }
                break;
            case MEM_SCR_MENU:
                if (dir){
                    // The sets that are on, then the two-player tile.
                    const int n = v.twoTile ? MEM_THEMES + 1 : MEM_THEMES;
                    for (int i = 1; i <= n; i++){
                        const uint8_t m = (uint8_t)((v.menu + n * 2 + dir * i) % n);
                        if (m == MEM_MENU_TWO || (settings.themes & (1u << m))){ v.menu = m; break; }
                    }
                    redraw = true;
                    kk_Sound(*k, KK_CLICK);
                }
                if (click){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = MEM_SCR_STOP; redraw = true; }
                    else if (v.menu == MEM_MENU_TWO){
                        if (k->count == 2){ v.names[1] = other_Child(k->child); start_Game(mem_Enabled_Theme(settings.theme[real_Child()], settings.themes), 2, ms); }
                        else { v.pick = other_Child(k->child); v.screen = MEM_SCR_PARTNER; redraw = true; }
                    } else {
                        settings.theme[real_Child()] = v.menu;
                        dirty = true;
                        start_Game(v.menu, 1, ms);
                    }
                }
                if (hold && k->count > 1){ v.screen = MEM_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case MEM_SCR_PARTNER:
                if (dir){ v.pick = other_Child(v.pick); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){ v.names[0] = k->child; v.names[1] = v.pick; start_Game(mem_Enabled_Theme(settings.theme[real_Child()], settings.themes), 2, ms); }
                if (hold){ v.screen = MEM_SCR_MENU; menu_Setup(); redraw = true; }
                break;
            case MEM_SCR_GAME: {
                if (hold){ say_Quiet(); v.screen = MEM_SCR_MENU; menu_Setup(); redraw = true; break; }
                // The knob moves the cursor even while a card turns.
                if (v.phase == MEM_PLAY && dir){ v.cursor = mem_Step(*g, v.cursor, dir); redraw = true; }
                if (flipping){
                    const uint32_t since = ms - flipMs;
                    v.flipT = (uint8_t)(since >= FLIP_MS ? 255 : since * 255 / FLIP_MS);
                    redraw = true;
                    if (since < FLIP_MS) break;
                    flipping = false;
                    v.flipCard[0] = v.flipCard[1] = MEM_NONE;
                    peekFlip = false;
                    const uint8_t then = after;
                    after = AFTER_NONE;
                    if (then == AFTER_PEEK){
                        for (uint8_t c = 0; c < g->count; c++) if (g->state[c] == MEM_UP) g->state[c] = MEM_DOWN;
                        set_Phase(MEM_PLAY, ms);
                    } else if (then == AFTER_CHECK){
                        const uint8_t a = g->first, b = g->second;
                        if (mem_Check(*g)){
                            v.matchA = a; v.matchB = b;
                            kk_Sound(*k, KK_YAY);
                            int n = 0;
                            const Mem_Pic_t* pics = mem_Theme_Pics(g->theme, n);
                            if (g->pic[a] < n){
                                char w[40];
                                snprintf(w, sizeof(w), "%s!", pics[g->pic[a]].name);
                                w[0] = (char)toupper((unsigned char)w[0]);
                                say(*k, w);
                            }
                            set_Phase(MEM_MATCH, ms);
                        } else { miss_Sound(*k); set_Phase(MEM_MISS, ms); }
                    } else if (then == AFTER_HIDE){
                        mem_Hide(*g);
                        if (g->players == 2){
                            char a[20], w[48];
                            name_Of(*k, v.names[g->turn & 1], a, sizeof(a));
                            snprintf(w, sizeof(w), "%s's turn!", a);
                            say(*k, w);
                            set_Phase(MEM_SWAP, ms);
                        } else set_Phase(MEM_PLAY, ms);
                    }
                    break;
                }
                switch (v.phase){
                    case MEM_PEEK: {
                        // Every card shows a while (longer for more cards), then they all turn over.
                        const uint32_t show = 2500 + 350u * g->pairs;
                        if (ms - phaseMs >= show || (click && ms - phaseMs >= 800)){
                            for (uint8_t c = 0; c < g->count; c++) g->state[c] = MEM_UP;
                            peekFlip = true;
                            start_Flip(MEM_NONE, MEM_NONE, false, AFTER_PEEK, ms);
                            flip_Sound(*k);
                        }
                        break;
                    }
                    case MEM_PLAY:
                        if (click){
                            const uint8_t c = v.cursor;
                            if (mem_Turn(*g, c)){
                                flip_Sound(*k);
                                start_Flip(c, MEM_NONE, true, g->second != MEM_NONE ? AFTER_CHECK : AFTER_NONE, ms);
                            }
                        }
                        break;
                    case MEM_MATCH:
                        if (ms - phaseMs < 900){ redraw = true; break; }        // the pair glows
                        v.matchA = v.matchB = MEM_NONE;
                        if (mem_Done(*g)){ end_Game(ms); break; }
                        if (g->state[v.cursor] != MEM_DOWN) v.cursor = mem_Step(*g, v.cursor, 1);
                        set_Phase(MEM_PLAY, ms);
                        break;
                    case MEM_MISS:
                        // A good look at both, then they turn back (a press turns them sooner).
                        if (ms - phaseMs >= 1500 || (click && ms - phaseMs >= 400)){
                            flip_Sound(*k);
                            start_Flip(g->first, g->second, false, AFTER_HIDE, ms);
                        }
                        break;
                    default:    // MEM_SWAP: the other player's go
                        if (ms - phaseMs >= 1200 || click){
                            if (g->state[v.cursor] != MEM_DOWN) v.cursor = mem_Step(*g, v.cursor, 1);
                            set_Phase(MEM_PLAY, ms);
                        }
                        break;
                }
                break;
            }
            case MEM_SCR_RESULT:
                if (click){ start_Game(g->theme, g->players, ms); }
                if (hold){ v.screen = MEM_SCR_MENU; menu_Setup(); redraw = true; }
                if (confettiStart && ms - confettiStart < 2500) redraw = true;
                break;
            case MEM_SCR_STOP:
                if (click || hold){ v.screen = MEM_SCR_MENU; menu_Setup(); redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == MEM_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;
        v.flipAll = peekFlip && flipping;           // the cards shown at the start turn over together

        say_Pump(ms);
        if (redraw){ redraw = false; mem_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(MEM_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    kk_End(*k);
    mtb_Write_Nvs_Struct(MEM_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    heap_caps_free(g);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void mem_Values(JsonObject values){
    Mem_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    values["peek"] = s->peek;
    values["twoPlayer"] = s->twoPlayer;
    for (int i = 0; i < MEM_THEMES; i++) values[THEME_KEYS[i]] = (s->themes >> i) & 1;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[112];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % MEM_CHILDREN;
        const uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != MEM_BY_AGE ? s->startLevel : mem_Level_For_Age(k.ages[c]));
        char name[12];
        snprintf(name, sizeof(name), "%s", mem_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        if (s->games[real]){
            const uint16_t best = s->best[real][lv];
            if (best) snprintf(t, sizeof(t), "Level %u (%s, %u pairs), best %u tries, %u games, %u pairs found", lv + 1, name, mem_Pairs(lv), best, s->games[real], s->pairs[real]);
            else snprintf(t, sizeof(t), "Level %u (%s, %u pairs), %u games, %u pairs found", lv + 1, name, mem_Pairs(lv), s->games[real], s->pairs[real]);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s, %u pairs)", lv + 1, name, mem_Pairs(lv));
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
