/**
 * @file spx_App.h
 * @brief Space Explorer's pictures (spx_Art.cpp), screens (spx_Ui.cpp) and what the app task (spaceExplorer.cpp) shows.
 */
#ifndef SPX_APP_H
#define SPX_APP_H

#include "spx_Model.h"
#include "kk_Kids.h"

enum Spx_Screen_t : uint8_t { SPX_SCR_PICK = 0, SPX_SCR_MENU, SPX_SCR_EXPLORE, SPX_SCR_ASK, SPX_SCR_RESULT, SPX_SCR_TRIP, SPX_SCR_STOP };
enum Spx_Phase_t : uint8_t { SPX_ASKING = 0, SPX_RIGHT, SPX_WRONG, SPX_SHOW };
enum Spx_Menu_t : uint8_t { SPX_MENU_EXPLORE = 0, SPX_MENU_QUIZ, SPX_MENU_TRIP, SPX_MENU_COUNT };
/** The rocket trip: choose where, count down, lift off, fly, arrive. */
enum Spx_Trip_t : uint8_t { SPX_TRIP_CHOOSE = 0, SPX_TRIP_COUNT, SPX_TRIP_LIFT, SPX_TRIP_FLY, SPX_TRIP_ARRIVE };

#define SPX_FLY_MS      500     // Explore: flying from one body to the next
#define SPX_LIFT_MS     1800
#define SPX_CRUISE_MS   5000

struct Spx_View_t {
    uint8_t screen;
    const Spx_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t real;                       /**< the child's place in Kids Learning */
    uint8_t level;
    uint8_t menu;                       /**< Spx_Menu_t the knob is on */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    bool speak;
    uint32_t ms;                        /**< now, for what moves */
    // Explore.
    uint8_t body, from;                 /**< the body shown, and the one flown from */
    uint8_t page;                       /**< 0 its card, 1-2 its fun facts */
    uint32_t flyMs;                     /**< since the flight began, 0 none */
    int8_t direction;
    // The quiz.
    const Spx_Question_t* q;
    uint8_t number;                     /**< 1-8 */
    uint8_t cursor;
    uint8_t phase;                      /**< Spx_Phase_t */
    int8_t wrong;
    bool flash;
    // The result.
    uint8_t right;
    uint16_t stars;
    bool levelUp, levelDown;
    uint32_t confettiMs;
    // The rocket trip.
    uint8_t trip;                       /**< Spx_Trip_t */
    uint8_t count;                      /**< the countdown's number now */
    uint32_t tripMs;                    /**< since this part of the trip began */
    bool newPlace;                      /**< arrived somewhere not visited before */
};

// Pictures --------------------------------------------------------------------------------------------------------------
/** @brief A body drawn as a lit ball of radius @p r centred on (cx, cy); @p ms turns the ones that spin. */
void spx_Draw_Body(uint8_t body, int16_t cx, int16_t cy, int16_t r, uint32_t ms);
/** @brief Stars over the screen from @p top; @p speed > 0 streaks them leftwards (flying). */
void spx_Stars(int16_t top, uint32_t ms, float speed, float offset);
/** @brief The rocket, standing (@p up) or flying right, its nose at (x, y), @p flame 0-1. */
void spx_Rocket(int16_t x, int16_t y, bool up, float flame, uint32_t ms);

void spx_Draw(const Spx_View_t& v);

#endif
