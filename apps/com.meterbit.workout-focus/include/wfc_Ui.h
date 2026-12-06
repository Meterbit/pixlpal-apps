/**
 * @file wfc_Ui.h
 * @brief Workout & Focus Coach's 256x128 screen (from y = 10): choosing what to do, a workout's big countdown, a focus
 *        session, the end of a workout, and the week.
 */
#ifndef WFC_UI_H
#define WFC_UI_H

#include "wfc_Model.h"

enum Wfc_Screen_t : uint8_t { WFC_SCR_HOME = 0, WFC_SCR_WORKOUT, WFC_SCR_FOCUS, WFC_SCR_DONE, WFC_SCR_WEEK };
enum Wfc_Focus_Phase_t : uint8_t { WFC_F_FOCUS = 0, WFC_F_SHORT, WFC_F_LONG };

struct Wfc_View_t {
    const Wfc_Settings_t* settings;
    const Wfc_Log_t* log;
    uint32_t now;                       /**< Unix */
    uint32_t today;                     /**< Days since 1970 */
    uint8_t screen;
    bool paused, blink;
    // Home.
    uint8_t selected;                   /**< The activity under the knob */
    // A workout.
    const Wfc_Plan_t* plan;
    const Wfc_Phase_t* phases;
    int count, index;
    uint32_t leftMs;                    /**< In this phase */
    uint32_t totalLeft;                 /**< Seconds, the whole workout */
    uint32_t totalSeconds;
    // Focus.
    uint8_t focusPhase;                 /**< Wfc_Focus_Phase_t */
    uint8_t inCycle;                    /**< Focus sessions done since the last long break */
    uint32_t focusLeftMs, focusSeconds;
    bool waiting;                       /**< The next part waits for a click */
    // The end of a workout.
    char doneTitle[32], doneLine1[48], doneLine2[48];
};

void wfc_Draw(const Wfc_View_t& v);
/** @brief The activities the home list shows (the custom workouts in use only), in order. Returns how many. */
int wfc_Home_List(const Wfc_Settings_t& s, uint8_t* list, int max);

#endif
