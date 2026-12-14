/**
 * @file chr_Mobile_Ui.h
 * @brief Chore Stars' phone page {19,14}, for parents. The eight chore editors are made when the app starts
 *        (chr_Build_Ui), each with its own argument names (name0 ... kid2_7), so the phone keeps each chore's values
 *        apart; a "For <child>" switch for each child set up in Kids Learning.
 *
 *   0 any of {"nameN": text, "iconN": 0-11, "starsN": 1-5, "daysN": 0 every day, 1 weekdays, 2 weekends, 3 chosen,
 *            "chosenN": "Mon Wed Fri", "kidC_N": 1|0}   (N the chore 0-7, C the child's place in Kids Learning 0-2)
 *   1 {} add a chore     2 {"slot": N} delete it     3 {"bonus": 1|0}     4 {"readAloud": 1|0}
 *   5 {} start today again (today's ticks cleared; stars already earned are kept)
 */
#ifndef CHR_MOBILE_UI_H
#define CHR_MOBILE_UI_H

#include <stdio.h>
#include <stdarg.h>
#include "chr_Model.h"

static const char CHR_UI_MANIFEST[] = R"json({
  "appID": "19/14",
  "name": "Chore Stars",
  "about": "A chore chart for children of 3 to 12. Set up to eight chores here, each with a picture, the stars it earns, who it's for and which days. On Pixlpal your child turns the knob to a chore and presses to tick it off, with cheers and stars, and sees their week.",
  "author": "Meterbit Cyb",
  "version": "v1.0.0"
})json";

static const char CHR_UI_HEAD[] = R"json({
  "widgets": [
    { "type": "statusPanel", "title": "Today", "source": "status", "emptyText": "Set up your children in Kids Learning." },
    { "type": "richTextBlock", "blocks": [ { "type": "note", "text": "Each chore below has a name, a picture, the stars it earns, the days it's on and who it's for. Tap a chore to change it. Changes show on Pixlpal at once." } ] },
    { "type": "borderButton", "label": "ADD A CHORE", "command": { "app_command": 1 }, "visibleWhen": { "arg": "full", "equals": 0 } })json";

// One chore's editor (kept without indents: it is there eight times). %u is its slot (0-7), %d its number (1-8); the
// children's switches go where %s is.
static const char CHR_UI_CHORE[] = R"json(,
{
"type": "section", "id": "chore%u", "title": "Chore %d", "collapsed": true, "visibleWhen": { "arg": "used%u", "equals": 1 }, "widgets": [
{ "type": "textField", "title": "Name", "emptyHint": "Make your bed, Feed the cat...", "filledHint": "Make your bed, Feed the cat...", "command": { "app_command": 0, "args": ["name%u"] } },
{ "type": "radioGroup", "title": "Picture", "default": 11, "options": [
{ "label": "A bed", "value": 0 }, { "label": "A tooth", "value": 1 }, { "label": "A toy box", "value": 2 }, { "label": "A plate", "value": 3 },
{ "label": "A plant", "value": 4 }, { "label": "A dog", "value": 5 }, { "label": "A book", "value": 6 }, { "label": "A bin", "value": 7 },
{ "label": "A T-shirt", "value": 8 }, { "label": "A shoe", "value": 9 }, { "label": "Homework", "value": 10 }, { "label": "A star (anything else)", "value": 11 } ],
"command": { "app_command": 0, "args": ["icon%u"] } },
{ "type": "slider", "title": "Stars It Earns", "min": 1, "max": 5, "default": 1, "command": { "app_command": 0, "args": ["stars%u"] } },
{ "type": "radioGroup", "title": "Days", "default": 0, "options": [
{ "label": "Every day", "value": 0 }, { "label": "Weekdays (Mon to Fri)", "value": 1 }, { "label": "Weekends", "value": 2 }, { "label": "Days I choose", "value": 3 } ],
"command": { "app_command": 0, "args": ["days%u"] } },
{ "type": "textField", "title": "Which Days", "emptyHint": "Mon Wed Fri", "filledHint": "Mon Wed Fri", "command": { "app_command": 0, "args": ["chosen%u"] }, "visibleWhen": { "arg": "days%u", "equals": 3 } }%s,
{ "type": "borderButton", "label": "DELETE THIS CHORE", "confirm": "Delete chore %d?", "command": { "app_command": 2, "slot": %u } }
]
})json";

