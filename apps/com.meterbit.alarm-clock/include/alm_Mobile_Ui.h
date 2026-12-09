/**
 * @file alm_Mobile_Ui.h
 * @brief Alarm Clock's phone page {0,5}. The eight alarm editors are made when the app starts (alm_Build_Ui), each
 *        with its own argument names (on0, time0 ... fade7), so the phone keeps each alarm's values apart.
 *
 *   0 any of {"onN": 1|0, "timeN": "HH:MM", "daysN": 0-4, "chosenN": "Mon Wed", "labelN": text, "soundN": 0-6,
 *            "urlN": "https://...", "volumeN": 1-10, "fadeN": 0-5}   (N 0-7)
 *   1 {} add an alarm          2 {"slot": N} delete it          3 {"snoozeMin": 1-30} and/or {"autoStopMin": 1-60}
 *   4 {"night": 1|0} / {"nightFrom": "HH:MM", "nightTo": "HH:MM"} / {"nightLevel": 1-3}
 *   5 {"speak": 1|0}           6 {"slot": N} ring it now (a test, 30 s)       7 {"skip": 1|0} skip the next alarm
 */
#ifndef ALM_MOBILE_UI_H
#define ALM_MOBILE_UI_H

#include <stdio.h>
#include <stdarg.h>
#include "alm_Model.h"

static const char ALM_UI_MANIFEST[] = R"json({
  "appID": "0/5",
  "name": "Alarm Clock",
  "about": "A bedside alarm clock: up to eight alarms with their own days, sound, volume and gentle fade-up, snooze with the knob, and dim red digits at night. Keep it open on Pixlpal overnight: alarms ring while it is on the screen.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char ALM_UI_HEAD[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "Alarm Clock", "source": "status", "emptyText": "Open Alarm Clock on Pixlpal." },
    { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Leave Alarm Clock open on Pixlpal all night: alarms ring only while it is on the screen. On Pixlpal, press or turn the knob to snooze and hold it to stop." } ] },
    { "type": "borderButton", "label": "ADD AN ALARM", "command": { "app_command": 1 }, "visibleWhen": { "arg": "full", "equals": 0 } },
    { "type": "switch", "title": "Skip the Next Alarm", "subtitle": "Only the next one: the rest ring as usual", "default": false, "command": { "app_command": 7, "args": ["skip"] }, "visibleWhen": { "arg": "any", "equals": 1 } })json";

// One alarm's editor (kept without indents: it is there eight times); %d is its number (1-8), %u its slot (0-7).
static const char ALM_UI_ALARM[] = R"json(,
{
"type": "section", "id": "alarm%u", "title": "Alarm %d", "collapsed": true, "visibleWhen": { "arg": "used%u", "equals": 1 }, "widgets": [
{ "type": "switch", "title": "On", "default": true, "command": { "app_command": 0, "args": ["on%u"] } },
{ "type": "timeRange", "title": "Time", "mode": "single", "defaultFrom": "07:00", "fromLabel": "Rings at", "command": { "app_command": 0, "args": ["time%u"] } },
{ "type": "radioGroup", "title": "Days", "default": 1, "options": [
{ "label": "Every day", "value": 0 }, { "label": "Weekdays (Mon to Fri)", "value": 1 }, { "label": "Weekends", "value": 2 },
{ "label": "Days I choose", "value": 3 }, { "label": "Once (then it turns off)", "value": 4 } ],
"command": { "app_command": 0, "args": ["days%u"] } },
{ "type": "textField", "title": "Which Days", "emptyHint": "Mon Wed Fri", "filledHint": "Mon Wed Fri", "command": { "app_command": 0, "args": ["chosen%u"] }, "visibleWhen": { "arg": "days%u", "equals": 3 } },
{ "type": "textField", "title": "Label", "emptyHint": "Wake up, School run, Gym...", "command": { "app_command": 0, "args": ["label%u"] } },
{ "type": "radioGroup", "title": "Sound", "default": 0, "options": [
{ "label": "Sunrise (rising chimes)", "value": 0 }, { "label": "Meadow (bird song)", "value": 1 }, { "label": "Music box", "value": 2 },
{ "label": "Classic beep", "value": 3 }, { "label": "Ocean waves", "value": 4 }, { "label": "Rain", "value": 5 },
{ "label": "A radio station (its stream link)", "value": 6 } ],
"command": { "app_command": 0, "args": ["sound%u"] } },
{ "type": "textField", "title": "Stream Link", "emptyHint": "https://...", "command": { "app_command": 0, "args": ["url%u"] }, "visibleWhen": { "arg": "sound%u", "equals": 6 } },
{ "type": "slider", "title": "Volume", "min": 1, "max": 10, "default": 6, "command": { "app_command": 0, "args": ["volume%u"] } },
{ "type": "slider", "title": "Fade Up Over", "min": 0, "max": 5, "default": 1, "suffix": " min", "command": { "app_command": 0, "args": ["fade%u"] } },
{ "type": "borderButton", "label": "TEST IT ON PIXLPAL", "command": { "app_command": 6, "slot": %u } },
{ "type": "borderButton", "label": "DELETE ALARM %d", "confirm": "Delete alarm %d?", "command": { "app_command": 2, "slot": %u } }
]
})json";

