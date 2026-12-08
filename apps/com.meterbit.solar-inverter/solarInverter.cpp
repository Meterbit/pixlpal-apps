/**
 * Solar Inverter: a solar system's power flow, live. The panels, the battery, the grid and the house around a hub,
 * with dots running along the lines the way the power flows (faster for more), each with its power; the battery's
 * charge; today's energy and how much of the house the sun and battery cover. Eleven sources (sol_Common.h):
 *   - over the internet: SolarEdge, Victron VRM, Growatt, Solarman (the owner's keys and logins) (sol_Http.cpp);
 *   - on the owner's network over HTTP: Fronius, Home Assistant, any JSON address (sol_Http.cpp);
 *   - on the owner's network over TCP (App API 0.8): a Solarman stick in front of a Deye, SunSpec Modbus TCP, a
 *     Victron GX device's MQTT, any MQTT broker such as Solar Assistant's (sol_Tcp.cpp).
 * Addresses on the owner's network are sites the owner allows ("ownerNet"). Knob: the brightness.
 * NVS "solSave2" (1.0.0's "solSave" is read once and moved over).
 */
#include "mtb_engine.h"
#include "mtb_ble.h"
#include "mtb_kit_json.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_http.h"
#include "mtb_device_prefs.h"
#include "mtb_task_map.h"
#include "esp_heap_caps.h"
#include "sol_Common.h"
#include "sol_Mobile_Ui.h"
#include <ArduinoJson.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
#include <time.h>

#define W           256
#define H           128
#define NVS_KEY     "solSave2"
#define NVS_KEY_V1  "solSave"
#define SAVE_MAGIC  0x534F4C02u
#define V1_MAGIC    0x534F4C01u

static const char* const SOURCE_NAME[SOURCES] = {"SOLAREDGE", "FRONIUS", "JSON ADDRESS", "HOME ASSISTANT", "VICTRON VRM", "GROWATT",
    "SOLARMAN CLOUD", "VICTRON GX (MQTT)", "MQTT BROKER", "SOLARMAN STICK", "SUNSPEC MODBUS"};

EXT_RAM_BSS_ATTR TaskHandle_t solarInverter_Task_H = NULL;
static void solarInverter_App_Task(void* dApplication);
static void sol_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen* solarInverter_App;
Mtb_Applications* solarInverter_App_GetInstance(){
    if (!solarInverter_App){
        solarInverter_App = new Mtb_Applications_FullScreen(solarInverter_App_Task, &solarInverter_Task_H, "Solar Inverter", {0,0}, 8192);
        solarInverter_App->mtb_App_Set_Mobile_UI(SOL_UI_MANIFEST, SOL_UI_API, nullptr, sol_Values);
    }
    return solarInverter_App;
}
MTB_REGISTER_APP(solarInverter_App, 0, 0)       // the catalogue gives the app its number

struct Sol_Shared_t {
    Sol_Flow_t f;
    bool known;
    bool waiting;                       // why says what it is waiting for, not what failed
    uint32_t at;                        // unix
    char why[48];
    uint32_t version;
    volatile bool stop, running, again;
};

static EXT_RAM_BSS_ATTR Sol_Save_t save;
static EXT_RAM_BSS_ATTR Sol_Shared_t sh;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool appOpen = false, phoneChanged = false, saveWanted = false;

static bool cloud(uint8_t source){ return source == SRC_SOLAREDGE || source == SRC_VRM || source == SRC_GROWATT || source == SRC_SOLARMAN; }
static bool mqtt(uint8_t source){ return source == SRC_VICTRON_GX || source == SRC_MQTT; }

int sol_Wait(int ms){ vTaskDelay(pdMS_TO_TICKS(ms)); return !sh.stop; }

// 1.0.0's settings.
struct Sol_Save_v1_t { uint32_t magic; uint8_t source, unitKw, gridSells, capacity; char siteId[16]; char key[48]; char address[128]; char header[128]; char paths[160]; };

