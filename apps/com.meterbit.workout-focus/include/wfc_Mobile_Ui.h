/**
 * @file wfc_Mobile_Ui.h
 * @brief Mobile UI of Workout & Focus Coach {14,1} (HEALTH), rendered by the Pixlpal phone app (docs/MOBILE_UI_FILES,
 *        format 2).
 *
 * Commands (workoutFocus.cpp): 0 start ({"activity"} optional: else the one chosen)   1 pause or go on   2 skip
 *   3 stop   4 numbers: {"activity"} | {"editSlot"} | {"voice"} | {"language"} | {"beeps"} | {"tenSeconds"} | {"volume"} |
 *   {"focusMin"} | {"shortMin"} | {"longMin"} | {"longEvery"} | {"goal"} | {"autoStart"} | {"ambient"} | {"ambientLevel"} |
 *   {"ambientInBreaks"} | {"endVoice"} | the edited workout's {"cWarmup"} {"cWork"} {"cRest"} {"cRounds"} {"cSets"} {"cSetRest"}
 *   {"cCooldown"} {"cStyle"}   5 {"cName"} | {"cExercises"} | {"task"}   6 clear the week and the streaks
 * Status rows: "now", "today", "week".
 */
#ifndef WFC_MOBILE_UI_H
#define WFC_MOBILE_UI_H

