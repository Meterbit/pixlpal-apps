/**
 * @file ecl_App.h
 * @brief Echo Lights' screens (ecl_Ui.cpp) and what the app task (echoLights.cpp) shows.
 */
#ifndef ECL_APP_H
#define ECL_APP_H

#include "ecl_Model.h"
#include "kk_Kids.h"

enum Ecl_Screen_t : uint8_t { ECL_SCR_PICK = 0, ECL_SCR_MENU, ECL_SCR_GAME, ECL_SCR_RESULT, ECL_SCR_FREE, ECL_SCR_STOP };
enum Ecl_Phase_t : uint8_t { ECL_READY = 0, ECL_SHOW, ECL_TURN, ECL_GOOD, ECL_FAIL };

struct Ecl_View_t {
    uint8_t screen;
    const Ecl_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t level;
    uint8_t menu;                       /**< 0 play, 1 free play */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    // A game, or free play.
    uint8_t phase;                      /**< Ecl_Phase_t */
    uint8_t pads;
    uint8_t length, input;              /**< the sequence so far, the steps repeated this turn */
    int8_t lit;                         /**< the pad lit, -1 none */
    uint8_t cursor;                     /**< the pad the knob is on */
    bool showCursor;
    uint8_t tries;                      /**< tries left in this game (hearts) */
    // The result.
    uint8_t score, best;
    bool newBest, levelUp, levelDown;
    uint16_t stars;
    uint32_t confettiMs;                /**< since the celebration began, 0 none */
};

void ecl_Draw(const Ecl_View_t& v);

#endif
