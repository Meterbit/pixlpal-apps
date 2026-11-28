/**
 * Solar Inverter's sources on the owner's network over TCP (App API 0.8, sol_Common.h). The connection stays open
 * between checks (Solarman sticks dislike a new one each time), and opens again after a failure.
 *   - A Solarman logger stick (port 8899) in front of a Deye hybrid (Sunsynk and other Deye-made ones too): holding
 *     registers as Home Assistant's Solarman integration reads them. Single phase: 184 SOC, 186-187 PV1-2, 190
 *     battery (signed, + discharging), 169 grid (signed), 178 load, 108 today (0.1 kWh). Three phase (SG04LP3):
 *     588 SOC, 590 battery, 625 grid, 653 load, 672-673 PV1-2, 529 today.
 *   - SunSpec Modbus TCP (port 502): the "SunS" map at 40000 (or 0, 50000), walked model by model: inverter 101-103
 *     (W at 12, W_SF 13) for the panels' AC power, meter 201-204 (W at 16, W_SF 20) for the grid.
 *   - A Victron GX device's MQTT broker (Settings, Services, MQTT on LAN): N/<portal>/system/0/... with a keepalive
 *     every 30 s (R/<portal>/keepalive); the portal ID from N/+/system/0/Serial unless given.
 *   - Any MQTT broker: five topics (pv, load, soc, grid, battery), Solar Assistant's by default.
 */
#include "sol_Common.h"
#include "mtb_engine.h"
#include "mtb_kit_ui.h"
#include "pxl_mqtt.h"
#include "pxl_modbus.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static int tcp = 0;                     // the open connection (Modbus sources)
static char tcpFor[72];                 // to which host:port
static pxl_mqtt_t mq;
static char mqFor[200];                 // the broker and account the client is for
static bool mqSubscribed;
static char portal[24];                 // a Victron GX device's portal ID
static float mv[16];                    // MQTT values, by slot (below)
static uint32_t mvAt, keepaliveAt;

void sol_Tcp_Reset(void){
    if (tcp > 0) pxl_tcp_close(tcp);
    tcp = 0; tcpFor[0] = '\0';
    pxl_mqtt_stop(&mq);
    mqFor[0] = '\0'; mqSubscribed = false; portal[0] = '\0'; mvAt = 0; keepaliveAt = 0;
    for (float& v : mv) v = NAN;
}

void sol_Mqtt_Stop(void){
    if (mq.state == PXL_MQTT_IDLE && !mqFor[0]) return;
    pxl_mqtt_stop(&mq);
    mqFor[0] = '\0';
}

/** "192.168.1.30" or "192.168.1.30:8899" into a host and port. */
static bool host_Port(const char* in, int fallback, char* host, size_t n, int& port){
    const char* colon = strrchr(in, ':');
    port = fallback;
    if (colon){ port = atoi(colon + 1); snprintf(host, n, "%.*s", (int)(colon - in), in); }
    else snprintf(host, n, "%s", in);
    return host[0] && port > 0 && port < 65536;
}

static void tcp_Why(int code, char* why){
    if (code == PXL_TCP_NOT_ALLOWED) snprintf(why, 48, "ALLOW THE DEVICE'S ADDRESS IN THE PHONE APP");
    else if (code == PXL_TCP_NO_HOST) snprintf(why, 48, "NO DEVICE OF THAT NAME ON THE NETWORK");
    else if (code == PXL_TCP_REFUSED) snprintf(why, 48, "THE DEVICE REFUSED THE CONNECTION");
    else if (code == PXL_TCP_TIMEOUT) snprintf(why, 48, "NO ANSWER FROM THE DEVICE'S ADDRESS");
    else if (code == PXL_MODBUS_TIMEOUT) snprintf(why, 48, "THE DEVICE DIDN'T ANSWER THE READ");
    else if (code <= PXL_MODBUS_EXCEPTION) snprintf(why, 48, "THE DEVICE SAID NO (MODBUS %d)", PXL_MODBUS_EXCEPTION - code);
    else snprintf(why, 48, "THE CONNECTION FAILED (%d)", code);
}

