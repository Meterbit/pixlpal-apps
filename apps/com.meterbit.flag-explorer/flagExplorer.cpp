/**
 * Flag Explorer, ID {19,19} (KIDS, ages 5-12): the flags of 87 countries with their capitals, continents and a fun
 * fact. Explore turns through them continent by continent, read out when speaking is on; the Quiz asks in rounds of 8
 * (a flag and three names, a name and three flags, a flag and three capitals), at three levels that follow how the
 * child does; and every country answered right first time is stamped in the child's Passport. Stars and play time
 * are the child's in Kids Learning (one daily limit and bedtime for every kids app).
 *
 * The flags are World Flags' SVGs (the woble/flags set on GitHub), fetched as they are needed, the next ones while the
 * child looks at these, and the last 24 kept in memory. Each of the 87 was checked by eye; Ireland's, which the set has
 * the wrong way round, is drawn from the app instead.
 *
 * Speech: one thing said at a time, as Phonics Pals: what is to be said waits until the last has had time to finish,
 * and something newer replaces what is still waiting.
 *
 * The knob: turn to choose (or to the next country), press to pick (Explore: the next continent), press twice to hear
 * it again, hold to go back (from the menu: who is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_kit_http.h"
#include "mtb_kit_image.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "flx_App.h"
#include "flx_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <ctype.h>

#define FLX_FLAG_URL        "https://raw.githubusercontent.com/woble/flags/refs/heads/master/SVG/3x2/%s.svg"
#define FLX_FLAG_MAX        (64 * 1024)
#define FLX_CACHE           24
#define FLX_RETRY_MS        20000           // a flag that could not be fetched is tried again after this

EXT_RAM_BSS_ATTR TaskHandle_t flagExplorer_Task_H = NULL;
static void flagExplorer_App_Task(void* dApplication);
static void flx_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *flagExplorer_App;
Mtb_Applications* flagExplorer_App_GetInstance() {
    if (!flagExplorer_App){
        flagExplorer_App = new Mtb_Applications_StatusBar(flagExplorer_App_Task, &flagExplorer_Task_H, "Flag Explorer", {19,19}, 8192);
        flagExplorer_App->mtb_App_Set_Mobile_UI(FLX_UI_MANIFEST, FLX_UI_API, nullptr, flx_Values);
    }
    return flagExplorer_App;
}
MTB_REGISTER_APP(flagExplorer_App, 19, 19)

EXT_RAM_BSS_ATTR static Flx_Settings_t settings;
EXT_RAM_BSS_ATTR static Flx_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, progressReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t playing = -1;            // the child playing, for the phone

static void read_Settings(Flx_Settings_t& s){
    flx_Settings_Default(s);
    Flx_Settings_t* saved = (Flx_Settings_t*)heap_caps_calloc(1, sizeof(Flx_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(FLX_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == FLX_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    flx_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Flx_Settings_t* begin_Change(void){
    Flx_Settings_t* n = (Flx_Settings_t*)heap_caps_malloc(sizeof(Flx_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Flx_Settings_t* n){
    flx_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(FLX_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"startLevel": 0-2, or 255 by age}
static void cmd_Level(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["startLevel"], 0, 255, v) || (v >= FLX_LEVELS && v != FLX_BY_AGE)){ mtb_Ble_App_Cmd_Reject(); return; }
    Flx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->startLevel = (uint8_t)v;
    memset(n->level, 0xFF, sizeof(n->level));       // everyone starts again from it
    end_Change(n);
}

// 1 {"continent": 0-5, or 255 the whole world}
static void cmd_Continent(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["continent"], 0, 255, v) || (v >= FLX_CONTINENTS && v != FLX_ALL)){ mtb_Ble_App_Cmd_Reject(); return; }
    Flx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->continent = (uint8_t)v;
    end_Change(n);
}

// 2 {"questions": 0 mixed, 1 name the flag, 2 find the flag}
static void cmd_Questions(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["questions"], 0, FLX_Q_NAMES, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Flx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->questions = (uint8_t)v;
    end_Change(n);
}

// 3 {} passports, levels and progress start again
static void cmd_Reset(JsonDocument&){
    Flx_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    memset(n->level, 0xFF, sizeof(n->level));
    memset(n->rounds, 0, sizeof(n->rounds));
    memset(n->right, 0, sizeof(n->right));
    memset(n->asked, 0, sizeof(n->asked));
    memset(n->passport, 0, sizeof(n->passport));
    if (appOpen) progressReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = b.count >= 2 ? 2 : 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Flags: World Flags' fetch and cache --------------------------------------------------------------------------------
// Only the app task touches flags[]. The fetch task hands over in flagArrival.
struct Flx_Flag_t { char code[3]; char* svg; size_t length; bool failed; uint32_t usedMs; };
static Flx_Flag_t flags[FLX_CACHE];
static Flx_Flag_t flagArrival;
static volatile bool flagBusy = false, flagArrived = false;

// Flags drawn from here rather than fetched: the set's Ireland has its colours the wrong way round (orange at the
// pole), which would make it Cote d'Ivoire's. Ireland's is green, white and orange from the pole.
struct Flx_Local_Flag_t { char code[3]; const char* svg; };
static const Flx_Local_Flag_t LOCAL_FLAGS[] = {
    {"ie", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"240\" height=\"160\" viewBox=\"0 0 60 40\">"
           "<path fill=\"#169B62\" d=\"M0 0h20v40H0z\"/><path fill=\"#FFF\" d=\"M20 0h20v40H20z\"/>"
           "<path fill=\"#FF883E\" d=\"M40 0h20v40H40z\"/></svg>"},
};
static const char* flag_Local(const char* code){
    for (const auto& f : LOCAL_FLAGS) if (strncmp(f.code, code, 2) == 0) return f.svg;
    return nullptr;
}

static Flx_Flag_t* flag_Cached(const char* code){
    for (auto& f : flags) if (f.code[0] && strncmp(f.code, code, 2) == 0) return &f;
    return nullptr;
}

static void flag_Task(void* parameter){
    Flx_Flag_t result = {};
    memcpy(result.code, parameter, sizeof(result.code));
    heap_caps_free(parameter);
    char url[128];
    snprintf(url, sizeof(url), FLX_FLAG_URL, result.code);
    Mtb_Kit_Http_t http;
    char* body = mtb_Kit_Http_Get(url, nullptr, nullptr, 0, FLX_FLAG_MAX, http, "Pixlpal-FlagExplorer/1.0 (ESP32 LED display)");
    if (body && http.code == 200 && !http.truncated){ result.svg = body; result.length = http.length; }
    else { heap_caps_free(body); result.failed = true; }
    flagArrival = result;
    flagArrived = true;
    vTaskDelete(NULL);
}

// Into the cache, over the least recently used.
static void flag_Install(void){
    Flx_Flag_t* slot = flag_Cached(flagArrival.code);
    for (auto& f : flags) if (slot == nullptr && f.code[0] == '\0') slot = &f;
    if (slot == nullptr){ slot = &flags[0]; for (auto& f : flags) if (f.usedMs < slot->usedMs) slot = &f; }
    heap_caps_free(slot->svg);
    *slot = flagArrival;
    slot->usedMs = millis();
    memset(&flagArrival, 0, sizeof(flagArrival));
    flagBusy = false;
}

/** Starts fetching a flag not yet in memory (or one that failed a while ago). True if it is there. */
static bool flag_Request(int country){
    if (country < 0 || country >= FLX_COUNTRY_COUNT) return true;
    const char* code = FLX_COUNTRIES[country].code;
    if (flag_Local(code)) return true;
    Flx_Flag_t* f = flag_Cached(code);
    if (f && (!f->failed || millis() - f->usedMs < FLX_RETRY_MS)) return true;
    if (flagBusy || Mtb_Applications::internetConnectStatus != true) return false;
    char* parameter = (char*)heap_caps_malloc(3, MALLOC_CAP_SPIRAM);
    if (parameter == nullptr) return false;
    memcpy(parameter, code, 3);
    flagBusy = true;
    if (xTaskCreatePinnedToCore(flag_Task, "flxFlag", 8192, parameter, 1, NULL, tskNO_AFFINITY) != pdPASS){ heap_caps_free(parameter); flagBusy = false; }
    return false;
}

