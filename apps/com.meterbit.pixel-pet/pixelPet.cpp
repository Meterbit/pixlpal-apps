/**
 * Pixel Pet, ID {19,11} (KIDS, ages 5-10): each child has their own pet, a round sprout-headed critter that hatches
 * from an egg and grows up with care. Feed it, play catch-the-stars with it, wash it and put it to bed. Its needs go
 * down slowly in real time, but never so far that it is ill or gone. Stars earned in the other kids apps become
 * treats. Time and bedtime are Kids Learning's (one daily limit and bedtime for every kids app).
 *
 * The knob: turn to choose, press to do it, hold to go back (from the pet: who is playing).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_random.h"
#include "pet_App.h"
#include "pet_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

EXT_RAM_BSS_ATTR TaskHandle_t pixelPet_Task_H = NULL;
static void pixelPet_App_Task(void* dApplication);
static void pet_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *pixelPet_App;
Mtb_Applications* pixelPet_App_GetInstance() {
    if (!pixelPet_App){
        pixelPet_App = new Mtb_Applications_StatusBar(pixelPet_App_Task, &pixelPet_Task_H, "Pixel Pet", {19,11}, 8192);
        pixelPet_App->mtb_App_Set_Mobile_UI(PET_UI_MANIFEST, PET_UI_API, nullptr, pet_Values);
    }
    return pixelPet_App;
}
MTB_REGISTER_APP(pixelPet_App, 19, 11)

EXT_RAM_BSS_ATTR static Pet_Settings_t settings;
EXT_RAM_BSS_ATTR static Pet_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false;
static volatile uint8_t clicksRequested = 0;
static volatile uint8_t eggRequested = 0;          // children whose pet the phone set back to an egg (bits)
static volatile int turns = 0;
static volatile int8_t playing = -1;               // the child playing (Kids Learning's place), for the phone

#define VALID_TIME 1700000000u
#define GAME_MS 20000u

static void read_Settings(Pet_Settings_t& s){
    pet_Settings_Default(s);
    Pet_Settings_t* saved = (Pet_Settings_t*)heap_caps_calloc(1, sizeof(Pet_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(PET_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == PET_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    pet_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Pet_Settings_t* begin_Change(void){
    Pet_Settings_t* n = (Pet_Settings_t*)heap_caps_malloc(sizeof(Pet_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Pet_Settings_t* n){
    pet_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(PET_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0 {"child": 0-2} the pet the page edits
static void cmd_Child(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["child"], 0, PET_CHILDREN - 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Pet_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->editing = (uint8_t)v;
    end_Change(n);
}

// 1 {"petName": "1 to 11 bytes"}
static void cmd_Name(JsonDocument& c){
    const char* s = c["petName"].as<const char*>();
    if (!s){ mtb_Ble_App_Cmd_Reject(); return; }
    while (*s == ' ') s++;
    size_t len = strlen(s);
    while (len && s[len - 1] == ' ') len--;
    if (len == 0 || len >= PET_NAME_LEN){ mtb_Ble_App_Cmd_Reject(); return; }
    Pet_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    Pet_t& p = n->pets[n->editing % PET_CHILDREN];
    memset(p.name, 0, sizeof(p.name));
    memcpy(p.name, s, len);
    end_Change(n);
}

// 2 {"petColour": 0-4}
static void cmd_Colour(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["petColour"], 0, PET_COLOURS - 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Pet_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->pets[n->editing % PET_CHILDREN].colour = (uint8_t)v;
    end_Change(n);
}

// 3 {"perTreat": 1-5}
static void cmd_Per_Treat(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["perTreat"], 1, 5, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Pet_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    n->perTreat = (uint8_t)v;
    end_Change(n);
}

// 4 {} a new egg for the child the page edits (name, colour and treats are kept)
static void cmd_New_Egg(JsonDocument&){
    Pet_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    const uint8_t c = n->editing % PET_CHILDREN;
    pet_New_Egg(n->pets[c], c);
    if (appOpen){ portENTER_CRITICAL(&requestLock); eggRequested |= (uint8_t)(1u << c); portEXIT_CRITICAL(&requestLock); }
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Little tunes ---------------------------------------------------------------------------------------------------------
static const Snd_Note_t YUM[] = {{660, 80}, {0, 30}, {880, 120}};
static const Snd_Note_t GIGGLE[] = {{988, 60}, {1175, 60}, {988, 60}, {1319, 100}};
static const Snd_Note_t BUBBLES[] = {{1400, 40}, {0, 60}, {1600, 40}, {0, 80}, {1350, 40}, {0, 50}, {1700, 40}};
static const Snd_Note_t CATCH[] = {{1568, 40}, {2093, 50}};
static const Snd_Note_t LULLABY[] = {{523, 220}, {440, 220}, {392, 420}};
static const Snd_Note_t TAP[] = {{330, 50}};
static const Snd_Note_t BOING[] = {{392, 60}, {523, 60}, {659, 60}, {784, 120}};

static void tune(const Kk_Session_t& k, const Snd_Note_t* notes, int count){
    if (k.sound) snd_Play(notes, count, 0.35f, false);
}
#define TUNE(k, t) tune(k, t, (int)(sizeof(t) / sizeof(t[0])))

// The app -------------------------------------------------------------------------------------------------------------
struct Pet_Star_t { int16_t x; int32_t y16; uint8_t speed; uint8_t live; };   // y in 1/16 px, speed px/s

static void pixelPet_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Child, cmd_Name, cmd_Colour, cmd_Per_Treat, cmd_New_Egg);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = false;
    eggRequested = 0;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    if (!k){ mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    uint32_t rng = esp_random() | 1;
    auto rnd = [&](uint32_t n) -> uint32_t { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return n ? rng % n : 0; };

    Pet_View_t v = {};
    v.k = k;
    v.pick = k->child;
    Pet_Star_t stars[PET_DROPS] = {};
    Pet_Drop_t drops[PET_DROPS] = {};
    v.drops = drops;
    char banner[40] = "", line[40] = "";
    uint32_t bannerUntil = 0, lineUntil = 0, lookAt = 0, lastSecond = 0, lastDecay = 0, saveAt = 0;
    uint32_t gameStart = 0, lastStar = 0, lastFrame = 0, confettiStart = 0, restAt = 0;
    bool dirty = false;
    uint8_t pi = 0;                                  // the pet shown: Kids Learning's place of the child

    auto pet = [&]() -> Pet_t& { return settings.pets[pi]; };
    auto say = [&](const char* text, uint32_t ms, uint32_t forMs){
        snprintf(line, sizeof(line), "%s", text);
        v.line = line;
        lineUntil = ms + forMs;
    };
    uint32_t actStart = 0;
    auto start_Act = [&](uint8_t a, uint32_t ms){ v.act = a; v.actMs = 0; actStart = restAt = ms; };
    auto add_Care = [&](uint8_t points, uint32_t ms, uint32_t now){
        Pet_t& p = pet();
        p.care = (uint16_t)(p.care + points > 60000 ? 60000 : p.care + points);
        if (now > VALID_TIME && pet_Grow(p, now)){
            char t[40];
            snprintf(t, sizeof(t), p.stage == PET_GROWN ? "I'm all grown up!" : "Look, I grew!");
            say(t, ms, 4000);
            confettiStart = ms;
            kk_Sound(*k, KK_LEVEL_UP);
            kk_Say(*k, t);
        }
        dirty = true;
    };
    // Opens a child's pet: brings it up to date and turns new stars into treats.
    auto open_Pet = [&](uint32_t ms, uint32_t now){
        pi = k->real[k->child] % PET_CHILDREN;
        playing = (int8_t)pi;
        Pet_t& p = pet();
        v.pet = &p;
        if (now > VALID_TIME) pet_Decay(p, now, PET_FLOOR_AWAY, false);
        lastDecay = ms;
        const uint8_t got = pet_Collect_Treats(p, kk_Stars(*k), settings.perTreat);
        v.screen = PET_SCR_HOME;
        v.menu = PET_MENU_FEED;
        start_Act(PET_ACT_NONE, ms);
        v.line = nullptr;
        if (got){
            snprintf(banner, sizeof(banner), "+%u TREAT%s FROM LEARNING!", got, got == 1 ? "" : "S");
            v.banner = banner;
            bannerUntil = ms + 3500;
            kk_Sound(*k, KK_YAY);
        } else if (p.stage != PET_EGG){
            char t[40];
            snprintf(t, sizeof(t), "Hi %s!", kk_Name(*k));
            say(t, ms, 2500);
        }
        if (p.stage == PET_EGG) kk_Say(*k, "Press the knob to tap the egg.");
        dirty = true;
        const uint8_t stop = now > VALID_TIME ? kk_Stop(*k, kk_Local_Minute(now)) : KK_GO;
        if (stop != KK_GO){ v.stop = stop; v.screen = PET_SCR_STOP; }
    };

    const uint32_t ms0 = millis(), now0 = (uint32_t)time(nullptr);
    if (k->count > 1) v.screen = PET_SCR_PICK;
    else open_Pet(ms0, now0);
    // Something to show at once (the first frame).
    if (v.screen == PET_SCR_PICK) v.pet = &settings.pets[k->real[k->child] % PET_CHILDREN];

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        v.ms = ms;
        v.actMs = ms - actStart;

        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Pet_Settings_t keep = settings;
            settings = received;
            const uint8_t eggs = eggRequested;
            eggRequested = 0;
            settingsReceived = false;
            portEXIT_CRITICAL(&requestLock);
            // The phone sets names, colours and treats per star; what happened here meanwhile is kept.
            for (int i = 0; i < PET_CHILDREN; i++){
                if (eggs & (1u << i)) continue;
                Pet_t mine = keep.pets[i];
                memcpy(mine.name, settings.pets[i].name, sizeof(mine.name));
                mine.colour = settings.pets[i].colour;
                settings.pets[i] = mine;
            }
            if ((eggs & (1u << pi)) && v.screen != PET_SCR_PICK){ v.screen = PET_SCR_HOME; start_Act(PET_ACT_NONE, ms); }
            dirty = true;
        }

        // Each second: Kids Learning's clock, the needs, bedtime.
        if (now != lastSecond){
            lastSecond = now;
            const bool counts = v.screen != PET_SCR_PICK && v.screen != PET_SCR_STOP;
            if (now > VALID_TIME){
                kk_Tick(*k, counts);
                if (v.screen != PET_SCR_PICK){
                    if (ms - lastDecay >= 60000u){ lastDecay = ms; pet_Decay(pet(), now, PET_FLOOR_OPEN, v.act == PET_ACT_SLEEP); if (ms - saveAt > 300000u) dirty = true; }
                    const uint8_t stop = kk_Stop(*k, kk_Local_Minute(now));
                    if (stop != KK_GO && v.screen != PET_SCR_STOP){
                        snd_Stop();
                        v.stop = stop;
                        v.screen = PET_SCR_STOP;
                        start_Act(PET_ACT_NONE, ms);
                        if (stop == KK_BEDTIME){ TUNE(*k, LULLABY); kk_Say(*k, "Bedtime! Sleep well."); }
                        else kk_Sound(*k, KK_SOFT);
                        dirty = true;
                    } else if (stop == KK_GO && v.screen == PET_SCR_STOP){ v.screen = PET_SCR_HOME; start_Act(PET_ACT_NONE, ms); }
                }
            }
        }
        if (v.banner && ms >= bannerUntil) v.banner = nullptr;
        if (v.line && ms >= lineUntil) v.line = nullptr;
        if (ms >= lookAt){ v.look = (uint8_t)rnd(3); lookAt = ms + 1500 + rnd(2500); }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case PET_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); kk_Sound(*k, KK_CLICK); }
                if (click){ kk_Select(*k, v.pick); open_Pet(ms, now); }
                break;

            case PET_SCR_HOME: {
                Pet_t& p = pet();
                if (hold){
                    if (v.act == PET_ACT_SLEEP){ start_Act(PET_ACT_NONE, ms); say("Good morning!", ms, 2500); break; }
                    if (k->count > 1){ snd_Stop(); v.screen = PET_SCR_PICK; v.pick = k->child; playing = -1; dirty = true; }
                    break;
                }
                if (p.stage == PET_EGG){
                    if (click){
                        TUNE(*k, TAP);
                        start_Act(PET_ACT_TAP, ms);
                        if (pet_Tap_Egg(p, now > VALID_TIME ? now : 0)){
                            start_Act(PET_ACT_HATCH, ms);
                            confettiStart = ms;
                            kk_Sound(*k, KK_FANFARE);
                            char tx[40];
                            snprintf(tx, sizeof(tx), "Hi! I'm %s!", p.name);
                            say(tx, ms, 5000);
                            snprintf(banner, sizeof(banner), "SAY HELLO TO %s!", p.name);
                            mtb_Kit_Upper(banner);
                            v.banner = banner;
                            bannerUntil = ms + 3000;
                            kk_Say(*k, tx);
                        }
                        dirty = true;
                    }
                    break;
                }
                if (v.act == PET_ACT_SLEEP){
                    // Rest comes back while it sleeps: a point every 1.5 s; wide awake at 100.
                    if (ms - restAt >= 1500){ restAt = ms; pet_Rest(p, 1); dirty = true; }
                    if (p.need[PET_REST] >= 100){ start_Act(PET_ACT_JOY, ms); say("I feel great!", ms, 3000); TUNE(*k, BOING); add_Care(1, ms, now); }
                    if (click){ start_Act(PET_ACT_NONE, ms); say(p.need[PET_REST] >= 70 ? "Good morning!" : "Yawn...", ms, 2500); kk_Sound(*k, KK_CLICK); }
                    break;
                }
                // An act runs its course before the next.
                const uint32_t busy = v.act == PET_ACT_EAT || v.act == PET_ACT_TREAT ? 2600 : v.act == PET_ACT_WASH ? 3600 :
                                      v.act == PET_ACT_JOY ? 2600 : v.act == PET_ACT_HATCH ? 4000 : 0;
                if (v.act != PET_ACT_NONE && v.actMs >= busy) v.act = PET_ACT_NONE;
                if (t && v.act == PET_ACT_NONE){ v.menu = (uint8_t)((v.menu + PET_MENU_COUNT * 4 + t) % PET_MENU_COUNT); kk_Sound(*k, KK_CLICK); }
                if (click && v.act == PET_ACT_NONE){
                    switch (v.menu){
                        case PET_MENU_FEED: v.screen = PET_SCR_FEED; v.feed = p.treats ? 1 : 0; kk_Sound(*k, KK_CLICK); break;
                        case PET_MENU_PLAY:
                            if (p.need[PET_REST] < 15){ say("Too tired... sleep?", ms, 2500); kk_Sound(*k, KK_SOFT); break; }
                            v.screen = PET_SCR_GAME;
                            memset(stars, 0, sizeof(stars));
                            memset(drops, 0, sizeof(drops));
                            v.caught = 0;
                            v.gameX = 128;
                            v.gameLeftMs = GAME_MS;
                            gameStart = lastStar = lastFrame = ms;
                            TUNE(*k, BOING);
                            kk_Say(*k, "Catch the stars!");
                            break;
                        case PET_MENU_WASH: {
                            const uint8_t care = pet_Wash(p);
                            start_Act(PET_ACT_WASH, ms);
                            TUNE(*k, BUBBLES);
                            add_Care(care, ms, now);
                            break;
                        }
                        case PET_MENU_SLEEP:
                            start_Act(PET_ACT_SLEEP, ms);
                            v.line = nullptr;
                            TUNE(*k, LULLABY);
                            break;
                        default: v.screen = PET_SCR_INFO; kk_Sound(*k, KK_CLICK); break;
                    }
                }
                break;
            }

            case PET_SCR_FEED: {
                Pet_t& p = pet();
                if (hold){ v.screen = PET_SCR_HOME; break; }
                if (t){ v.feed = (uint8_t)((v.feed + 3 * 4 + t) % 3); kk_Sound(*k, KK_CLICK); }
                if (click){
                    v.screen = PET_SCR_HOME;
                    if (v.feed == 0){
                        if (p.need[PET_FOOD] >= 95){ say("I'm full!", ms, 2000); kk_Sound(*k, KK_SOFT); break; }
                        const uint8_t care = pet_Feed(p);
                        p.fed++;
                        start_Act(PET_ACT_EAT, ms);
                        TUNE(*k, YUM);
                        add_Care(care, ms, now);
                    } else if (v.feed == 1){
                        if (!p.treats){ say("No treats yet!", ms, 2500); kk_Sound(*k, KK_SOFT); kk_Say(*k, "Earn stars in the other kids apps for treats."); break; }
                        const uint8_t care = pet_Treat(p);
                        p.fed++;
                        start_Act(PET_ACT_TREAT, ms);
                        TUNE(*k, GIGGLE);
                        add_Care(care, ms, now);
                    }
                }
                break;
            }

            case PET_SCR_GAME: {
                if (hold){ v.screen = PET_SCR_HOME; start_Act(PET_ACT_NONE, ms); break; }
                if (t){ int x = v.gameX + t * 12; v.gameX = (int16_t)(x < 12 ? 12 : x > 244 ? 244 : x); }
                const uint32_t dt = ms - lastFrame;
                lastFrame = ms;
                const uint32_t gone = ms - gameStart;
                v.gameLeftMs = (uint16_t)(gone >= GAME_MS ? 0 : GAME_MS - gone);
                if (gone > 1200 && gone < GAME_MS - 1000 && ms - lastStar >= 600){
                    lastStar = ms;
                    for (int i = 0; i < PET_DROPS; i++) if (!stars[i].live){
                        stars[i].live = 1;
                        stars[i].x = (int16_t)(14 + rnd(228));
                        stars[i].y16 = (MTB_KIT_TOP + 22) * 16;
                        stars[i].speed = (uint8_t)(32 + rnd(18) + (gone / 1000));
                        break;
                    }
                }
                const int catchY = PANEL_RES_Y - 4 - 20;
                for (int i = 0; i < PET_DROPS; i++){
                    Pet_Star_t& s = stars[i];
                    if (!s.live) continue;
                    s.y16 += (int32_t)(s.speed * dt * 16 / 1000);
                    const int y = s.y16 / 16;
                    const int dx = s.x - v.gameX;
                    if (y >= catchY && y <= catchY + 12 && dx >= -14 && dx <= 14){
                        s.live = 0;
                        if (v.caught < 99) v.caught++;
                        TUNE(*k, CATCH);
                    } else if (y > PANEL_RES_Y + 4) s.live = 0;
                    drops[i].x = s.x; drops[i].y = (int16_t)y; drops[i].live = s.live;
                }
                if (gone >= GAME_MS){
                    Pet_t& p = pet();
                    const uint8_t care = pet_Play(p, v.caught);
                    p.played++;
                    v.screen = PET_SCR_HOME;
                    start_Act(PET_ACT_JOY, ms);
                    snprintf(banner, sizeof(banner), "YOU CAUGHT %u STAR%s!", v.caught, v.caught == 1 ? "" : "S");
                    v.banner = banner;
                    bannerUntil = ms + 3500;
                    say(v.caught >= 8 ? "That was SO fun!" : "Again, again!", ms, 3500);
                    kk_Sound(*k, v.caught >= 8 ? KK_FANFARE : KK_YAY);
                    if (v.caught >= 8) confettiStart = ms;
                    add_Care(care, ms, now);
                }
                break;
            }

            case PET_SCR_INFO:
                if (click || hold){ v.screen = PET_SCR_HOME; kk_Sound(*k, KK_CLICK); }
                break;

            case PET_SCR_STOP:
                if (hold && k->count > 1){ v.screen = PET_SCR_PICK; v.pick = k->child; playing = -1; }
                break;
        }

        // Every frame: the pet is always moving.
        pet_Draw(v);
        if (confettiStart && ms - confettiStart < 2800) kk_Confetti(ms - confettiStart, confettiStart, MTB_KIT_TOP);
        else confettiStart = 0;
        if (dirty){
            dirty = false;
            saveAt = ms;
            mtb_Write_Nvs_Struct(PET_NVS_KEY, &settings, sizeof(settings));
            THIS_APP->mtb_App_Push_Mobile_Values();
        }
        delay(30);
    }
    appOpen = false;
    playing = -1;
    snd_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(PET_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void pet_Values(JsonObject values){
    Pet_Settings_t* s = begin_Change();
    if (!s) return;
    const Pet_t& e = s->pets[s->editing % PET_CHILDREN];
    values["child"] = s->editing;
    values["petName"] = e.name;
    values["petColour"] = e.colour;
    values["perTreat"] = s->perTreat;
    Kk_Session_t k;
    kk_Begin(k);
    JsonArray rows = values["status"].to<JsonArray>();
    char t[120], label[40];
    for (int c = 0; c < k.count; c++){
        const uint8_t real = k.real[c] % PET_CHILDREN;
        const Pet_t& p = s->pets[real];
        snprintf(label, sizeof(label), "%s (child %u)", k.names[c], real + 1);
        if (p.stage == PET_EGG) snprintf(t, sizeof(t), "%s is still an egg, %u treat%s waiting", p.name, p.treats, p.treats == 1 ? "" : "s");
        else snprintf(t, sizeof(t), "%s, %s %s: food %u, fun %u, clean %u, rest %u; %u treat%s", p.name, pet_Colour_Name(p.colour),
                      pet_Stage_Name(p.stage), p.need[PET_FOOD], p.need[PET_FUN], p.need[PET_CLEAN], p.need[PET_REST], p.treats, p.treats == 1 ? "" : "s");
        uint8_t low = 100;
        for (int i = 0; i < PET_NEEDS; i++) if (p.need[i] < low) low = p.need[i];
        JsonObject o = rows.add<JsonObject>();
        o["label"] = label;
        o["value"] = t;
        o["state"] = playing == real ? "ok" : p.stage == PET_EGG ? "info" : low < 30 ? "warn" : "info";
    }
    heap_caps_free(s);
}
