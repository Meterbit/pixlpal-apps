/**
 * @file flx_Mobile_Ui.h
 * @brief Flag Explorer's phone UI {19,19}, for parents.
 *
 *   0 {"startLevel": 0-2 | 255 by age}   1 {"continent": 0-5 | 255 all}   2 {"questions": 0 mixed, 1 flag to name,
 *   2 name to flag}   3 {} passports and progress start again
 */
#ifndef FLX_MOBILE_UI_H
#define FLX_MOBILE_UI_H

static const char FLX_UI_MANIFEST[] = R"json({
  "appID": "19/19",
  "name": "Flag Explorer",
  "about": "For children of 5 to 12: explore the flags of 87 countries, continent by continent, with their capitals and a fun fact, then play the flag quiz to collect flags in a passport. Three levels, from famous flags to harder ones. It teaches flags, countries, capitals and where they are in the world.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char FLX_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "richTextBlock", "title": "How to Play",
      "blocks": [
        { "type": "paragraph", "text": "Explore: turn the knob to go from country to country. Each one shows its flag, its name, its capital and a fun fact, and Pixlpal reads them out. Press to jump to the next continent." },
        { "type": "paragraph", "text": "Quiz: rounds of 8 questions. Find a country's name from its flag, its flag from its name, and at the higher levels its capital. Turn to choose, press to pick. Every right answer earns a star." },
        { "type": "paragraph", "text": "Passport: a country answered right first time gets a stamp. Turn through the passport to see every flag collected." },
        { "type": "note", "text": "Press twice to hear it again. Hold the knob to go back." }
      ]
    },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Famous: the best-known flags", "value": 0 },
            { "label": "2. Explorer: more countries, trickier choices", "value": 1 },
            { "label": "3. Expert: every country, and capitals", "value": 2 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 5 to 7 start with Famous, 8 and 9 with Explorer, 10 and up with Expert. 7 right out of 8 moves a child up a level, 3 or fewer back down." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "Continent", "default": 255,
      "options": [
        { "label": "The whole world", "value": 255 },
        { "label": "Africa", "value": 0 },
        { "label": "Asia", "value": 1 },
        { "label": "Europe", "value": 2 },
        { "label": "North America", "value": 3 },
        { "label": "South America", "value": 4 },
        { "label": "Oceania", "value": 5 }
      ],
      "command": { "app_command": 1, "args": ["continent"] }
    },
    {
      "type": "radioGroup", "title": "Quiz Questions", "default": 0,
      "options": [
        { "label": "A mix (Recommended)", "value": 0 },
        { "label": "Name the flag", "value": 1 },
        { "label": "Find the flag", "value": 2 }
      ],
      "command": { "app_command": 2, "args": ["questions"] }
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "START PASSPORTS AGAIN", "confirm": "Empty every child's passport and start their levels again?", "command": { "app_command": 3 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "The flags are downloaded from the internet as they are needed, so Pixlpal needs to be online. Pixlpal speaks in English, using Google's text to speech." },
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. With speaking off, everything is shown on the screen instead." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Passports reset" }
  ]
})json";

#endif
