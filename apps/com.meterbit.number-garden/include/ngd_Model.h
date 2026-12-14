/**
 * @file ngd_Model.h
 * @brief Number Garden {19,17} (KIDS, ages 3-8): counting and early sums. Each right answer makes the child's garden
 *        grow: a seed is planted or a plant grows, and every day the child comes back, the growing plants grow once
 *        more overnight. The activities (which are also the levels), the questions, the garden and what a parent
 *        sets. No panel, no sound: tested on a PC.
 *
 * Five activities, easiest first:
 *   0 Count     "How many bees?": 1 to 10 things, three numbers to choose from.
 *   1 More      three groups of things: "Which has the most?" (or the fewest).
 *   2 Add 10    "3 + 4": the two groups shown, sums up to 10.
 *   3 Take 10   "7 - 2": the things taken away crossed out, up to 10.
 *   4 Add 20    "8 + 7": sums from 11 to 20, with two ten-frames.
 */
#ifndef NGD_MODEL_H
#define NGD_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define NGD_SETTINGS_MAGIC  0x4E474431u     // "NGD1"
#define NGD_NVS_KEY         "ngdSet"
#define NGD_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define NGD_LEVELS          5
#define NGD_BY_AGE          255
#define NGD_ROUND           8               // questions in a round
#define NGD_SPOTS           20              // places in a garden
#define NGD_BLOOM           5               // a plant's last stage: in full bloom
#define NGD_KINDS           7               // flower colours
#define NGD_ALL_ACTIVITIES  0x1F
#define NGD_THINGS_COUNT    8
#define NGD_GARDEN_STARS    5               // stars for a garden in full bloom

enum Ngd_Level_t : uint8_t { NGD_COUNT = 0, NGD_MORE, NGD_ADD10, NGD_SUB10, NGD_ADD20 };

/** @brief A child's garden. Each place: 0 empty, else the flower's kind (high 4 bits) and its stage 1-5 (low). */
struct Ngd_Garden_t {
    uint8_t plant[NGD_SPOTS];
    uint32_t day;                           /**< the local day it last grew overnight (0 not yet) */
    uint16_t bloomed;                       /**< flowers grown to full bloom, all time */
    uint16_t gardens;                       /**< gardens grown in full bloom (each then starts again) */
};

struct Ngd_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< NGD_BY_AGE, or the level everyone starts from */
    uint8_t activities;                     /**< bit per Ngd_Level_t: on (one always is) */
    uint8_t level[NGD_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t reserved1[3];
    Ngd_Garden_t garden[NGD_CHILDREN];
    uint16_t rounds[NGD_CHILDREN];
    uint16_t right[NGD_CHILDREN];           /**< right first time */
    uint16_t asked[NGD_CHILDREN];
    uint8_t reserved[4];
};

void ngd_Settings_Default(Ngd_Settings_t& s);
void ngd_Settings_Clamp(Ngd_Settings_t& s);

// The things to count (ngd_Art.cpp) --------------------------------------------------------------------------------------
struct Ngd_Thing_t { const char* const* art; const char* one; const char* many; };
extern const Ngd_Thing_t NGD_THINGS[NGD_THINGS_COUNT];
/** @brief A picture's colour (RGB888), or 0xFFFFFFFF for see-through ('.'). */
uint32_t ngd_Art_Colour(char c);

// Levels ---------------------------------------------------------------------------------------------------------------
uint8_t ngd_Level_For_Age(uint8_t age);
const char* ngd_Level_Name(uint8_t level);          /**< "COUNT", "MORE", "ADD", "TAKE AWAY", "ADD TO 20" */
const char* ngd_Level_Hint(uint8_t level);          /**< "COUNT TO 10" ... */
uint8_t ngd_Enabled_Level(uint8_t level, uint8_t activities);
/** @brief The level after a round of @p right out of NGD_ROUND: the next activity on at 7, the one before at 3 or fewer. */
uint8_t ngd_Next_Level(uint8_t level, uint8_t right, uint8_t activities);
/** @brief Stars for a round: one for each right, plus 3 at 7, 2 at 5, 1 at 3. */
uint16_t ngd_Stars(uint8_t right);

// Questions ------------------------------------------------------------------------------------------------------------
struct Ngd_Question_t {
    uint8_t kind;                           /**< Ngd_Level_t */
    uint8_t thing;                          /**< what is counted (NGD_THINGS) */
    uint8_t a, b;                           /**< count: a; sums: a + b or a - b */
    bool most;                              /**< more: the most (else the fewest) */
    uint8_t choice[3];                      /**< numbers (more: each group's count), smallest first */
    uint8_t answer;                         /**< the right choice, 0-2 */
};

uint32_t ngd_Random(uint32_t& state);
/** @brief A new question for @p level, not the same as @p last. */
void ngd_Make(Ngd_Question_t& q, uint8_t level, const Ngd_Question_t* last, uint32_t& rng);
/** @brief The question as said ("How many bees?"), shown ("HOW MANY BEES?"), and the answer said ("3 plus 4 is 7"). */
void ngd_Prompt(const Ngd_Question_t& q, char* out, size_t n);
void ngd_Shown(const Ngd_Question_t& q, char* out, size_t n);
void ngd_Answer_Text(const Ngd_Question_t& q, char* out, size_t n);

// The garden -----------------------------------------------------------------------------------------------------------
/** @brief A new day: every growing plant grows a stage (once a day). @return how many grew. */
uint8_t ngd_New_Day(Ngd_Garden_t& g, uint32_t today);
/** @brief A right answer: a seed is planted (while fewer than 3 plants are growing and there is room), else the
 *         youngest plant grows. @return the place that changed, or -1 (all in bloom). */
int ngd_Water(Ngd_Garden_t& g, uint32_t& rng);
uint8_t ngd_Stage(uint8_t plant);
uint8_t ngd_Kind(uint8_t plant);
uint8_t ngd_Blooms(const Ngd_Garden_t& g);
bool ngd_Complete(const Ngd_Garden_t& g);
/** @brief A garden in full bloom is counted, and starts again. */
void ngd_Fresh(Ngd_Garden_t& g);

#endif
