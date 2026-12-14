/**
 * @file ngd_Mobile_Ui.h
 * @brief Number Garden's phone UI {19,17}, for parents.
 *
 *   0 {"startLevel": 0-4 | 255 by age}
 *   1 {"aCount" | "aMore" | "aAdd" | "aTake" | "aAdd20": 0/1} (the last one on can't go off)
 *   2 {} levels and progress start again (the gardens are kept)   3 {} every child's garden starts again
 */
#ifndef NGD_MOBILE_UI_H
#define NGD_MOBILE_UI_H

static const char NGD_UI_MANIFEST[] = R"json({
  "appID": "19/17",
  "name": "Number Garden",
  "about": "For children of 3 to 8: counting and first sums, answered with the knob from three choices. Every right answer makes your child's own garden grow, and it grows a little more each day they come back. Count to 10, most and fewest, adding and taking away within 10, and adding to 20; the level follows how your child does.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char NGD_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Count: how many, up to 10", "value": 0 },
            { "label": "2. More: which has the most or fewest", "value": 1 },
            { "label": "3. Add: sums up to 10", "value": 2 },
            { "label": "4. Take away: within 10", "value": 3 },
            { "label": "5. Add to 20: across ten", "value": 4 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 4 starts with Count, 5 with More, 6 with Add, 7 with Take Away, 8 and up with Add to 20. A round is 8 questions: 7 right first time moves a child on to the next activity, 3 or fewer back to the one before." } ] }
      ]
    },
    {
      "type": "section", "id": "activities", "title": "Activities", "widgets": [
        { "type": "switch", "title": "Count", "default": true, "command": { "app_command": 1, "args": ["aCount"] } },
        { "type": "switch", "title": "More", "default": true, "command": { "app_command": 1, "args": ["aMore"] } },
        { "type": "switch", "title": "Add", "default": true, "command": { "app_command": 1, "args": ["aAdd"] } },
        { "type": "switch", "title": "Take Away", "default": true, "command": { "app_command": 1, "args": ["aTake"] } },
        { "type": "switch", "title": "Add to 20", "default": true, "command": { "app_command": 1, "args": ["aAdd20"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Activities turned off are skipped on Pixlpal and in the levels. One always stays on." } ] }
      ]
    },
    {
      "type": "section", "id": "how", "title": "How to Play", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Pixlpal asks a question, out loud when speaking is on in Kids Learning: how many bees, which group has the most, or a sum with the things to count shown. Turn the knob to the answer and press. A wrong answer gets another try; after two, Pixlpal shows the answer." },
          { "type": "paragraph", "text": "Each right answer plants a seed or makes a plant grow in your child's own garden. Plants that are still growing grow once more each new day your child plays. When all 20 flowers bloom, your child earns 5 extra stars and a new garden is ready to plant." },
          { "type": "bullet", "text": "Press twice to hear the question again. Hold the knob to go back; on the menu, hold to change who is playing." },
          { "type": "bullet", "text": "Trains counting, comparing amounts, and adding and taking away, with pictures for the youngest and ten-frames for adding to 20." },
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. Spoken questions use Google's text to speech." }
        ] }
      ]
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "START PROGRESS AGAIN", "confirm": "Start every child's levels and scores again? Their gardens are kept.", "command": { "app_command": 2 } },
        { "type": "borderButton", "label": "NEW GARDENS", "confirm": "Clear every child's garden? The flowers they grew are gone.", "command": { "app_command": 3 } }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Progress reset" },
    { "when": { "app_command": 3 }, "text": "New gardens ready" }
  ]
})json";

#endif
