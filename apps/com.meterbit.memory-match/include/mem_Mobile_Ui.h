/**
 * @file mem_Mobile_Ui.h
 * @brief Memory Match's phone UI {19,16}, for parents.
 *
 *   0 {"startLevel": 0-4 | 255 by age}   1 {"peek": 0 never, 1 small grids, 2 always}
 *   2 {"tAnimals" | "tFruit" | "tVehicles" | "tShapes": 0/1} (the last one on can't go off)   3 {"twoPlayer": 0/1}
 *   4 {} the levels and best scores start again
 */
#ifndef MEM_MOBILE_UI_H
#define MEM_MOBILE_UI_H

static const char MEM_UI_MANIFEST[] = R"json({
  "appID": "19/16",
  "name": "Memory Match",
  "about": "For children of 3 to 10: the classic pairs game. Cards lie face down; your child turns two at a time with the knob and keeps the pairs that match. Fewer tries earn more stars, and the grid grows from 3 pairs to 12 as they get better. Animals, fruit, vehicles and shapes; two children can play together.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char MEM_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Starter: 3 pairs", "value": 0 },
            { "label": "2. Easy: 6 pairs", "value": 1 },
            { "label": "3. Medium: 8 pairs", "value": 2 },
            { "label": "4. Hard: 10 pairs", "value": 3 },
            { "label": "5. Master: 12 pairs", "value": 4 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 4 starts with 3 pairs, 5 with 6, 6 and 7 with 8, 8 and 9 with 10, 10 and up with 12. Finding every pair in up to 1.5 tries a pair (3 stars), or twice running in up to 2.5 (2 stars), moves a child up; more than 3 tries a pair moves them down." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "A Peek at the Start", "default": 1,
      "options": [
        { "label": "On the small grids (Recommended)", "value": 1 },
        { "label": "Always", "value": 2 },
        { "label": "Never", "value": 0 }
      ],
      "command": { "app_command": 1, "args": ["peek"] }
    },
    { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "With a peek, every card shows for a few seconds before they turn over: a gentle start for the youngest." } ] },
    {
      "type": "section", "id": "sets", "title": "Picture Sets", "widgets": [
        { "type": "switch", "title": "Animals", "default": true, "command": { "app_command": 2, "args": ["tAnimals"] } },
        { "type": "switch", "title": "Fruit", "default": true, "command": { "app_command": 2, "args": ["tFruit"] } },
        { "type": "switch", "title": "Vehicles", "default": true, "command": { "app_command": 2, "args": ["tVehicles"] } },
        { "type": "switch", "title": "Shapes", "default": true, "command": { "app_command": 2, "args": ["tShapes"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Sets turned off are skipped on Pixlpal. One always stays on." } ] }
      ]
    },
    { "type": "switch", "title": "Two Players", "default": true, "command": { "app_command": 3, "args": ["twoPlayer"] } },
    { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "With two or more children in Kids Learning, they can play together: they take turns, a pair found gives another go, and the most pairs wins. Each earns stars for their pairs. Play time counts for the child who started the game." } ] },
    {
      "type": "section", "id": "more", "title": "How to Play", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Pick a picture set on Pixlpal. Turn the knob to move between the cards, and press to turn one over. Turn over two: if they match, they stay up and Pixlpal says what they are; if not, look closely before they turn back. Find every pair in as few tries as you can." },
          { "type": "bullet", "text": "Hold the knob to go back to the menu; on the menu, hold to change who is playing." },
          { "type": "bullet", "text": "Trains memory, attention and concentration, and teaches the names of animals, fruit, vehicles and shapes." },
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. Spoken words use Google's text to speech." }
        ] },
        { "type": "borderButton", "label": "START PROGRESS AGAIN", "confirm": "Start every child's levels and best scores again?", "command": { "app_command": 4 } }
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
