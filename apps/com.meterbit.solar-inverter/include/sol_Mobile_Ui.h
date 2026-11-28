/**
 * @file sol_Mobile_Ui.h
 * @brief Solar Inverter's phone page (rendered by the Pixlpal phone app, format 2).
 *
 * Commands (solarInverter.cpp); each source shows only its own settings:
 *   0 {"source": 0-10}      sol_Common.h Sol_Source_e
 *   1 {"siteId"}  2 {"apiKey"}                              SolarEdge
 *   3 {"address": "http://..."}                             Fronius, JSON, Home Assistant (sites the owner allows)
 *   4 {"header": "Name: value"}  5 {"paths": "..."}         JSON pointers; Home Assistant entities; MQTT topics
 *   6 {"unit": 0|1}  7 {"gridSign": 0|1}  18 {"battSign": 0|1}   units and signs of what a source gives
 *   8 {"capacity": 1-100}   the panels' size in kW
 *   9 {"token"}             Home Assistant, Victron VRM, Growatt
 *   10 {"ident"}            VRM installation, Growatt serial, Solarman station, logger serial, GX portal ID (optional
 *                           where the app can find it)
 *   11 {"user"}  12 {"password"}                            Solarman email and password (only its SHA-256 is kept); MQTT
 *   13 {"appId"}  14 {"appSecret"}                          Solarman cloud
 *   15 {"host": "192.168.1.30[:port]"}                      a device on the owner's network (TCP, App API 0.8)
 *   16 {"model": 0-2}       Solarman stick: Deye single-phase or three-phase; Growatt: its server
 *   17 {"unitId": 1-247}    Modbus unit
 */
#ifndef SOL_MOBILE_UI_H
#define SOL_MOBILE_UI_H

static const char SOL_UI_MANIFEST[] = R"json({
  "name": "Solar Inverter",
  "about": "Your solar system's power flow, live: what the panels make, what the house uses, the battery's charge, and whether you are buying from or selling to the grid, with today's energy. From SolarEdge, Victron, Growatt, Solarman and Deye, Fronius, SunSpec inverters, Home Assistant, Solar Assistant or any MQTT broker.",
  "author": "Meterbit Cyb",
  "version": "v1.1.0"
})json";

