/**
 * Quiet Meter, ID {21,1} (PRODUCTIVITY): a sound-level light for open offices, libraries and classrooms. The level
 * (approximate dB SPL, slow time weighting) in large figures with a traffic light: green below the limit by 5 dB or
 * more, amber within 5 dB, red above. After the room has stayed above the limit for a while (a minute by default)
 * Pixlpal nudges: "GETTING LOUD" across the screen and, if wanted, a soft chime. Beside it, the last ten minutes and
 * today's hours (their average and loudest), with the quietest and loudest hour.
 *
 * An installed app since App API 0.12: Pixlpal's loudness meter (permission "micLevel") gives it the level every
 * 100 ms, and the sound itself never reaches the app, so nothing can be kept or sent. The meter reads the microphones
 * (ICS-43434, about -26 dBFS at 94 dB SPL) at 16 kHz: dBFS less their digital gain, plus 120 dB; the app adds the
 * owner's calibration. Pixlpal's microphone light (a red dot near the top-right corner, full screen) is on while it listens.
 *
 * Knob: turn to change the limit, click for the large view. NVS "qmtSave".
 */
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_json.h"
#include "mtb_audio_meter.h"
#include "mtb_device_prefs.h"
#include "mtb_task_map.h"
#include "snd_Sound.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "qmt_Mobile_Ui.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

#define TAG         "QMT"
#define W           256
#define H           128
#define BLOCK_MS    100                 // the meter's block
#define HIST        60                  // ten minutes, a point every 10 s
#define NVS_KEY     "qmtSave"
#define SAVE_MAGIC  0x514D5401u
#define COOLDOWN_MS (5 * 60000u)

EXT_RAM_BSS_ATTR TaskHandle_t quietMeter_Task_H = NULL;
static void quietMeter_App_Task(void* dApplication);
static void qmt_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen* quietMeter_App;
Mtb_Applications* quietMeter_App_GetInstance(){
    if (!quietMeter_App){
        quietMeter_App = new Mtb_Applications_FullScreen(quietMeter_App_Task, &quietMeter_Task_H, "Quiet Meter", {21,1}, 8192);
        quietMeter_App->mtb_App_Set_Mobile_UI(QMT_UI_MANIFEST, QMT_UI_API, nullptr, qmt_Values);
    }
    return quietMeter_App;
}
MTB_REGISTER_APP(quietMeter_App, 21, 1)

struct Qmt_Save_t {
    uint32_t magic;
    uint8_t limit;                      // dB
    uint16_t after;                     // seconds
    uint8_t chime, big;
    int8_t trim;                        // dB
};

/** Today, an hour a slot: the energy summed (for the average), the loudest second, and how many blocks. */
struct Qmt_Day_t {
    int32_t day;                        // local days since 1970
    double energy[24];
    float peak[24];
    uint32_t blocks[24];
};

struct Qmt_Shared_t {
    float level;                        // slow (1 s), dB
    float hist[HIST];                   // the last ten minutes, oldest first, NAN before any
    uint32_t histVersion;
    uint32_t overSince;                 // millis() the level went over the limit, 0 below it
    volatile bool run, alive, ok, tried;    // tried: the microphones were asked for (ok: and they opened)
};

static EXT_RAM_BSS_ATTR Qmt_Save_t save;
static EXT_RAM_BSS_ATTR Qmt_Shared_t sh;
static EXT_RAM_BSS_ATTR Qmt_Day_t today;           // kept while Pixlpal runs, across openings
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool appOpen = false, phoneChanged = false, resetDay = false;
static volatile uint32_t quietUntil = 0;           // the chime's own sound isn't counted

static void read_Save(Qmt_Save_t& s){
    memset(&s, 0, sizeof(s));
    mtb_Read_Nvs_Struct(NVS_KEY, &s, sizeof(s));
    if (s.magic != SAVE_MAGIC){ memset(&s, 0, sizeof(s)); s.magic = SAVE_MAGIC; s.limit = 60; s.after = 60; s.chime = 1; }
    if (s.limit < 40 || s.limit > 90) s.limit = 60;
    if (s.after < 10 || s.after > 300) s.after = 60;
    if (s.trim < -15 || s.trim > 15) s.trim = 0;
}