/** The connection to host:port, opened if it isn't. PXL_TCP_OPEN, or why not. */
static int connection(const char* address, int fallbackPort){
    char host[64];
    int port;
    if (!host_Port(address, fallbackPort, host, sizeof(host), port)) return PXL_TCP_BAD;
    char key[72];
    snprintf(key, sizeof(key), "%s:%d", host, port);
    if (tcp > 0 && strcmp(key, tcpFor)){ pxl_tcp_close(tcp); tcp = 0; }
    if (tcp > 0 && pxl_tcp_state(tcp) == PXL_TCP_OPEN) return PXL_TCP_OPEN;
    if (tcp > 0){ pxl_tcp_close(tcp); tcp = 0; }
    tcp = pxl_tcp_open(host, port);
    if (tcp <= 0){ const int e = tcp; tcp = 0; return e; }
    snprintf(tcpFor, sizeof(tcpFor), "%s", key);
    const int st = pxl_tcp_wait_open(tcp, 9000, sol_Wait);
    if (st != PXL_TCP_OPEN){ pxl_tcp_close(tcp); tcp = 0; }
    return st;
}
static void drop_Connection(void){ if (tcp > 0) pxl_tcp_close(tcp); tcp = 0; }

// A Solarman stick -----------------------------------------------------------------------------------------------------------
int sol_Fetch_Stick(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.host[0] || !s.ident[0]){ snprintf(why, 48, "ADD THE STICK'S ADDRESS AND SERIAL"); return SOL_NEEDS_SETUP; }
    char* end;
    const unsigned long serial = strtoul(s.ident, &end, 10);
    if (*end || !serial){ snprintf(why, 48, "THE LOGGER SERIAL IS A NUMBER"); return SOL_NEEDS_SETUP; }
    const int st = connection(s.host, 8899);
    if (st != PXL_TCP_OPEN){ tcp_Why(st, why); return st; }
    const uint8_t unit = s.unitId ? s.unitId : 1;
    uint16_t r[32], today[1];
    int e;
    sol_Flow_None(f);
    if (s.model == 0){
        e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 169, 22, r, 5000, sol_Wait);      // 169-190
        if (!e) e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 108, 1, today, 5000, sol_Wait);
        if (e){ drop_Connection(); tcp_Why(e, why); return e; }
        f.grid = pxl_modbus_s16(r[169 - 169]);
        f.load = r[178 - 169];
        f.soc = r[184 - 169];
        f.pv = (float)r[186 - 169] + r[187 - 169];
        f.battery = pxl_modbus_s16(r[190 - 169]);
    } else {
        uint16_t a[3], g[1], l[1], p[2];
        e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 588, 3, a, 5000, sol_Wait);         // 588-590
        if (!e) e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 625, 1, g, 5000, sol_Wait);
        if (!e) e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 653, 1, l, 5000, sol_Wait);
        if (!e) e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 672, 2, p, 5000, sol_Wait);
        if (!e) e = pxl_solarman_read(tcp, (uint32_t)serial, unit, PXL_MODBUS_HOLDING, 529, 1, today, 5000, sol_Wait);
        if (e){ drop_Connection(); tcp_Why(e, why); return e; }
        f.soc = a[0];
        f.battery = pxl_modbus_s16(a[2]);
        f.grid = pxl_modbus_s16(g[0]);
        f.load = l[0];
        f.pv = (float)p[0] + p[1];
    }
    if (s.gridSells) f.grid = -f.grid;
    if (s.battCharges) f.battery = -f.battery;
    f.todayKwh = today[0] / 10.0f;
    if (f.soc > 100) f.soc = NAN;                       // not a hybrid's map: leave it out
    return 200;
}

// SunSpec Modbus TCP -----------------------------------------------------------------------------------------------------------
static float scaled(uint16_t value, uint16_t sf){
    if (value == 0x8000 || sf == 0x8000) return NAN;    // not implemented
    float v = (int16_t)value;
    int e = (int16_t)sf;
    while (e > 0){ v *= 10; e--; }
    while (e < 0){ v /= 10; e++; }
    return v;
}

