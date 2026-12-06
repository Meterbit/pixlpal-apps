/**
 * @file qmt_Mobile_Ui.h
 * @brief Quiet Meter's phone page {21,1} (rendered by the Pixlpal phone app, format 2).
 *
 * Commands (quietMeter.cpp):
 *   0 {"limit": 40-90}      the level (dB) above which it is too loud
 *   1 {"after": 10-300}     seconds above the limit before Pixlpal nudges
 *   2 {"chime": 0|1}        a soft chime with the nudge
 *   3 {"trim": -15..15}     calibration, dB added to what the microphones measure
 *   4 {"big": 0|1}          the large view (the level and the light only)
 *   5 {}                    start today's figures again
 */
#ifndef QMT_MOBILE_UI_H
#define QMT_MOBILE_UI_H

static const char QMT_UI_MANIFEST[] = R"json({
  "appID": "21/1",
  "name": "Quiet Meter",
  "about": "A sound-level light for open offices, libraries and classrooms: green while it's calm, amber as it rises, red when it's too loud, with a gentle nudge after a minute above the limit. It also shows the last ten minutes and today's quietest and loudest hours. It only measures loudness: nothing is recorded or sent.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char QMT_UI_API[] = R"json({
  "widgets": [
    { "type": "image", "src": "asset:quietMeter.png", "height": 64, "alt": "Quiet Meter" },
    { "type": "statusPanel", "title": "The Room Now", "source": "now" },
    { "type": "slider", "title": "Too Loud Above", "min": 40, "max": 90, "default": 60, "suffix": " dB", "command": { "app_command": 0, "args": ["limit"] } },
    { "type": "slider", "title": "Nudge After", "min": 10, "max": 300, "step": 10, "default": 60, "suffix": " s", "command": { "app_command": 1, "args": ["after"] } },
    { "type": "switch", "title": "A Soft Chime with the Nudge", "default": true, "command": { "app_command": 2, "args": ["chime"] } },
    { "type": "switch", "title": "Large View (Level and Light Only)", "default": false, "command": { "app_command": 4, "args": ["big"] } },
    {
      "type": "section",
      "id": "calibrate",
      "title": "Calibration",
      "collapsed": true,
      "widgets": [
        { "type": "slider", "title": "Adjust the Reading", "min": -15, "max": 15, "default": 0, "suffix": " dB", "command": { "app_command": 3, "args": ["trim"] } },
        { "type": "richTextBlock", "blocks": [
          { "type": "note", "text": "Readings are approximate (unweighted, from the microphones' published sensitivity). If you have a sound level meter or a phone app you trust, hold them side by side and adjust until they agree." }
        ] },
        { "type": "borderButton", "label": "START TODAY'S FIGURES AGAIN", "command": { "app_command": 5 } }
      ]
    },
    {
      "type": "richTextBlock",
      "title": "How It Reads",
      "blocks": [
        { "type": "bullet", "text": "Green: below the limit by 5 dB or more. Amber: within 5 dB of it. Red: above it." },
        { "type": "bullet", "text": "The level moves slowly (over about a second) so a dropped pen or a door doesn't count. A nudge comes only after the room has stayed above the limit for the time set." },
        { "type": "bullet", "text": "As a guide: a quiet library is about 40 dB, a calm office 50, conversation 60, a busy open office 65 to 70." },
        { "type": "bullet", "text": "On Pixlpal, turn the knob to change the limit, click for the large view." },
        { "type": "note", "text": "Quiet Meter only measures how loud it is. Nothing is recorded, kept or sent." }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Limit saved" },
    { "when": { "app_command": 3 }, "text": "Calibration saved" },
    { "when": { "app_command": 5 }, "text": "Today's figures start again" },
    { "when": { "app_command": 5, "response": 0 }, "text": "Open Quiet Meter on Pixlpal first" }
  ]
})json";

#endif
