/**
 * @file phn_Model.h
 * @brief Phonics Pals {19,12} (KIDS, ages 3-7): letters, first sounds, spelling and reading, with pictures. The words
 *        and pictures, the questions and their wrong answers, the levels and what a parent sets. No panel, no sound:
 *        tested on a PC.
 *
 * Four activities, which are also the levels a child moves through:
 *   0 Letters  "Find the letter B": three big letters (capitals first, small letters later).
 *   1 Sounds   a picture and its word, "What letter does sun start with?": three letters.
 *   2 Spell    a picture of a three-letter word (cat): its letters one at a time, three to choose from each time.
 *   3 Read     a word: the picture that goes with it, three to choose from; and sight words ("Find the word 'the'").
 * Letters are said by name ("the letter S, as in sun"), not as bare sounds, which speech can't say reliably.
 */
#ifndef PHN_MODEL_H
#define PHN_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define PHN_SETTINGS_MAGIC  0x50484E31u     // "PHN1"
#define PHN_NVS_KEY         "phnSet"
#define PHN_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define PHN_LEVELS          4
#define PHN_BY_AGE          255
#define PHN_ROUND           8               // questions in a round
#define PHN_ART_SIZE        16              // pictures are 16 x 16
#define PHN_ALL_ACTIVITIES  0x0F

enum Phn_Level_t : uint8_t { PHN_LV_LETTERS = 0, PHN_LV_SOUNDS, PHN_LV_SPELL, PHN_LV_READ };
enum Phn_Kind_t : uint8_t { PHN_LETTER = 0, PHN_SOUND, PHN_SPELL, PHN_READ, PHN_SIGHT };
enum Phn_Case_t : uint8_t { PHN_CASE_CAPITALS = 0, PHN_CASE_SMALL, PHN_CASE_AUTO };
enum Phn_Voice_t : uint8_t { PHN_VOICE_UK = 0, PHN_VOICE_US };

struct Phn_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< PHN_BY_AGE, or the level everyone starts from */
    uint8_t letterCase;                     /**< Phn_Case_t */
    uint8_t activities;                     /**< bit per Phn_Level_t: on (at least one always is) */
    uint8_t voice;                          /**< Phn_Voice_t */
    uint8_t level[PHN_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t smallReady;                     /**< bit per child: ready for small letters (PHN_CASE_AUTO) */
    uint16_t rounds[PHN_CHILDREN];          /**< rounds finished */
    uint16_t right[PHN_CHILDREN];           /**< questions right first time */
    uint16_t asked[PHN_CHILDREN];
    uint32_t letters[PHN_CHILDREN];         /**< bit per letter a-z: found right first time at least once */
    uint8_t reserved[4];
};

void phn_Settings_Default(Phn_Settings_t& s);
void phn_Settings_Clamp(Phn_Settings_t& s);

// The words with pictures (phn_Art.cpp has a picture for each, in the same order) ---------------------------------------
struct Phn_Word_t { const char* word; const char* spoken; };
extern const Phn_Word_t PHN_WORDS[];
extern const int PHN_WORD_COUNT;
extern const char* const* const PHN_ART[];
extern const int PHN_ART_COUNT;
/** @brief A picture's colour (RGB888), or 0xFFFFFFFF for see-through ('.'). */
uint32_t phn_Art_Colour(char c);
extern const char* const PHN_SIGHT_WORDS[];
extern const int PHN_SIGHT_COUNT;
/** @brief Whether picture @p i's word is consonant, vowel, consonant (cat), so it can be spelt. */
bool phn_Is_Cvc(int i);

// Levels --------------------------------------------------------------------------------------------------------------
uint8_t phn_Level_For_Age(uint8_t age);
const char* phn_Level_Name(uint8_t level);           /**< "LETTERS", "SOUNDS", "SPELL", "READ" */
/** @brief @p level if its activity is on, else the nearest one that is (lower first). */
uint8_t phn_Enabled_Level(uint8_t level, uint8_t activities);
/** @brief The level after a round of @p right out of PHN_ROUND: the next activity on at 7, the one before at 3 or fewer. */
uint8_t phn_Next_Level(uint8_t level, uint8_t right, uint8_t activities);
/** @brief Stars for a round: one for each right, plus 3 at 7, 2 at 5, 1 at 3. */
uint16_t phn_Stars(uint8_t right);
/** @brief Whether letters show small: never with capitals, always with small, and with auto once the child is ready
 *         (a level past Letters, or a very good round of capitals): then half the Letters questions use small ones. */
bool phn_Use_Small(const Phn_Settings_t& s, uint8_t real, uint8_t level, uint8_t kind, uint32_t& rng);

// Questions -----------------------------------------------------------------------------------------------------------
struct Phn_Question_t {
    uint8_t kind;                           /**< Phn_Kind_t */
    bool small;                             /**< letters and words shown small */
    uint8_t picture;                        /**< the picture asked about (sound, spell), 0xFF none */
    uint8_t answer;                         /**< the right choice, 0-2 */
    char target[12];                        /**< the letter or word asked for */
    char choice[3][12];                     /**< letters or words to choose from (read: the pictures' words) */
    uint8_t choicePicture[3];               /**< read: the pictures */
    // Spell: one letter at a time.
    uint8_t steps, step;
    char stepChoice[3][3];                  /**< each step's three letters */
    uint8_t stepAnswer[3];
};

uint32_t phn_Random(uint32_t& state);
/** @brief Which kind of question a level asks next (read mixes in sight words, 3 in 8). */
uint8_t phn_Kind_For(uint8_t level, uint32_t& rng);
/** @brief A new question. @p used: bits of letters, pictures or sight words asked this round, kept up to date (none
 *         asked again until all have been). */
void phn_Make(Phn_Question_t& q, uint8_t kind, bool small, uint32_t& used, uint32_t& rng);
/** @brief The right choice now (spell: this step's). */
uint8_t phn_Answer(const Phn_Question_t& q);
/** @brief What Pixlpal says to ask the question, the answer when shown, and after the last letter is spelt. */
void phn_Prompt(const Phn_Question_t& q, char* out, size_t n);
void phn_Answer_Text(const Phn_Question_t& q, char* out, size_t n);
/** @brief A spelling so far: the letters found, '_' for the rest ("ca_"). */
void phn_Spelt(const Phn_Question_t& q, char* out, size_t n);
/** @brief Bit for the letter (a-z, either case), 0 for anything else. */
uint32_t phn_Letter_Bit(char c);

#endif
