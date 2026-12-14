/**
 * @file flx_Model.h
 * @brief Flag Explorer {19,19} (KIDS, ages 5-12): the countries (flag code, name, capital, continent, how well known,
 *        a short fun fact), the levels, the quiz questions and their wrong answers, the passport and what a parent
 *        sets. No panel, no sound: tested on a PC.
 *
 * Three levels, which decide the countries the quiz asks about:
 *   0 Famous    the best-known flags (and others only when a continent has too few)
 *   1 Explorer  more countries; wrong answers come from the same continent
 *   2 Expert    every country; capital questions too
 * Question kinds: a flag and three names, a name and three flags, and (Explorer and Expert) a flag and three capitals.
 * A country answered right first time is stamped in the child's passport.
 */
#ifndef FLX_MODEL_H
#define FLX_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define FLX_SETTINGS_MAGIC  0x464C5831u     // "FLX1"
#define FLX_NVS_KEY         "flxSet"
#define FLX_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define FLX_LEVELS          3
#define FLX_BY_AGE          255
#define FLX_ROUND           8               // questions in a round
#define FLX_CONTINENTS      6
#define FLX_ALL             255             // every continent
#define FLX_MAX_COUNTRIES   128             // the passport's bits
#define FLX_PASSPORT_BYTES  (FLX_MAX_COUNTRIES / 8)

enum Flx_Continent_t : uint8_t { FLX_AFRICA = 0, FLX_ASIA, FLX_EUROPE, FLX_N_AMERICA, FLX_S_AMERICA, FLX_OCEANIA };
enum Flx_Level_t : uint8_t { FLX_FAMOUS = 0, FLX_EXPLORER, FLX_EXPERT };
enum Flx_Kind_t : uint8_t { FLX_FLAG_TO_NAME = 0, FLX_NAME_TO_FLAG, FLX_CAPITAL };
enum Flx_Questions_t : uint8_t { FLX_Q_MIXED = 0, FLX_Q_FLAGS, FLX_Q_NAMES };

struct Flx_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< FLX_BY_AGE, or the level everyone starts from */
    uint8_t continent;                      /**< FLX_ALL or a Flx_Continent_t: what Explore and the quiz cover */
    uint8_t questions;                      /**< Flx_Questions_t */
    uint8_t level[FLX_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint16_t rounds[FLX_CHILDREN];          /**< rounds finished */
    uint16_t right[FLX_CHILDREN];           /**< questions right first time */
    uint16_t asked[FLX_CHILDREN];
    uint8_t passport[FLX_CHILDREN][FLX_PASSPORT_BYTES];    /**< bit per country (its place in FLX_COUNTRIES) */
    uint8_t reserved[4];
};

void flx_Settings_Default(Flx_Settings_t& s);
void flx_Settings_Clamp(Flx_Settings_t& s);

// The countries ---------------------------------------------------------------------------------------------------------
struct Flx_Country_t {
    char code[3];                           /**< the flag's file: ISO 3166 code, lower case */
    const char* name;
    const char* capital;
    uint8_t continent;                      /**< Flx_Continent_t */
    uint8_t tier;                           /**< 0 famous, 1 well known, 2 the rest */
    const char* fact;                       /**< short, true, for children (two lines of the panel at most) */
};
/** Passport bits are by place in this list: add new countries at the end. */
extern const Flx_Country_t FLX_COUNTRIES[];
extern const int FLX_COUNTRY_COUNT;

const char* flx_Continent_Name(uint8_t continent);      /**< "AFRICA" ... */
const char* flx_Continent_Words(uint8_t continent);     /**< "Africa", for speech */
uint32_t flx_Continent_Colour(uint8_t continent);       /**< RGB888 */
/** @brief Countries in Explore's order (by continent, best known first, then by name), only @p continent's unless
 *         FLX_ALL. @return how many. */
int flx_Explore_Order(uint8_t continent, uint8_t* out, int max);
/** @brief Two flags too alike to be told apart on the panel (never asked together). */
bool flx_Alike(int a, int b);

// Levels and progress ---------------------------------------------------------------------------------------------------
uint8_t flx_Level_For_Age(uint8_t age);
const char* flx_Level_Name(uint8_t level);              /**< "FAMOUS", "EXPLORER", "EXPERT" */
/** @brief The level after a round of @p right out of FLX_ROUND: up at 7, down at 3 or fewer. */
uint8_t flx_Next_Level(uint8_t level, uint8_t right);
/** @brief Stars for a round: one for each right, plus 3 at 7, 2 at 5, 1 at 3. */
uint16_t flx_Stars(uint8_t right);
bool flx_Stamped(const Flx_Settings_t& s, uint8_t real, int country);
void flx_Stamp(Flx_Settings_t& s, uint8_t real, int country);
int flx_Stamps(const Flx_Settings_t& s, uint8_t real, int continent = -1);
int flx_Count(int continent = -1);

// Questions -------------------------------------------------------------------------------------------------------------
struct Flx_Question_t {
    uint8_t kind;                           /**< Flx_Kind_t */
    uint8_t country;                        /**< the country asked about */
    uint8_t choice[3];                      /**< three countries (their names, flags or capitals); one is the answer */
    uint8_t answer;                         /**< 0-2 */
};

uint32_t flx_Random(uint32_t& state);
/** @brief A new question at @p level from the countries of @p continent (FLX_ALL: all). @p used: bits of countries
 *         asked this round, kept up to date (none asked again in a round while others are left). */
void flx_Make(Flx_Question_t& q, uint8_t level, uint8_t continent, uint8_t questions, uint8_t* used, uint32_t& rng);
/** @brief What Pixlpal says to ask, and to tell the answer. */
void flx_Prompt(const Flx_Question_t& q, char* out, size_t n);
void flx_Answer_Text(const Flx_Question_t& q, char* out, size_t n);
/** @brief What Explore says about a country: its name, capital and fact. */
void flx_Explore_Text(int country, char* out, size_t n);

#endif