static const char CHR_UI_KID[] = R"json(,
{ "type": "switch", "title": "For %s", "default": true, "command": { "app_command": 0, "args": ["kid%u_%u"] } })json";

static const char CHR_UI_TAIL[] = R"json(,
    {
      "type": "section", "id": "more", "title": "Stars and Sounds", "collapsed": true, "widgets": [
        { "type": "switch", "title": "Bonus Star", "subtitle": "One more star when all of the day's chores are done", "default": true, "command": { "app_command": 3, "args": ["bonus"] } },
        { "type": "switch", "title": "Read the Chores Aloud", "subtitle": "For children who can't read yet (when speaking is on in Kids Learning)", "default": true, "command": { "app_command": 4, "args": ["readAloud"] } },
        { "type": "borderButton", "label": "START TODAY AGAIN", "confirm": "Clear today's ticks for every child? Stars already earned are kept.", "command": { "app_command": 5 } }
      ]
    },
    {
      "type": "section", "id": "how", "title": "How It Works", "collapsed": true, "widgets": [
        { "type": "richTextBlock", "blocks": [
          { "type": "bullet", "text": "On Pixlpal each child sees only their chores for today, as big pictures. Turn the knob to a chore and press to tick it off: a cheer, confetti and its stars." },
          { "type": "bullet", "text": "The ticks start again each morning. Turn past the last chore for My Week: a box for each chore every day, and a star for each day when all were done." },
          { "type": "bullet", "text": "With more than one child in Kids Learning, Pixlpal asks who is doing their chores; hold the knob to change. Stars go to that child and count in every kids app." },
          { "type": "note", "text": "A chore can't be unticked on Pixlpal, so stars can't be earned twice. Time in Chore Stars doesn't count toward the daily limit, and bedtime doesn't stop it." }
        ] }
      ]
    }
  ],
  "toasts": [
    { "when": { "app_command": 1 }, "text": "Chore added" },
    { "when": { "app_command": 2 }, "text": "Chore deleted" },
    { "when": { "app_command": 5 }, "text": "Today's ticks cleared" }
  ]
})json";

/** @brief A child's name made safe inside a JSON string (letters, digits, spaces and simple marks). */
static void chr_Ui_Name(char* out, size_t size, const char* name){
    size_t n = 0;
    for (const char* p = name; *p && n + 1 < size; p++){
        const unsigned char c = (unsigned char)*p;
        if (c < 32 || c == '"' || c == '\\' || c >= 127) continue;
        out[n++] = (char)c;
    }
    out[n] = 0;
    if (!n) snprintf(out, size, "Child");
}

/**
 * @brief The whole page into @p out. @p names / @p places: the children set up in Kids Learning (@p count, 0-3); with
 *        fewer than two, no "For" switches. Returns false if it didn't fit.
 */
static bool chr_Build_Ui(char* out, size_t size, const char names[][16], const uint8_t* places, int count){
    size_t at = 0;
    auto add = [&](const char* fmt, ...) -> bool {
        va_list ap; va_start(ap, fmt);
        const int n = vsnprintf(out + at, size - at, fmt, ap);
        va_end(ap);
        if (n < 0 || (size_t)n >= size - at) return false;
        at += (size_t)n;
        return true;
    };
    if (!add("%s", CHR_UI_HEAD)) return false;
    for (unsigned i = 0; i < CHR_CHORES; i++){
        char kids[600] = "";
        size_t k = 0;
        for (int c = 0; count > 1 && c < count; c++){
            char name[20];
            chr_Ui_Name(name, sizeof(name), names[c]);
            const int n = snprintf(kids + k, sizeof(kids) - k, CHR_UI_KID, name, (unsigned)places[c], i);
            if (n < 0 || (size_t)n >= sizeof(kids) - k) break;
            k += (size_t)n;
        }
        const int no = (int)i + 1;
        if (!add(CHR_UI_CHORE, i, no, i, i, i, i, i, i, i, kids, no, i)) return false;
    }
    return add("%s", CHR_UI_TAIL);
}

#endif