static void read_Save(Sol_Save_t& s){
    memset(&s, 0, sizeof(s));
    mtb_Read_Nvs_Struct_If_Saved(NVS_KEY, &s, sizeof(s));
    if (s.magic != SAVE_MAGIC){
        memset(&s, 0, sizeof(s));
        s.magic = SAVE_MAGIC; s.capacity = 5; s.unitId = 1;
        Sol_Save_v1_t old;
        memset(&old, 0, sizeof(old));
        mtb_Read_Nvs_Struct_If_Saved(NVS_KEY_V1, &old, sizeof(old));
        if (old.magic == V1_MAGIC){
            s.source = old.source <= 2 ? old.source : 0; s.unitKw = old.unitKw; s.gridSells = old.gridSells; s.capacity = old.capacity;
            memcpy(s.siteId, old.siteId, sizeof(s.siteId)); memcpy(s.key, old.key, sizeof(s.key));
            memcpy(s.address, old.address, sizeof(s.address)); memcpy(s.header, old.header, sizeof(s.header));
            memcpy(s.paths, old.paths, sizeof(old.paths));
        }
    }
    if (s.source >= SOURCES) s.source = 0;
    s.unitKw = s.unitKw ? 1 : 0; s.gridSells = s.gridSells ? 1 : 0; s.battCharges = s.battCharges ? 1 : 0;
    if (s.capacity < 1 || s.capacity > 100) s.capacity = 5;
    if (s.model > 2) s.model = 0;
    if (!s.unitId) s.unitId = 1;
    s.siteId[sizeof(s.siteId) - 1] = s.key[sizeof(s.key) - 1] = s.address[sizeof(s.address) - 1] = '\0';
    s.header[sizeof(s.header) - 1] = s.paths[sizeof(s.paths) - 1] = s.token[sizeof(s.token) - 1] = '\0';
    s.ident[sizeof(s.ident) - 1] = s.user[sizeof(s.user) - 1] = s.password[sizeof(s.password) - 1] = '\0';
    s.appId[sizeof(s.appId) - 1] = s.appSecret[sizeof(s.appSecret) - 1] = s.host[sizeof(s.host) - 1] = '\0';
}

