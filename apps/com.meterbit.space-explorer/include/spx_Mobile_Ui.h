/**
 * @file spx_Mobile_Ui.h
 * @brief Space Explorer's phone UI {19,20}, for parents.
 *
 *   0 {"startLevel": 0-2 | 255 by age}   1 {"countdown": 3, 5 or 10}   2 {} levels, progress and trips start again
 */
#ifndef SPX_MOBILE_UI_H
#define SPX_MOBILE_UI_H

static const char SPX_UI_MANIFEST[] = R"json({
  "appID": "19/20",
  "name": "Space Explorer",
  "about": "For children of 5 to 12: fly through the solar system with the knob, from the Sun to Neptune and Halley's Comet, with simple, true facts about each one read aloud. Then a space quiz at three levels, and rocket trips with a countdown that tell how long real spacecraft took to get there.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char SPX_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "richTextBlock", "title": "How to Play",
      "blocks": [
        { "type": "paragraph", "text": "Explore: turn the knob to fly from the Sun out past the planets to Halley's Comet. Each one shows how big it is next to Earth, how long its day and year are, its moons and how hot or cold it is. Press for fun facts. Pixlpal reads them out." },
        { "type": "paragraph", "text": "Quiz: rounds of 8 questions. Which planet is this? Which is the biggest? Which one has rings? Turn to choose, press to pick. Every right answer earns a star." },
        { "type": "paragraph", "text": "Rocket Trip: choose where to fly, watch the countdown and blast off. On arrival, Pixlpal tells how long real spacecraft took to get there. Each new place visited earns 2 stars." },
        { "type": "note", "text": "Press twice to hear it again. Hold the knob to go back." }
      ]
    },
    {
      "type": "section", "id": "level", "title": "Levels", "widgets": [
        {
          "type": "radioGroup", "title": "Start At", "default": 255,
          "options": [
            { "label": "Right for their age (Recommended)", "value": 255 },
            { "label": "1. Rookie: the Sun, Earth, the Moon, Mars, Jupiter and Saturn", "value": 0 },
            { "label": "2. Astronaut: all eight planets, biggest and smallest", "value": 1 },
            { "label": "3. Commander: the comet, moons, winds and facts", "value": 2 }
          ],
          "command": { "app_command": 0, "args": ["startLevel"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Choosing a level starts every child again from it. By age: 5 to 7 start as Rookies, 8 and 9 as Astronauts, 10 and up as Commanders. 7 right out of 8 moves a child up a level, 3 or fewer back down." } ] }
      ]
    },
    {
      "type": "radioGroup", "title": "Rocket Countdown", "default": 5,
      "options": [
        { "label": "From 10", "value": 10 },
        { "label": "From 5", "value": 5 },
        { "label": "From 3", "value": 3 }
      ],
      "command": { "app_command": 1, "args": ["countdown"] }
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "START PROGRESS AGAIN", "confirm": "Start every child's levels, progress and rocket trips again?", "command": { "app_command": 2 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "The planets are drawn bigger or smaller to fit the screen, not to scale: the Sun is really 109 times as wide as Earth. The facts use the well-known figures; moons are given as \"more than\" because new small ones are still being found. Pixlpal speaks in English, using Google's text to speech." },
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning, and count for every kids app. With speaking off, everything is shown on the screen instead." }
        ] }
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