static const char SOL_UI_API[] = R"json({
  "widgets": [
    { "type": "image", "src": "https://raw.githubusercontent.com/Meterbit/pixlpal-apps/main/catalogue/icons/com.meterbit.solar-inverter.png", "height": 64, "alt": "Solar Inverter" },
    { "type": "statusPanel", "title": "Right Now", "source": "now", "emptyText": "Open Solar Inverter on Pixlpal." },
    {
      "type": "radioGroup",
      "title": "Where the Values Come From",
      "default": 0,
      "options": [
        { "label": "SolarEdge (its cloud)", "value": 0 },
        { "label": "Victron VRM (its cloud)", "value": 4 },
        { "label": "Growatt (its cloud)", "value": 5 },
        { "label": "Solarman cloud (Deye, Sunsynk, Sofar...)", "value": 6 },
        { "label": "Solarman stick on your network (Deye)", "value": 9 },
        { "label": "Victron GX on your network (MQTT)", "value": 7 },
        { "label": "Solar Assistant, or any MQTT broker", "value": 8 },
        { "label": "SunSpec Modbus TCP (SolarEdge, SMA, Fronius...)", "value": 10 },
        { "label": "Fronius on your network", "value": 1 },
        { "label": "Home Assistant", "value": 3 },
        { "label": "Any JSON address", "value": 2 }
      ],
      "command": { "app_command": 0, "args": ["source"] }
    },

    { "type": "section", "title": "SolarEdge", "visibleWhen": { "arg": "source", "equals": 0 }, "widgets": [
      { "type": "textField", "title": "Site ID", "emptyHint": "The number in your monitoring link", "filledHint": "Change the site", "command": { "app_command": 1, "args": ["siteId"] } },
      { "type": "textField", "title": "API Key", "emptyHint": "Admin, Site Access, API Access", "filledHint": "A key is saved (send an empty one to forget it)", "secret": true, "command": { "app_command": 2, "args": ["apiKey"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "SolarEdge allows 300 requests a day for a site: Pixlpal asks every 6 minutes." } ] }
    ] },

    { "type": "section", "title": "Victron VRM", "visibleWhen": { "arg": "source", "equals": 4 }, "widgets": [
      { "type": "textField", "title": "Access Token", "emptyHint": "VRM: Preferences, Integrations, Access tokens", "filledHint": "A token is saved (send an empty one to forget it)", "secret": true, "command": { "app_command": 9, "args": ["token"] } },
      { "type": "textField", "title": "Installation ID (optional)", "emptyHint": "Empty: your first installation", "filledHint": "Change the installation", "command": { "app_command": 10, "args": ["ident"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "The installation ID is the number in its VRM link (vrm.victronenergy.com/installation/12345/...). Pixlpal asks every 5 minutes. On the same network as a GX device, \"Victron GX on your network\" is live instead." } ] }
    ] },

    { "type": "section", "title": "Growatt", "visibleWhen": { "arg": "source", "equals": 5 }, "widgets": [
      { "type": "textField", "title": "API Token", "emptyHint": "Ask Growatt or your installer for an OpenAPI token", "filledHint": "A token is saved (send an empty one to forget it)", "secret": true, "command": { "app_command": 9, "args": ["token"] } },
      { "type": "radioGroup", "title": "Server", "default": 0, "options": [ { "label": "International (Europe, Africa, Asia)", "value": 0 }, { "label": "North America", "value": 1 }, { "label": "China", "value": 2 } ], "command": { "app_command": 16, "args": ["model"] } },
      { "type": "textField", "title": "Inverter Serial (optional)", "emptyHint": "Empty: your first hybrid inverter", "filledHint": "Change the inverter", "command": { "app_command": 10, "args": ["ident"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Growatt's SPH and MIN hybrids show everything; other inverters show the plant's power and today's energy. Growatt allows about one request a minute: Pixlpal asks every 5." } ] }
    ] },

    { "type": "section", "title": "Solarman Cloud", "visibleWhen": { "arg": "source", "equals": 6 }, "widgets": [
      { "type": "textField", "title": "App ID", "emptyHint": "From Solarman's OpenAPI (ask Solarman support)", "filledHint": "Change the app ID", "command": { "app_command": 13, "args": ["appId"] } },
      { "type": "textField", "title": "App Secret", "emptyHint": "Given with the app ID", "filledHint": "A secret is saved", "secret": true, "command": { "app_command": 14, "args": ["appSecret"] } },
      { "type": "textField", "title": "Solarman Email", "emptyHint": "Your Solarman app login", "filledHint": "Change the email", "command": { "app_command": 11, "args": ["user"] } },
      { "type": "textField", "title": "Solarman Password", "emptyHint": "Pixlpal keeps only a scrambled form (SHA-256)", "filledHint": "A password is saved", "secret": true, "command": { "app_command": 12, "args": ["password"] } },
      { "type": "textField", "title": "Station ID (optional)", "emptyHint": "Empty: your first station", "filledHint": "Change the station", "command": { "app_command": 10, "args": ["ident"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Without an app ID: if the Solarman stick is on your network, choose \"Solarman stick on your network\" instead, which needs no account." } ] }
    ] },

    { "type": "section", "title": "Solarman Stick (Deye)", "visibleWhen": { "arg": "source", "equals": 9 }, "widgets": [
      { "type": "textField", "title": "The Stick's Address", "emptyHint": "192.168.1.30 (port 8899 unless you add one)", "filledHint": "Change the address", "command": { "app_command": 15, "args": ["host"] } },
      { "type": "textField", "title": "Logger Serial Number", "emptyHint": "On the stick's label, or 'Logger SN' in the app", "filledHint": "Change the serial", "command": { "app_command": 10, "args": ["ident"] } },
      { "type": "radioGroup", "title": "Inverter", "default": 0, "options": [ { "label": "Deye single-phase hybrid (Sunsynk...)", "value": 0 }, { "label": "Deye three-phase hybrid (SG04LP3...)", "value": 1 } ], "command": { "app_command": 16, "args": ["model"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "The stick's address is in your router's list of devices. The serial is the stick's (10 digits, often starting 27, 23 or 40), not the inverter's. Pixlpal asks every 10 seconds." } ] }
    ] },

    { "type": "section", "title": "Victron GX", "visibleWhen": { "arg": "source", "equals": 7 }, "widgets": [
      { "type": "textField", "title": "The GX Device's Address", "emptyHint": "192.168.1.40", "filledHint": "Change the address", "command": { "app_command": 15, "args": ["host"] } },
      { "type": "textField", "title": "Portal ID (optional)", "emptyHint": "Empty: found by itself (within a minute)", "filledHint": "Change the portal ID", "command": { "app_command": 10, "args": ["ident"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "On the GX device (Cerbo, Venus, Color Control): Settings, Services, MQTT on LAN (plaintext), on. Values arrive live." } ] }
    ] },

    { "type": "section", "title": "MQTT Broker", "visibleWhen": { "arg": "source", "equals": 8 }, "widgets": [
      { "type": "textField", "title": "Broker Address", "emptyHint": "192.168.1.50 (port 1883 unless you add one)", "filledHint": "Change the address", "command": { "app_command": 15, "args": ["host"] } },
      { "type": "textField", "title": "User (optional)", "emptyHint": "If the broker asks for one", "filledHint": "Change the user", "command": { "app_command": 11, "args": ["user"] } },
      { "type": "textField", "title": "Password (optional)", "emptyHint": "If the broker asks for one", "filledHint": "A password is saved", "secret": true, "command": { "app_command": 12, "args": ["password"] } },
      { "type": "textField", "title": "Topics (empty: Solar Assistant's)", "emptyHint": "pv,load,battery %,grid,battery power", "filledHint": "Change the topics", "command": { "app_command": 5, "args": ["paths"] } },
      { "type": "radioGroup", "title": "The Values Are In", "default": 0, "options": [ { "label": "Watts", "value": 0 }, { "label": "Kilowatts", "value": 1 } ], "command": { "app_command": 6, "args": ["unit"] } },
      { "type": "radioGroup", "title": "A Positive Grid Value Means", "default": 0, "options": [ { "label": "Buying from the grid", "value": 0 }, { "label": "Selling to the grid", "value": 1 } ], "command": { "app_command": 7, "args": ["gridSign"] } },
      { "type": "radioGroup", "title": "A Positive Battery Value Means", "default": 0, "options": [ { "label": "Discharging", "value": 0 }, { "label": "Charging", "value": 1 } ], "command": { "app_command": 18, "args": ["battSign"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Solar Assistant: in its settings, MQTT, turn the broker on; the topics are its own by default. If the battery shows charging when it discharges, switch the battery's sign." } ] }
    ] },

    { "type": "section", "title": "SunSpec Modbus TCP", "visibleWhen": { "arg": "source", "equals": 10 }, "widgets": [
      { "type": "textField", "title": "Inverter Address", "emptyHint": "192.168.1.20 (port 502 unless you add one)", "filledHint": "Change the address", "command": { "app_command": 15, "args": ["host"] } },
      { "type": "slider", "title": "Modbus Unit ID", "min": 1, "max": 247, "step": 1, "default": 1, "command": { "app_command": 17, "args": ["unitId"] } },
      { "type": "radioGroup", "title": "A Positive Meter Value Means", "default": 0, "options": [ { "label": "Buying from the grid", "value": 0 }, { "label": "Selling to the grid", "value": 1 } ], "command": { "app_command": 7, "args": ["gridSign"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Turn on Modbus TCP in the inverter's settings (SolarEdge: SetApp; SMA: unit ID 3; Fronius: Modbus, SunSpec float off). Shows the panels' power and, with a meter, the grid." } ] }
    ] },

    { "type": "section", "title": "Fronius", "visibleWhen": { "arg": "source", "equals": 1 }, "widgets": [
      { "type": "textField", "title": "Inverter Address", "emptyHint": "http://192.168.1.60", "filledHint": "Change the address", "command": { "app_command": 3, "args": ["address"] } }
    ] },

    { "type": "section", "title": "Home Assistant", "visibleWhen": { "arg": "source", "equals": 3 }, "widgets": [
      { "type": "textField", "title": "Home Assistant Address", "emptyHint": "http://192.168.1.10:8123", "filledHint": "Change the address", "command": { "app_command": 3, "args": ["address"] } },
      { "type": "textField", "title": "Long-Lived Access Token", "emptyHint": "Your profile, Security, Long-lived access tokens", "filledHint": "A token is saved", "secret": true, "command": { "app_command": 9, "args": ["token"] } },
      { "type": "textField", "title": "Entities", "emptyHint": "sensor.pv_power,sensor.load_power,sensor.battery_soc,sensor.grid_power,sensor.battery_power", "filledHint": "Change the entities", "command": { "app_command": 5, "args": ["paths"] } },
      { "type": "radioGroup", "title": "A Positive Grid Value Means", "default": 0, "options": [ { "label": "Buying from the grid", "value": 0 }, { "label": "Selling to the grid", "value": 1 } ], "command": { "app_command": 7, "args": ["gridSign"] } },
      { "type": "radioGroup", "title": "A Positive Battery Value Means", "default": 0, "options": [ { "label": "Discharging", "value": 0 }, { "label": "Charging", "value": 1 } ], "command": { "app_command": 18, "args": ["battSign"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Entities in this order: solar power, the house's use, battery %, grid power, battery power. Leave out what you don't have, keeping the commas. Watts and kilowatts are read from each entity. Home Assistant works with almost every inverter brand." } ] }
    ] },

    { "type": "section", "title": "Any JSON Address", "visibleWhen": { "arg": "source", "equals": 2 }, "widgets": [
      { "type": "textField", "title": "Address", "emptyHint": "http://192.168.1.20/status.json", "filledHint": "Change the address", "command": { "app_command": 3, "args": ["address"] } },
      { "type": "textField", "title": "Header (optional)", "emptyHint": "Authorization: Bearer your-token", "filledHint": "A header is saved (send an empty one to drop it)", "secret": true, "command": { "app_command": 4, "args": ["header"] } },
      { "type": "textField", "title": "Where Each Value Is", "emptyHint": "/pv,/load,/battery_soc,/grid,/battery_power", "filledHint": "Change the paths", "command": { "app_command": 5, "args": ["paths"] } },
      { "type": "radioGroup", "title": "The Values Are In", "default": 0, "options": [ { "label": "Watts", "value": 0 }, { "label": "Kilowatts", "value": 1 } ], "command": { "app_command": 6, "args": ["unit"] } },
      { "type": "radioGroup", "title": "A Positive Grid Value Means", "default": 0, "options": [ { "label": "Buying from the grid", "value": 0 }, { "label": "Selling to the grid", "value": 1 } ], "command": { "app_command": 7, "args": ["gridSign"] } },
      { "type": "radioGroup", "title": "A Positive Battery Value Means", "default": 0, "options": [ { "label": "Discharging", "value": 0 }, { "label": "Charging", "value": 1 } ], "command": { "app_command": 18, "args": ["battSign"] } },
      { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Paths are JSON Pointers, in this order: solar power, the house's use, battery %, grid, battery power. For {\"data\": {\"pv\": 3200}} the path is /data/pv. Leave out what you don't have, keeping the commas." } ] }
    ] },

    { "type": "slider", "title": "Your Panels' Size", "min": 1, "max": 100, "step": 1, "default": 5, "suffix": " kW", "command": { "app_command": 8, "args": ["capacity"] } },
    {
      "type": "richTextBlock",
      "title": "Good to Know",
      "blocks": [
        { "type": "bullet", "text": "Keys, tokens and passwords stay on Pixlpal and go only to the service they are for." },
        { "type": "bullet", "text": "An address on your own network (an inverter, a stick, a GX device, Home Assistant) needs your OK: the phone asks the first time. Use its number (192.168.1.30) rather than a name." },
        { "type": "note", "text": "The moving dots show which way the power flows: faster for more power." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 1, "response": 0 }, "text": "The site ID is a number" },
    { "when": { "app_command": 3, "response": 0 }, "text": "Start it with http:// or https://" },
    { "when": { "app_command": 5, "response": 0 }, "text": "Each path starts with / (or leave it empty)" },
    { "when": { "app_command": 15, "response": 0 }, "text": "An address like 192.168.1.30 or 192.168.1.30:8899" },
    { "when": { "app_command": 9 }, "text": "Token saved" },
    { "when": { "app_command": 12 }, "text": "Password saved" }
  ]
})json";

#endif
