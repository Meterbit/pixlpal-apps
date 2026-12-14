/**
 * @file anq_Mobile_Ui.h
 * @brief Animal Quiz's phone UI {19,18}, for parents.
 *
 *   0 {"startLevel": 0-3 | 255 by age}
 *   1 {"aFind" | "aSays" | "aName" | "aHome": 0/1} (the last one on can't go off)
 *   2 {} levels and progress start again
 */
#ifndef ANQ_MOBILE_UI_H
#define ANQ_MOBILE_UI_H

static const char ANQ_UI_MANIFEST[] = R"json({
  "appID": "19/18",
  "name": "Animal Quiz",
  "about": "For children of 3 to 8: 22 animals in bright pixel art. Find the animal Pixlpal names, guess who says Moo, read the animal's name, and match each one to where it lives, choosing with the knob from three. Rounds of 8 earn stars, and the level follows how your child does.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char ANQ_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Find It: the animal named", "value": 0 },
            { "label": "2. Who Says: the animal that makes a noise", "value": 1 },
            { "label": "3. Name It: read the animal's name", "value": 2 },
            { "label": "4. Homes: where it lives", "value": 3 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 4 starts with Find It, 5 with Who Says, 6 and 7 with Name It, 8 and up with Homes. A round is 8 questions: 7 right first time moves a child on to the next activity, 3 or fewer back to the one before." } ] }
      ]
    },
    {
      "type": "section", "id": "activities", "title": "Activities", "widgets": [
        { "type": "switch", "title": "Find It", "default": true, "command": { "app_command": 1, "args": ["aFind"] } },
        { "type": "switch", "title": "Who Says", "default": true, "command": { "app_command": 1, "args": ["aSays"] } },
        { "type": "switch", "title": "Name It", "default": true, "command": { "app_command": 1, "args": ["aName"] } },
        { "type": "switch", "title": "Homes", "default": true, "command": { "app_command": 1, "args": ["aHome"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Activities turned off are skipped on Pixlpal and in the levels. One always stays on. Find It and Who Says need speaking on in Kids Learning for children who can't read yet; without it, the words are only shown." } ] }
      ]
    },
    {
      "type": "section", "id": "how", "title": "How to Play", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Pixlpal asks a question, out loud when speaking is on: where is the cow, who says Moo, what animal is this, or where does it live. Turn the knob to an answer and press. A wrong answer gets another try; after two, Pixlpal shows and says the answer." },
          { "type": "paragraph", "text": "Pixlpal's speaker plays notes, not real animal noises, so a little tune plays and then the noise is said: \"Moo!\", \"Quack quack!\"." },
          { "type": "bullet", "text": "Press twice to hear the question again. Hold the knob to go back; on the menu, hold to change who is playing." },
          { "type": "bullet", "text": "Teaches animal names, the noises they make and where they live (farm, woods, jungle, savanna, pond, sea, ice, our homes), and early reading." },
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. Spoken words use Google's text to speech." }
        ] },
        { "type": "borderButton", "label": "START PROGRESS AGAIN", "confirm": "Start every child's levels and progress again?", "command": { "app_command": 2 } }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Progress reset" }
  ]
})json";

#endif
