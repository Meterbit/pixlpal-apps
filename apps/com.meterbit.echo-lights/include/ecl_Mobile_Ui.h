/**
 * @file ecl_Mobile_Ui.h
 * @brief Echo Lights' phone UI {19,9}, for parents.
 *
 *   0 {"startLevel": 0-3 | 255 by age}   1 {"names": 0 nothing, 1 colours, 2 notes}   2 {} reset the best scores
 */
#ifndef ECL_MOBILE_UI_H
#define ECL_MOBILE_UI_H

static const char ECL_UI_MANIFEST[] = R"json({
  "appID": "19/9",
  "name": "Echo Lights",
  "about": "For children of 4 to 12: Pixlpal lights up pads that each sing a note, and your child repeats the pattern with the knob. One more light each round, faster at higher levels. It trains memory, attention and listening, and teaches colours and notes. Free Play turns the pads into an instrument.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char ECL_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Starter: 3 pads, slow", "value": 0 },
            { "label": "2. Classic: 4 pads", "value": 1 },
            { "label": "3. Quick: 4 pads, faster", "value": 2 },
            { "label": "4. Master: 6 pads, faster", "value": 3 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. Remembering 6 lights moves a child up from Starter, 9 from Classic and 10 from Quick; remembering 2 or fewer moves them down." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "Words on the Pads", "default": 1,
      "options": [
        { "label": "Colours (to learn colour words)", "value": 1 },
        { "label": "Notes (C, D, E, G, A)", "value": 2 },
        { "label": "Nothing", "value": 0 }
      ],
      "command": { "app_command": 1, "args": ["names"] }
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "RESET THE BEST SCORES", "confirm": "Start every child's best scores again?", "command": { "app_command": 2 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime and sounds are set in Kids Learning, and count for every kids app. With sounds off, the pads light without their notes." },
          { "type": "note", "text": "On Pixlpal: watch and listen, then turn the knob to move to a pad and press to tap it. Hold to go back. The pads go from low notes on the left to high on the right." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Best scores reset" }
  ]
})json";

#endif
