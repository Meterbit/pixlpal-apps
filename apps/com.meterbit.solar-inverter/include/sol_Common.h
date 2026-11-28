/**
 * @file sol_Common.h
 * @brief Solar Inverter's settings and sources, shared by solarInverter.cpp (the app), sol_Http.cpp (sources asked
 *        over HTTP: clouds and local web APIs) and sol_Tcp.cpp (sources on the owner's network over TCP: Modbus,
 *        Solarman sticks and MQTT, App API 0.8).
 */
#ifndef SOL_COMMON_H
#define SOL_COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>

enum Sol_Source_e {
    SRC_SOLAREDGE = 0,      // SolarEdge monitoring cloud: site ID, API key
    SRC_FRONIUS,            // Fronius Solar API on the owner's network
    SRC_JSON,               // any JSON address, values by JSON Pointer
    SRC_HOMEASSISTANT,      // Home Assistant: its REST API, entity by entity, with a long-lived token
    SRC_VRM,                // Victron VRM cloud: access token (installation found by itself)
    SRC_GROWATT,            // Growatt OpenAPI: token (plant and device found by themselves)
    SRC_SOLARMAN,           // Solarman cloud (Deye, Sunsynk, Sofar...): app ID and secret, email and password
    SRC_VICTRON_GX,         // Victron GX device on the owner's network, over MQTT
    SRC_MQTT,               // any MQTT broker (Solar Assistant's topics by default)
    SRC_SOLARMAN_STICK,     // a Solarman logger stick on the owner's network (Deye registers), port 8899
    SRC_SUNSPEC,            // SunSpec Modbus TCP (SolarEdge, SMA, Fronius...), port 502
    SOURCES
};

struct Sol_Save_t {
    uint32_t magic;
    uint8_t source, unitKw, gridSells, capacity;
    uint8_t battCharges;                // a positive battery value means charging (else discharging)
    uint8_t model;                      // Solarman stick: 0 Deye single-phase, 1 three-phase; Growatt: 0 global, 1 North America, 2 China
    uint8_t unitId;                     // Modbus unit
    uint8_t pad;
    char siteId[16];                    // SolarEdge
    char key[48];                       // SolarEdge API key
    char address[128];                  // Fronius, JSON, Home Assistant: a web address
    char header[128];                   // JSON: one header line
    char paths[320];                    // JSON: pointers; Home Assistant: entity IDs; MQTT: topics (pv,load,soc,grid,battery)
    char token[256];                    // Home Assistant, VRM, Growatt
    char ident[40];                     // VRM installation, Growatt device serial, Solarman station, logger serial, GX portal ID
    char user[64];                      // Solarman email, MQTT user
    char password[72];                  // Solarman: its SHA-256 (hex), never the password; MQTT: the password
    char appId[24], appSecret[48];      // Solarman cloud
    char host[64];                      // a device on the owner's network: "192.168.1.30" or "192.168.1.30:1883"
};

// Power in watts. Grid: + buying, - selling. Battery: + discharging, - charging. NAN: not known.
struct Sol_Flow_t { float pv, load, grid, battery, soc; float todayKwh; };

static inline void sol_Flow_None(Sol_Flow_t& f){ f.pv = f.load = f.grid = f.battery = f.soc = f.todayKwh = NAN; }

// Reasons a source didn't answer, beside HTTP codes and PXL_* codes.
#define SOL_PARSE_ERROR     (-100)      // not PXL_HTTP_NOT_ALLOWED (-2)
#define SOL_NEEDS_SETUP     (-50)       // a setting is missing: why says which
#define SOL_NOTHING_FOUND   (-53)       // the answer had none of the values
#define SOL_NO_DEVICE       (-54)       // the account has no installation, plant or station
#define SOL_REFUSED         (-55)       // the service refused the credentials

/** A source's answer: 200 and the flow, or a reason; @p why (48 bytes) a line for the screen when it says more. */
typedef int (*Sol_Fetch_fn)(const Sol_Save_t& s, Sol_Flow_t& f, char* why);

// sol_Http.cpp
int sol_Fetch_SolarEdge(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_Fronius(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_Json(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_HomeAssistant(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_Vrm(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_Growatt(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_Solarman(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
/** Forgets what a source found by itself (an installation, a device, a token), after a settings change. */
void sol_Http_Reset(void);
/** The JSON Pointer reader (exposed for tests). */
float sol_At_Pointer_Text(const char* json, const char* pointer);

// sol_Tcp.cpp: kept open between checks; sol_Tcp_Poll runs the MQTT clients.
int sol_Fetch_Stick(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
int sol_Fetch_SunSpec(const Sol_Save_t& s, Sol_Flow_t& f, char* why);
/** MQTT sources: keeps the connection, returns 200 with the latest values once some have come, else a reason. */
int sol_Mqtt_Poll(const Sol_Save_t& s, Sol_Flow_t& f, char* why, uint32_t ms);
void sol_Tcp_Reset(void);
/** Stops the MQTT client, if one runs (the Modbus connection stays). */
void sol_Mqtt_Stop(void);

// sol_Sha256.cpp
void sol_Sha256_Hex(const char* text, char out[65]);

/** The worker's wait: 0 once the app is closing. */
int sol_Wait(int ms);

#endif