int sol_Fetch_SunSpec(const Sol_Save_t& s, Sol_Flow_t& f, char* why){
    if (!s.host[0]){ snprintf(why, 48, "ADD THE DEVICE'S ADDRESS IN THE PHONE APP"); return SOL_NEEDS_SETUP; }
    const int st = connection(s.host, 502);
    if (st != PXL_TCP_OPEN){ tcp_Why(st, why); return st; }
    const uint8_t unit = s.unitId ? s.unitId : 1;
    // Where the map starts.
    static const uint16_t BASES[3] = {40000, 0, 50000};
    uint16_t r[64];
    int base = -1, e = 0;
    for (uint16_t b : BASES){
        e = pxl_modbus_read(tcp, unit, PXL_MODBUS_HOLDING, b, 2, r, 3000, sol_Wait);
        if (e == PXL_MODBUS_CLOSED || e == PXL_MODBUS_STOPPED) break;
        if (!e && r[0] == 0x5375 && r[1] == 0x6E53){ base = b; break; }
    }
    if (base < 0){
        if (e == PXL_MODBUS_CLOSED || e == PXL_MODBUS_TIMEOUT){ drop_Connection(); tcp_Why(e, why); return e; }
        snprintf(why, 48, "NO SUNSPEC MAP: TRY ANOTHER UNIT ID");
        return SOL_NOTHING_FOUND;
    }
    sol_Flow_None(f);
    float pv = NAN, grid = NAN;
    uint32_t at = (uint32_t)base + 2;
    for (int models = 0; models < 30 && at < 65000; models++){
        uint16_t h[2];
        e = pxl_modbus_read(tcp, unit, PXL_MODBUS_HOLDING, (uint16_t)at, 2, h, 3000, sol_Wait);
        if (e){ if (e == PXL_MODBUS_CLOSED || e == PXL_MODBUS_TIMEOUT){ drop_Connection(); tcp_Why(e, why); return e; } break; }
        const uint16_t id = h[0], len = h[1];
        if (id == 0xFFFF || len == 0) break;
        if (id >= 101 && id <= 103 && len >= 14){
            if (!pxl_modbus_read(tcp, unit, PXL_MODBUS_HOLDING, (uint16_t)(at + 2), 14, r, 3000, sol_Wait)){
                const float w = scaled(r[12], r[13]);
                if (!isnan(w)) pv = (isnan(pv) ? 0 : pv) + w;
            }
        } else if (id >= 201 && id <= 204 && len >= 21 && isnan(grid)){
            if (!pxl_modbus_read(tcp, unit, PXL_MODBUS_HOLDING, (uint16_t)(at + 2), 21, r, 3000, sol_Wait)) grid = scaled(r[16], r[20]);
        }
        at += 2u + len;
    }
    if (isnan(pv) && isnan(grid)){ snprintf(why, 48, "THE SUNSPEC MAP HAS NO INVERTER OR METER"); return SOL_NOTHING_FOUND; }
    f.pv = pv < 0 ? 0 : pv;
    f.grid = isnan(grid) ? NAN : (s.gridSells ? -grid : grid);
    return 200;
}

// MQTT --------------------------------------------------------------------------------------------------------------------------
// Slots of mv[]: the five values for a broker; a GX device's parts, summed below.
enum { M_PV, M_LOAD, M_SOC, M_GRID, M_BATT, GX_PVDC, GX_PVAC1, GX_PVAC2, GX_PVAC3, GX_GRID1, GX_GRID2, GX_GRID3, GX_LOAD1, GX_LOAD2, GX_LOAD3, M_SLOTS };
static const char* const SA_TOPICS[5] = {"solar_assistant/inverter_1/pv_power/state", "solar_assistant/inverter_1/load_power/state",
    "solar_assistant/total/battery_state_of_charge/state", "solar_assistant/inverter_1/grid_power/state", "solar_assistant/total/battery_power/state"};
static char topics[5][80];
static uint8_t mqSource;

static bool topic_Is(const char* t, int n, const char* want){ return (int)strlen(want) == n && !strncmp(t, want, (size_t)n); }

