/**
 * Solar Inverter's sources asked over HTTP (sol_Common.h):
 *   - SolarEdge monitoring API: currentPowerFlow, and overview (today) every half hour; 300 requests a day.
 *   - Fronius Solar API v1 (on the owner's network): GetPowerFlowRealtimeData.
 *   - Any JSON address: values by JSON Pointer.
 *   - Home Assistant REST API: GET /api/states/<entity> for each value, with a long-lived access token; kW entities
 *     are read as kW (their unit_of_measurement).
 *   - Victron VRM API v2: header "x-authorization: Token ..."; the installation from /users/me and its installations;
 *     the values from /installations/{idSite}/diagnostics, by the GX device's D-Bus paths (com.victronenergy.system).
 *   - Growatt OpenAPI v1: header "token"; plant/list, device/list, then device/mix/mix_last_data (SPH hybrids) or
 *     device/tlx/tlx_last_data (MIN), else the plant's own figures (plant/data). About one request a minute.
 *   - Solarman OpenAPI: /account/v1.0/token (app ID and secret, email, the password's SHA-256), then
 *     /station/v1.0/list and /station/v1.0/realTime.
 * Each runs on the app's worker task, which may wait.
 */
#include "sol_Common.h"
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "mtb_kit_http.h"
#include "esp_heap_caps.h"
#include <ArduinoJson.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

#define UA "Pixlpal-SolarInverter/1.1"

/** A request: GET, or POST with @p body. headers: name, value pairs, ending in nullptr. Parses JSON into @p doc. */
static int request(const char* url, const char* const* headers, const char* body, const char* type, JsonDocument& doc,
                   JsonDocument* filter, size_t max = 48000){
    const char* h[12];
    int n = 0;
    h[n++] = "Accept"; h[n++] = "application/json";
    if (body && type){ h[n++] = "Content-Type"; h[n++] = type; }
    for (int i = 0; headers && headers[i] && n < 10; i += 2){ h[n++] = headers[i]; h[n++] = headers[i + 1]; }
    h[n] = nullptr;
    Mtb_Kit_Http_t r = {};
    char* text = body ? mtb_Kit_Http_Send("POST", url, h, body, strlen(body), nullptr, 0, max, r, UA)
                      : mtb_Kit_Http_Get(url, h, nullptr, 0, max, r, UA);
    int code = r.code;
    if (code == 200 && text){
        const DeserializationError e = filter ? deserializeJson(doc, text, r.length, DeserializationOption::Filter(*filter)) : deserializeJson(doc, text, r.length);
        if (e || r.truncated) code = SOL_PARSE_ERROR;
    }
    heap_caps_free(text);
    return code;
}

static float num(JsonVariantConst v){
    if (v.is<float>() || v.is<int>() || v.is<long>()) return v.as<float>();
    if (v.is<const char*>()){ char* e; const float f = strtof(v.as<const char*>(), &e); if (e != v.as<const char*>()) return f; }
    return NAN;
}

/** The i-th of the comma-separated items of @p list into @p out ("" if none). */
static void item(const char* list, int i, char* out, size_t n){
    out[0] = '\0';
    const char* p = list;
    for (int k = 0; k < i && p; k++){ p = strchr(p, ','); if (p) p++; }
    if (!p) return;
    while (*p == ' ') p++;
    size_t k = 0;
    while (*p && *p != ',' && k + 1 < n) out[k++] = *p++;
    while (k && out[k - 1] == ' ') k--;
    out[k] = '\0';
}

// Things a source found by itself, kept while the app is open.
static char vrmSite[16], growattSn[32], solarmanStation[24], solarmanToken[1100];
static int growattType;
static uint32_t solarmanTokenAt;
void sol_Http_Reset(void){ vrmSite[0] = growattSn[0] = solarmanStation[0] = solarmanToken[0] = '\0'; growattType = 0; solarmanTokenAt = 0; }

