/**
 * @file pet_Mobile_Ui.h
 * @brief Pixel Pet's phone UI {19,11}, for parents.
 *
 *   0 {"child": 0-2} the pet below   1 {"petName": "..."}   2 {"petColour": 0-4}   3 {"perTreat": 1-5}   4 {} a new egg
 */
#ifndef PET_MOBILE_UI_H
#define PET_MOBILE_UI_H

static const char PET_UI_MANIFEST[] = R"json({
  "appID": "19/11",
  "name": "Pixel Pet",
  "about": "For children of 5 to 10: each child hatches their own little pet and looks after it with the knob. Feed it, play catch-the-stars, give it a bath and put it to bed. Its needs go down slowly over the day, but it never gets ill or runs away. Stars earned in the other kids apps become treats.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char PET_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "The Pets", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "section", "id": "pet", "title": "Name and Colour", "widgets": [
        {
          "type": "radioGroup", "title": "Whose Pet", "default": 0,
          "options": [
            { "label": "Child 1's pet", "value": 0 },
            { "label": "Child 2's pet", "value": 1 },
            { "label": "Child 3's pet", "value": 2 }
          ],
          "command": { "app_command": 0, "args": ["child"] }
        },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Children are numbered as in Kids Learning; the list above shows who is who." } ] },
        { "type": "textField", "title": "Pet's Name", "emptyHint": "Up to 11 letters", "filledHint": "Change the name", "command": { "app_command": 1, "args": ["petName"] } },
        {
          "type": "radioGroup", "title": "Colour", "default": 0,
          "options": [
            { "label": "Mint", "value": 0 },
            { "label": "Peach", "value": 1 },
            { "label": "Sky", "value": 2 },
            { "label": "Lilac", "value": 3 },
            { "label": "Sunny", "value": 4 }
          ],
          "command": { "app_command": 2, "args": ["petColour"] }
        }
      ]
    },
    {
      "type": "section", "id": "treats", "title": "Treats", "widgets": [
        { "type": "slider", "title": "Stars for One Treat", "min": 1, "max": 5, "step": 1, "default": 1, "command": { "app_command": 3, "args": ["perTreat"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Stars earned in the other kids apps since the last visit become treats (up to 30 waiting). The stars themselves are kept. Everyday food is always free." } ] }
      ]
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "START A NEW EGG", "confirm": "Start this child's pet again from an egg? Its name, colour and treats are kept.", "command": { "app_command": 4 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "The pet grows from a baby to young after a day and some care, and to grown-up after four days and lots of care. Left alone it only gets hungry, bored, grubby or sleepy." },
          { "type": "paragraph", "text": "Children, the daily time limit, bedtime and sounds are set in Kids Learning, and count for every kids app. At bedtime the pet is asleep." },
          { "type": "note", "text": "On Pixlpal: turn the knob to choose Feed, Play, Wash, Sleep or Info, and press. In the game, turn to move and catch the falling stars. Hold to go back." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 1 }, "text": "Name saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Saved" },
    { "when": { "app_command": 4 }, "text": "A new egg is waiting" }
  ]
})json";

#endif
