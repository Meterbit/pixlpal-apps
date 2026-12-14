/**
 * @file anq_Model.h
 * @brief Animal Quiz {19,18} (KIDS, ages 3-8): 22 animals in original pixel art, their names, what they say and where
 *        they live. The activities (which are also the levels), the questions and what a parent sets. No panel, no
 *        sound: tested on a PC.
 *
 * Four activities, easiest first:
 *   0 Find It   "Where is the cow?": three pictures.
 *   1 Who Says  "Who says Moo?" (said, after a little tune): three pictures. Pixlpal's notes can't make animal noises,
 *               so the noise is spoken.
 *   2 Name It   "What animal is this?": a big picture, three names to read.
 *   3 Homes     "Where does it live?": a big picture, three places (farm, woods, jungle, savanna, pond, sea, ice, home).
 */
#ifndef ANQ_MODEL_H
#define ANQ_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define ANQ_SETTINGS_MAGIC  0x414E5131u     // "ANQ1"
#define ANQ_NVS_KEY         "anqSet"
#define ANQ_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define ANQ_LEVELS          4
#define ANQ_BY_AGE          255
#define ANQ_ROUND           8               // questions in a round
#define ANQ_ANIMAL_COUNT    22
#define ANQ_PLACE_COUNT     8
#define ANQ_ALL_ACTIVITIES  0x0F

enum Anq_Level_t : uint8_t { ANQ_FIND = 0, ANQ_SOUND, ANQ_NAME, ANQ_PLACE };
enum Anq_Place_Id_t : uint8_t { ANQ_HOME = 0, ANQ_FARM, ANQ_WOODS, ANQ_JUNGLE, ANQ_SAVANNA, ANQ_POND, ANQ_SEA, ANQ_ICE, ANQ_NOWHERE = 0xFF };

struct Anq_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< ANQ_BY_AGE, or the level everyone starts from */
    uint8_t activities;                     /**< bit per Anq_Level_t: on (one always is) */
    uint8_t level[ANQ_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t reserved1;
    uint16_t rounds[ANQ_CHILDREN];
    uint16_t right[ANQ_CHILDREN];           /**< right first time */
    uint16_t asked[ANQ_CHILDREN];
    uint32_t known[ANQ_CHILDREN];           /**< bit per animal: got right first time at least once */
    uint8_t reserved[4];
};

void anq_Settings_Default(Anq_Settings_t& s);
void anq_Settings_Clamp(Anq_Settings_t& s);

// The animals and places (anq_Art.cpp) -------------------------------------------------------------------------------
struct Anq_Animal_t {
    const char* const* art;                 /**< 16 x 16, rows of colour letters */
    const char* name;                       /**< "cow" */
    const char* says;                       /**< "Moo!", "" if it has no noise a child would know */
    uint8_t place;                          /**< Anq_Place_Id_t, ANQ_NOWHERE if it lives in many */
    uint8_t size;                           /**< for its little tune: 0 big, 1 middling, 2 small */
};
struct Anq_Place_t { const char* const* art; const char* name; const char* where; };
extern const Anq_Animal_t ANQ_ANIMALS[ANQ_ANIMAL_COUNT];
extern const Anq_Place_t ANQ_PLACES[ANQ_PLACE_COUNT];
/** @brief A picture's colour (RGB888), or 0xFFFFFFFF for see-through ('.'). */
uint32_t anq_Art_Colour(char c);
/** @brief "a cow", "an owl". */
const char* anq_Article(uint8_t animal);

// Levels ---------------------------------------------------------------------------------------------------------------
uint8_t anq_Level_For_Age(uint8_t age);
const char* anq_Level_Name(uint8_t level);          /**< "FIND IT", "WHO SAYS", "NAME IT", "HOMES" */
uint8_t anq_Enabled_Level(uint8_t level, uint8_t activities);
/** @brief The level after a round of @p right out of ANQ_ROUND: the next activity on at 7, the one before at 3 or fewer. */
uint8_t anq_Next_Level(uint8_t level, uint8_t right, uint8_t activities);
/** @brief Stars for a round: one for each right, plus 3 at 7, 2 at 5, 1 at 3. */
uint16_t anq_Stars(uint8_t right);

// Questions ------------------------------------------------------------------------------------------------------------
struct Anq_Question_t {
    uint8_t kind;                           /**< Anq_Level_t */
    uint8_t animal;                         /**< the animal asked about */
    uint8_t choice[3];                      /**< animals (find, sound, name) or places (place) */
    uint8_t answer;                         /**< the right choice, 0-2 */
};

uint32_t anq_Random(uint32_t& state);
/** @brief A new question. @p used: bits of animals asked this round, kept up to date (none twice until all have been). */
void anq_Make(Anq_Question_t& q, uint8_t kind, uint32_t& used, uint32_t& rng);
/** @brief What Pixlpal says to ask ("Who says Moo?"), shows ("WHO SAYS MOO?"), and says once it's found. */
void anq_Prompt(const Anq_Question_t& q, char* out, size_t n);
void anq_Shown(const Anq_Question_t& q, char* out, size_t n);
void anq_Answer_Text(const Anq_Question_t& q, char* out, size_t n);

#endif