static void flag_Draw(int country, Mtb_Kit_Box_t box){
    if (country < 0 || country >= FLX_COUNTRY_COUNT) return;
    const char* local = flag_Local(FLX_COUNTRIES[country].code);
    if (local && mtb_Kit_Draw_Svg(local, strlen(local), box, BLACK)) return;
    Flx_Flag_t* f = flag_Cached(FLX_COUNTRIES[country].code);
    if (f && f->svg){
        f->usedMs = millis();
        if (mtb_Kit_Draw_Svg(f->svg, f->length, box, BLACK)) return;
    }
    // Not there (yet): a dim box with a word in it.
    mtb_Panel_Fill_Rect(box.x, box.y, (int16_t)(box.x + box.w - 1), (int16_t)(box.y + box.h - 1), MTB_KIT_RGB(14, 16, 30));
    const char* word = Mtb_Applications::internetConnectStatus != true ? "OFFLINE" : f && f->failed ? "NO FLAG" : "LOADING";
    mtb_Kit_Text_Centre((int16_t)(box.x + box.w / 2), (int16_t)(box.y + box.h / 2 - 3), Terminal4x6, KIT_DIM, word, MTB_KIT_RGB(14, 16, 30));
}

static void flags_Free(void){
    for (auto& f : flags){ heap_caps_free(f.svg); memset(&f, 0, sizeof(f)); }
}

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

