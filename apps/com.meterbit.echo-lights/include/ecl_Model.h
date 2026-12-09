/**
 * @file ecl_Model.h
 * @brief Echo Lights {19,9} (KIDS, ages 4-12): a sequence of lit, singing pads to watch and repeat, one step longer
 *        each round. The levels (pads and speed), the sequences, the scores and what a parent sets. No panel, no
 *        sound: tested on a PC.
 *
 * The pads' notes are a pentatonic scale from low (left) to high (right), so every sequence sounds like a tune.
 */
#ifndef ECL_MODEL_H
#define ECL_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define ECL_SETTINGS_MAGIC  0x45434C31u     // "ECL1"
#define ECL_NVS_KEY         "eclSet"
#define ECL_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define ECL_LEVELS          4
#define ECL_PADS_MAX        6
#define ECL_SEQ_MAX         40
#define ECL_BY_AGE          255

enum Ecl_Level_t : uint8_t { ECL_STARTER = 0, ECL_CLASSIC, ECL_QUICK, ECL_MASTER };
enum Ecl_Names_t : uint8_t { ECL_NAMES_NONE = 0, ECL_NAMES_COLOURS, ECL_NAMES_NOTES };

struct Ecl_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< ECL_BY_AGE, or a level everyone starts from */
    uint8_t names;                          /**< Ecl_Names_t: what the pads say on them */
    uint8_t level[ECL_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t best[ECL_CHILDREN][ECL_LEVELS]; /**< the longest sequence remembered, each level */
    uint16_t games[ECL_CHILDREN];
    uint8_t reserved[4];
};

void ecl_Settings_Default(Ecl_Settings_t& s);
void ecl_Settings_Clamp(Ecl_Settings_t& s);

uint8_t ecl_Level_For_Age(uint8_t age);
const char* ecl_Level_Name(uint8_t level);
uint8_t ecl_Pads(uint8_t level);
/** @brief How long the @p step-th pad of a sequence of @p length lights (ms): shorter as sequences grow. */
uint16_t ecl_On_Ms(uint8_t level, uint8_t length);
/** @brief The pause between two pads shown (ms). */
uint16_t ecl_Gap_Ms(uint8_t level, uint8_t length);

/** @brief Pad @p pad of @p pads: its note (Hz), colour (RGB888) and words. */
float ecl_Note(uint8_t pads, uint8_t pad);
uint32_t ecl_Colour(uint8_t pads, uint8_t pad);
const char* ecl_Colour_Name(uint8_t pads, uint8_t pad);
const char* ecl_Note_Name(uint8_t pads, uint8_t pad);

/** @brief A small random number generator (so sequences can be tested). */
uint32_t ecl_Random(uint32_t& state);
/** @brief One more step on the sequence: never the same pad three times running. @return the new length. */
uint8_t ecl_Extend(uint8_t* seq, uint8_t length, uint8_t pads, uint32_t& rng);

/** @brief Tries in a game: a miss replays the same sequence while one is left (Starter 3, the rest 2). */
uint8_t ecl_Tries(uint8_t level);
/** @brief Stars for remembering @p score in a row: one for every two, rounded up, at most 10; a new best of 3 or more adds 2. */
uint16_t ecl_Stars(uint8_t score, bool newBest);
/** @brief The level after a game with this score: up after a long one, down after a very short one. */
uint8_t ecl_Next_Level(uint8_t level, uint8_t score);
/** @brief Remembering this many moves a child up from @p level (0 at the top). */
uint8_t ecl_Up_At(uint8_t level);

#endif