static const char ALM_UI_TAIL[] = R"json(,
    {
      "type": "section", "id": "ringing", "title": "Snooze and Ringing", "collapsed": true, "widgets": [
        { "type": "slider", "title": "Snooze", "min": 1, "max": 30, "default": 9, "suffix": " min", "command": { "app_command": 3, "args": ["snoozeMin"] } },
        { "type": "slider", "title": "Stop Ringing After", "min": 1, "max": 60, "default": 15, "suffix": " min", "command": { "app_command": 3, "args": ["autoStopMin"] } },
        { "type": "switch", "title": "Say the Time and Date", "subtitle": "\"Good morning. It's 7:00, Tuesday the 9th of December.\"", "default": true, "command": { "app_command": 5, "args": ["speak"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "An alarm nobody answers stops by itself and shows as missed on Pixlpal. While an alarm rings, Pixlpal's volume is raised if it was low, and put back afterwards. A radio alarm that can't play rings a chime instead. Speaking needs the internet." } ] }
      ]
    },
    {
      "type": "section", "id": "night", "title": "Night", "collapsed": true, "widgets": [
        { "type": "switch", "title": "Dim Red Digits at Night", "default": true, "command": { "app_command": 4, "args": ["night"] } },
        { "type": "timeRange", "title": "Night Hours", "defaultFrom": "22:00", "defaultTo": "06:30", "command": { "app_command": 4, "args": ["nightFrom", "nightTo"] }, "visibleWhen": { "arg": "night", "equals": 1 } },
        { "type": "radioGroup", "title": "How Dim", "default": 2, "options": [ { "label": "Dim", "value": 1 }, { "label": "Dimmer", "value": 2 }, { "label": "Darkest", "value": 3 } ],
          "command": { "app_command": 4, "args": ["nightLevel"] }, "visibleWhen": { "arg": "night", "equals": 1 } }
      ]
    },
    {
      "type": "section", "id": "knob", "title": "On Pixlpal", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "bullet", "text": "Turn or press the knob at the clock to see the alarms; turn to choose one and press to turn it on or off. Hold to go back." },
          { "type": "bullet", "text": "Hold the knob at the clock to skip the next alarm (Pixlpal asks first). Hold again to ring it after all." },
          { "type": "bullet", "text": "While it rings: press or turn to snooze, hold to stop. While snoozing, hold to stop the alarm." },
          { "type": "bullet", "text": "Until Pixlpal knows the time (it needs the internet once after starting), it waits and doesn't ring." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 1 }, "text": "Alarm added" },
    { "when": { "app_command": 2 }, "text": "Alarm deleted" },
    { "when": { "app_command": 6 }, "text": "Ringing on Pixlpal" }
  ]
})json";

/** @brief The whole page into @p out (about 21 KB). Returns false if it didn't fit. */
static bool alm_Build_Ui(char* out, size_t size){
    size_t at = 0;
    auto add = [&](const char* fmt, ...) -> bool {
        va_list ap; va_start(ap, fmt);
        const int n = vsnprintf(out + at, size - at, fmt, ap);
        va_end(ap);
        if (n < 0 || (size_t)n >= size - at) return false;
        at += (size_t)n;
        return true;
    };
    if (!add("%s", ALM_UI_HEAD)) return false;
    for (unsigned i = 0; i < ALM_COUNT; i++){
        const int n = (int)i + 1;
        if (!add(ALM_UI_ALARM, i, n, i, i, i, i, i, i, i, i, i, i, i, i, i, n, n, i)) return false;
    }
    return add("%s", ALM_UI_TAIL);
}

#endif
