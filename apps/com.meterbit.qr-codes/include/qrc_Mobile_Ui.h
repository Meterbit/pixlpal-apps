/**
 * @file qrc_Mobile_Ui.h
 * @brief QR Codes' phone page (rendered by the Pixlpal phone app, format 2).
 *
 * Commands (qrCodes.cpp). Codes 3-5 take their text under any one argument name (the page names them per type):
 *   0 {"slot": 0-7} the code to edit (it shows on Pixlpal)   1 {"type": 0-8} (QRC_TYPE_*)   2 {"label": "..."}
 *   3 {"url" | "text" | "ssid" | "name" | "to" | "number" | "smsNumber" | "waNumber" | "place": "..."}  the first field
 *   4 {"password" | "phone" | "subject" | "smsText" | "waText": "..."}  the second   5 {"email" | "body": "..."}  the third
 *   6 {"security": 0 WPA, 1 WEP, 2 none}   7 {} clear this code   8 {"layout": 0 details, 1 code only}
 *   9 {"rotate": 0, 10, 30, 60} seconds a code shows before the next   10 {"theme": 0-4}   11 {"ecc": 0-3}
 *   12 {"showPassword": 0|1}   13 {"quick": "..."} show a code now for five minutes, not saved   14 {} stop showing it
 */
#ifndef QRC_MOBILE_UI_H
#define QRC_MOBILE_UI_H

