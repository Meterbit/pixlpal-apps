/**
 * @file anq_App.h
 * @brief Animal Quiz's screens (anq_Ui.cpp) and what the app task (animalQuiz.cpp) shows.
 */
#ifndef ANQ_APP_H
#define ANQ_APP_H

#include "anq_Model.h"
#include "kk_Kids.h"

enum Anq_Screen_t : uint8_t { ANQ_SCR_PICK = 0, ANQ_SCR_MENU, ANQ_SCR_ASK, ANQ_SCR_RESULT, ANQ_SCR_STOP };
enum Anq_Phase_t : uint8_t { ANQ_ASKING = 0, ANQ_RIGHT, ANQ_WRONG, ANQ_SHOW };

struct Anq_View_t {
    uint8_t screen;
    const Anq_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t level;                      /**< the child's level now (the gold star on the menu) */
    uint8_t menu;                       /**< the activity the knob is on */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    uint32_t ms;                        /**< for the little hop of a right answer */
    // A question.
    const Anq_Question_t* q;
    uint8_t activity;
    uint8_t number;                     /**< 1-8 */
    uint8_t cursor;
    uint8_t phase;                      /**< Anq_Phase_t */
    int8_t wrong;                       /**< the choice picked wrongly, -1 none */
    bool flash;
    uint32_t phaseMs;                   /**< since the phase began */
    // The result.
    uint8_t right;
    uint16_t stars;
    uint8_t met;                        /**< animals the child knows */
    bool levelUp, levelDown;
    uint8_t found[ANQ_ROUND];           /**< the animals of the round (shown on the result), bit 7: missed */
    uint32_t confettiMs;
};

void anq_Draw(const Anq_View_t& v);

#endif
