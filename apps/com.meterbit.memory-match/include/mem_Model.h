/**
 * @file mem_Model.h
 * @brief Memory Match {19,16} (KIDS, ages 3-10): the pairs game. Cards face down in a grid; two are turned at a time,
 *        and a pair that matches stays up. The levels (grid sizes), the deal, the cursor, the stars and what a parent
 *        sets. No panel, no sound: tested on a PC.
 *
 * Five levels, from 3 pairs on a 3 x 2 grid to 12 pairs on 6 x 4. Fewer tries earn more stars; a very good game moves
 * a child up a level, a hard one down. Four picture sets: animals, fruit, vehicles and shapes.
 */
#ifndef MEM_MODEL_H
#define MEM_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define MEM_SETTINGS_MAGIC  0x4D454D31u     // "MEM1"
#define MEM_NVS_KEY         "memSet"
#define MEM_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define MEM_LEVELS          5
#define MEM_BY_AGE          255
#define MEM_CARDS_MAX       24
#define MEM_THEMES          4
#define MEM_ALL_THEMES      0x0F
#define MEM_NONE            0xFF

enum Mem_Theme_t : uint8_t { MEM_ANIMALS = 0, MEM_FRUIT, MEM_VEHICLES, MEM_SHAPES };
enum Mem_Peek_t : uint8_t { MEM_PEEK_OFF = 0, MEM_PEEK_SMALL, MEM_PEEK_ALWAYS };
enum Mem_Card_t : uint8_t { MEM_DOWN = 0, MEM_UP, MEM_MATCHED };

struct Mem_Settings_t {
    uint32_t magic;
    uint8_t startLevel;                     /**< MEM_BY_AGE, or the level everyone starts from */
    uint8_t peek;                           /**< Mem_Peek_t: all cards shown a moment at the start */
    uint8_t themes;                         /**< bit per Mem_Theme_t: on (one always is) */
    uint8_t twoPlayer;                      /**< 1: two children can play together */
    uint8_t level[MEM_CHILDREN];            /**< each child's level now (0xFF not yet played), by Kids Learning's place */
    uint8_t goodRun[MEM_CHILDREN];          /**< two-star games in a row at this level */
    uint8_t theme[MEM_CHILDREN];            /**< the set each child chose last */
    uint8_t reserved1;
    uint16_t best[MEM_CHILDREN][MEM_LEVELS];/**< fewest tries to finish each level, 0 not yet */
    uint16_t games[MEM_CHILDREN];
    uint16_t pairs[MEM_CHILDREN];           /**< pairs found, all time */
    uint8_t reserved[4];
};

void mem_Settings_Default(Mem_Settings_t& s);
void mem_Settings_Clamp(Mem_Settings_t& s);

// The pictures (mem_Art.cpp) ----------------------------------------------------------------------------------------
struct Mem_Pic_t { const char* const* art; const char* name; };
/** @brief A set's pictures (16 x 16, rows of colour letters) and how many. */
const Mem_Pic_t* mem_Theme_Pics(uint8_t theme, int& count);
/** @brief A picture's colour (RGB888), or 0xFFFFFFFF for see-through ('.'). */
uint32_t mem_Art_Colour(char c);
const char* mem_Theme_Name(uint8_t theme);          /**< "ANIMALS", "FRUIT", "VEHICLES", "SHAPES" */
/** @brief @p theme if it is on, else the next one that is. */
uint8_t mem_Enabled_Theme(uint8_t theme, uint8_t themes);

// Levels ---------------------------------------------------------------------------------------------------------------
uint8_t mem_Level_For_Age(uint8_t age);
const char* mem_Level_Name(uint8_t level);          /**< "STARTER" ... "MASTER" */
uint8_t mem_Cols(uint8_t level);
uint8_t mem_Rows(uint8_t level);
uint8_t mem_Pairs(uint8_t level);
/** @brief How well a game went, 1-3: 3 for up to 1.5 tries a pair, 2 for up to 2.5. */
uint8_t mem_Rating(uint8_t pairs, uint16_t tries);
/** @brief Stars for a game: the rating, and one for every 3 pairs (rounded up). */
uint16_t mem_Stars(uint8_t pairs, uint16_t tries);
/** @brief The level after a game: up after a 3-star game or two 2-star games running, down after more than 3 tries a
 *         pair. @p goodRun is kept up to date. */
uint8_t mem_Next_Level(uint8_t level, uint8_t pairs, uint16_t tries, uint8_t& goodRun);
/** @brief Whether the cards are shown at the start. */
bool mem_Peeks(uint8_t peek, uint8_t level);

// A game -------------------------------------------------------------------------------------------------------------
struct Mem_Game_t {
    uint8_t level, cols, rows, count, pairs, theme;
    uint8_t pic[MEM_CARDS_MAX];             /**< each card's picture (an index in the set) */
    uint8_t state[MEM_CARDS_MAX];           /**< Mem_Card_t */
    uint8_t owner[MEM_CARDS_MAX];           /**< two players: who found it (0 or 1) */
    uint8_t first, second;                  /**< the cards turned this go, MEM_NONE none */
    uint16_t tries;                         /**< goes (two cards turned) */
    uint8_t found;                          /**< pairs found */
    uint8_t players, turn;                  /**< 1 or 2; whose go it is */
    uint8_t score[2];                       /**< pairs each player found */
};

uint32_t mem_Random(uint32_t& state);
/** @brief Deals a new game: @p pairs pictures chosen at random from the set, two cards each, shuffled. */
void mem_Deal(Mem_Game_t& g, uint8_t level, uint8_t theme, uint8_t players, uint32_t& rng);
/** @brief The next card face down from @p from, @p dir +1 or -1 in reading order (wrapping); @p from if none. */
uint8_t mem_Step(const Mem_Game_t& g, uint8_t from, int dir);
/** @brief The first card face down (0 if none). */
uint8_t mem_First_Down(const Mem_Game_t& g);
/** @brief Turns card @p c. @return false if it can't be turned (already up, or two are up). */
bool mem_Turn(Mem_Game_t& g, uint8_t c);
/** @brief After the second card: whether they match. A match stays up and scores for whoever turned it; a miss is
 *         turned back with mem_Hide (and, with two players, the turn passes). Counts the try. */
bool mem_Check(Mem_Game_t& g);
void mem_Hide(Mem_Game_t& g);
bool mem_Done(const Mem_Game_t& g);

#endif
