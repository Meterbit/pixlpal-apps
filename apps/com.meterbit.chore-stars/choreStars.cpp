/**
 * Chore Stars, ID {19,14} (KIDS, ages 3-12): a chore chart. A parent sets up to eight chores from the phone, each with
 * a name, a picture, the stars it earns, which children and which days. Pixlpal shows the child's chores for today as
 * big pictures; the child turns the knob to one and presses to tick it off (a cheer, confetti, its stars), with a
 * bonus star and a celebration when all are done. The ticks start again each local day; My Week shows the last 7.
 * Stars are the child's in Kids Learning. Chores are a routine, not play: the time doesn't count toward the daily limit,
 * and bedtime doesn't stop it (as Sleep Trainer).
 *
 * The knob: turn to move between the chores (and My Week, after the last); press to tick a chore off or open My Week;
 * hold to go back (from today's chores: who is doing them).
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "chr_App.h"
#include "chr_Mobile_Ui.h"
#include <time.h>
#include <string.h>
#include <stdio.h>

#define CHR_UI_SIZE     24576
#define CHR_TIME_KNOWN  1700000000u

EXT_RAM_BSS_ATTR TaskHandle_t choreStars_Task_H = NULL;
static void choreStars_App_Task(void* dApplication);
static void chr_Values(JsonObject values);

EXT_RAM_BSS_ATTR static char chrUi[CHR_UI_SIZE];

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *choreStars_App;
Mtb_Applications* choreStars_App_GetInstance() {
    if (!choreStars_App){
        choreStars_App = new Mtb_Applications_StatusBar(choreStars_App_Task, &choreStars_Task_H, "Chore Stars", {19,14}, 8192);
        // The page names the children set up in Kids Learning ("For Maya").
        Kk_Session_t k;
        kk_Begin(k);
        if (!chr_Build_Ui(chrUi, sizeof(chrUi), k.names, k.real, k.count)) snprintf(chrUi, sizeof(chrUi), "{\"widgets\":[]}");
        choreStars_App->mtb_App_Set_Mobile_UI(CHR_UI_MANIFEST, chrUi, nullptr, chr_Values);
    }
    return choreStars_App;
}
MTB_REGISTER_APP(choreStars_App, 19, 14)

EXT_RAM_BSS_ATTR static Chr_Settings_t settings;
EXT_RAM_BSS_ATTR static Chr_Settings_t received;
static portMUX_TYPE requestLock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool settingsReceived = false, appOpen = false, longPressRequested = false, todayReset = false;
static volatile uint8_t clicksRequested = 0;
static volatile int turns = 0;
static volatile int8_t doing = -1;              // the child doing chores, for the phone

static void read_Settings(Chr_Settings_t& s){
    chr_Settings_Default(s);
    Chr_Settings_t* saved = (Chr_Settings_t*)heap_caps_calloc(1, sizeof(Chr_Settings_t), MALLOC_CAP_SPIRAM);
    if (!saved) return;
    mtb_Read_Nvs_Struct(CHR_NVS_KEY, saved, sizeof(*saved));
    if (saved->magic == CHR_SETTINGS_MAGIC) s = *saved;
    heap_caps_free(saved);
    chr_Settings_Clamp(s);
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------
static Chr_Settings_t* begin_Change(void){
    Chr_Settings_t* n = (Chr_Settings_t*)heap_caps_malloc(sizeof(Chr_Settings_t), MALLOC_CAP_SPIRAM);
    if (!n) return nullptr;
    if (appOpen){ portENTER_CRITICAL(&requestLock); *n = settingsReceived ? received : settings; portEXIT_CRITICAL(&requestLock); }
    else read_Settings(*n);
    return n;
}
static void end_Change(Chr_Settings_t* n){
    chr_Settings_Clamp(*n);
    if (appOpen){ portENTER_CRITICAL(&requestLock); received = *n; settingsReceived = true; portEXIT_CRITICAL(&requestLock); }
    else mtb_Write_Nvs_Struct(CHR_NVS_KEY, n, sizeof(*n));
    heap_caps_free(n);
}

// 0: one or more fields of one or more chores, "name3": "Feed the cat" and so on.
static void cmd_Chore(JsonDocument& c){
    Chr_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    bool any = false, bad = false;
    char key[16];
    for (int i = 0; i < CHR_CHORES && !bad; i++){
        Chr_Chore_t& ch = n->chores[i];
        long v;
        snprintf(key, sizeof(key), "name%d", i);
        if (!c[key].isNull()){
            const char* t = c[key].as<const char*>();
            if (!t) bad = true;
            else {
                char ascii[CHR_NAME_LEN];
                mtb_Kit_To_Ascii(ascii, sizeof(ascii), t);
                // Spaces trimmed; nothing left: the picture's own name.
                char* s = ascii;
                while (*s == ' ') s++;
                size_t len = strlen(s);
                while (len && s[len - 1] == ' ') s[--len] = 0;
                snprintf(ch.name, sizeof(ch.name), "%s", s);
                any = true;
            }
        }
        snprintf(key, sizeof(key), "icon%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 0, CHR_ICONS - 1, v)){ ch.icon = (uint8_t)v; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "stars%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 1, 5, v)){ ch.stars = (uint8_t)v; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "days%d", i);
        if (!c[key].isNull()){ if (mtb_Kit_Json_Range(c[key], 0, CHR_DAYS_MODES - 1, v)){ ch.daysMode = (uint8_t)v; any = true; } else bad = true; }
        snprintf(key, sizeof(key), "chosen%d", i);
        if (!c[key].isNull()){
            const uint8_t d = chr_Parse_Days(c[key].as<const char*>());
            if (d){ ch.chosen = d; ch.daysMode = CHR_DAYS_CHOSEN; any = true; } else bad = true;
        }
        for (int k = 0; k < CHR_CHILDREN; k++){
            snprintf(key, sizeof(key), "kid%d_%d", k, i);
            if (c[key].isNull()) continue;
            if (!mtb_Kit_Json_Range(c[key], 0, 1, v)){ bad = true; break; }
            if (v) ch.kids |= (uint8_t)(1 << k); else ch.kids &= (uint8_t)~(1 << k);
            any = true;
        }
    }
    if (bad || !any){ heap_caps_free(n); mtb_Ble_App_Cmd_Reject(); return; }
    end_Change(n);
}

// 1 {}: the first free slot, a star chore for everyone, every day.
static void cmd_Add(JsonDocument&){
    Chr_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    for (int i = 0; i < CHR_CHORES; i++) if (!n->chores[i].used){
        chr_Chore_Default(n->chores[i]);
        n->chores[i].used = 1;
        chr_Forget(*n, i);
        end_Change(n);
        return;
    }
    heap_caps_free(n);
    mtb_Ble_App_Cmd_Reject();                   // all eight are in use
}

// 2 {"slot": N}
static void cmd_Delete(JsonDocument& c){
    long v;
    if (!mtb_Kit_Json_Range(c["slot"], 0, CHR_CHORES - 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Chr_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    chr_Chore_Default(n->chores[v]);
    chr_Forget(*n, (int)v);
    end_Change(n);
}

static void set_Flag(JsonDocument& c, const char* key, size_t offset){
    long v;
    if (!mtb_Kit_Json_Range(c[key], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; }
    Chr_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    ((uint8_t*)n)[offset] = (uint8_t)v;
    end_Change(n);
}
static void cmd_Bonus(JsonDocument& c){ set_Flag(c, "bonus", offsetof(Chr_Settings_t, bonus)); }              // 3
static void cmd_Read_Aloud(JsonDocument& c){ set_Flag(c, "readAloud", offsetof(Chr_Settings_t, readAloud)); }  // 4

// 5 {}: today's ticks cleared for every child.
static void cmd_Today_Again(JsonDocument&){
    Chr_Settings_t* n = begin_Change();
    if (!n){ mtb_Ble_App_Cmd_Reject(); return; }
    for (int k = 0; k < CHR_CHILDREN; k++) n->done[k][0] = 0;
    if (appOpen) todayReset = true;
    end_Change(n);
}

// The knob -------------------------------------------------------------------------------------------------------------
static void on_Button(button_event_t b){
    if (b.type == BUTTON_PRESSED_LONG) longPressRequested = true;
    else if (b.type == BUTTON_CLICKED && b.count >= 1) clicksRequested = 1;
}
static void on_Turn(rotary_encoder_rotation_t direction){ turns += direction == ROT_CLOCKWISE ? 1 : -1; }

// Speech: one waiting at most; something newer replaces it -------------------------------------------------------
static char sayText[160];
static bool sayWaiting = false;
static uint32_t sayAfter = 0;

static void say(const Kk_Session_t& k, const char* text){
    if (!k.speak || !text || !text[0]) return;
    snprintf(sayText, sizeof(sayText), "%s", text);
    sayWaiting = true;
}
static void say_Pump(const Kk_Session_t& k, uint32_t ms){
    if (!sayWaiting || (int32_t)(ms - sayAfter) < 0 || snd_Busy()) return;
    sayWaiting = false;
    kk_Say(k, sayText);
    const uint32_t gap = 1200 + 70 * (uint32_t)strlen(sayText);
    sayAfter = ms + (gap < 2100 ? 2100 : gap);
}

// The app -------------------------------------------------------------------------------------------------------------
static void choreStars_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Chore, cmd_Add, cmd_Delete, cmd_Bonus, cmd_Read_Aloud, cmd_Today_Again);
    THIS_APP->mtb_App_Init();
    read_Settings(settings);
    settingsReceived = todayReset = false;
    longPressRequested = false;
    clicksRequested = 0;
    turns = 0;
    sayWaiting = false;
    sayAfter = 0;
    Kk_Session_t* k = (Kk_Session_t*)heap_caps_calloc(1, sizeof(Kk_Session_t), MALLOC_CAP_SPIRAM);
    if (!k){ mtb_Delete_This_App(THIS_APP); return; }
    kk_Begin(*k);
    appOpen = true;
    doing = (int8_t)k->child;

    Chr_View_t v = {};
    v.s = &settings;
    v.k = k;
    v.screen = k->count > 1 ? CHR_SCR_PICK : CHR_SCR_TODAY;
    v.pick = k->child;
    uint32_t lastSecond = 0, frameMs = 0, popStart = 0, confettiStart = 0, allDoneAt = 0, restMs = 0;
    bool redraw = true, dirty = false, rested = true;

    auto refresh = [&](uint32_t now){
        v.child = k->real[k->child] % CHR_CHILDREN;
        v.timeKnown = now > CHR_TIME_KNOWN;
        if (!v.timeKnown){ v.count = 0; return; }
        const time_t t = (time_t)now;
        struct tm lt;
        localtime_r(&t, &lt);
        v.weekday = (uint8_t)lt.tm_wday;
        const uint32_t day = kk_Local_Day(now);
        if (day != settings.day[v.child]){ chr_Move_To(settings, v.child, day); dirty = true; }
        if (day != v.today){ v.today = day; redraw = true; }
        uint8_t list[CHR_CHORES];
        const uint8_t n = (uint8_t)chr_List(settings, v.child, v.weekday, list);
        if (n != v.count || memcmp(list, v.list, n)){ memcpy(v.list, list, n); v.count = n; redraw = true; }
        if (v.cursor > v.count) v.cursor = v.count;
    };
    auto all_Done_Now = [&]() -> bool {
        if (!v.count) return false;
        for (uint8_t i = 0; i < v.count; i++) if (!chr_Done(settings, v.child, v.today, 0, v.list[i])) return false;
        return true;
    };
    auto first_Not_Done = [&](){
        v.cursor = 0;
        for (uint8_t i = 0; i < v.count; i++) if (!chr_Done(settings, v.child, v.today, 0, v.list[i])){ v.cursor = i; return; }
    };
    auto chore_Name = [&](uint8_t item, char* out, size_t size){
        mtb_Kit_To_Ascii(out, size, chr_Chore_Name(settings.chores[v.list[item]]));
        for (char* c = out + 1; *c; c++) if (*c >= 'A' && *c <= 'Z') *c = (char)(*c + 32);       // "MAKE YOUR BED" said as words
    };
    refresh((uint32_t)time(nullptr));
    first_Not_Done();

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        const uint32_t now = (uint32_t)time(nullptr);
        if (settingsReceived){
            portENTER_CRITICAL(&requestLock);
            const Chr_Settings_t keep = settings;
            settings = received;
            settingsReceived = false;
            const bool reset = todayReset;
            todayReset = false;
            portEXIT_CRITICAL(&requestLock);
            // The ticks made here meanwhile are kept; a chore added or deleted starts with none.
            memcpy(settings.day, keep.day, sizeof(settings.day));
            memcpy(settings.done, keep.done, sizeof(settings.done));
            for (int i = 0; i < CHR_CHORES; i++) if (keep.chores[i].used != settings.chores[i].used) chr_Forget(settings, i);
            if (reset) for (int c = 0; c < CHR_CHILDREN; c++) settings.done[c][0] = 0;
            refresh(now);
            dirty = redraw = true;
        }
        if (now != lastSecond){
            lastSecond = now;
            refresh(now);
            if (v.timeKnown) kk_Tick(*k, false);          // stars saved; chore time doesn't count
        }

        const int t = turns;
        if (t) turns = 0;
        const bool click = clicksRequested != 0;
        clicksRequested = 0;
        const bool hold = longPressRequested;
        longPressRequested = false;

        switch (v.screen){
            case CHR_SCR_PICK:
                if (t){ v.pick = (uint8_t)((v.pick + k->count + (t > 0 ? 1 : -1)) % k->count); redraw = true; kk_Sound(*k, KK_CLICK); }
                if (click){
                    kk_Select(*k, v.pick);
                    doing = (int8_t)k->child;
                    v.screen = CHR_SCR_TODAY;
                    v.count = 0xFF;                    // listed again for this child
                    refresh(now);
                    first_Not_Done();
                    popStart = 0;
                    redraw = dirty = true;
                }
                break;
            case CHR_SCR_TODAY: {
                const uint8_t items = (uint8_t)(v.count + 1);
                if (t && v.timeKnown){
                    v.cursor = (uint8_t)((v.cursor + items * 4 + t) % items);
                    popStart = 0;
                    restMs = ms;
                    rested = false;
                    kk_Sound(*k, KK_CLICK);
                    redraw = true;
                }
                // Resting on a chore a moment: its name said, for those who can't read yet.
                if (!rested && ms - restMs >= 700){
                    rested = true;
                    if (settings.readAloud && v.cursor < v.count){ char n[CHR_NAME_LEN + 4]; chore_Name(v.cursor, n, sizeof(n)); say(*k, n); }
                }
                if (click && v.timeKnown){
                    if (v.cursor >= v.count){ v.screen = CHR_SCR_WEEK; redraw = true; break; }
                    const uint8_t i = v.list[v.cursor];
                    if (chr_Mark(settings, v.child, v.today, i)){
                        const uint8_t stars = settings.chores[i].stars;
                        kk_Add_Stars(*k, stars);
                        v.popStars = stars;
                        popStart = ms;
                        kk_Sound(*k, KK_YAY);
                        char n[CHR_NAME_LEN + 4], s[80];
                        chore_Name(v.cursor, n, sizeof(n));
                        snprintf(s, sizeof(s), "Great job, %s! %s, done!", kk_Name(*k), n);
                        if (all_Done_Now()) allDoneAt = ms + 1300;       // the celebration, after this one's cheer
                        else say(*k, s);
                        dirty = true;
                    } else {
                        v.popStars = 0;
                        popStart = ms;
                        kk_Sound(*k, KK_SOFT);
                    }
                    rested = true;
                    redraw = true;
                }
                if (hold && k->count > 1){ v.screen = CHR_SCR_PICK; v.pick = k->child; redraw = true; }
                if (allDoneAt && (int32_t)(ms - allDoneAt) >= 0){
                    allDoneAt = 0;
                    v.bonus = settings.bonus != 0;
                    if (v.bonus) kk_Add_Stars(*k, 1);
                    v.screen = CHR_SCR_ALL_DONE;
                    confettiStart = ms;
                    kk_Sound(*k, KK_FANFARE);
                    char s[80];
                    snprintf(s, sizeof(s), "Amazing, %s! All your chores are done!", kk_Name(*k));
                    say(*k, s);
                    sayAfter = ms + 1600;
                    redraw = true;
                }
                break;
            }
            case CHR_SCR_WEEK:
                if (click || hold){ v.screen = CHR_SCR_TODAY; redraw = true; }
                break;
            default:   // CHR_SCR_ALL_DONE
                if (click || hold){ v.screen = CHR_SCR_TODAY; v.cursor = v.count; redraw = true; }
                break;
        }
        say_Pump(*k, ms);
        v.popMs = popStart && ms - popStart < 1500 ? ms - popStart + 1 : 0;
        if (popStart && !v.popMs){ popStart = 0; redraw = true; }
        v.confettiMs = v.screen == CHR_SCR_ALL_DONE && confettiStart && ms - confettiStart < 3500 ? ms - confettiStart + 1 : 0;
        if (ms - frameMs >= 50){
            frameMs = ms;
            v.frame++;
            if (v.popMs || v.screen == CHR_SCR_ALL_DONE) redraw = true;
        }

        if (redraw){ redraw = false; chr_Draw(v); }
        if (dirty){ dirty = false; mtb_Write_Nvs_Struct(CHR_NVS_KEY, &settings, sizeof(settings)); THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(15);
    }
    appOpen = false;
    doing = -1;
    snd_Stop();
    kk_End(*k);
    mtb_Write_Nvs_Struct(CHR_NVS_KEY, &settings, sizeof(settings));
    heap_caps_free(k);
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) ---------------------------------------------------------------------------------
static void chr_Values(JsonObject values){
    Chr_Settings_t* s = begin_Change();
    if (!s) return;
    char key[16], t[160];
    int used = 0;
    for (int i = 0; i < CHR_CHORES; i++){
        const Chr_Chore_t& c = s->chores[i];
        snprintf(key, sizeof(key), "used%d", i);   values[key] = c.used;
        if (c.used) used++;
        if (!c.used) continue;
        snprintf(key, sizeof(key), "name%d", i);   values[key] = c.name;
        snprintf(key, sizeof(key), "icon%d", i);   values[key] = c.icon;
        snprintf(key, sizeof(key), "stars%d", i);  values[key] = c.stars;
        snprintf(key, sizeof(key), "days%d", i);   values[key] = c.daysMode;
        chr_Days_Text(t, sizeof(t), c.chosen);
        snprintf(key, sizeof(key), "chosen%d", i); values[key] = t;
        for (int k = 0; k < CHR_CHILDREN; k++){ snprintf(key, sizeof(key), "kid%d_%d", k, i); values[key] = (c.kids >> k) & 1; }
    }
    values["full"] = used >= CHR_CHORES ? 1 : 0;
    values["bonus"] = s->bonus;
    values["readAloud"] = s->readAloud;

    JsonArray rows = values["status"].to<JsonArray>();
    const uint32_t now = (uint32_t)time(nullptr);
    if (!used){
        JsonObject o = rows.add<JsonObject>();
        o["label"] = "Chores";
        o["value"] = "None yet: add one below";
        o["state"] = "off";
    } else if (now <= CHR_TIME_KNOWN){
        JsonObject o = rows.add<JsonObject>();
        o["label"] = "Today";
        o["value"] = "Waiting for the time (Pixlpal needs Wi-Fi once)";
        o["state"] = "warn";
    } else {
        const time_t tt = (time_t)now;
        struct tm lt;
        localtime_r(&tt, &lt);
        const uint32_t today = kk_Local_Day(now);
        Kk_Session_t k;
        kk_Begin(k);
        for (int c = 0; c < k.count; c++){
            const uint8_t child = k.real[c] % CHR_CHILDREN;
            uint8_t list[CHR_CHORES];
            const int n = chr_List(*s, child, (uint8_t)lt.tm_wday, list);
            int done = 0;
            char left[100] = "";
            size_t at = 0;
            for (int i = 0; i < n; i++){
                if (chr_Done(*s, child, today, 0, list[i])){ done++; continue; }
                const int w = snprintf(left + at, sizeof(left) - at, "%s%s", at ? ", " : "", chr_Chore_Name(s->chores[list[i]]));
                if (w > 0 && (size_t)w < sizeof(left) - at) at += (size_t)w;
            }
            if (!n) snprintf(t, sizeof(t), "No chores today");
            else if (done == n) snprintf(t, sizeof(t), "All %d done today", n);
            else snprintf(t, sizeof(t), "%d of %d done. Still to do: %s", done, n, left);
            JsonObject o = rows.add<JsonObject>();
            o["label"] = k.names[c];
            o["value"] = t;
            o["state"] = n && done == n ? "ok" : doing == c ? "ok" : "info";
        }
    }
    heap_caps_free(s);
}
