/**
 * @file ngd_App.h
 * @brief Number Garden's screens (ngd_Ui.cpp) and what the app task (numberGarden.cpp) shows.
 */
#ifndef NGD_APP_H
#define NGD_APP_H

#include "ngd_Model.h"
#include "kk_Kids.h"

enum Ngd_Screen_t : uint8_t { NGD_SCR_PICK = 0, NGD_SCR_MENU, NGD_SCR_ASK, NGD_SCR_RESULT, NGD_SCR_STOP };
enum Ngd_Phase_t : uint8_t { NGD_ASKING = 0, NGD_RIGHT, NGD_WRONG, NGD_SHOW };
enum Ngd_Mark_t : uint8_t { NGD_MARK_NONE = 0, NGD_MARK_RIGHT, NGD_MARK_MISSED };

struct Ngd_View_t {
    uint8_t screen;
    const Ngd_Settings_t* s;
    const Kk_Session_t* k;
    const Ngd_Garden_t* garden;         /**< the child's garden */
    uint8_t level;                      /**< the child's level now (the gold star on the menu) */
    uint8_t menu;                       /**< the activity the knob is on */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    uint8_t grewOvernight;              /**< plants that grew since the last visit (the menu says so) */
    uint32_t ms;                        /**< for the bee and the sparkles */
    // A question.
    const Ngd_Question_t* q;
    uint8_t activity;
    uint8_t number;                     /**< 1-8 */
    uint8_t cursor;
    uint8_t phase;                      /**< Ngd_Phase_t */
    int8_t wrong;                       /**< the choice picked wrongly, -1 none */
    bool flash;
    uint8_t marks[NGD_ROUND];           /**< Ngd_Mark_t: how each question went (the row of flowers) */
    uint32_t markMs;                    /**< since the last flower came up */
    // The result.
    uint8_t right;
    uint16_t stars;
    bool levelUp, levelDown, complete;
    uint32_t grown;                     /**< bit per place that grew this round (they sparkle) */
    uint32_t confettiMs;
};

void ngd_Draw(const Ngd_View_t& v);

#endif
