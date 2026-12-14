/**
 * @file sty_Mobile_Ui.h
 * @brief Story Spinner's phone UI {19,15}, for parents.
 *
 *   0 {"band": 255 by age, 0 little ones, 1 bigger children}   1 {"speak": 0/1}   2 {"storyMinutes": 0 off, 1-3}
 */
#ifndef STY_MOBILE_UI_H
#define STY_MOBILE_UI_H

static const char STY_UI_MANIFEST[] = R"json({
  "appID": "19/15",
  "name": "Story Spinner",
  "about": "For children of 3 to 10: spin three reels, who, where and what, and Pixlpal makes the start of a story, such as \"Once upon a time, a sleepy dragon under the sea found a golden key\", reads it aloud, and gives your child a minute or more to tell the rest. Builds imagination, speaking and storytelling.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char STY_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "Stories", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "radioGroup", "title": "Words", "default": 255,
      "options": [
        { "label": "Right for their age (Recommended)", "value": 255 },
        { "label": "Little ones (3 to 6): \"a sleepy dragon\"", "value": 0 },
        { "label": "Bigger children (7 to 10): \"a dragon who was scared of the dark\"", "value": 1 }
      ],
      "command": { "app_command": 0, "args": ["band"] }
    },
    { "type": "switch", "title": "Read the Story Aloud", "subtitle": "When speaking is on in Kids Learning", "default": true, "command": { "app_command": 1, "args": ["speak"] } },
    {
      "type": "radioGroup", "title": "Story Time", "default": 1,
      "options": [
        { "label": "1 minute to tell the story", "value": 1 },
        { "label": "2 minutes", "value": 2 },
        { "label": "3 minutes", "value": 3 },
        { "label": "Off (just spin)", "value": 0 }
      ],
      "command": { "app_command": 2, "args": ["storyMinutes"] }
    },
    {
      "type": "section", "id": "how", "title": "How It Works", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Three reels spin and stop on a character, a place and a thing, each with a little picture. Pixlpal puts them together into the first line of a story and reads it out. Then it's your child's turn: Story Time counts down while they tell what happens next, to you, a sibling or a toy. A star when the time is up." },
          { "type": "bullet", "text": "Press the knob to spin all three reels." },
          { "type": "bullet", "text": "Turn the knob to choose one reel, then press to spin only that one (to swap the dragon for a robot, say). Turn back to the start to choose all three again." },
          { "type": "bullet", "text": "Hold the knob to change who is playing, or with one child to clear the reels." },
          { "type": "note", "text": "Children, stars, the daily time limit, bedtime, sounds and speaking are set in Kids Learning and count for every kids app. Reading aloud uses Google's text to speech, so the story's words go to Google." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" }
  ]
})json";

#endif
