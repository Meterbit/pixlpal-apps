/**
 * @file spx_Model.h
 * @brief Space Explorer {19,20} (KIDS, ages 5-12): the Sun, the eight planets, the Moon and Halley's Comet, with short
 *        true facts for children; the quiz's questions; the rocket trips; the levels and what a parent sets. No
 *        panel, no sound: tested on a PC.
 *
 * Three levels, which decide what the quiz asks:
 *   0 Rookie     which is this (the Sun, Earth, the Moon, Mars, Jupiter, Saturn), the red planet, the one with rings...
 *   1 Astronaut  all eight planets; the biggest, smallest, closest, farthest, hottest
 *   2 Commander  the comet too; most moons, spins on its side, windiest; questions about the facts
 *
 * The numbers are the well-known ones (NASA's planet fact sheets). Moons are given as "more than" where new ones are
 * still being found. A "day" is from one sunrise to the next.
 */
#ifndef SPX_MODEL_H
#define SPX_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define SPX_SETTINGS_MAGIC  0x53505831u     // "SPX1"
#define SPX_NVS_KEY         "spxSet"
#define SPX_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define SPX_LEVELS          3
#define SPX_BY_AGE          255
#define SPX_ROUND           8               // questions in a round
#define SPX_ROWS            5               // fact rows on a body's card
#define SPX_FUN             2               // fun facts for each body

enum Spx_Body_t : uint8_t {
    SPX_SUN = 0, SPX_MERCURY, SPX_VENUS, SPX_EARTH, SPX_MOON, SPX_MARS, SPX_JUPITER, SPX_SATURN, SPX_URANUS, SPX_NEPTUNE,
    SPX_COMET, SPX_BODIES
};
enum Spx_Level_t : uint8_t { SPX_ROOKIE = 0, SPX_ASTRONAUT, SPX_COMMANDER };
enum Spx_Kind_t : uint8_t { SPX_Q_WHICH = 0, SPX_Q_PICK, SPX_Q_FACT };
/** What a "pick" question asks: the one of three that is... */
enum Spx_Ask_t : uint8_t {
    SPX_BIGGEST = 0, SPX_SMALLEST, SPX_CLOSEST, SPX_FARTHEST, SPX_HOTTEST, SPX_RINGS, SPX_RED, SPX_HOME, SPX_STAR,
    SPX_MOST_MOONS, SPX_SIDE, SPX_WINDIEST, SPX_STORM, SPX_ASKS
};

struct Spx_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< SPX_BY_AGE, or the level everyone starts from */
    uint8_t countdown;                      /**< the rocket's countdown from: 3, 5 or 10 */
    uint8_t level[SPX_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t pad;
    uint16_t rounds[SPX_CHILDREN];          /**< rounds finished */
    uint16_t right[SPX_CHILDREN];           /**< questions right first time */
    uint16_t asked[SPX_CHILDREN];
    uint16_t visited[SPX_CHILDREN];         /**< bit per body reached by rocket */
    uint8_t reserved[4];
};

void spx_Settings_Default(Spx_Settings_t& s);
void spx_Settings_Clamp(Spx_Settings_t& s);

// The bodies ------------------------------------------------------------------------------------------------------------
struct Spx_Row_t { const char* label; const char* value; };
struct Spx_Info_t {
    const char* name;                       /**< "MARS" */
    const char* spoken;                     /**< "Mars" */
    const char* where;                      /**< "4TH PLANET FROM THE SUN" */
    Spx_Row_t rows[SPX_ROWS];               /**< size, day, year, moons, how hot (the comet and the Sun: their own) */
    const char* fun[SPX_FUN];               /**< two fun facts, said and shown */
    const char* trip;                       /**< how long real spacecraft took to get there (the rocket trip) */
    const char* tripShort;                  /**< "7 MONTHS" */
};
extern const Spx_Info_t SPX_INFO[SPX_BODIES];
uint32_t spx_Colour(uint8_t body);          /**< its main colour, RGB888 */
bool spx_Is_Planet(uint8_t body);

/** @brief The places the rocket can fly to (all but Earth, where it starts), in order. @return how many. */
int spx_Trips(uint8_t* out, int max);

// Levels and progress ---------------------------------------------------------------------------------------------------
uint8_t spx_Level_For_Age(uint8_t age);
const char* spx_Level_Name(uint8_t level);  /**< "ROOKIE", "ASTRONAUT", "COMMANDER" */
uint8_t spx_Next_Level(uint8_t level, uint8_t right);
uint16_t spx_Stars(uint8_t right);
int spx_Visited(const Spx_Settings_t& s, uint8_t real);

// Questions -------------------------------------------------------------------------------------------------------------
struct Spx_Question_t {
    uint8_t kind;                           /**< Spx_Kind_t */
    uint8_t ask;                            /**< Spx_Ask_t (pick) */
    uint8_t body;                           /**< the body shown (which), or the answer (pick) */
    uint8_t choice[3];                      /**< bodies (which, pick) */
    uint8_t fact;                           /**< the fact question (fact) */
    uint8_t order[3];                       /**< fact: which of its answers is in each place */
    uint8_t answer;                         /**< 0-2 */
};

uint32_t spx_Random(uint32_t& state);
/** @brief A new question at @p level. @p used: bits of bodies (which), picks and facts asked this round, kept up to date. */
void spx_Make(Spx_Question_t& q, uint8_t level, uint64_t& used, uint32_t& rng);
/** @brief The question as shown ("WHICH IS THE BIGGEST?") and said. */
const char* spx_Question_Text(const Spx_Question_t& q);
void spx_Prompt(const Spx_Question_t& q, char* out, size_t n);
/** @brief Choice @p c's words (the body's name, or the fact's answer). */
const char* spx_Choice_Text(const Spx_Question_t& q, int c);
void spx_Answer_Text(const Spx_Question_t& q, char* out, size_t n);

#endif
