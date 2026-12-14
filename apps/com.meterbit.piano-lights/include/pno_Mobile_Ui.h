/**
 * @file pno_Mobile_Ui.h
 * @brief Piano Lights' phone UI {19,21}, for parents.
 *
 *   0 {"labels": 0 automatic, 1 notes, 2 letters, 3 nothing}   1 {"sound": 0 piano, 1 bells, 2 robot, 3 bird}
 *   2 {"easyKnob": 0|1}   3 {"slow": 0|1}   4 {} reset the stars for songs and the echo bests
 */
#ifndef PNO_MOBILE_UI_H
#define PNO_MOBILE_UI_H

static const char PNO_UI_MANIFEST[] = R"json({
  "appID": "19/21",
  "name": "Piano Lights",
  "about": "For children of 4 to 12: a light-up piano of two octaves. Each key glows in its own colour as it plays. Free Play with four sounds, Learn a Song (the next note falls onto its key and waits for your child) and Echo (copy a short tune). Plays from the knob or a USB computer keyboard.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char PNO_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "richTextBlock", "title": "How to Play", "blocks": [
        { "type": "paragraph", "text": "Plug a USB computer keyboard into Pixlpal and the letter keys become piano keys, as on most computer pianos. Without a keyboard, the knob plays: turn it to move along the keys and press to play." },
        { "type": "bullet", "text": "Bottom letter row: Z X C V B N M play C D E F G A B. S D G H J are the black keys between them." },
        { "type": "bullet", "text": "Top letter row: Q W E R T Y U I play the next octave, C up to the high C. 2 3 5 6 7 are its black keys." },
        { "type": "bullet", "text": "Enter or Space is a press of the knob, Esc goes back, and the arrow keys move like turning the knob. Tab changes the sound in Free Play and plays the song first in Learn a Song." },
        { "type": "bullet", "text": "Free Play: each note rises as a light, as long as the key is held. A double press of the knob changes the sound: piano, bells, robot or bird." },
        { "type": "bullet", "text": "Learn a Song: the notes of the song fall onto their keys. The next one glows and waits until your child plays it, so there is no hurry. Up to 3 stars for each song, for few wrong keys." },
        { "type": "bullet", "text": "Echo: Pixlpal plays a short tune with its keys lighting up, and your child plays it back. The tunes grow longer, and there are 3 tries." },
        { "type": "note", "text": "The songs are traditional tunes: Hot Cross Buns, Mary Had a Little Lamb, Twinkle Twinkle Little Star, London Bridge, Frere Jacques and Ode to Joy." }
      ]
    },
    {
      "type": "radioGroup", "title": "Words on the Keys", "default": 0,
      "options": [
        { "label": "Automatic: letters with a keyboard, notes without (Recommended)", "value": 0 },
        { "label": "Note names (C, D, E...)", "value": 1 },
        { "label": "Keyboard letters (Z, X, C...)", "value": 2 },
        { "label": "Nothing, just the colours", "value": 3 }
      ],
      "command": { "app_command": 0, "args": ["labels"] }
    },
    {
      "type": "radioGroup", "title": "Free Play Sound", "default": 0,
      "options": [
        { "label": "Piano", "value": 0 },
        { "label": "Bells", "value": 1 },
        { "label": "Robot", "value": 2 },
        { "label": "Bird", "value": 3 }
      ],
      "command": { "app_command": 1, "args": ["sound"] }
    },
    {
      "type": "section", "id": "help", "title": "For Younger Children", "widgets": [
        { "type": "switch", "title": "Easy Knob in Songs", "default": 0, "command": { "app_command": 2, "args": ["easyKnob"] } },
        { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "With Easy Knob, the knob moves to the next note of the song by itself, so a small child only presses to play the tune." } ] },
        { "type": "switch", "title": "Play Songs and Tunes Slowly", "default": 0, "command": { "app_command": 3, "args": ["slow"] } }
      ]
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "RESET SONG STARS AND ECHO BESTS", "confirm": "Start every child's song stars and Echo bests again? Stars already earned in Kids Learning stay.", "command": { "app_command": 4 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime and sounds are set in Kids Learning, and count for every kids app. With sounds off there, the keys light up without their notes." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Saved" },
    { "when": { "app_command": 4 }, "text": "Reset" }
  ]
})json";

#endif
