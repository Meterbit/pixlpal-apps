/**
 * @file slt_Mobile_Ui.h
 * @brief Sleep Trainer's phone UI {19,10}, for parents.
 *
 *   0 {"bedSchool","wakeSchool": "HH:MM"}   1 {"bedWeekend","wakeWeekend"}   2 {"nap": 0/1}   3 {"napStart": "HH:MM"}
 *   4 {"napMinutes": 15-180}   5 {"window": 0-60}   6 {"light": 0 off, 1 red, 2 amber}   7 {"lightLevel": 1-10}
 *   8 {"nightBrightness": 0-50 %}   9 {"lullaby": 0/1}   10 {"ambient": SND_AMB_...}   11 {"ambientLevel": 1-10}
 *   12 {"soundMinutes": 0 all night, 1-120}   13 {"speak": 0/1}   14 {"chime": 0/1}
 *   15 {} test the morning (20 s)   16 {} play the lullaby now   17 {} choose the child again on Pixlpal
 */
#ifndef SLT_MOBILE_UI_H
#define SLT_MOBILE_UI_H

static const char SLT_UI_MANIFEST[] = R"json({
  "appID": "19/10",
  "name": "Sleep Trainer",
  "about": "An \"OK to wake\" clock for children of 2 to 7. At night Pixlpal glows a dim red or amber with a sleeping moon scene, a sunrise shows when it's nearly time, and at wake time the sun comes up with a chime and a good morning. Staying in bed earns a star each morning.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char SLT_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "Tonight", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "times", "title": "Bed and Wake Times", "widgets": [
        { "type": "timeRange", "title": "School Nights (Sunday to Thursday)", "mode": "range", "fromLabel": "Bed", "toLabel": "OK to wake",
          "defaultFrom": "19:30", "defaultTo": "07:00", "command": { "app_command": 0, "args": ["bedSchool", "wakeSchool"] } },
        { "type": "timeRange", "title": "Weekend Nights (Friday and Saturday)", "mode": "range", "fromLabel": "Bed", "toLabel": "OK to wake",
          "defaultFrom": "20:00", "defaultTo": "07:30", "command": { "app_command": 1, "args": ["bedWeekend", "wakeWeekend"] } },
        {
          "type": "radioGroup", "title": "Nearly Time (a Sunrise Before Waking)", "default": 15,
          "options": [
            { "label": "None", "value": 0 },
            { "label": "5 minutes", "value": 5 },
            { "label": "10 minutes", "value": 10 },
            { "label": "15 minutes", "value": 15 },
            { "label": "30 minutes", "value": 30 }
          ],
          "command": { "app_command": 5, "args": ["window"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Bedtime can be from 4 pm to midnight and waking from 4 am to noon." } ] }
      ]
    },
    {
      "type": "section", "id": "nap", "title": "Nap", "collapsed": true, "widgets": [
        { "type": "switch", "title": "A Daily Nap", "default": false, "command": { "app_command": 2, "args": ["nap"] } },
        { "type": "timeRange", "title": "Nap Starts", "mode": "single", "fromLabel": "At", "defaultFrom": "13:00",
          "command": { "app_command": 3, "args": ["napStart"] }, "visibleWhen": { "arg": "nap", "equals": 1 } },
        {
          "type": "radioGroup", "title": "Nap Length", "default": 60,
          "options": [
            { "label": "30 minutes", "value": 30 },
            { "label": "45 minutes", "value": 45 },
            { "label": "1 hour", "value": 60 },
            { "label": "1 hour 30", "value": 90 },
            { "label": "2 hours", "value": 120 }
          ],
          "command": { "app_command": 4, "args": ["napMinutes"] }, "visibleWhen": { "arg": "nap", "equals": 1 }
        }
      ]
    },
    {
      "type": "section", "id": "night", "title": "Night Light", "widgets": [
        {
          "type": "radioGroup", "title": "Colour", "default": 2,
          "options": [
            { "label": "Amber", "value": 2 },
            { "label": "Red (the least waking)", "value": 1 },
            { "label": "Off (only a faint moon)", "value": 0 }
          ],
          "command": { "app_command": 6, "args": ["light"] }
        },
        { "type": "slider", "title": "Glow", "min": 1, "max": 10, "default": 3, "command": { "app_command": 7, "args": ["lightLevel"] } },
        {
          "type": "radioGroup", "title": "Panel Brightness at Night", "default": 10,
          "options": [
            { "label": "5 %", "value": 5 },
            { "label": "10 % (Recommended)", "value": 10 },
            { "label": "20 %", "value": 20 },
            { "label": "30 %", "value": 30 },
            { "label": "Leave it as it is", "value": 0 }
          ],
          "command": { "app_command": 8, "args": ["nightBrightness"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Your own brightness comes back in the day and when you close the app, and after a power cut. Turning the knob does nothing in this app." } ] }
      ]
    },
    {
      "type": "section", "id": "bedtime", "title": "Bedtime Sounds", "widgets": [
        { "type": "switch", "title": "Brahms' Lullaby at Bedtime", "default": true, "command": { "app_command": 9, "args": ["lullaby"] } },
        {
          "type": "radioGroup", "title": "Calm Sound", "default": 6,
          "options": [
            { "label": "The sea", "value": 6 },
            { "label": "Rain", "value": 1 },
            { "label": "White noise", "value": 5 },
            { "label": "Pink noise", "value": 4 },
            { "label": "Brown noise", "value": 3 },
            { "label": "None", "value": 0 }
          ],
          "command": { "app_command": 10, "args": ["ambient"] }
        },
        { "type": "slider", "title": "Sound Level", "min": 1, "max": 10, "default": 3, "command": { "app_command": 11, "args": ["ambientLevel"] }, "visibleWhen": { "arg": "ambient", "notEquals": 0 } },
        {
          "type": "radioGroup", "title": "Plays For", "default": 30,
          "options": [
            { "label": "15 minutes", "value": 15 },
            { "label": "30 minutes", "value": 30 },
            { "label": "1 hour", "value": 60 },
            { "label": "All night (until the sunrise)", "value": 0 }
          ],
          "command": { "app_command": 12, "args": ["soundMinutes"] }, "visibleWhen": { "arg": "ambient", "notEquals": 0 }
        },
        { "type": "borderButton", "label": "PLAY THE LULLABY NOW", "command": { "app_command": 16 } }
      ]
    },
    {
      "type": "section", "id": "morning", "title": "Morning", "widgets": [
        { "type": "switch", "title": "Music-Box Chime at Wake Time", "default": true, "command": { "app_command": 14, "args": ["chime"] } },
        { "type": "switch", "title": "Say \"Good Morning\" With Their Name", "default": true, "command": { "app_command": 13, "args": ["speak"] } },
        { "type": "borderButton", "label": "TEST THE MORNING", "command": { "app_command": 15 } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Shows the good-morning screen for 20 seconds, with its chime. No star is given." } ] }
      ]
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "CHOOSE THE CHILD AGAIN", "command": { "app_command": 17 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "With more than one child in Kids Learning, Pixlpal asks once who sleeps in this room. Stars go to that child, and count in every kids app. Speaking and the child's name follow Kids Learning's settings." },
          { "type": "note", "text": "On Pixlpal: press the knob in the morning for the star; at night a press shows that it's still sleeping time. Hold the knob for a summary of tonight's settings. Time in this app doesn't count toward the daily limit." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Saved" },
    { "when": { "app_command": 15 }, "text": "Good morning! (20 seconds)" },
    { "when": { "app_command": 16 }, "text": "Playing the lullaby" },
    { "when": { "app_command": 17 }, "text": "Choose on Pixlpal" }
  ]
})json";

#endif
