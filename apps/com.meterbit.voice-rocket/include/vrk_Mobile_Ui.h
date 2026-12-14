/**
 * @file vrk_Mobile_Ui.h
 * @brief Voice Rocket's phone UI {19,22}, for parents.
 *
 *   0 {"voice": 0 soft, 1 normal, 2 loud}   1 {"quietSeconds": 10|20|30|60}   2 {"speed": 0-2 | 255 by age}
 *   3 {} reset the bests
 */
#ifndef VRK_MOBILE_UI_H
#define VRK_MOBILE_UI_H

static const char VRK_UI_MANIFEST[] = R"json({
  "appID": "19/22",
  "name": "Voice Rocket",
  "about": "For children of 4 to 12: the louder your child sings, hums or shouts, the higher a pixel rocket flies. Launch it to space, steer it between clouds, or keep it landed with the calming Quiet Challenge. Pixlpal only measures how loud the room is: nothing is recorded or sent.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char VRK_UI_API[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "How They Are Doing", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    {
      "type": "richTextBlock", "title": "The Microphone", "blocks": [
        { "type": "note", "text": "Voice Rocket only measures how loud the room is, a few times a second. Nothing is recorded, kept or sent anywhere, and no words or voices can be made out from it. The red microphone light on Pixlpal shows while it listens, and listening stops when the app closes." }
      ]
    },
    {
      "type": "richTextBlock", "title": "How to Play", "blocks": [
        { "type": "paragraph", "text": "Each game starts with a moment of quiet while Pixlpal listens to the room, so the rocket follows your child's voice and not the background. The bar on the left shows how loud they are." },
        { "type": "bullet", "text": "Launch: make a big noise (sing, roar, cheer) for about 3 seconds to fill the rocket with power. It lifts off and climbs through the clouds to space, faster the louder your child is." },
        { "type": "bullet", "text": "Fly: louder takes the rocket up, quieter brings it down. Steer through the gaps between the clouds and catch the stars. A long humming note works best. Bumping a cloud does no harm." },
        { "type": "bullet", "text": "Quiet Challenge: keep the rocket on its pad by staying still and quiet, with a slow breathing circle to follow. Noise only pauses the count. Good for calming down." },
        { "type": "bullet", "text": "The knob: turn to choose, press to start, hold to go back." }
      ]
    },
    {
      "type": "radioGroup", "title": "How Loud to Fly", "default": 1,
      "options": [
        { "label": "A soft voice is enough (quiet homes, little voices)", "value": 0 },
        { "label": "Normal (Recommended)", "value": 1 },
        { "label": "It takes a big voice (noisy rooms)", "value": 2 }
      ],
      "command": { "app_command": 0, "args": ["voice"] }
    },
    {
      "type": "radioGroup", "title": "Quiet Challenge", "default": 20,
      "options": [
        { "label": "10 seconds", "value": 10 },
        { "label": "20 seconds", "value": 20 },
        { "label": "30 seconds", "value": 30 },
        { "label": "1 minute", "value": 60 }
      ],
      "command": { "app_command": 1, "args": ["quietSeconds"] }
    },
    {
      "type": "radioGroup", "title": "Fly Speed", "default": 255,
      "options": [
        { "label": "Right for their age (Recommended)", "value": 255 },
        { "label": "Gentle: slow, wide gaps", "value": 0 },
        { "label": "Steady", "value": 1 },
        { "label": "Quick: faster, narrower gaps", "value": 2 }
      ],
      "command": { "app_command": 2, "args": ["speed"] }
    },
    {
      "type": "section", "id": "more", "title": "More", "collapsed": true, "widgets": [
        { "type": "borderButton", "label": "RESET THE BESTS", "confirm": "Start every child's quickest launch and best flight again? Stars already earned in Kids Learning stay.", "command": { "app_command": 3 } },
        { "type": "richTextBlock", "blocks": [
          { "type": "paragraph", "text": "Children, stars, the daily time limit, bedtime and sounds are set in Kids Learning, and count for every kids app." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 0 }, "text": "Saved" },
    { "when": { "app_command": 1 }, "text": "Saved" },
    { "when": { "app_command": 2 }, "text": "Saved" },
    { "when": { "app_command": 3 }, "text": "Bests reset" }
  ]
})json";

#endif
