/**
 * @file bru_Mobile_Ui.h
 * @brief Brush Buddy's phone UI {19,13}, for parents.
 *
 *   0 {"minutes": 1-3}   1 {"cues": 0/1}   2 {"backing": 0 quiet, 1 ticks, 2 music}   3 {} start the charts again
 */
#ifndef BRU_MOBILE_UI_H
#define BRU_MOBILE_UI_H

static const char BRU_UI_MANIFEST[] = R"json({
  "appID": "19/13",
  "name": "Brush Buddy",
  "about": "A tooth-brushing timer for children of 3 to 10. Buddy shows which part of the mouth to brush, top left, top right, bottom left and bottom right, with a cue at each change, music while they brush and a star at the end. Mornings and evenings are kept on a chart for the week.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char BRU_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "Brushing This Week", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "radioGroup", "title": "Brushing Time", "default": 2,
      "options": [
        { "label": "1 minute (the youngest)", "value": 1 },
        { "label": "2 minutes (Recommended)", "value": 2 },
        { "label": "3 minutes", "value": 3 }
      ],
      "command": { "app_command": 0, "args": ["minutes"] }
    },
    { "type": "switch", "title": "Spoken Cues", "subtitle": "\"Now the top right!\" at each change", "default": true, "command": { "app_command": 1, "args": ["cues"] } },
    {
      "type": "radioGroup", "title": "While Brushing", "default": 2,
      "options": [
        { "label": "A happy tune", "value": 2 },
        { "label": "A soft tick each second", "value": 1 },
        { "label": "Quiet (only the cues)", "value": 0 }
      ],
      "command": { "app_command": 2, "args": ["backing"] }
    },
    {
      "type": "section", "id": "how", "title": "How It Works", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "The brushing time is split into four equal parts: top left, top right, bottom left and bottom right. Buddy's mouth shows the part to brush with a toothbrush scrubbing on it, the teeth already brushed sparkle, and a chime (and a spoken cue) says when to move on. The mouth is shown like a mirror: left on the screen is your child's left." },
          { "type": "bullet", "text": "A brush before 3 pm counts as the morning's, after it as the evening's." },
          { "type": "bullet", "text": "A star for the morning brush and one for the evening brush, and a bonus star when both are done the same day. Brushing again the same morning or evening is cheered but earns no more stars." },
          { "type": "bullet", "text": "My Week shows a sun for each morning and a moon for each evening brushed, and how many days in a row had both." },
          { "type": "note", "text": "On Pixlpal: turn the knob to choose Brush or My Week and press. While brushing, press to pause and hold to stop. Hold at the menu to change who is brushing. Children, stars, sounds and speaking are set in Kids Learning. Brushing doesn't count toward the daily time limit, and works at bedtime." }
        ] },
        { "type": "borderButton", "label": "START THE CHARTS AGAIN", "confirm": "Clear every child's brushing chart and streak? Stars already earned are kept.", "command": { "app_command": 3 } }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Charts cleared" }
  ]
})json";

#endif