// SolarEdge ---------------------------------------------------------------------------------------------------------------
int sol_Fetch_SolarEdge(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.siteId[0] || !s.key[0]){ snprintf(why, 48, "ADD THE SITE ID AND KEY IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    static uint32_t todayAt = 0;
    static float today = NAN;
    char url[200];
    snprintf(url, sizeof(url), "https://monitoringapi.solaredge.com/site/%s/currentPowerFlow?api_key=%s", s.siteId, s.key);
    JsonDocument doc;
    const int code = request(url, nullptr, nullptr, nullptr, doc, nullptr);
    if (code != 200) return code;
    JsonVariantConst p = doc["siteCurrentPowerFlow"];
    const float k = !strcmp(p["unit"] | "kW", "W") ? 1.0f : 1000.0f;
    f.pv = num(p["PV"]["currentPower"]) * k;
    f.load = num(p["LOAD"]["currentPower"]) * k;
    const float grid = num(p["GRID"]["currentPower"]) * k, battery = num(p["STORAGE"]["currentPower"]) * k;
    f.soc = num(p["STORAGE"]["chargeLevel"]);
    // The directions are in the connections: {"from": "GRID", "to": "Load"}.
    bool gridIn = true, battOut = false;
    for (JsonVariantConst c : p["connections"].as<JsonArrayConst>()){
        const char* from = c["from"] | ""; const char* to = c["to"] | "";
        if (!strcasecmp(to, "grid")) gridIn = false;
        if (!strcasecmp(from, "grid")) gridIn = true;
        if (!strcasecmp(from, "storage")) battOut = true;
        if (!strcasecmp(to, "storage")) battOut = false;
    }
    f.grid = isnan(grid) ? NAN : gridIn ? grid : -grid;
    f.battery = isnan(battery) ? NAN : battOut ? battery : -battery;
    if (!p["STORAGE"].is<JsonObjectConst>()){ f.battery = NAN; f.soc = NAN; }
    // Today's energy every half hour (the 300 a day: a flow every 6 minutes, and this).
    if (!todayAt || millis() - todayAt >= 1800000u){
        todayAt = millis() ? millis() : 1;
        snprintf(url, sizeof(url), "https://monitoringapi.solaredge.com/site/%s/overview?api_key=%s", s.siteId, s.key);
        JsonDocument o, filter;
        filter["overview"]["lastDayData"]["energy"] = true;
        if (request(url, nullptr, nullptr, nullptr, o, &filter) == 200){ const float e = num(o["overview"]["lastDayData"]["energy"]); if (!isnan(e)) today = e / 1000.0f; }
    }
    f.todayKwh = today;
    return 200;
}

// Fronius ------------------------------------------------------------------------------------------------------------------
int sol_Fetch_Fronius(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.address[0]){ snprintf(why, 48, "ADD THE INVERTER'S ADDRESS IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    char url[200];
    snprintf(url, sizeof(url), "%s/solar_api/v1/GetPowerFlowRealtimeData.fcgi", s.address);
    JsonDocument doc, filter;
    filter["Body"]["Data"]["Site"] = true;
    filter["Body"]["Data"]["Inverters"] = true;
    const int code = request(url, nullptr, nullptr, nullptr, doc, &filter);
    if (code != 200) return code;
    JsonVariantConst site = doc["Body"]["Data"]["Site"];
    if (!site.is<JsonObjectConst>()) return SOL_PARSE_ERROR;
    f.pv = site["P_PV"].isNull() ? 0.0f : num(site["P_PV"]);          // null at night
    const float load = num(site["P_Load"]);
    f.load = isnan(load) ? NAN : fabsf(load);                          // negative: used
    f.grid = num(site["P_Grid"]);                                      // positive: bought
    f.battery = site["P_Akku"].isNull() ? NAN : num(site["P_Akku"]);   // positive: discharging
    const float e = num(site["E_Day"]);
    if (!isnan(e)) f.todayKwh = e / 1000.0f;
    for (JsonPairConst inv : doc["Body"]["Data"]["Inverters"].as<JsonObjectConst>()){
        const float soc = num(inv.value()["SOC"]);
        if (!isnan(soc)){ f.soc = soc; break; }
    }
    return 200;
}

// Any JSON address --------------------------------------------------------------------------------------------------------
/** The value at a JSON Pointer ("/data/0/pv"; "~1" is "/", "~0" is "~"), or NAN. */
static float at_Pointer(JsonVariantConst root, const char* p, size_t n){
    while (n && *p == ' '){ p++; n--; }
    while (n && p[n - 1] == ' ') n--;
    if (!n || *p != '/') return NAN;
    JsonVariantConst v = root;
    size_t i = 1;
    while (i <= n){
        char key[48];
        size_t k = 0;
        while (i < n && p[i] != '/'){
            char c = p[i];
            if (c == '~' && i + 1 < n){ c = p[i + 1] == '1' ? '/' : '~'; i++; }
            if (k + 1 < sizeof(key)) key[k++] = c;
            i++;
        }
        key[k] = '\0';
        if (v.is<JsonArrayConst>()){
            char* end;
            const long idx = strtol(key, &end, 10);
            if (*end || idx < 0) return NAN;
            v = v[(size_t)idx];
        } else v = v[(const char*)key];
        if (v.isNull()) return NAN;
        i++;
    }
    return num(v);
}
float sol_At_Pointer_Text(const char* json, const char* pointer){
    JsonDocument d;
    if (deserializeJson(d, json)) return NAN;
    return at_Pointer(d.as<JsonVariantConst>(), pointer, strlen(pointer));
}

/** Fills the flow from five values (pv, load, soc, grid, battery) in the owner's units and signs. */
static int from_Five(const Sol_Save_t& s, const float* v, Sol_Flow_t& f){
    const float k = s.unitKw ? 1000.0f : 1.0f;
    f.pv = v[0] * k; f.load = isnan(v[1]) ? NAN : fabsf(v[1] * k); f.soc = v[2];
    f.grid = v[3] * k * (s.gridSells ? -1 : 1);
    f.battery = v[4] * k * (s.battCharges ? -1 : 1);
    if (isnan(f.pv) && isnan(f.load) && isnan(f.grid) && isnan(f.soc) && isnan(f.battery)) return SOL_NOTHING_FOUND;
    return 200;
}

int sol_Fetch_Json(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.address[0]){ snprintf(why, 48, "ADD THE ADDRESS IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    if (!s.paths[0]){ snprintf(why, 48, "ADD WHERE THE VALUES ARE IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    char name[64] = "", value[128] = "";
    const char* headers[3] = {nullptr, nullptr, nullptr};
    if (s.header[0]){
        const char* colon = strchr(s.header, ':');
        if (colon && colon - s.header < (int)sizeof(name)){
            snprintf(name, sizeof(name), "%.*s", (int)(colon - s.header), s.header);
            const char* v = colon + 1;
            while (*v == ' ') v++;
            snprintf(value, sizeof(value), "%s", v);
            headers[0] = name; headers[1] = value;
        }
    }
    JsonDocument doc(mtb_Kit_Json_Allocator());
    const int code = request(s.address, headers, nullptr, nullptr, doc, nullptr);
    if (code != 200) return code;
    float v[5] = {NAN, NAN, NAN, NAN, NAN};
    const char* p = s.paths;
    for (int k = 0; k < 5 && *p; k++){
        const char* comma = strchr(p, ',');
        const size_t n = comma ? (size_t)(comma - p) : strlen(p);
        v[k] = at_Pointer(doc.as<JsonVariantConst>(), p, n);
        if (!comma) break;
        p = comma + 1;
    }
    const int r = from_Five(s, v, f);
    if (r == SOL_NOTHING_FOUND) snprintf(why, 48, "NONE OF THE PATHS FOUND A NUMBER");
    return r;
}

// Home Assistant ------------------------------------------------------------------------------------------------------------
int sol_Fetch_HomeAssistant(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.address[0] || !s.token[0]){ snprintf(why, 48, "ADD HOME ASSISTANT'S ADDRESS AND TOKEN"); return SOL_NEEDS_SETUP; }
    if (!s.paths[0]){ snprintf(why, 48, "ADD THE ENTITIES IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    char base[136];
    snprintf(base, sizeof(base), "%s", s.address);
    size_t bl = strlen(base);
    while (bl && base[bl - 1] == '/') base[--bl] = '\0';
    char auth[272];
    snprintf(auth, sizeof(auth), "Bearer %s", s.token);
    const char* headers[] = {"Authorization", auth, nullptr};
    float v[5] = {NAN, NAN, NAN, NAN, NAN};
    int last = 200, got = 0;
    for (int k = 0; k < 5; k++){
        char entity[72];
        item(s.paths, k, entity, sizeof(entity));
        if (!entity[0]) continue;
        for (const char* c = entity; *c; c++) if (!(isalnum((unsigned char)*c) || *c == '_' || *c == '.')){ snprintf(why, 48, "AN ENTITY ID LOOKS WRONG: %.20s", entity); return SOL_NEEDS_SETUP; }
        char url[240];
        snprintf(url, sizeof(url), "%s/api/states/%s", base, entity);
        JsonDocument doc, filter;
        filter["state"] = true; filter["attributes"]["unit_of_measurement"] = true;
        const int code = request(url, headers, nullptr, nullptr, doc, &filter, 8000);
        if (code != 200){
            last = code;
            if (code == 401){ snprintf(why, 48, "HOME ASSISTANT REFUSED THE TOKEN"); return SOL_REFUSED; }
            if (code == 404){ snprintf(why, 48, "NO ENTITY %.30s", entity); mtb_Kit_Upper(why); }
            continue;
        }
        float x = num(doc["state"]);
        const char* unit = doc["attributes"]["unit_of_measurement"] | "";
        // An entity in kW (or MW) is read as such; the owner's unit choice is for entities without one.
        if (!isnan(x) && k != 2){
            if (!strcmp(unit, "kW")) x *= 1000.0f / (s.unitKw ? 1000.0f : 1.0f);
            else if (!strcmp(unit, "W") && s.unitKw) x /= 1000.0f;
            else if (!strcmp(unit, "MW")) x *= 1000000.0f / (s.unitKw ? 1000.0f : 1.0f);
        }
        v[k] = x;
        if (!isnan(x)) got++;
    }
    if (!got) return last != 200 ? last : (snprintf(why, 48, "NO ENTITY HAD A NUMBER"), SOL_NOTHING_FOUND);
    return from_Five(s, v, f);
}

// Victron VRM -------------------------------------------------------------------------------------------------------------
static bool path_Is(const char* path, const char* prefix, const char* suffix){
    const size_t p = strlen(prefix), sfx = strlen(suffix), n = strlen(path);
    return n > p + sfx && !strncmp(path, prefix, p) && !strcmp(path + n - sfx, suffix);
}

int sol_Fetch_Vrm(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.token[0]){ snprintf(why, 48, "ADD A VRM ACCESS TOKEN IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    char auth[272], url[200];
    snprintf(auth, sizeof(auth), "Token %s", s.token);
    const char* headers[] = {"x-authorization", auth, nullptr};
    // The installation: the owner's, or the account's first.
    if (s.ident[0]) snprintf(vrmSite, sizeof(vrmSite), "%s", s.ident);
    if (!vrmSite[0]){
        JsonDocument me, filter;
        filter["user"]["id"] = true;
        int code = request("https://vrmapi.victronenergy.com/v2/users/me", headers, nullptr, nullptr, me, &filter, 8000);
        if (code == 401 || code == 403){ snprintf(why, 48, "VRM REFUSED THE TOKEN"); return SOL_REFUSED; }
        if (code != 200) return code;
        const long user = me["user"]["id"] | 0L;
        snprintf(url, sizeof(url), "https://vrmapi.victronenergy.com/v2/users/%ld/installations", user);
        JsonDocument list, f2;
        f2["records"][0]["idSite"] = true;
        code = request(url, headers, nullptr, nullptr, list, &f2, 60000);
        if (code != 200) return code;
        const long site = list["records"][0]["idSite"] | 0L;
        if (!site){ snprintf(why, 48, "NO INSTALLATION ON THAT VRM ACCOUNT"); return SOL_NO_DEVICE; }
        snprintf(vrmSite, sizeof(vrmSite), "%ld", site);
    }
    // The diagnostics, a page of 80 records at a time (a page fits an answer), matched by D-Bus path.
    float pvDc = NAN, pvAc = NAN, grid = NAN, load = NAN;
    sol_Flow_None(f);
    bool any = false;
    for (int page = 1; page <= 6; page++){
        snprintf(url, sizeof(url), "https://vrmapi.victronenergy.com/v2/installations/%s/diagnostics?count=80&page=%d", vrmSite, page);
        JsonDocument doc(mtb_Kit_Json_Allocator()), filter;
        JsonObject r = filter["records"].add<JsonObject>();
        r["dbusServiceType"] = true; r["dbusPath"] = true; r["rawValue"] = true; r["code"] = true;
        filter["num_records"] = true;
        const int code = request(url, headers, nullptr, nullptr, doc, &filter, 64000);
        if (code == 401 || code == 403){ snprintf(why, 48, "VRM REFUSED THE TOKEN FOR THAT SITE"); return SOL_REFUSED; }
        if (code != 200){ if (any) break; return code; }
        int count = 0;
        for (JsonVariantConst rec : doc["records"].as<JsonArrayConst>()){
            count++;
            const char* type = rec["dbusServiceType"] | "";
            const char* path = rec["dbusPath"] | "";
            const char* c = rec["code"] | "";
            const float v = num(rec["rawValue"]);
            if (isnan(v)) continue;
            if (!strcmp(type, "system")){
                if (!strcmp(path, "/Dc/Pv/Power")) pvDc = v;
                else if (path_Is(path, "/Ac/PvOnGrid/", "/Power") || path_Is(path, "/Ac/PvOnOutput/", "/Power") || path_Is(path, "/Ac/PvOnGenset/", "/Power")) pvAc = (isnan(pvAc) ? 0 : pvAc) + v;
                else if (path_Is(path, "/Ac/Grid/", "/Power") && strncmp(path, "/Ac/Grid/Total", 14)) grid = (isnan(grid) ? 0 : grid) + v;
                else if (path_Is(path, "/Ac/Consumption/", "/Power") && strncmp(path, "/Ac/Consumption/Total", 21)) load = (isnan(load) ? 0 : load) + v;
                else if (!strcmp(path, "/Dc/Battery/Soc")) f.soc = v;
                else if (!strcmp(path, "/Dc/Battery/Power")) f.battery = -v;          // VRM: + charging
                any = true;
            } else if (!strcmp(c, "bs") && isnan(f.soc)) f.soc = v;
        }
        const int total = doc["num_records"] | 0;
        if (count < 80 || page * 80 >= total) break;
        sol_Wait(400);
    }
    f.pv = isnan(pvDc) && isnan(pvAc) ? NAN : (isnan(pvDc) ? 0 : pvDc) + (isnan(pvAc) ? 0 : pvAc);
    f.grid = grid; f.load = load;
    if (isnan(f.pv) && isnan(f.soc) && isnan(f.grid) && isnan(f.load)){ snprintf(why, 48, "VRM HAD NO SYSTEM VALUES FOR IT"); return SOL_NOTHING_FOUND; }
    return 200;
}

// Growatt -----------------------------------------------------------------------------------------------------------------
int sol_Fetch_Growatt(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.token[0]){ snprintf(why, 48, "ADD A GROWATT API TOKEN IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    static const char* const BASE[3] = {"https://openapi.growatt.com/v1/", "https://openapi-us.growatt.com/v1/", "https://openapi-cn.growatt.com/v1/"};
    const char* base = BASE[s.model < 3 ? s.model : 0];
    const char* headers[] = {"token", s.token, nullptr};
    char url[200];
    static long plant = 0;
    // The plant and device: the owner's serial, or the account's first storage inverter.
    if (!growattSn[0]){
        JsonDocument doc;
        snprintf(url, sizeof(url), "%splant/list", base);
        int code = request(url, headers, nullptr, nullptr, doc, nullptr, 32000);
        if (code != 200) return code;
        if ((doc["error_code"] | 0) != 0){ snprintf(why, 48, "GROWATT: %.38s", doc["error_msg"] | "REFUSED"); mtb_Kit_Upper(why); return SOL_REFUSED; }
        plant = doc["data"]["plants"][0]["plant_id"] | 0L;
        if (!plant){ snprintf(why, 48, "NO PLANT ON THAT GROWATT ACCOUNT"); return SOL_NO_DEVICE; }
        sol_Wait(1500);
        snprintf(url, sizeof(url), "%sdevice/list?plant_id=%ld&page=1&perpage=20", base, plant);
        JsonDocument list;
        code = request(url, headers, nullptr, nullptr, list, nullptr, 32000);
        if (code != 200) return code;
        growattType = 0;
        for (JsonVariantConst d : list["data"]["devices"].as<JsonArrayConst>()){
            const int type = d["type"] | 0;
            const char* sn = d["device_sn"] | "";
            if (!sn[0]) continue;
            if (s.ident[0] && strcasecmp(sn, s.ident)) continue;
            if (!growattSn[0] || type == 5 || type == 7){ snprintf(growattSn, sizeof(growattSn), "%s", sn); growattType = type; }
            if (type == 5 || type == 7) break;
        }
        sol_Wait(1500);
    }
    sol_Flow_None(f);
    if (growattSn[0] && (growattType == 5 || growattType == 7)){
        char body[64];
        const bool mix = growattType == 5;
        snprintf(url, sizeof(url), "%sdevice/%s", base, mix ? "mix/mix_last_data" : "tlx/tlx_last_data");
        snprintf(body, sizeof(body), "%s=%s", mix ? "mix_sn" : "tlx_sn", growattSn);
        JsonDocument doc(mtb_Kit_Json_Allocator());
        const int code = request(url, headers, body, "application/x-www-form-urlencoded", doc, nullptr, 60000);
        if (code != 200) return code;
        const int err = doc["error_code"] | 0;
        if (err == 10012){ snprintf(why, 48, "GROWATT SAYS WAIT A MINUTE"); return 429; }
        if (err){ snprintf(why, 48, "GROWATT: %.38s", doc["error_msg"] | "REFUSED"); mtb_Kit_Upper(why); return SOL_REFUSED; }
        JsonVariantConst d = doc["data"];
        // SPH ("mix") fields, as Growatt returns them; MIN ("tlx") hybrids use most of the same names.
        f.pv = num(d["ppv"]);
        const float charge = num(d["pcharge1"]), discharge = num(d["pdischarge1"]);
        if (!isnan(charge) || !isnan(discharge)) f.battery = (isnan(discharge) ? 0 : discharge) - (isnan(charge) ? 0 : charge);
        f.soc = d["soc"].isNull() ? num(d["bmsSOC"]) : num(d["soc"]);
        const float buy = d["pacToUserR"].isNull() ? num(d["pacToUserTotal"]) : num(d["pacToUserR"]);
        const float sell = d["pacToGridR"].isNull() ? num(d["pacToGridTotal"]) : num(d["pacToGridR"]);
        if (!isnan(buy) || !isnan(sell)) f.grid = (isnan(buy) ? 0 : buy) - (isnan(sell) ? 0 : sell);
        f.load = d["plocalLoadR"].isNull() ? num(d["pLocalLoadTotal"]) : num(d["plocalLoadR"]);
        const float today = d["epvtoday"].isNull() ? num(d["epvToday"]) : num(d["epvtoday"]);
        if (!isnan(today)) f.todayKwh = today;
        if (isnan(f.pv) && isnan(f.soc)) f.pv = num(d["pac"]);
        if (!isnan(f.pv) || !isnan(f.soc)) return 200;
    }
    // Any other inverter: the plant's own figures.
    if (!plant){ snprintf(why, 48, "NO GROWATT DEVICE FOUND"); return SOL_NO_DEVICE; }
    snprintf(url, sizeof(url), "%splant/data?plant_id=%ld", base, plant);
    JsonDocument doc;
    const int code = request(url, headers, nullptr, nullptr, doc, nullptr, 16000);
    if (code != 200) return code;
    if ((doc["error_code"] | 0) == 10012){ snprintf(why, 48, "GROWATT SAYS WAIT A MINUTE"); return 429; }
    f.pv = num(doc["data"]["current_power"]);
    f.todayKwh = num(doc["data"]["today_energy"]);
    if (isnan(f.pv)){ snprintf(why, 48, "GROWATT GAVE NO POWER FOR THE PLANT"); return SOL_NOTHING_FOUND; }
    return 200;
}

// Solarman -----------------------------------------------------------------------------------------------------------------
int sol_Fetch_Solarman(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.appId[0] || !s.appSecret[0] || !s.user[0] || !s.password[0]){ snprintf(why, 48, "ADD THE APP ID, SECRET, EMAIL, PASSWORD"); return SOL_NEEDS_SETUP; }
    static const char* const API = "https://globalapi.solarmanpv.com";
    char url[200];
    // A token lasts 60 days; one a day is plenty.
    if (!solarmanToken[0] || millis() - solarmanTokenAt > 86400000u){
        snprintf(url, sizeof(url), "%s/account/v1.0/token?appId=%s&language=en", API, s.appId);
        JsonDocument body;
        body["appSecret"] = s.appSecret; body["email"] = s.user; body["password"] = s.password;
        char text[400];
        serializeJson(body, text, sizeof(text));
        JsonDocument doc, filter;
        filter["access_token"] = true; filter["msg"] = true; filter["success"] = true;
        const int code = request(url, nullptr, text, "application/json", doc, &filter, 8000);
        if (code != 200) return code;
        const char* t = doc["access_token"] | "";
        if (!t[0] || strlen(t) >= sizeof(solarmanToken)){ snprintf(why, 48, "SOLARMAN: %.37s", doc["msg"] | "REFUSED THE LOGIN"); mtb_Kit_Upper(why); return SOL_REFUSED; }
        snprintf(solarmanToken, sizeof(solarmanToken), "%s", t);
        solarmanTokenAt = millis() ? millis() : 1;
    }
    static char auth[1120];
    snprintf(auth, sizeof(auth), "bearer %s", solarmanToken);
    const char* headers[] = {"Authorization", auth, nullptr};
    if (s.ident[0]) snprintf(solarmanStation, sizeof(solarmanStation), "%s", s.ident);
    if (!solarmanStation[0]){
        snprintf(url, sizeof(url), "%s/station/v1.0/list?language=en", API);
        JsonDocument doc, filter;
        filter["stationList"][0]["id"] = true;
        const int code = request(url, headers, "{\"page\":1,\"size\":10}", "application/json", doc, &filter, 32000);
        if (code == 401){ solarmanToken[0] = '\0'; return code; }
        if (code != 200) return code;
        const long id = doc["stationList"][0]["id"] | 0L;
        if (!id){ snprintf(why, 48, "NO STATION ON THAT SOLARMAN ACCOUNT"); return SOL_NO_DEVICE; }
        snprintf(solarmanStation, sizeof(solarmanStation), "%ld", id);
    }
    snprintf(url, sizeof(url), "%s/station/v1.0/realTime?language=en", API);
    char body[64];
    snprintf(body, sizeof(body), "{\"stationId\":%s}", solarmanStation);
    JsonDocument doc;
    const int code = request(url, headers, body, "application/json", doc, nullptr, 16000);
    if (code == 401){ solarmanToken[0] = '\0'; return code; }
    if (code != 200) return code;
    if (doc["success"].is<bool>() && !doc["success"].as<bool>()){ snprintf(why, 48, "SOLARMAN: %.37s", doc["msg"] | "NO DATA"); mtb_Kit_Upper(why); return SOL_REFUSED; }
    sol_Flow_None(f);
    f.pv = num(doc["generationPower"]);
    f.load = doc["usePower"].isNull() ? num(doc["consumptionPower"]) : num(doc["usePower"]);
    const float buy = num(doc["purchasePower"]), sell = num(doc["gridPower"]);
    if (!isnan(buy) || !isnan(sell)) f.grid = (isnan(buy) ? 0 : buy) - (isnan(sell) ? 0 : sell);
    f.battery = num(doc["batteryPower"]);                                   // + discharging
    f.soc = doc["batterySoc"].isNull() ? num(doc["batterySOC"]) : num(doc["batterySoc"]);
    if (isnan(f.pv) && isnan(f.load) && isnan(f.soc)){ snprintf(why, 48, "SOLARMAN GAVE NO VALUES YET"); return SOL_NOTHING_FOUND; }
    return 200;
}