// Phone commands (the BLE task) --------------------------------------------------------------------------------------------
static void changed(void){ sh.again = true; phoneChanged = saveWanted = true; }
static bool range_Cmd(JsonDocument& c, const char* key, long lo, long hi, uint8_t& out){
    long v;
    if (!mtb_Kit_Json_Range(c[key], lo, hi, v)){ mtb_Ble_App_Cmd_Reject(); return false; }
    portENTER_CRITICAL(&lock); out = (uint8_t)v; portEXIT_CRITICAL(&lock);
    return true;
}
/** A text setting: no control characters, at most size - 1 bytes, each byte allowed by @p ok (nullptr: any printable). */
static bool text_Cmd(JsonDocument& c, const char* key, char* out, size_t size, bool (*ok)(char) = nullptr){
    const char* v = c[key] | (const char*)nullptr;
    if (!v || strlen(v) >= size){ mtb_Ble_App_Cmd_Reject(); return false; }
    for (const char* k = v; *k; k++) if ((unsigned char)*k < ' ' || *k == 0x7f || (ok && !ok(*k))){ mtb_Ble_App_Cmd_Reject(); return false; }
    portENTER_CRITICAL(&lock); snprintf(out, size, "%s", v); portEXIT_CRITICAL(&lock);
    return true;
}
static bool is_Digit(char c){ return isdigit((unsigned char)c); }
static bool is_Alnum(char c){ return isalnum((unsigned char)c); }
static bool is_Key(char c){ return isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.'; }
static bool is_Host(char c){ return isalnum((unsigned char)c) || c == '.' || c == '-' || c == ':'; }

static void cmd_Source(JsonDocument& c){ if (range_Cmd(c, "source", 0, SOURCES - 1, save.source)){ sh.known = false; changed(); } }
static void cmd_Site(JsonDocument& c){ if (text_Cmd(c, "siteId", save.siteId, sizeof(save.siteId), is_Digit)) changed(); }
static void cmd_Key(JsonDocument& c){ if (text_Cmd(c, "apiKey", save.key, sizeof(save.key), is_Alnum)) changed(); }
static void cmd_Address(JsonDocument& c){
    const char* v = c["address"] | (const char*)nullptr;
    if (!v){ mtb_Ble_App_Cmd_Reject(); return; }
    while (*v == ' ') v++;
    size_t n = strlen(v);
    while (n && v[n - 1] == ' ') n--;
    const bool scheme = !strncasecmp(v, "http://", 7) || !strncasecmp(v, "https://", 8);
    if ((n && !scheme) || n >= sizeof(save.address)){ mtb_Ble_App_Cmd_Reject(); return; }
    for (size_t i = 0; i < n; i++) if (v[i] <= ' ' || v[i] == '"' || v[i] == '\\'){ mtb_Ble_App_Cmd_Reject(); return; }
    portENTER_CRITICAL(&lock);
    snprintf(save.address, sizeof(save.address), "%.*s", (int)n, v);
    if (save.source != SRC_JSON){ size_t k = strlen(save.address); while (k && save.address[k - 1] == '/') save.address[--k] = '\0'; }
    portEXIT_CRITICAL(&lock);
    changed();
}
static void cmd_Header(JsonDocument& c){
    const char* v = c["header"] | "";
    if (v[0] && !strchr(v, ':')){ mtb_Ble_App_Cmd_Reject(); return; }
    if (text_Cmd(c, "header", save.header, sizeof(save.header))) changed();
}
static void cmd_Paths(JsonDocument& c){
    const char* v = c["paths"] | (const char*)nullptr;
    if (!v){ mtb_Ble_App_Cmd_Reject(); return; }
    if (save.source == SRC_JSON){       // JSON Pointers: each empty or starting with "/"
        bool start = true;
        for (const char* k = v; *k; k++){
            if (start && *k != ',' && *k != '/' && *k != ' '){ mtb_Ble_App_Cmd_Reject(); return; }
            start = *k == ',';
        }
    }
    if (text_Cmd(c, "paths", save.paths, sizeof(save.paths))) changed();
}
static void cmd_Unit(JsonDocument& c){ if (range_Cmd(c, "unit", 0, 1, save.unitKw)) changed(); }
static void cmd_Grid_Sign(JsonDocument& c){ if (range_Cmd(c, "gridSign", 0, 1, save.gridSells)) changed(); }
static void cmd_Capacity(JsonDocument& c){ if (range_Cmd(c, "capacity", 1, 100, save.capacity)){ phoneChanged = saveWanted = true; } }
static void cmd_Token(JsonDocument& c){ if (text_Cmd(c, "token", save.token, sizeof(save.token), is_Key)) changed(); }
static void cmd_Ident(JsonDocument& c){ if (text_Cmd(c, "ident", save.ident, sizeof(save.ident), is_Key)) changed(); }
static void cmd_User(JsonDocument& c){ if (text_Cmd(c, "user", save.user, sizeof(save.user))) changed(); }
static void cmd_Password(JsonDocument& c){
    const char* v = c["password"] | (const char*)nullptr;
    if (!v || strlen(v) >= 64){ mtb_Ble_App_Cmd_Reject(); return; }
    // Solarman takes the password's SHA-256: only that is kept. An MQTT broker takes the password itself.
    char kept[72];
    if (save.source == SRC_SOLARMAN && v[0]) sol_Sha256_Hex(v, kept); else snprintf(kept, sizeof(kept), "%s", v);
    portENTER_CRITICAL(&lock); snprintf(save.password, sizeof(save.password), "%s", kept); portEXIT_CRITICAL(&lock);
    changed();
}
static void cmd_App_Id(JsonDocument& c){ if (text_Cmd(c, "appId", save.appId, sizeof(save.appId), is_Key)) changed(); }
static void cmd_App_Secret(JsonDocument& c){ if (text_Cmd(c, "appSecret", save.appSecret, sizeof(save.appSecret), is_Key)) changed(); }
static void cmd_Host(JsonDocument& c){ if (text_Cmd(c, "host", save.host, sizeof(save.host), is_Host)) changed(); }
static void cmd_Model(JsonDocument& c){ if (range_Cmd(c, "model", 0, 2, save.model)) changed(); }
static void cmd_Unit_Id(JsonDocument& c){ if (range_Cmd(c, "unitId", 1, 247, save.unitId)) changed(); }
static void cmd_Batt_Sign(JsonDocument& c){ if (range_Cmd(c, "battSign", 0, 1, save.battCharges)) changed(); }

// The worker -------------------------------------------------------------------------------------------------------------------------
static int fetch(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    switch (s.source){
        case SRC_SOLAREDGE: return sol_Fetch_SolarEdge(s, f, why);
        case SRC_FRONIUS: return sol_Fetch_Fronius(s, f, why);
        case SRC_JSON: return sol_Fetch_Json(s, f, why);
        case SRC_HOMEASSISTANT: return sol_Fetch_HomeAssistant(s, f, why);
        case SRC_VRM: return sol_Fetch_Vrm(s, f, why);
        case SRC_GROWATT: return sol_Fetch_Growatt(s, f, why);
        case SRC_SOLARMAN: return sol_Fetch_Solarman(s, f, why);
        case SRC_SOLARMAN_STICK: return sol_Fetch_Stick(s, f, why);
        case SRC_SUNSPEC: return sol_Fetch_SunSpec(s, f, why);
    }
    return SOL_NEEDS_SETUP;
}

static void why_Of(int code, const Sol_Save_t& s, char* why){
    if (why[0]) return;                 // the source said
    if (code == PXL_HTTP_NOT_ALLOWED) snprintf(why, 48, "ALLOW THE ADDRESS IN THE PHONE APP");
    else if (code == SOL_PARSE_ERROR) snprintf(why, 48, "THE ANSWER WAS NOT JSON");
    else if (code == 403 || code == 401) snprintf(why, 48, s.source == SRC_SOLAREDGE ? "SOLAREDGE REFUSED THE KEY OR SITE" : "REFUSED: CHECK THE KEY OR TOKEN");
    else if (code == 429) snprintf(why, 48, "TOO MANY REQUESTS: WAITING");
    else if (code <= 0) snprintf(why, 48, "NO ANSWER");
    else snprintf(why, 48, "HTTP %d", code);
}

static void worker(void*){
    uint32_t nextAt = 0, publishedAt = 0;
    while (!sh.stop){
        if (sh.again){ sh.again = false; nextAt = 0; sol_Http_Reset(); sol_Tcp_Reset(); }
        Sol_Save_t s;
        portENTER_CRITICAL(&lock); s = save; portEXIT_CRITICAL(&lock);
        Sol_Flow_t f;
        sol_Flow_None(f);
        char why[48] = "";
        if (mqtt(s.source)){
            // MQTT: the client runs all the time; the screen gets its values once a second.
            const int code = sol_Mqtt_Poll(s, f, why, millis());
            if (code != 200 || millis() - publishedAt >= 1000u){
                publishedAt = millis();
                portENTER_CRITICAL(&lock);
                if (code == 200){ sh.f = f; sh.known = true; sh.at = (uint32_t)time(nullptr); sh.why[0] = '\0'; sh.waiting = false; }
                else { snprintf(sh.why, sizeof(sh.why), "%s", why); sh.waiting = code == 0; }
                sh.version++;
                portEXIT_CRITICAL(&lock);
            }
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        sol_Mqtt_Stop();                // (nothing to do unless it was an MQTT source a moment ago)
        if (nextAt && (int32_t)(millis() - nextAt) < 0){ vTaskDelay(pdMS_TO_TICKS(200)); continue; }
        const int code = fetch(s, f, why);
        // The house uses what comes in, when the source doesn't say.
        if (code == 200 && isnan(f.load) && !isnan(f.pv)){
            f.load = f.pv + (isnan(f.grid) ? 0 : f.grid) + (isnan(f.battery) ? 0 : f.battery);
            if (f.load < 0) f.load = 0;
        }
        if (code != 200) why_Of(code, s, why);
        portENTER_CRITICAL(&lock);
        if (code == 200){ sh.f = f; sh.known = true; sh.at = (uint32_t)time(nullptr); sh.why[0] = '\0'; }
        else snprintf(sh.why, sizeof(sh.why), "%s", why);
        sh.waiting = false;
        sh.version++;
        portEXIT_CRITICAL(&lock);
        // How often each source is asked: within the clouds' limits, every 10-20 s on the owner's network.
        uint32_t every;
        switch (s.source){
            case SRC_SOLAREDGE: every = 360000u; break;                     // 300 requests a day
            case SRC_VRM: case SRC_GROWATT: case SRC_SOLARMAN: every = 300000u; break;
            case SRC_HOMEASSISTANT: every = 20000u; break;                  // up to five requests a time
            default: every = 10000u;
        }
        if (code == SOL_NEEDS_SETUP) every = 2000u;
        else if (code == 429) every = s.source == SRC_SOLAREDGE ? 3600000u : 600000u;
        else if (code != 200) every = cloud(s.source) ? 120000u : 30000u;
        nextAt = millis() + every;
    }
    sol_Tcp_Reset();
    sh.running = false;
    vTaskDelete(nullptr);
}

// Drawing ----------------------------------------------------------------------------------------------------------------------------
static const uint16_t C_BG = MTB_KIT_RGB(6, 8, 12), C_LINE = MTB_KIT_RGB(40, 44, 56);
static const uint16_t C_SUN = MTB_KIT_RGB(255, 200, 40), C_HOME = MTB_KIT_RGB(120, 200, 255), C_BATT = MTB_KIT_RGB(80, 220, 120);
static const uint16_t C_BUY = MTB_KIT_RGB(255, 90, 70), C_SELL = MTB_KIT_RGB(80, 220, 120);

#define HUB_X 128
#define HUB_Y 64

static void power_Text(char* t, size_t n, float w){
    if (isnan(w)){ snprintf(t, n, "--"); return; }
    const float a = fabsf(w);
    if (a >= 10000) snprintf(t, n, "%.1f KW", a / 1000);
    else if (a >= 1000) snprintf(t, n, "%.2f KW", a / 1000);
    else snprintf(t, n, "%d W", (int)lroundf(a));
}

/** A line from a node to the hub, with dots running along it: towards the hub if @p in, faster for more power. */
static void flow(int x0, int y0, float watts, bool in, uint16_t color, uint32_t ms){
    mtb_Panel_Draw_Line((int16_t)x0, (int16_t)y0, HUB_X, HUB_Y, C_LINE);
    if (isnan(watts) || fabsf(watts) < 10) return;
    const float speed = 0.15f + fminf(fabsf(watts), 6000.0f) / 6000.0f * 0.85f;      // lengths a second
    const float phase = fmodf(ms / 1000.0f * speed, 1.0f);
    for (int k = 0; k < 3; k++){
        float t = fmodf(phase + k / 3.0f, 1.0f);
        if (!in) t = 1 - t;                         // away from the node: t runs hub to node
        const int x = (int)lroundf(x0 + (HUB_X - x0) * t), y = (int)lroundf(y0 + (HUB_Y - y0) * t);
        mtb_Panel_Fill_Rect((int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(x + 1), (int16_t)(y + 1), color);
    }
}

static void icon_Sun(int x, int y, uint16_t c){
    mtb_Panel_Fill_Circle((int16_t)x, (int16_t)y, 6, c);
    static const int8_t R[8][2] = {{0, -10}, {7, -7}, {10, 0}, {7, 7}, {0, 10}, {-7, 7}, {-10, 0}, {-7, -7}};
    for (const auto& r : R) mtb_Panel_Draw_Line((int16_t)(x + r[0] * 8 / 10), (int16_t)(y + r[1] * 8 / 10), (int16_t)(x + r[0]), (int16_t)(y + r[1]), c);
}
static void icon_Home(int x, int y, uint16_t c){
    mtb_Panel_Fill_Triangle((int16_t)(x - 10), (int16_t)(y - 1), (int16_t)x, (int16_t)(y - 10), (int16_t)(x + 10), (int16_t)(y - 1), c);
    mtb_Panel_Fill_Rect((int16_t)(x - 7), (int16_t)(y - 1), (int16_t)(x + 7), (int16_t)(y + 9), c);
    mtb_Panel_Fill_Rect((int16_t)(x - 2), (int16_t)(y + 3), (int16_t)(x + 2), (int16_t)(y + 9), C_BG);
}
static void icon_Grid(int x, int y, uint16_t c){     // a pylon
    mtb_Panel_Draw_Line((int16_t)(x - 7), (int16_t)(y + 10), (int16_t)x, (int16_t)(y - 10), c);
    mtb_Panel_Draw_Line((int16_t)(x + 7), (int16_t)(y + 10), (int16_t)x, (int16_t)(y - 10), c);
    mtb_Panel_Draw_HLine((int16_t)(y - 5), (int16_t)(x - 9), (int16_t)(x + 9), c);
    mtb_Panel_Draw_HLine((int16_t)(y + 1), (int16_t)(x - 7), (int16_t)(x + 7), c);
    mtb_Panel_Draw_Line((int16_t)(x - 4), (int16_t)(y + 1), (int16_t)(x + 5), (int16_t)(y + 8), c);
    mtb_Panel_Draw_Line((int16_t)(x + 4), (int16_t)(y + 1), (int16_t)(x - 5), (int16_t)(y + 8), c);
}
static void icon_Battery(int x, int y, float soc, uint16_t c){
    mtb_Panel_Draw_Rect((int16_t)(x - 11), (int16_t)(y - 6), (int16_t)(x + 9), (int16_t)(y + 6), c);
    mtb_Panel_Fill_Rect((int16_t)(x + 10), (int16_t)(y - 2), (int16_t)(x + 11), (int16_t)(y + 2), c);
    if (!isnan(soc)){
        const int w = (int)lroundf(17 * fminf(fmaxf(soc, 0), 100) / 100.0f);
        const uint16_t fill = soc < 20 ? KIT_RED : soc < 50 ? KIT_GOLD : c;
        if (w > 0) mtb_Panel_Fill_Rect((int16_t)(x - 9), (int16_t)(y - 4), (int16_t)(x - 9 + w - 1), (int16_t)(y + 4), fill);
    }
}

static void draw(const Sol_Save_t& s, const Sol_Shared_t& d, uint32_t ms){
    mtb_Panel_Fill_Screen(C_BG);
    if (!d.known){
        mtb_Kit_Text_Centre(W / 2, 54, Terminal6x8, KIT_LABEL, "SOLAR INVERTER", C_BG);
        mtb_Kit_Text_Centre(W / 2, 66, Terminal6x8, d.why[0] && !d.waiting ? KIT_ORANGE : KIT_LABEL, d.why[0] ? d.why : "ASKING THE SYSTEM...", C_BG);
        mtb_Kit_Text_Centre(W / 2, 80, Terminal4x6, KIT_DIM, SOURCE_NAME[s.source < SOURCES ? s.source : 0], C_BG);
        return;
    }
    const Sol_Flow_t& f = d.f;
    char t[32];
    const bool hasBatt = !isnan(f.battery) || !isnan(f.soc);
    // Nodes: the sun top left, the grid top right, the battery bottom left, the house bottom right.
    const int sx = 26, sy = 30, gx = 230, gy = 30, bx = 26, by = 100, hx = 230, hy = 100;
    flow(sx + 6, sy + 13, f.pv, true, C_SUN, ms);     // from below the sun: the line passes under its "% OF" text
    flow(gx - 12, gy + 6, f.grid, f.grid > 0, f.grid > 0 ? C_BUY : C_SELL, ms);
    if (hasBatt) flow(bx + 14, by - 6, f.battery, f.battery > 0, C_BATT, ms);
    flow(hx - 12, hy - 6, f.load, false, C_HOME, ms);
    mtb_Panel_Fill_Circle(HUB_X, HUB_Y, 4, MTB_KIT_RGB(90, 94, 110));
    // The sun, with its share of the panels' size.
    const bool sunny = !isnan(f.pv) && f.pv >= 10;
    icon_Sun(sx, sy, sunny ? C_SUN : KIT_DIM);
    power_Text(t, sizeof(t), f.pv);
    mtb_Kit_Text(sx + 14, sy - 12, Terminal8x12, sunny ? C_SUN : KIT_LABEL, t, C_BG);
    if (!isnan(f.pv)){
        const float share = f.pv / (s.capacity * 1000.0f);
        mtb_Kit_Bar(sx + 14, sy + 2, 54, 3, share > 1 ? 1 : share < 0 ? 0 : share, C_SUN);
        snprintf(t, sizeof(t), "%d%% OF %d KW", (int)lroundf(fminf(share, 1.5f) * 100), s.capacity);
        mtb_Kit_Text(sx + 14, sy + 7, Terminal4x6, KIT_DIM, t, C_BG);
    }
    // The grid: buying or selling.
    const bool buying = !isnan(f.grid) && f.grid > 10, selling = !isnan(f.grid) && f.grid < -10;
    icon_Grid(gx, gy, buying ? C_BUY : selling ? C_SELL : KIT_DIM);
    power_Text(t, sizeof(t), f.grid);
    mtb_Kit_Text_Right(gx - 14, gy - 12, Terminal8x12, buying ? C_BUY : selling ? C_SELL : KIT_LABEL, t, C_BG);
    mtb_Kit_Text_Right(gx - 14, gy + 2, Terminal4x6, KIT_DIM, isnan(f.grid) ? "GRID" : buying ? "BUYING" : selling ? "SELLING" : "GRID IDLE", C_BG);
    // The battery.
    if (hasBatt){
        icon_Battery(bx, by, f.soc, C_BATT);
        if (!isnan(f.soc)){ snprintf(t, sizeof(t), "%d%%", (int)lroundf(f.soc)); mtb_Kit_Text(bx + 16, by - 2, Terminal8x12, f.soc < 20 ? KIT_RED : KIT_TEXT, t, C_BG); }
        power_Text(t, sizeof(t), f.battery);
        const bool charging = !isnan(f.battery) && f.battery < -10, discharging = !isnan(f.battery) && f.battery > 10;
        char line[40];
        snprintf(line, sizeof(line), "%s %s", charging ? "CHARGING" : discharging ? "USING" : "IDLE", charging || discharging ? t : "");
        mtb_Kit_Text(bx + 16, by + 12, Terminal4x6, charging ? C_BATT : discharging ? KIT_GOLD : KIT_DIM, line, C_BG);
        mtb_Kit_Text(bx - 11, by - 16, Terminal4x6, KIT_DIM, "BATTERY", C_BG);
    }
    // The house.
    icon_Home(hx, hy, C_HOME);
    power_Text(t, sizeof(t), f.load);
    mtb_Kit_Text_Right(hx - 14, hy - 2, Terminal8x12, KIT_TEXT, t, C_BG);
    mtb_Kit_Text_Right(hx - 14, hy + 12, Terminal4x6, KIT_DIM, "THE HOUSE USES", C_BG);
    // The middle top: today, and how much of the house the sun and battery cover.
    if (!isnan(f.todayKwh)){
        snprintf(t, sizeof(t), "TODAY %.1f KWH", f.todayKwh);
        mtb_Kit_Text_Centre(HUB_X, 2, Terminal6x8, C_SUN, t, C_BG);
    }
    if (!isnan(f.load) && f.load > 20){
        const float bought = !isnan(f.grid) && f.grid > 0 ? f.grid : 0;
        int self = (int)lroundf((1 - bought / f.load) * 100);
        if (self < 0) self = 0;
        if (self > 100) self = 100;
        snprintf(t, sizeof(t), "%d%% OWN POWER", self);
        mtb_Kit_Text_Centre(HUB_X, 76, Terminal4x6, self >= 80 ? KIT_GREEN : self >= 40 ? KIT_GOLD : KIT_LABEL, t, C_BG);
    }
    const time_t now = time(nullptr);
    const int32_t age = (int32_t)(now - (time_t)d.at);
    if (d.why[0]) mtb_Kit_Text_Centre(HUB_X, H - 7, Terminal4x6, KIT_ORANGE, d.why, C_BG);
    else if (age > (cloud(s.source) ? 900 : 120)){ char ago[24], line[40]; mtb_Kit_Ago(ago, sizeof(ago), age); mtb_Kit_Upper(ago); snprintf(line, sizeof(line), "LAST HEARD %s", ago); mtb_Kit_Text_Centre(HUB_X, H - 7, Terminal4x6, KIT_ORANGE, line, C_BG); }
}


// The app -------------------------------------------------------------------------------------------------------------------------------
static void solarInverter_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(buttonDoNothing, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Source, cmd_Site, cmd_Key, cmd_Address, cmd_Header, cmd_Paths, cmd_Unit, cmd_Grid_Sign, cmd_Capacity,
                                       cmd_Token, cmd_Ident, cmd_User);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(12, cmd_Password);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(13, cmd_App_Id);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(14, cmd_App_Secret);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(15, cmd_Host);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(16, cmd_Model);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(17, cmd_Unit_Id);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(18, cmd_Batt_Sign);
    THIS_APP->mtb_App_Init();
    read_Save(save);
    phoneChanged = false;
    saveWanted = true;                  // 1.0.0's settings, moved over, are kept in the new place
    memset(&sh, 0, sizeof(sh));
    sh.running = true;
    if (xTaskCreatePinnedToCore(worker, "solNet", 16384, nullptr, MTB_PRIO_APP, nullptr, tskNO_AFFINITY) != pdPASS) sh.running = false;
    appOpen = true;
    Sol_Shared_t* d = (Sol_Shared_t*)heap_caps_calloc(1, sizeof(Sol_Shared_t), MALLOC_CAP_SPIRAM);
    if (!d){ sh.stop = true; appOpen = false; mtb_Delete_This_App(THIS_APP); return; }
    uint32_t version = 0xFFFFFFFF, pushedMs = 0;
    bool push = true;
    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        if (phoneChanged){ phoneChanged = false; push = true; }
        portENTER_CRITICAL(&lock);
        if (sh.version != version){ memcpy(d, &sh, sizeof(sh)); version = sh.version; push = true; }
        portEXIT_CRITICAL(&lock);
        Sol_Save_t s;
        portENTER_CRITICAL(&lock); s = save; portEXIT_CRITICAL(&lock);
        draw(s, *d, ms);                // every frame: the dots move
        if (saveWanted){ saveWanted = false; Sol_Save_t w; portENTER_CRITICAL(&lock); w = save; portEXIT_CRITICAL(&lock); mtb_Write_Nvs_Struct(NVS_KEY, &w, sizeof(w)); }
        if ((push && ms - pushedMs >= 3000) || ms - pushedMs >= 30000){ push = false; pushedMs = ms; THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(40);
    }
    appOpen = false;
    sh.stop = true;
    for (int i = 0; i < 400 && sh.running; i++) vTaskDelay(pdMS_TO_TICKS(50));
    heap_caps_free(d);
    mtb_Write_Nvs_Struct(NVS_KEY, &save, sizeof(save));
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows --------------------------------------------------------------------------------------------------------------
static void sol_Values(JsonObject values){
    Sol_Save_t s;
    Sol_Shared_t* d = (Sol_Shared_t*)heap_caps_calloc(1, sizeof(Sol_Shared_t), MALLOC_CAP_SPIRAM);
    if (!d) return;
    if (appOpen){ portENTER_CRITICAL(&lock); s = save; memcpy(d, &sh, sizeof(sh)); portEXIT_CRITICAL(&lock); } else read_Save(s);
    JsonArray rows = values["now"].to<JsonArray>();
    char t[64];
    auto row = [&](const char* label, const char* value, const char* state){ JsonObject o = rows.add<JsonObject>(); o["label"] = label; o["value"] = value; o["state"] = state; };
    char src[24];
    snprintf(src, sizeof(src), "%s", SOURCE_NAME[s.source]);
    for (char* p = src + 1; *p; p++) if (p[-1] != ' ') *p = (char)tolower((unsigned char)*p);
    row("From", src, "info");
    if (!appOpen) row("Power", "While Solar Inverter is open", "off");
    else if (!d->known) row("Power", d->why[0] ? d->why : "Asking the system", d->why[0] && !d->waiting ? "warn" : "info");
    else {
        const Sol_Flow_t& f = d->f;
        power_Text(t, sizeof(t), f.pv); row("Solar", t, !isnan(f.pv) && f.pv >= 10 ? "ok" : "off");
        power_Text(t, sizeof(t), f.load); row("The house", t, "info");
        if (!isnan(f.grid)){ char p[24]; power_Text(p, sizeof(p), f.grid); snprintf(t, sizeof(t), "%s %s", f.grid > 10 ? "Buying" : f.grid < -10 ? "Selling" : "Idle,", p); row("Grid", t, f.grid > 10 ? "warn" : "ok"); }
        if (!isnan(f.soc)){ char p[24]; power_Text(p, sizeof(p), f.battery); snprintf(t, sizeof(t), "%d%%, %s %s", (int)lroundf(f.soc), !isnan(f.battery) && f.battery < -10 ? "charging" : !isnan(f.battery) && f.battery > 10 ? "using" : "idle", !isnan(f.battery) && fabsf(f.battery) > 10 ? p : ""); row("Battery", t, f.soc < 20 ? "warn" : "ok"); }
        if (!isnan(f.todayKwh)){ snprintf(t, sizeof(t), "%.1f kWh", f.todayKwh); row("Today", t, "info"); }
        if (d->why[0] && !d->waiting) row("Last check", d->why, "warn");
    }
    values["source"] = s.source;
    values["siteId"] = s.siteId;
    values["apiKey_set"] = s.key[0] ? 1 : 0;
    values["address"] = s.address;
    values["header_set"] = s.header[0] ? 1 : 0;
    values["paths"] = s.paths;
    values["unit"] = s.unitKw;
    values["gridSign"] = s.gridSells;
    values["battSign"] = s.battCharges;
    values["capacity"] = s.capacity;
    values["token_set"] = s.token[0] ? 1 : 0;
    values["ident"] = s.ident;
    values["user"] = s.user;
    values["password_set"] = s.password[0] ? 1 : 0;
    values["appId"] = s.appId;
    values["appSecret_set"] = s.appSecret[0] ? 1 : 0;
    values["host"] = s.host;
    values["model"] = s.model;
    values["unitId"] = s.unitId;
    heap_caps_free(d);
}
