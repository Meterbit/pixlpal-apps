/**
 * @file slt_App.h
 * @brief Sleep Trainer's screens (slt_Ui.cpp) and what the app task (sleepTrainer.cpp) shows.
 */
#ifndef SLT_APP_H
#define SLT_APP_H

#include "slt_Model.h"
#include "kk_Kids.h"

enum Slt_Screen_t : uint8_t { SLT_SCR_PICK = 0, SLT_SCR_MAIN, SLT_SCR_INFO };

struct Slt_View_t {
    uint8_t screen;
    const Slt_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t pick;                       /**< who sleeps here: the child selected */
    bool timeKnown;                     /**< Pixlpal has the time */
    Slt_Now_t now;
    uint16_t minute;                    /**< local, after midnight */
    uint8_t weekday;
    bool h24;
    bool starToday;                     /**< the star for this morning was given */
    bool justStarred;                   /**< ... a moment ago: the celebration */
    bool test;                          /**< "test the morning" from the phone */
    bool note;                          /**< a press at night: "still sleeping time" */
    uint32_t frame;                     /**< for slow animation (twinkles, z's) */
    uint32_t confettiMs;
};

void slt_Draw(const Slt_View_t& v);

#endif