static const char WFC_UI_MANIFEST[] = R"json({
  "appID": "14/1",
  "name": "Workout & Focus",
  "about": "Interval workouts (Tabata, HIIT, the 7-minute workout, EMOM, stretching and your own) with a big countdown, beeps and spoken cues, and focus sessions with rain, café or noise made on Pixlpal, a daily goal and streaks.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char WFC_UI_API[] = R"json({
  "widgets": [
    { "type": "image", "src": "asset:workoutFocus.png", "height": 64, "alt": "Workout & Focus" },
    { "type": "statusPanel", "title": "Now", "source": "now" },
    {
      "type": "radioGroup",
      "title": "What to Start",
      "default": 1,
      "options": [
        { "label": "Tabata (20 s on, 10 s off)", "value": 0 }, { "label": "HIIT 40/20", "value": 1 }, { "label": "7-Minute Workout", "value": 2 },
        { "label": "EMOM 12 (Every Minute)", "value": 3 }, { "label": "Stretching", "value": 4 }, { "label": "My Workout 1", "value": 5 },
        { "label": "My Workout 2", "value": 6 }, { "label": "My Workout 3", "value": 7 }, { "label": "Focus", "value": 8 }
      ],
      "command": { "app_command": 4, "args": ["activity"] }
    },
    { "type": "borderButton", "label": "START", "command": { "app_command": 0 } },
    { "type": "borderButton", "label": "PAUSE OR GO ON", "command": { "app_command": 1 }, "visibleWhen": { "arg": "running", "equals": 1 } },
    { "type": "borderButton", "label": "SKIP TO THE NEXT PART", "command": { "app_command": 2 }, "visibleWhen": { "arg": "running", "equals": 1 } },
    { "type": "borderButton", "label": "STOP", "command": { "app_command": 3 }, "visibleWhen": { "arg": "running", "equals": 1 } },
    { "type": "statusPanel", "title": "Today", "source": "today" },
    {
      "type": "section",
      "id": "focus",
      "title": "Focus",
      "subtitle": "Work in sessions, with breaks between",
      "widgets": [
        { "type": "textField", "title": "What Are You Working On? (Optional)", "emptyHint": "The quarterly report", "command": { "app_command": 5, "args": ["task"] } },
        { "type": "slider", "title": "Focus", "min": 5, "max": 120, "default": 25, "step": 5, "suffix": "Mins", "command": { "app_command": 4, "args": ["focusMin"] } },
        { "type": "slider", "title": "Short Break", "min": 1, "max": 30, "default": 5, "step": 1, "suffix": "Mins", "command": { "app_command": 4, "args": ["shortMin"] } },
        { "type": "slider", "title": "Long Break", "min": 5, "max": 60, "default": 15, "step": 5, "suffix": "Mins", "command": { "app_command": 4, "args": ["longMin"] } },
        { "type": "slider", "title": "A Long Break After", "min": 2, "max": 8, "default": 4, "step": 1, "suffix": "Sessions", "command": { "app_command": 4, "args": ["longEvery"] } },
        { "type": "slider", "title": "Daily Goal", "min": 1, "max": 16, "default": 8, "step": 1, "suffix": "Sessions", "command": { "app_command": 4, "args": ["goal"] } },
        { "type": "switch", "title": "Start the Next Part by Itself", "default": false, "command": { "app_command": 4, "args": ["autoStart"] } },
        {
          "type": "radioGroup",
          "title": "Focus Sound",
          "default": 1,
          "options": [
            { "label": "None", "value": 0 }, { "label": "Rain", "value": 1 }, { "label": "Café", "value": 2 }, { "label": "Brown Noise", "value": 3 },
            { "label": "Pink Noise", "value": 4 }, { "label": "White Noise", "value": 5 }, { "label": "Ocean", "value": 6 }, { "label": "Fireplace", "value": 7 }
          ],
          "command": { "app_command": 4, "args": ["ambient"] }
        },
        { "type": "slider", "title": "Sound Volume", "min": 1, "max": 10, "default": 4, "step": 1, "suffix": "", "command": { "app_command": 4, "args": ["ambientLevel"] }, "visibleWhen": { "arg": "ambient", "notEquals": 0 } },
        { "type": "switch", "title": "Keep the Sound in Breaks", "default": false, "command": { "app_command": 4, "args": ["ambientInBreaks"] }, "visibleWhen": { "arg": "ambient", "notEquals": 0 } },
        { "type": "switch", "title": "Say When a Session or Break Ends", "default": true, "command": { "app_command": 4, "args": ["endVoice"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "The sounds are made on Pixlpal as they play, so they never repeat and need no internet. On Pixlpal, turning the knob during focus changes the sound's volume." } ] }
      ]
    },
    {
      "type": "section",
      "id": "voice",
      "title": "Voice and Beeps",
      "collapsed": true,
      "widgets": [
        { "type": "switch", "title": "Spoken Cues (Need the Internet)", "default": true, "command": { "app_command": 4, "args": ["voice"] } },
        {
          "type": "radioGroup",
          "title": "Language",
          "default": 0,
          "options": [ { "label": "English", "value": 0 }, { "label": "Français", "value": 1 }, { "label": "Español", "value": 2 }, { "label": "Deutsch", "value": 3 }, { "label": "Português", "value": 4 } ],
          "command": { "app_command": 4, "args": ["language"] },
          "visibleWhen": { "arg": "voice", "equals": 1 }
        },
        { "type": "switch", "title": "\"Halfway\" and \"10 Seconds\"", "default": true, "command": { "app_command": 4, "args": ["tenSeconds"] }, "visibleWhen": { "arg": "voice", "equals": 1 } },
        { "type": "switch", "title": "Beeps on 3, 2, 1", "default": true, "command": { "app_command": 4, "args": ["beeps"] } },
        { "type": "slider", "title": "Beeps and Chimes Volume", "min": 1, "max": 10, "default": 6, "step": 1, "suffix": "", "command": { "app_command": 4, "args": ["volume"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "The built-in workouts' exercises are said in the language chosen. Beeps and chimes are made on Pixlpal and are exactly on time; spoken cues come a moment later, as they are fetched." } ] }
      ]
    },
    {
      "type": "section",
      "id": "custom",
      "title": "My Workouts",
      "subtitle": "Three of your own",
      "collapsed": true,
      "widgets": [
        {
          "type": "radioGroup",
          "title": "Edit",
          "default": 0,
          "options": [ { "label": "My Workout 1", "value": 0 }, { "label": "My Workout 2", "value": 1 }, { "label": "My Workout 3", "value": 2 } ],
          "command": { "app_command": 4, "args": ["editSlot"] }
        },
        { "type": "textField", "title": "Name", "emptyHint": "Leg day", "command": { "app_command": 5, "args": ["cName"] } },
        { "type": "textField", "title": "Exercises, in Order (Empty: Not in Use)", "emptyHint": "Squats, push-ups, lunges, plank", "command": { "app_command": 5, "args": ["cExercises"] } },
        {
          "type": "radioGroup",
          "title": "Kind",
          "default": 0,
          "options": [ { "label": "Work and Rest", "value": 0 }, { "label": "Stretching (Hold and Switch)", "value": 1 } ],
          "command": { "app_command": 4, "args": ["cStyle"] },
          "visibleWhen": { "arg": "cUsed", "equals": 1 }
        },
        { "type": "slider", "title": "Warm-Up", "min": 0, "max": 600, "default": 60, "step": 15, "suffix": "Secs", "command": { "app_command": 4, "args": ["cWarmup"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "slider", "title": "Work (or Hold)", "min": 5, "max": 600, "default": 30, "step": 5, "suffix": "Secs", "command": { "app_command": 4, "args": ["cWork"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "slider", "title": "Rest (or Switch)", "min": 0, "max": 300, "default": 15, "step": 5, "suffix": "Secs", "command": { "app_command": 4, "args": ["cRest"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "slider", "title": "Rounds in a Set", "min": 1, "max": 30, "default": 6, "step": 1, "suffix": "", "command": { "app_command": 4, "args": ["cRounds"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "slider", "title": "Sets", "min": 1, "max": 10, "default": 2, "step": 1, "suffix": "", "command": { "app_command": 4, "args": ["cSets"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "slider", "title": "Rest Between Sets", "min": 0, "max": 600, "default": 60, "step": 15, "suffix": "Secs", "command": { "app_command": 4, "args": ["cSetRest"] }, "visibleWhen": { "arg": "cSets", "notEquals": 1 } },
        { "type": "slider", "title": "Cool-Down", "min": 0, "max": 600, "default": 60, "step": 15, "suffix": "Secs", "command": { "app_command": 4, "args": ["cCooldown"] }, "visibleWhen": { "arg": "cUsed", "equals": 1 } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "The exercises are taken in turn, one per round, and start again from the first when there are more rounds than exercises. Name them in the language of the voice: they are said as written." } ] }
      ]
    },
    { "type": "statusPanel", "title": "This Week", "source": "week" },
    { "type": "borderButton", "label": "CLEAR THE WEEK AND THE STREAKS", "confirm": { "title": "Clear everything?", "text": "The week's minutes, the streaks and the totals go back to nothing.", "ok": "Clear", "cancel": "Keep" }, "command": { "app_command": 6 } },
    {
      "type": "richTextBlock",
      "title": "On Pixlpal",
      "blocks": [
        { "type": "bullet", "text": "Choosing: turn the knob, click to start, hold for the week's chart." },
        { "type": "bullet", "text": "During a workout or focus: click to pause or go on, two clicks to skip to the next part, hold to stop. What was done still counts." },
        { "type": "bullet", "text": "The move streak counts days with a workout finished (or most of one); the focus streak, days with a focus session finished." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Started on Pixlpal" },
    { "when": { "app_command": 3 }, "text": "Stopped" },
    { "when": { "app_command": 6 }, "text": "Cleared" },
    { "when": { "app_command": 0, "response": 0 }, "text": "Open Workout & Focus on Pixlpal first" },
    { "when": { "app_command": 1, "response": 0 }, "text": "Open Workout & Focus on Pixlpal first" },
    { "when": { "app_command": 4, "response": 0 }, "text": "Name that workout's exercises first" },
    { "when": { "app_command": 5, "response": 0 }, "text": "Too long, or no exercise named" }
  ]
})json";

#endif