static const char QRC_UI_MANIFEST[] = R"json({
  "name": "QR Codes",
  "about": "Big, scannable QR codes on Pixlpal: a web link, Wi-Fi that guests join without typing, a contact card, a call, a text, WhatsApp, an email or directions to a place. Keep up to eight and turn the knob between them, or let them take turns. Share a link from your phone to the screen in a moment.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char QRC_UI_API[] = R"json({
  "widgets": [
    { "type": "image", "src": "https://raw.githubusercontent.com/Meterbit/pixlpal-apps/main/catalogue/icons/com.meterbit.qr-codes.png", "height": 64, "alt": "QR Codes" },
    {
      "type": "section",
      "id": "quick",
      "title": "Show a Code Now",
      "widgets": [
        { "type": "textField", "title": "Link or Text", "emptyHint": "Paste a link: it shows on Pixlpal for five minutes", "filledHint": "Show another", "command": { "app_command": 13, "args": ["quick"] } },
        { "type": "borderButton", "label": "STOP SHOWING IT", "command": { "app_command": 14 }, "visibleWhen": { "arg": "quickOn", "equals": 1 } }
      ]
    },
    { "type": "statusPanel", "title": "Saved Codes", "emptyText": "None yet: make one below.", "source": "codes" },
    {
      "type": "section",
      "id": "edit",
      "title": "Make or Change a Code",
      "widgets": [
        {
          "type": "radioGroup", "title": "Code", "default": 0,
          "options": [ { "label": "1", "value": 0 }, { "label": "2", "value": 1 }, { "label": "3", "value": 2 }, { "label": "4", "value": 3 },
                       { "label": "5", "value": 4 }, { "label": "6", "value": 5 }, { "label": "7", "value": 6 }, { "label": "8", "value": 7 } ],
          "command": { "app_command": 0, "args": ["slot"] }
        },
        { "type": "statusPanel", "title": "This Code", "source": "current" },
        {
          "type": "radioGroup", "title": "What It Opens", "default": 0,
          "options": [
            { "label": "A web link", "value": 0 }, { "label": "Text", "value": 1 }, { "label": "Wi-Fi: join the network", "value": 2 },
            { "label": "A contact card", "value": 3 }, { "label": "An email", "value": 4 }, { "label": "A phone call", "value": 5 },
            { "label": "A text message (SMS)", "value": 6 }, { "label": "A WhatsApp chat", "value": 7 }, { "label": "A place on a map", "value": 8 }
          ],
          "command": { "app_command": 1, "args": ["type"] }
        },
        { "type": "textField", "title": "Web Address", "emptyHint": "e.g. meterbit.com/menu", "filledHint": "Change the address", "command": { "app_command": 3, "args": ["url"] }, "visibleWhen": { "arg": "type", "equals": 0 } },
        { "type": "textField", "title": "Text", "emptyHint": "Anything up to 150 characters", "filledHint": "Change the text", "command": { "app_command": 3, "args": ["text"] }, "visibleWhen": { "arg": "type", "equals": 1 } },
        { "type": "textField", "title": "Network Name", "emptyHint": "e.g. Office-Guest", "filledHint": "Change the network name", "command": { "app_command": 3, "args": ["ssid"] }, "visibleWhen": { "arg": "type", "equals": 2 } },
        { "type": "textField", "title": "Password", "emptyHint": "The network's password", "filledHint": "A password is saved (send a new one to change it)", "secret": true, "command": { "app_command": 4, "args": ["password"] }, "visibleWhen": { "arg": "type", "equals": 2 } },
        { "type": "radioGroup", "title": "Security", "default": 0, "options": [ { "label": "WPA, WPA2 or WPA3", "value": 0 }, { "label": "WEP", "value": 1 }, { "label": "None (open network)", "value": 2 } ], "command": { "app_command": 6, "args": ["security"] }, "visibleWhen": { "arg": "type", "equals": 2 } },
        { "type": "textField", "title": "Name", "emptyHint": "e.g. Ada Okafor", "filledHint": "Change the name", "command": { "app_command": 3, "args": ["name"] }, "visibleWhen": { "arg": "type", "equals": 3 } },
        { "type": "textField", "title": "Phone Number", "emptyHint": "e.g. +234 801 234 5678", "filledHint": "Change the number", "command": { "app_command": 4, "args": ["phone"] }, "visibleWhen": { "arg": "type", "equals": 3 } },
        { "type": "textField", "title": "Email", "emptyHint": "e.g. ada@example.com", "filledHint": "Change the email", "command": { "app_command": 5, "args": ["email"] }, "visibleWhen": { "arg": "type", "equals": 3 } },
        { "type": "textField", "title": "Send To", "emptyHint": "e.g. hello@example.com", "filledHint": "Change the address", "command": { "app_command": 3, "args": ["to"] }, "visibleWhen": { "arg": "type", "equals": 4 } },
        { "type": "textField", "title": "Subject", "emptyHint": "Optional", "filledHint": "Change the subject", "command": { "app_command": 4, "args": ["subject"] }, "visibleWhen": { "arg": "type", "equals": 4 } },
        { "type": "textField", "title": "Message", "emptyHint": "Optional: the email's first words", "filledHint": "Change the message", "command": { "app_command": 5, "args": ["body"] }, "visibleWhen": { "arg": "type", "equals": 4 } },
        { "type": "textField", "title": "Phone Number", "emptyHint": "e.g. +234 801 234 5678", "filledHint": "Change the number", "command": { "app_command": 3, "args": ["number"] }, "visibleWhen": { "arg": "type", "equals": 5 } },
        { "type": "textField", "title": "Phone Number", "emptyHint": "e.g. +234 801 234 5678", "filledHint": "Change the number", "command": { "app_command": 3, "args": ["smsNumber"] }, "visibleWhen": { "arg": "type", "equals": 6 } },
        { "type": "textField", "title": "Message", "emptyHint": "Optional: ready to send", "filledHint": "Change the message", "command": { "app_command": 4, "args": ["smsText"] }, "visibleWhen": { "arg": "type", "equals": 6 } },
        { "type": "textField", "title": "WhatsApp Number", "emptyHint": "With the country code, e.g. +234 801 234 5678", "filledHint": "Change the number", "command": { "app_command": 3, "args": ["waNumber"] }, "visibleWhen": { "arg": "type", "equals": 7 } },
        { "type": "textField", "title": "Message", "emptyHint": "Optional: ready to send", "filledHint": "Change the message", "command": { "app_command": 4, "args": ["waText"] }, "visibleWhen": { "arg": "type", "equals": 7 } },
        { "type": "textField", "title": "Address or Coordinates", "emptyHint": "e.g. 12 Marina Road, Lagos, or 6.4541, 3.3947", "filledHint": "Change the place", "command": { "app_command": 3, "args": ["place"] }, "visibleWhen": { "arg": "type", "equals": 8 } },
        { "type": "textField", "title": "Caption on Pixlpal", "emptyHint": "Optional, e.g. Our menu, Guest Wi-Fi, Call reception", "filledHint": "Change the caption (empty: none)", "command": { "app_command": 2, "args": ["label"] } },
        { "type": "borderButton", "label": "CLEAR THIS CODE", "confirm": { "title": "Clear this code?", "text": "Its contents and caption are removed.", "ok": "Clear", "cancel": "Keep" }, "command": { "app_command": 7 } }
      ]
    },
    {
      "type": "section",
      "id": "screen",
      "title": "On Pixlpal",
      "collapsed": true,
      "widgets": [
        { "type": "radioGroup", "title": "Layout", "default": 0, "options": [ { "label": "The code, with its caption and details", "value": 0 }, { "label": "The code only, in the middle", "value": 1 } ], "command": { "app_command": 8, "args": ["layout"] } },
        { "type": "radioGroup", "title": "Take Turns", "default": 0, "options": [ { "label": "Off: the knob changes code", "value": 0 }, { "label": "Every 10 seconds", "value": 10 }, { "label": "Every 30 seconds", "value": 30 }, { "label": "Every minute", "value": 60 } ], "command": { "app_command": 9, "args": ["rotate"] } },
        { "type": "radioGroup", "title": "Colours", "default": 0, "options": [ { "label": "Black on white", "value": 0 }, { "label": "Soft: less glare in a dim room", "value": 1 }, { "label": "Teal", "value": 2 }, { "label": "Navy", "value": 3 }, { "label": "Wine", "value": 4 } ], "command": { "app_command": 10, "args": ["theme"] } },
        { "type": "switch", "title": "Show Wi-Fi Passwords Beside the Code", "default": true, "command": { "app_command": 12, "args": ["showPassword"] } },
        { "type": "radioGroup", "title": "Error Correction", "default": 1, "options": [ { "label": "Low: the largest squares", "value": 0 }, { "label": "Medium (recommended)", "value": 1 }, { "label": "Quartile", "value": 2 }, { "label": "High: scans even partly covered", "value": 3 } ], "command": { "app_command": 11, "args": ["ecc"] } }
      ]
    },
    {
      "type": "richTextBlock",
      "title": "On Pixlpal",
      "blocks": [
        { "type": "bullet", "text": "Turn the knob: the next or previous code. Click: the code alone, larger and centred, or with its details." },
        { "type": "bullet", "text": "Point a phone's camera at the code. If it won't read, step back a little or lower Pixlpal's brightness: bright LEDs can glare." },
        { "type": "note", "text": "Codes are made on Pixlpal and need no internet. Wi-Fi passwords stay on Pixlpal and are never sent back to the phone." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 2 }, "text": "Caption saved" },
    { "when": { "app_command": 3 }, "text": "Saved" },
    { "when": { "app_command": 3, "response": 0 }, "text": "That doesn't fit this kind of code: check it, or make it shorter" },
    { "when": { "app_command": 4 }, "text": "Saved" },
    { "when": { "app_command": 4, "response": 0 }, "text": "That doesn't fit: check it, or make it shorter" },
    { "when": { "app_command": 5 }, "text": "Saved" },
    { "when": { "app_command": 5, "response": 0 }, "text": "That doesn't fit: check it, or make it shorter" },
    { "when": { "app_command": 7 }, "text": "Code cleared" },
    { "when": { "app_command": 13 }, "text": "On Pixlpal for five minutes" },
    { "when": { "app_command": 13, "response": 0 }, "text": "Too long for one code on Pixlpal" }
  ]
})json";

#endif