static int32_t local_Day(time_t t, int* hour){
    struct tm lt;
    localtime_r(&t, &lt);
    if (hour) *hour = lt.tm_hour;
    return mtb_Kit_Days_From_Civil(lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

// The microphones: Pixlpal's loudness meter (mtb_audio_meter.h), a level every 100 ms -------------------------------------
static void ear_Task(void*){
    sh.alive = true;
    bool open = mtb_Audio_Meter_Start();
    // The first level comes after 100 ms: wait for it (up to 2 s) before saying whether the microphones opened.
    float level = 0;
    bool got = false;
    for (int i = 0; open && !got && i < 20 && sh.run; i++){
        vTaskDelay(pdMS_TO_TICKS(BLOCK_MS));
        got = mtb_Audio_Meter_Read(&level);
        open = mtb_Audio_Meter_Running();
    }
    open = open && got;
    sh.ok = open;
    sh.tried = true;
    float slow = NAN;
    double histEnergy = 0;
    uint32_t histBlocks = 0, lastHist = millis();
    uint32_t next = millis();
    while (open && sh.run){
        next += BLOCK_MS;
        const int32_t wait = (int32_t)(next - millis());
        if (wait > 0) vTaskDelay(pdMS_TO_TICKS(wait));
        else next = millis();                           // fell behind: carry on from now (the meter averaged the gap)
        if (!mtb_Audio_Meter_Read(&level)){ if (!mtb_Audio_Meter_Running()) break; continue; }
        const float db = level + save.trim;
        if ((int32_t)(millis() - quietUntil) < 0) continue;                    // our own chime
        // Slow weighting: a time constant of 1 s (here, a block of 100 ms).
        const float p = powf(10.0f, db / 10.0f);
        static float slowPower = 0;
        slowPower = isnan(slow) ? p : slowPower + (p - slowPower) * 0.095f;
        slow = 10.0f * log10f(slowPower + 1e-12f);
        histEnergy += p; histBlocks++;
        // Today's hours.
        const time_t now = time(nullptr);
        if (now > 1700000000){
            int hour;
            const int32_t day = local_Day(now, &hour);
            portENTER_CRITICAL(&lock);
            if (day != today.day || resetDay){ memset(&today, 0, sizeof(today)); today.day = day; resetDay = false; }
            today.energy[hour] += p;
            today.blocks[hour]++;
            if (slow > today.peak[hour] || today.blocks[hour] == 1) today.peak[hour] = slow;
            portEXIT_CRITICAL(&lock);
        }
        portENTER_CRITICAL(&lock);
        sh.level = slow;
        if (slow > save.limit){ if (!sh.overSince) sh.overSince = millis() | 1; }
        else sh.overSince = 0;
        if (millis() - lastHist >= 10000){
            memmove(sh.hist, sh.hist + 1, sizeof(sh.hist[0]) * (HIST - 1));
            sh.hist[HIST - 1] = histBlocks ? 10.0f * log10f((float)(histEnergy / histBlocks) + 1e-12f) : NAN;
            histEnergy = 0; histBlocks = 0; lastHist = millis();
            sh.histVersion++;
        }
        portEXIT_CRITICAL(&lock);
    }
    mtb_Audio_Meter_Stop();
    sh.alive = false;
    vTaskDelete(nullptr);
}

// Phone commands (the BLE task) ---------------------------------------------------------------------------------------------
static void cmd_Limit(JsonDocument& c){ long v; if (!mtb_Kit_Json_Range(c["limit"], 40, 90, v)){ mtb_Ble_App_Cmd_Reject(); return; } save.limit = (uint8_t)v; phoneChanged = true; }
static void cmd_After(JsonDocument& c){ long v; if (!mtb_Kit_Json_Range(c["after"], 10, 300, v)){ mtb_Ble_App_Cmd_Reject(); return; } save.after = (uint16_t)v; phoneChanged = true; }
static void cmd_Chime(JsonDocument& c){ long v; if (!mtb_Kit_Json_Range(c["chime"], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; } save.chime = (uint8_t)v; phoneChanged = true; }
static void cmd_Trim(JsonDocument& c){ long v; if (!mtb_Kit_Json_Range(c["trim"], -15, 15, v)){ mtb_Ble_App_Cmd_Reject(); return; } save.trim = (int8_t)v; phoneChanged = true; }
static void cmd_Big(JsonDocument& c){ long v; if (!mtb_Kit_Json_Range(c["big"], 0, 1, v)){ mtb_Ble_App_Cmd_Reject(); return; } save.big = (uint8_t)v; phoneChanged = true; }
static void cmd_Reset(JsonDocument&){ if (!appOpen){ mtb_Ble_App_Cmd_Reject(); return; } resetDay = true; phoneChanged = true; }

// Knob -----------------------------------------------------------------------------------------------------------------------------
static volatile int turns = 0;
static volatile bool clickRequested = false;
static void on_Button(button_event_t b){ if (b.type == BUTTON_CLICKED) clickRequested = true; }
static void on_Turn(rotary_encoder_rotation_t d){ turns += d == ROT_CLOCKWISE ? 1 : -1; }

// Drawing ------------------------------------------------------------------------------------------------------------------------------
static const uint16_t C_BG = MTB_KIT_RGB(4, 6, 10), C_PANEL = MTB_KIT_RGB(14, 17, 26);
static const uint16_t C_GREEN = MTB_KIT_RGB(40, 210, 90), C_AMBER = MTB_KIT_RGB(255, 170, 20), C_RED = MTB_KIT_RGB(235, 40, 40);

static uint16_t zone_Color(float db, int limit){ return isnan(db) ? KIT_DIM : db > limit ? C_RED : db > limit - 5 ? C_AMBER : C_GREEN; }
static const char* zone_Word(float db, int limit){ return isnan(db) ? "LISTENING" : db > limit ? "TOO LOUD" : db > limit - 5 ? "GETTING LOUD" : "CALM"; }

static void hour_Text(char* t, size_t n, int h){
    if (mtb_Clock_24h()) snprintf(t, n, "%02d:00", h);
    else snprintf(t, n, "%d%s", h % 12 ? h % 12 : 12, h < 12 ? "AM" : "PM");
}

/** The quietest and loudest hours today (with at least five minutes of listening), -1 if none. */
static void day_Extremes(const Qmt_Day_t& d, int& quiet, int& loud, float& qDb, float& lDb){
    quiet = loud = -1; qDb = lDb = 0;
    for (int h = 0; h < 24; h++){
        if (d.blocks[h] < 3000) continue;              // 5 minutes of 100 ms blocks
        const float avg = 10.0f * log10f((float)(d.energy[h] / d.blocks[h]) + 1e-12f);
        if (quiet < 0 || avg < qDb){ quiet = h; qDb = avg; }
        if (loud < 0 || avg > lDb){ loud = h; lDb = avg; }
    }
}

static void light(int cx, int cy, int r, uint16_t c, uint32_t ms, bool pulse){
    const uint16_t glow = mtb_Kit_Dim(c, pulse ? (uint8_t)(70 + 50 * ((ms / 80) % 10) / 10) : 60);
    mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, (int16_t)(r + 4), glow);
    mtb_Panel_Fill_Circle((int16_t)cx, (int16_t)cy, (int16_t)r, c);
    mtb_Panel_Fill_Circle((int16_t)(cx - r / 3), (int16_t)(cy - r / 3), (int16_t)(r / 4), mtb_Kit_Blend(c, KIT_TEXT, 0.5f));
}

static void draw_Big(const Qmt_Shared_t& d, const Qmt_Save_t& s, uint32_t ms, bool nudge){
    const uint16_t c = zone_Color(d.level, s.limit);
    mtb_Panel_Fill_Screen(C_BG);
    light(64, 64, 44, c, ms, nudge);
    char t[16];
    if (isnan(d.level)) snprintf(t, sizeof(t), "--"); else snprintf(t, sizeof(t), "%d", (int)lroundf(d.level));
    mtb_Kit_Text_Centre(184, 18, MS_Gothic31x60, KIT_TEXT, t, C_BG);
    mtb_Kit_Text_Centre(184, 82, Terminal8x12, KIT_LABEL, "DB", C_BG);
    mtb_Kit_Text_Centre(184, 102, Terminal8x12, c, zone_Word(d.level, s.limit), C_BG);
}

static void draw_Full(const Qmt_Shared_t& d, const Qmt_Save_t& s, const Qmt_Day_t& day, uint32_t ms, bool nudge){
    const uint16_t c = zone_Color(d.level, s.limit);
    mtb_Panel_Fill_Screen(C_BG);
    char t[48], a[12], b[12];
    // The light, the level, the word.
    light(46, 34, 24, c, ms, nudge);
    if (isnan(d.level)) snprintf(t, sizeof(t), "--"); else snprintf(t, sizeof(t), "%d", (int)lroundf(d.level));
    const int w = mtb_Kit_Text_Width(PT_Sans_Narrow_Bold28x34, t);
    mtb_Kit_Text(46 - (w + 18) / 2, 66, PT_Sans_Narrow_Bold28x34, KIT_TEXT, t, C_BG);
    mtb_Kit_Text(46 - (w + 18) / 2 + w + 3, 86, Terminal6x8, KIT_LABEL, "DB", C_BG);
    mtb_Kit_Text_Centre(46, 104, Terminal6x8, c, zone_Word(d.level, s.limit), C_BG);
    snprintf(t, sizeof(t), "LIMIT %d DB", s.limit);
    mtb_Kit_Text_Centre(46, 117, Terminal4x6, KIT_DIM, t, C_BG);

    // The last ten minutes.
    const int gx = 98, gy = 2, gw = W - gx - 2, gh = 56;
    mtb_Panel_Fill_Rect(gx, gy, gx + gw - 1, gy + gh - 1, C_PANEL);
    mtb_Kit_Text(gx + 3, gy + 2, Terminal4x6, KIT_LABEL, "LAST 10 MIN", C_PANEL);
    const float lo = 30, hi = 90;
    auto yOf = [&](float db){ float f = (db - lo) / (hi - lo); if (f < 0) f = 0; if (f > 1) f = 1; return gy + gh - 3 - (int)(f * (gh - 12)); };
    const int ly = yOf((float)s.limit);
    for (int x = gx + 2; x < gx + gw - 2; x += 3) mtb_Panel_Draw_PixelRGB565((int16_t)x, (int16_t)ly, C_RED);
    int px = -1, py = 0;
    for (int i = 0; i < HIST; i++){
        if (isnan(d.hist[i])){ px = -1; continue; }
        const int x = gx + 3 + i * (gw - 6) / (HIST - 1), y = yOf(d.hist[i]);
        const uint16_t pc = zone_Color(d.hist[i], s.limit);
        mtb_Panel_Draw_VLine((int16_t)x, (int16_t)(y + 1), (int16_t)(gy + gh - 3), mtb_Kit_Dim(pc, 50));
        if (px >= 0) mtb_Panel_Draw_Line((int16_t)px, (int16_t)py, (int16_t)x, (int16_t)y, pc);
        px = x; py = y;
    }

    // Today, an hour a bar.
    const int by = 62, bh = 42;
    mtb_Panel_Fill_Rect(gx, by, gx + gw - 1, by + bh + 10, C_PANEL);
    mtb_Kit_Text(gx + 3, by + 2, Terminal4x6, KIT_LABEL, "TODAY", C_PANEL);
    const int barW = (gw - 8) / 24;
    for (int h = 0; h < 24; h++){
        const int x = gx + 4 + h * barW;
        if (day.blocks[h]){
            const float avg = 10.0f * log10f((float)(day.energy[h] / day.blocks[h]) + 1e-12f);
            float f = (avg - lo) / (hi - lo); if (f < 0.04f) f = 0.04f; if (f > 1) f = 1;
            const int top = by + bh - (int)(f * (bh - 10));
            mtb_Panel_Fill_Rect((int16_t)x, (int16_t)top, (int16_t)(x + barW - 2), (int16_t)(by + bh), zone_Color(avg, s.limit));
        } else mtb_Panel_Draw_HLine((int16_t)(by + bh), (int16_t)x, (int16_t)(x + barW - 2), KIT_LINE);
        if (h % 6 == 0){ snprintf(t, sizeof(t), "%d", h); mtb_Kit_Text((int16_t)x, (int16_t)(by + bh + 3), Terminal4x6, KIT_DIM, t, C_PANEL); }
    }
    int quiet, loud;
    float qDb, lDb;
    day_Extremes(day, quiet, loud, qDb, lDb);
    if (quiet >= 0 && quiet != loud){
        hour_Text(a, sizeof(a), quiet); hour_Text(b, sizeof(b), loud);
        snprintf(t, sizeof(t), "QUIETEST %s  LOUDEST %s", a, b);
    } else snprintf(t, sizeof(t), "QUIETEST AND LOUDEST HOURS SOON");
    mtb_Kit_Text(gx, 119, Terminal4x6, KIT_LABEL, t, C_BG);
}

// The app -------------------------------------------------------------------------------------------------------------------------------
static void quietMeter_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Limit, cmd_After, cmd_Chime, cmd_Trim, cmd_Big, cmd_Reset);
    THIS_APP->mtb_App_Init();
    read_Save(save);
    turns = 0; clickRequested = false; phoneChanged = false;
    portENTER_CRITICAL(&lock);
    sh.level = NAN; sh.overSince = 0; sh.ok = false; sh.tried = false;
    for (int i = 0; i < HIST; i++) sh.hist[i] = NAN;
    portEXIT_CRITICAL(&lock);
    sh.run = true;
    if (xTaskCreatePinnedToCore(ear_Task, "qmtEar", 4096, nullptr, MTB_PRIO_AUDIO_CAPTURE, nullptr, MTB_CORE_RADIO_AUDIO) != pdPASS){
        sh.run = false;
        ESP_LOGE(TAG, "The microphone task didn't start");
    }
    appOpen = true;

    uint32_t lastDraw = 0, pushedMs = 0, nudgeUntil = 0, lastNudge = 0, limitShownUntil = 0;
    bool push = true, saveNow = false;
    Qmt_Shared_t* d = (Qmt_Shared_t*)heap_caps_calloc(1, sizeof(Qmt_Shared_t), MALLOC_CAP_SPIRAM);
    Qmt_Day_t* day = (Qmt_Day_t*)heap_caps_calloc(1, sizeof(Qmt_Day_t), MALLOC_CAP_SPIRAM);
    while (d && day && THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        if (phoneChanged){ phoneChanged = false; push = saveNow = true; }
        const int t = turns;
        if (t){
            turns -= t;
            int l = (int)save.limit + t;
            save.limit = (uint8_t)(l < 40 ? 40 : l > 90 ? 90 : l);
            limitShownUntil = ms + 1500;
            push = saveNow = true;
        }
        if (clickRequested){ clickRequested = false; save.big = !save.big; push = saveNow = true; }
        portENTER_CRITICAL(&lock);
        *d = sh;
        *day = today;
        portEXIT_CRITICAL(&lock);

        // The nudge: the room has stayed over the limit for the time set (then at most every five minutes).
        // Signed: overSince can be a moment after ms (the microphone task set it after ms was read).
        if (d->overSince && (int32_t)(ms - d->overSince) >= (int32_t)save.after * 1000 && (!lastNudge || ms - lastNudge >= COOLDOWN_MS)){
            lastNudge = ms;
            nudgeUntil = ms + 6000;
            push = true;
            if (save.chime && !mtb_Silent_Mode()){
                static const Snd_Note_t CHIME[] = {{784, 220}, {0, 80}, {659, 420}};
                quietUntil = ms + 1500;
                snd_Play(CHIME, 3, 0.18f, false);
            }
        }
        const bool nudge = (int32_t)(nudgeUntil - ms) > 0;
        if (ms - lastDraw >= 100){
            lastDraw = ms;
            mtb_Panel_Begin_Update();
            if (d->tried && !d->ok){
                mtb_Panel_Fill_Screen(C_BG);
                mtb_Kit_Text_Centre(W / 2, 54, Terminal8x12, KIT_TEXT, "THE MICROPHONES ARE BUSY", C_BG);
                mtb_Kit_Text_Centre(W / 2, 72, Terminal4x6, KIT_LABEL, "CLOSE THE APP USING THEM AND OPEN QUIET METER AGAIN", C_BG);
            } else if (save.big) draw_Big(*d, save, ms, nudge);
            else draw_Full(*d, save, *day, ms, nudge);
            if (nudge){
                const bool on = (ms / 500) % 2;
                const uint16_t bg = on ? C_RED : MTB_KIT_RGB(70, 10, 10);
                mtb_Panel_Fill_Rect(0, 44, W - 1, 82, bg);
                mtb_Kit_Text_Centre(W / 2, 47, PT_Sans_Narrow_Bold28x34, on ? BLACK : C_RED, "GETTING LOUD", bg);
            } else if ((int32_t)(limitShownUntil - ms) > 0){
                char tx[24];
                snprintf(tx, sizeof(tx), "LIMIT %d DB", save.limit);
                mtb_Panel_Fill_Rect(40, 50, W - 41, 76, MTB_KIT_RGB(30, 34, 50));
                mtb_Kit_Text_Centre(W / 2, 54, PT_Sans_Narrow_Bold18x22, KIT_TEXT, tx, MTB_KIT_RGB(30, 34, 50));
            }
            mtb_Panel_End_Update();
        }
        if (saveNow){ saveNow = false; mtb_Write_Nvs_Struct(NVS_KEY, &save, sizeof(save)); }
        if ((push || ms - pushedMs >= 5000) && ms - pushedMs >= 1000){ push = false; pushedMs = ms; THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(30);
    }
    appOpen = false;
    sh.run = false;
    for (int i = 0; i < 100 && sh.alive; i++) vTaskDelay(pdMS_TO_TICKS(20));
    heap_caps_free(d);
    heap_caps_free(day);
    mtb_Write_Nvs_Struct(NVS_KEY, &save, sizeof(save));
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) -------------------------------------------------------------------------------------------------
static void qmt_Values(JsonObject values){
    Qmt_Save_t s;
    if (appOpen) s = save; else read_Save(s);
    values["limit"] = s.limit;
    values["after"] = s.after;
    values["chime"] = s.chime;
    values["trim"] = s.trim;
    values["big"] = s.big;
    JsonArray rows = values["now"].to<JsonArray>();
    JsonObject r = rows.add<JsonObject>();
    r["label"] = "Level";
    char t[96], a[12], b[12];
    float level;
    Qmt_Day_t* day = (Qmt_Day_t*)heap_caps_malloc(sizeof(Qmt_Day_t), MALLOC_CAP_SPIRAM);
    portENTER_CRITICAL(&lock);
    level = sh.level;
    if (day) *day = today;
    portEXIT_CRITICAL(&lock);
    if (!appOpen){ r["value"] = "Measured while Quiet Meter is open"; r["state"] = "off"; }
    else if (isnan(level)){ r["value"] = "Listening..."; r["state"] = "info"; }
    else {
        snprintf(t, sizeof(t), "%d dB, %s (limit %d dB)", (int)lroundf(level), level > s.limit ? "too loud" : level > s.limit - 5 ? "getting loud" : "calm", s.limit);
        r["value"] = t;
        r["state"] = level > s.limit ? "error" : level > s.limit - 5 ? "warn" : "ok";
    }
    if (day){
        int quiet, loud;
        float qDb, lDb;
        day_Extremes(*day, quiet, loud, qDb, lDb);
        if (quiet >= 0 && quiet != loud){
            JsonObject q = rows.add<JsonObject>();
            hour_Text(a, sizeof(a), quiet); hour_Text(b, sizeof(b), loud);
            snprintf(t, sizeof(t), "Quietest %s (%d dB), loudest %s (%d dB)", a, (int)lroundf(qDb), b, (int)lroundf(lDb));
            q["label"] = "Today";
            q["value"] = t;
            q["state"] = "info";
        }
        heap_caps_free(day);
    }
}
