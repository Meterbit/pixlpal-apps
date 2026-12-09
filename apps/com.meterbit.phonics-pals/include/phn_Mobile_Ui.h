/**
 * @file phn_Mobile_Ui.h
 * @brief Phonics Pals' phone UI {19,12}, for parents.
 *
 *   0 {"startLevel": 0-3 | 255 by age}   1 {"letterCase": 0 capitals, 1 small, 2 capitals first}
 *   2 {"aLetters" | "aSounds" | "aSpell" | "aRead": 0/1} (the last one on can't go off)   3 {"voice": 0 UK, 1 US}
 *   4 {} progress starts again
 */
#ifndef PHN_MOBILE_UI_H
#define PHN_MOBILE_UI_H

static const char PHN_UI_MANIFEST[] = R"json({
  "appID": "19/12",
  "name": "Phonics Pals",
  "about": "For children of 3 to 7: Pixlpal says a letter or a word, and your child finds it with the knob. Letter shapes, first sounds with pictures, spelling three-letter words and reading words and sight words. The level follows how your child does.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char PHN_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Letters: find the letter", "value": 0 },
            { "label": "2. Sounds: what a word starts with", "value": 1 },
            { "label": "3. Spell: three-letter words", "value": 2 },
            { "label": "4. Read: words and sight words", "value": 3 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 3 and 4 start with Letters, 5 with Sounds, 6 with Spell, 7 with Read. A round is 8 questions: 7 right moves a child on to the next activity, 3 or fewer back to the one before." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "Letters", "default": 2,
      "options": [
        { "label": "Capitals first, then small letters (Recommended)", "value": 2 },
        { "label": "Capitals only (A B C)", "value": 0 },
        { "label": "Small letters only (a b c)", "value": 1 }
      ],
      "command": { "app_command": 1, "args": ["letterCase"] }
    },
    {
      "type": "section", "id": "activities", "title": "Activities", "widgets": [
        { "type": "switch", "title": "Letters", "default": true, "command": { "app_command": 2, "args": ["aLetters"] } },
        { "type": "switch", "title": "Sounds", "default": true, "command": { "app_command": 2, "args": ["aSounds"] } },
        { "type": "switch", "title": "Spell", "default": true, "command": { "app_command": 2, "args": ["aSpell"] } },
        { "type": "switch", "title": "Read", "default": true, "command": { "app_command": 2, "args": ["aRead"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Activities turned off are skipped on Pixlpal and in the levels. One always stays on." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "Voice", "default": 0,
      "options": [
        { "label": "English (UK)", "value": 0 },
        { "label": "English (US)", "value": 1 }
      ],
      "command": { "app_command": 3, "args": ["voice"] }
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "START PROGRESS AGAIN", "confirm": "Start every child's levels and progress again?", "command": { "app_command": 4 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Phonics Pals speaks English, whatever language Kids Learning is set to. Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. With speaking off, the letters and words to find are shown instead." },
          { "type": "note", "text": "On Pixlpal: turn the knob to choose, press to pick, press twice to hear the question again, hold to go back. A USB keyboard works too: arrows, Enter, Esc, Space to hear again, or type the letter." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Saved" },
    { "when": { "app_command": 4 }, "text": "Progress reset" }
  ]
})json";

#endif
