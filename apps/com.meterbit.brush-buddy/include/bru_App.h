/**
 * @file bru_App.h
 * @brief Brush Buddy's screens (bru_Ui.cpp) and what the app task (brushBuddy.cpp) shows.
 */
#ifndef BRU_APP_H
#define BRU_APP_H

#include "bru_Model.h"
#include "kk_Kids.h"

enum Bru_Screen_t : uint8_t { BRU_SCR_PICK = 0, BRU_SCR_MENU, BRU_SCR_BRUSH, BRU_SCR_DONE, BRU_SCR_WEEK };
enum Bru_Phase_t : uint8_t { BRU_READY = 0, BRU_BRUSHING, BRU_PAUSED };

struct Bru_View_t {
    uint8_t screen;
    const Bru_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t pick;                       /**< who is brushing: the child selected */
    uint8_t menu;                       /**< 0 brush, 1 my week */
    uint32_t frame;                     /**< animation steps (about 20 a second) */
    // Today, for the child.
    bool timeKnown;
    bool evening;                       /**< now is the evening's brush */
    uint32_t today;                     /**< local day */
    uint8_t weekday;                    /**< today, 0 Sunday */
    // Brushing.
    uint8_t phase;                      /**< Bru_Phase_t */
    uint8_t countdown;                  /**< READY: 3, 2, 1 */
    uint8_t zone;                       /**< BRU_ZONES when finished */
    uint32_t elapsedMs, totalMs;
    // The end.
    uint8_t stars;                      /**< earned by this brush */
    bool fullDay;                       /**< morning and evening both done today, just now */
    uint32_t confettiMs;
};

void bru_Draw(const Bru_View_t& v);

#endif
