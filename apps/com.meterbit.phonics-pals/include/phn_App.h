/**
 * @file phn_App.h
 * @brief Phonics Pals' screens (phn_Ui.cpp) and what the app task (phonicsPals.cpp) shows.
 */
#ifndef PHN_APP_H
#define PHN_APP_H

#include "phn_Model.h"
#include "kk_Kids.h"

enum Phn_Screen_t : uint8_t { PHN_SCR_PICK = 0, PHN_SCR_MENU, PHN_SCR_ASK, PHN_SCR_RESULT, PHN_SCR_STOP };
enum Phn_Phase_t : uint8_t { PHN_ASKING = 0, PHN_RIGHT, PHN_WRONG, PHN_SHOW };

struct Phn_View_t {
    uint8_t screen;
    const Phn_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t level;                      /**< the child's level now (the gold star on the menu) */
    uint8_t menu;                       /**< the activity the knob is on */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    // A question.
    const Phn_Question_t* q;
    uint8_t activity;                   /**< the activity played (Phn_Level_t) */
    uint8_t number;                     /**< 1-8 */
    uint8_t cursor;                     /**< the choice the knob is on */
    uint8_t phase;                      /**< Phn_Phase_t */
    int8_t wrong;                       /**< the choice picked wrongly, -1 none */
    bool speak;                         /**< speaking on (else words are shown) */
    bool flash;                         /**< the answer lit (it flashes when shown) */
    // The result.
    uint8_t right;
    uint16_t stars;
    bool levelUp, levelDown;
    uint32_t confettiMs;                /**< since the celebration began, 0 none */
};

void phn_Draw(const Phn_View_t& v);

#endif