static void on_Message(void*, const char* topic, int tn, const uint8_t* p, int n){
    int ok = 0;
    const float v = pxl_mqtt_number(p, n, &ok);
    if (mqSource == SRC_VICTRON_GX){
        // N/<portal>/system/0/<path>
        if (tn > 2 && !strncmp(topic, "N/", 2)){
            const char* rest = (const char*)memchr(topic + 2, '/', (size_t)(tn - 2));
            if (!rest) return;
            if (!portal[0] && topic_Is(rest, tn - (int)(rest - topic), "/system/0/Serial")){
                const int pn = (int)(rest - topic - 2);
                if (pn > 0 && pn < (int)sizeof(portal)){ memcpy(portal, topic + 2, (size_t)pn); portal[pn] = '\0'; }
                return;
            }
            if (!ok) return;
            const int rn = tn - (int)(rest - topic);
            static const struct { const char* path; int slot; float sign; } P[] = {
                {"/system/0/Dc/Pv/Power", GX_PVDC, 1}, {"/system/0/Ac/PvOnGrid/L1/Power", GX_PVAC1, 1}, {"/system/0/Ac/PvOnGrid/L2/Power", GX_PVAC2, 1},
                {"/system/0/Ac/PvOnGrid/L3/Power", GX_PVAC3, 1}, {"/system/0/Ac/Grid/L1/Power", GX_GRID1, 1}, {"/system/0/Ac/Grid/L2/Power", GX_GRID2, 1},
                {"/system/0/Ac/Grid/L3/Power", GX_GRID3, 1}, {"/system/0/Ac/Consumption/L1/Power", GX_LOAD1, 1},
                {"/system/0/Ac/Consumption/L2/Power", GX_LOAD2, 1}, {"/system/0/Ac/Consumption/L3/Power", GX_LOAD3, 1},
                {"/system/0/Dc/Battery/Soc", M_SOC, 1}, {"/system/0/Dc/Battery/Power", M_BATT, -1}};      // the GX: + charging
            for (const auto& x : P) if (topic_Is(rest, rn, x.path)){ mv[x.slot] = v * x.sign; mvAt = millis() ? millis() : 1; return; }
        }
        return;
    }
    if (!ok) return;
    for (int k = 0; k < 5; k++) if (topics[k][0] && topic_Is(topic, tn, topics[k])){ mv[k] = v; mvAt = millis() ? millis() : 1; }
}

static float sum3(int a){ return isnan(mv[a]) && isnan(mv[a + 1]) && isnan(mv[a + 2]) ? NAN : (isnan(mv[a]) ? 0 : mv[a]) + (isnan(mv[a + 1]) ? 0 : mv[a + 1]) + (isnan(mv[a + 2]) ? 0 : mv[a + 2]); }