// The app -------------------------------------------------------------------------------------------------------------
static void flagExplorer_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Level, cmd_Continent, cmd_Questions, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = progressReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    Flx_Question_t* q = (Flx_Question_t*)heap_caps_calloc(1, sizeof(Flx_Question_t), MALLOC_CAP_SPIRAM);
    uint8_t* order = (uint8_t*)heap_caps_calloc(FLX_MAX_COUNTRIES, 1, MALLOC_CAP_SPIRAM);
    uint8_t* stamps = (uint8_t*)heap_caps_calloc(FLX_MAX_COUNTRIES, 1, MALLOC_CAP_SPIRAM);
    if (!k || !q || !order || !stamps){
        heap_caps_free(k); heap_caps_free(q); heap_caps_free(order); heap_caps_free(stamps);
        mtb_Delete_This_App(THIS_APP);
        return;
    }
    kk_Begin(*k);
    appOpen = true;
    playing = (int8_t)k->child;
    uint32_t rng = esp_random() | 1;
    uint8_t used[FLX_PASSPORT_BYTES] = {};
    Flx_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.q = q;
    v.flag = flag_Draw;
    v.wrong = -1;
    v.country = -1;
    v.screen = k->count > 1 ? FLX_SCR_PICK : FLX_SCR_MENU;
    v.pick = k->child;
    int orderCount = 0, stampCount = 0;
    uint8_t orderContinent = 0xFE;
    uint8_t tries = 0;                      // wrong picks on this question
    bool missed = false;                    // any wrong pick on this question
    const char* praise = nullptr;           // said before the next question
    uint32_t phaseMs = 0, lastSecond = 0, confettiStart = 0, animStart = 0, sayAt = 0;
    bool redraw = true, dirty = false;

    auto real_Child = [&]() -> uint8_t { return k->real[k->child] % FLX_CHILDREN; };
    auto level_Of = [&]() -> uint8_t {
        uint8_t& l = settings.level[real_Child()];
        if (l == 0xFF) l = settings.startLevel != FLX_BY_AGE ? settings.startLevel : flx_Level_For_Age(kk_Age(*k));
        return l;
    };
    v.real = real_Child();
    v.level = level_Of();
    auto build_Order = [&](){
        orderContinent = settings.continent;
        orderCount = flx_Explore_Order(settings.continent, order, FLX_MAX_COUNTRIES);
    };
    auto build_Stamps = [&](){
        uint8_t all[FLX_MAX_COUNTRIES];
        const int n = flx_Explore_Order(FLX_ALL, all, FLX_MAX_COUNTRIES);
        stampCount = 0;
        for (int i = 0; i < n; i++) if (flx_Stamped(settings, real_Child(), all[i])) stamps[stampCount++] = all[i];
    };
    // Explore and the passport: show place @p p of the list, sliding in from @p dir.
    auto show_Explore = [&](int p, int dir, uint32_t ms){
        if (!orderCount) return;
        p = ((p % orderCount) + orderCount) % orderCount;
        v.position = (int16_t)(p + 1);
        v.total = (int16_t)orderCount;
        v.country = order[p];
        v.direction = (int8_t)dir;
        animStart = dir ? ms : 0;
        sayAt = ms + (dir ? 700 : 300);       // said once the knob rests
        redraw = true;
    };
    auto show_Passport = [&](int p, int dir, uint32_t ms){
        const int pages = stampCount + 1;
        p = ((p % pages) + pages) % pages;
        v.position = (int16_t)p;
        v.total = (int16_t)stampCount;
        v.country = p > 0 ? stamps[p - 1] : -1;
        v.direction = (int8_t)dir;
        animStart = dir && p > 0 ? ms : 0;
        redraw = true;
    };
    auto ask = [&](bool withPraise){
        char t[200], p[160];
        flx_Prompt(*q, p, sizeof(p));
        if (withPraise && praise) snprintf(t, sizeof(t), "%s %s", praise, p);
        else snprintf(t, sizeof(t), "%s", p);
        say(*k, t);
    };
    auto next_Question = [&](uint32_t ms){
        flx_Make(*q, v.level, settings.continent, settings.questions, used, rng);
        v.number++;
        v.cursor = 1;
        v.wrong = -1;
        v.phase = FLX_ASKING;
        v.newStamp = false;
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
        v.newStamps = 0;
        memset(used, 0, sizeof(used));
        praise = nullptr;
        v.screen = FLX_SCR_ASK;
        next_Question(ms);
    };
    auto end_Round = [&](uint32_t ms){
        const uint8_t real = real_Child();
        v.stars = flx_Stars(v.right);
        if (v.stars) kk_Add_Stars(*k, v.stars);
        settings.rounds[real]++;
        const uint8_t before = level_Of();
        const uint8_t next = flx_Next_Level(before, v.right);
        v.levelUp = next > before;
        v.levelDown = next < before;
        settings.level[real] = next;
        v.level = next;
        dirty = true;
        v.screen = FLX_SCR_RESULT;
        confettiStart = v.right >= 6 ? ms : 0;
        kk_Sound(*k, v.levelUp ? KK_LEVEL_UP : v.right >= 6 ? KK_FANFARE : KK_SOFT);
        char t[120];
        const char* how = v.right >= 7 ? "Amazing!" : v.right >= 5 ? "Well done!" : v.right >= 3 ? "Good work!" : "Good try!";
        int n = snprintf(t, sizeof(t), "You got %u out of 8. %s", v.right, how);
        if (v.newStamps && n > 0 && n < (int)sizeof(t))
            n += snprintf(t + n, sizeof(t) - n, " %u new stamp%s in your passport.", v.newStamps, v.newStamps == 1 ? "" : "s");
        if (v.levelUp && n > 0 && n < (int)sizeof(t)) snprintf(t + n, sizeof(t) - n, " Level up!");
        say(*k, t);
        redraw = true;
    };
    auto choose = [&](uint8_t c, uint32_t ms){
        const uint8_t real = real_Child();
        if (c == q->answer){
            v.phase = FLX_RIGHT;
            phaseMs = ms;
            settings.asked[real]++;
            v.newStamp = false;
            if (!missed){
                v.right++;
                settings.right[real]++;
                if (!flx_Stamped(settings, real, q->country)){ flx_Stamp(settings, real, q->country); v.newStamp = true; v.newStamps++; }
            }
            kk_Sound(*k, v.newStamp ? KK_LEVEL_UP : KK_YAY);
            char t[120], a[96];
            flx_Answer_Text(*q, a, sizeof(a));
            snprintf(t, sizeof(t), "Yes! %s", a);
            say(*k, t);
        } else {
            missed = true;
            v.wrong = (int8_t)c;
            kk_Sound(*k, KK_OOPS);
            phaseMs = ms;
            if (++tries < 2){ v.phase = FLX_WRONG; say(*k, "Try again."); }
            else {
                // The second miss: the answer is shown and said.
                settings.asked[real]++;
                v.phase = FLX_SHOW;
                char t[96];
                flx_Answer_Text(*q, t, sizeof(t));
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
            const Flx_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = progressReset;
            progressReset = false;
            portEXIT_CRITICAL(&requestLock);
            // Progress made here meanwhile is kept, unless the phone reset it.
            if (!reset) for (int i = 0; i < FLX_CHILDREN; i++){
                if (settings.level[i] != 0xFF) settings.level[i] = keep.level[i];
                settings.rounds[i] = keep.rounds[i];
                settings.right[i] = keep.right[i];
                settings.asked[i] = keep.asked[i];
                memcpy(settings.passport[i], keep.passport[i], FLX_PASSPORT_BYTES);
            }
            flx_Settings_Clamp(settings);
            if (v.screen == FLX_SCR_PASSPORT){ build_Stamps(); show_Passport(0, 0, ms); }
            dirty = redraw = true;
        }
        if (v.screen == FLX_SCR_MENU){
            const uint8_t l = level_Of();
            if (l != v.level){ v.level = l; redraw = true; }
        }
        if (v.screen == FLX_SCR_EXPLORE && orderContinent != settings.continent){ build_Order(); show_Explore(0, 0, ms); }
        if (now != lastSecond){
            lastSecond = now;
            const bool playingNow = v.screen == FLX_SCR_EXPLORE || v.screen == FLX_SCR_ASK || v.screen == FLX_SCR_RESULT ||
                                    v.screen == FLX_SCR_PASSPORT;
            if (now > 1700000000u) kk_Tick(*k, playingNow);
            if (playingNow && now > 1700000000u){
                v.stop = kk_Stop(*k, kk_Local_Minute(now));
                if (v.stop != KK_GO){ v.screen = FLX_SCR_STOP; say_Quiet(); kk_Sound(*k, KK_SOFT); redraw = true; }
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
            case FLX_SCR_PICK:
                if (dir){ v.pick = (uint8_t)((v.pick + k->count + dir) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    kk_Select(*k, v.pick);
                    playing = (int8_t)k->child;
                    v.real = real_Child();
                    v.level = level_Of();
                    v.screen = FLX_SCR_MENU;
                    redraw = true;
                }
                break;
            case FLX_SCR_MENU:
                if (dir){ v.menu = (uint8_t)((v.menu + FLX_MENU_COUNT + dir) % FLX_MENU_COUNT); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click || again){
                    v.stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (v.stop != KK_GO && now > 1700000000u){ v.screen = FLX_SCR_STOP; redraw = true; }
                    else if (v.menu == FLX_MENU_QUIZ) start_Round(ms);
                    else if (v.menu == FLX_MENU_EXPLORE){ build_Order(); v.screen = FLX_SCR_EXPLORE; show_Explore(0, 0, ms); }
                    else { build_Stamps(); v.screen = FLX_SCR_PASSPORT; show_Passport(0, 0, ms); say(*k, stampCount ? "Your passport." : "Play the quiz to collect flag stamps!"); }
                }
                if (hold && k->count > 1){ v.screen = FLX_SCR_PICK; v.pick = k->child; redraw = true; }
                break;
            case FLX_SCR_EXPLORE:
                if (hold){ say_Quiet(); v.screen = FLX_SCR_MENU; redraw = true; break; }
                if (dir){ show_Explore(v.position - 1 + dir, dir, ms); kk_Sound(*k, KK_CLICK); sayWaiting = false; }
                if (click && orderCount){
                    // The first country of the next continent (the whole list again in one continent).
                    const uint8_t now_c = FLX_COUNTRIES[v.country].continent;
                    int p = v.position - 1;
                    for (int i = 1; i <= orderCount; i++){
                        const int j = (p + i) % orderCount;
                        if (FLX_COUNTRIES[order[j]].continent != now_c || j == 0){ p = j; break; }
                    }
                    show_Explore(p, 1, ms);
                    kk_Sound(*k, KK_CLICK);
                    sayWaiting = false;
                }
                if (again){ sayAt = ms; sayAfter = 0; }
                if (sayAt && ms >= sayAt){
                    sayAt = 0;
                    char s[200];
                    flx_Explore_Text(v.country, s, sizeof(s));
                    say(*k, s);
                }
                break;
            case FLX_SCR_PASSPORT:
                if (hold){ say_Quiet(); v.screen = FLX_SCR_MENU; redraw = true; break; }
                if (dir){
                    show_Passport(v.position + dir, dir, ms);
                    kk_Sound(*k, KK_CLICK);
                    sayWaiting = false;
                    sayAt = v.country >= 0 ? ms + 700 : 0;
                }
                if (again && v.country >= 0) sayAt = ms;
                if (sayAt && ms >= sayAt){
                    sayAt = 0;
                    if (v.country >= 0){
                        char s[120];
                        snprintf(s, sizeof(s), "%s. The capital is %s.", FLX_COUNTRIES[v.country].name, FLX_COUNTRIES[v.country].capital);
                        say(*k, s);
                    }
                }
                break;
            case FLX_SCR_ASK:
                if (hold){ say_Quiet(); v.screen = FLX_SCR_MENU; v.menu = FLX_MENU_QUIZ; redraw = true; break; }
                switch (v.phase){
                    case FLX_ASKING:
                        if (dir){ v.cursor = (uint8_t)((v.cursor + 3 + dir) % 3); redraw = true; kk_Sound(*k, KK_CLICK); }
                        if (again) ask(false);
                        if (click) choose(v.cursor, ms);
                        break;
                    case FLX_WRONG:
                        if (ms - phaseMs >= 1300){ v.phase = FLX_ASKING; v.wrong = -1; redraw = true; }
                        break;
                    case FLX_RIGHT:
                    case FLX_SHOW: {
                        const bool show = v.phase == FLX_SHOW;
                        // Time to hear the answer before the next question; a press goes on sooner.
                        const uint32_t wait = show ? 3800 : 3000;
                        const bool flash = show && (ms - phaseMs) / 300 % 2 == 0;
                        if (flash != v.flash){ v.flash = flash; redraw = true; }
                        if (ms - phaseMs >= wait || (click && ms - phaseMs >= 600)){
                            if (v.number >= FLX_ROUND) end_Round(ms);
                            else next_Question(ms);
                        }
                        break;
                    }
                }
                break;
            case FLX_SCR_RESULT:
                if (click) start_Round(ms);
                if (hold){ v.screen = FLX_SCR_MENU; v.menu = FLX_MENU_QUIZ; redraw = true; }
                if (confettiStart && ms - confettiStart < 2500) redraw = true;
                break;
            case FLX_SCR_STOP:
                if (click || hold){ v.screen = FLX_SCR_MENU; redraw = true; }
                break;
        }
        v.confettiMs = (v.screen == FLX_SCR_RESULT && confettiStart && ms - confettiStart < 2500) ? ms - confettiStart + 1 : 0;
        v.animMs = animStart && ms - animStart < 240 ? ms - animStart + 1 : 0;
        if (v.animMs) redraw = true;
        else if (animStart){ animStart = 0; redraw = true; }

        // The flags on the screen first, then the next ones.
        if (flagArrived){ flagArrived = false; flag_Install(); redraw = true; }
        int need[6], needs = 0;
        if ((v.screen == FLX_SCR_EXPLORE || v.screen == FLX_SCR_PASSPORT) && v.country >= 0){
            need[needs++] = v.country;
            if (v.screen == FLX_SCR_EXPLORE && orderCount){
                need[needs++] = order[v.position % orderCount];
                need[needs++] = order[(v.position - 2 + orderCount) % orderCount];
            } else if (stampCount){
                need[needs++] = stamps[v.position % stampCount];
                need[needs++] = stamps[(v.position - 2 + stampCount) % stampCount];
            }
        } else if (v.screen == FLX_SCR_ASK){
            need[needs++] = q->country;
            for (int c = 0; c < 3; c++) need[needs++] = q->choice[c];
        }
        for (int i = 0; i < needs; i++) if (!flag_Request(need[i])) break;

        say_Pump(ms);
        if (redraw){ redraw = false; flx_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(FLX_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    playing = -1;
    say_Quiet();
    kk_End(*k);
    mtb_Write_Nvs_Struct(FLX_NVS_KEY, &settings, sizeof(settings));
    if (flagArrived){ flagArrived = false; heap_caps_free(flagArrival.svg); memset(&flagArrival, 0, sizeof(flagArrival)); flagBusy = false; }
    flags_Free();
    heap_caps_free(k);
    heap_caps_free(q);
    heap_caps_free(order);
    heap_caps_free(stamps);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void flx_Values(JsonObject values){
    Flx_Settings_t* s = begin_Change();
    if (!s) return;
    values["startLevel"] = s->startLevel;
    values["continent"] = s->continent;
    values["questions"] = s->questions;
    // How each child is doing (the names are Kids Learning's).
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[120];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % FLX_CHILDREN;
        const uint8_t lv = s->level[real] != 0xFF ? s->level[real] : (s->startLevel != FLX_BY_AGE ? s->startLevel : flx_Level_For_Age(k.ages[c]));
        char name[12];
        snprintf(name, sizeof(name), "%s", flx_Level_Name(lv));
        for (char* p = name + 1; *p; p++) *p = (char)tolower((unsigned char)*p);
        const int stamps = flx_Stamps(*s, real);
        if (s->rounds[real]){
            const unsigned pc = s->asked[real] ? (unsigned)(s->right[real] * 100u / s->asked[real]) : 0;
            snprintf(t, sizeof(t), "Level %u (%s), %d of %d flags in the passport, %u%% right first time, %u rounds",
                     lv + 1, name, stamps, FLX_COUNTRY_COUNT, pc, s->rounds[real]);
        } else snprintf(t, sizeof(t), "Starts at level %u (%s)", lv + 1, name);
        JsonObject o = rows.add<JsonObject>();
        o["label"] = k.names[c];
        o["value"] = t;
        o["state"] = playing == c ? "ok" : "info";
    }
    heap_caps_free(s);
}