int sol_Mqtt_Poll(const Sol_Save_t& s, Sol_Flow_t& f, char* why, uint32_t ms){
    if (!s.host[0]){ snprintf(why, 48, s.source == SRC_VICTRON_GX ? "ADD THE GX DEVICE'S ADDRESS" : "ADD THE BROKER'S ADDRESS"); return SOL_NEEDS_SETUP; }
    char host[64];
    int port;
    if (!host_Port(s.host, 1883, host, sizeof(host), port)){ snprintf(why, 48, "THE ADDRESS LOOKS WRONG"); return SOL_NEEDS_SETUP; }
    char key[200];
    snprintf(key, sizeof(key), "%u|%s:%d|%s|%s|%s|%s", s.source, host, port, s.user, s.password, s.paths, s.ident);
    // A new client for other settings, or after it failed (again after a pause).
    static uint32_t failedAt = 0;
    if (strcmp(key, mqFor) || (mq.state < 0 && ms - failedAt > 15000u) || mq.state == PXL_MQTT_IDLE){
        pxl_mqtt_stop(&mq);
        for (float& v : mv) v = NAN;
        mqSource = s.source;
        mqSubscribed = false; mvAt = 0; keepaliveAt = 0;
        portal[0] = '\0';
        if (s.source == SRC_VICTRON_GX && s.ident[0]) snprintf(portal, sizeof(portal), "%s", s.ident);
        for (int k = 0; k < 5; k++){
            char t[80] = "";
            const char* p = s.paths;
            for (int i = 0; i < k && p; i++){ p = strchr(p, ','); if (p) p++; }
            if (p){ size_t n = 0; while (*p == ' ') p++; while (p[n] && p[n] != ',' && n + 1 < sizeof(t)) n++; snprintf(t, sizeof(t), "%.*s", (int)n, p); }
            while (strlen(t) && t[strlen(t) - 1] == ' ') t[strlen(t) - 1] = '\0';
            snprintf(topics[k], sizeof(topics[k]), "%s", s.paths[0] ? t : SA_TOPICS[k]);
        }
        char client[32];
        snprintf(client, sizeof(client), "pixlpal-solar-%04x", (unsigned)(pxl_random() & 0xFFFF));
        pxl_mqtt_start(&mq, host, port, client, s.user, s.source == SRC_MQTT ? s.password : "", 60, on_Message, nullptr);
        snprintf(mqFor, sizeof(mqFor), "%s", key);
    }
    const int st = pxl_mqtt_poll(&mq, ms);
    if (st < 0){
        if (!failedAt || ms - failedAt > 15000u) failedAt = ms;
        if (st == PXL_MQTT_ERR_TCP) tcp_Why(mq.tcpError, why);
        else if (st == PXL_MQTT_ERR_REFUSED) snprintf(why, 48, mq.refusal == 4 || mq.refusal == 5 ? "THE BROKER REFUSED THE USER OR PASSWORD" : "THE BROKER REFUSED (%d)", mq.refusal);
        else snprintf(why, 48, "THE BROKER STOPPED ANSWERING");
        return st;
    }
    if (st != PXL_MQTT_UP){ snprintf(why, 48, "CONNECTING TO THE BROKER..."); return 0; }
    if (s.source == SRC_VICTRON_GX){
        if (!portal[0]){
            // A GX device publishes its serial (its portal ID) even before a keepalive, about once a minute.
            if (!mqSubscribed) mqSubscribed = pxl_mqtt_subscribe(&mq, "N/+/system/0/Serial");
            snprintf(why, 48, "FINDING THE GX DEVICE (UP TO A MINUTE)...");
            return 0;
        }
        static char subFor[24] = "";
        if (strcmp(subFor, portal)){
            char t[96];
            snprintf(t, sizeof(t), "N/%s/system/0/Dc/#", portal);
            pxl_mqtt_subscribe(&mq, t);
            snprintf(t, sizeof(t), "N/%s/system/0/Ac/#", portal);
            pxl_mqtt_subscribe(&mq, t);
            snprintf(subFor, sizeof(subFor), "%s", portal);
            keepaliveAt = 0;
        }
        // Without a keepalive every minute or so, a GX device stops publishing. The first asks for everything; the
        // later ones only keep it going.
        if (!keepaliveAt || ms - keepaliveAt > 30000u){
            char t[64];
            snprintf(t, sizeof(t), "R/%s/keepalive", portal);
            static const char QUIET[] = "{\"keepalive-options\": [\"suppress-republish\"]}";
            if (keepaliveAt) pxl_mqtt_publish(&mq, t, QUIET, (int)sizeof(QUIET) - 1, 0); else pxl_mqtt_publish(&mq, t, "", 0, 0);
            keepaliveAt = ms;
        }
    } else if (!mqSubscribed){
        bool all = true;
        for (int k = 0; k < 5; k++) if (topics[k][0] && !pxl_mqtt_subscribe(&mq, topics[k])) all = false;
        mqSubscribed = all;
    }
    if (!mvAt){ snprintf(why, 48, "WAITING FOR THE FIRST VALUES..."); return 0; }
    sol_Flow_None(f);
    if (s.source == SRC_VICTRON_GX){
        const float ac = sum3(GX_PVAC1);
        f.pv = isnan(mv[GX_PVDC]) && isnan(ac) ? NAN : (isnan(mv[GX_PVDC]) ? 0 : mv[GX_PVDC]) + (isnan(ac) ? 0 : ac);
        f.grid = sum3(GX_GRID1);
        f.load = sum3(GX_LOAD1);
        f.soc = mv[M_SOC];
        f.battery = mv[M_BATT];
    } else {
        const float k = s.unitKw ? 1000.0f : 1.0f;
        f.pv = mv[M_PV] * k;
        f.load = isnan(mv[M_LOAD]) ? NAN : fabsf(mv[M_LOAD] * k);
        f.soc = mv[M_SOC];
        f.grid = mv[M_GRID] * k * (s.gridSells ? -1 : 1);
        f.battery = mv[M_BATT] * k * (s.battCharges ? -1 : 1);
    }
    return 200;
}
