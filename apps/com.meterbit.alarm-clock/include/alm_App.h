/**
 * @file alm_App.h
 * @brief Alarm Clock's screens (alm_Ui.cpp) and what the app task (alarmClock.cpp) shows.
 */
#ifndef ALM_APP_H
#define ALM_APP_H

#include "alm_Model.h"

enum Alm_Screen_t : uint8_t { ALM_SCR_WAIT = 0, ALM_SCR_CLOCK, ALM_SCR_LIST, ALM_SCR_SKIP, ALM_SCR_RING, ALM_SCR_SNOOZE };

struct Alm_View_t {
    uint8_t screen;
    const Alm_Settings_t* s;
    bool h24;
    bool night;                         /**< dim red (the clock screens) */
    uint16_t minute;                    /**< now, after midnight */
    uint8_t second, weekday, day, month;
    // The clock: the next alarm.
    int8_t next;                        /**< -1 none */
    uint32_t nextAway;                  /**< minutes */
    bool skipping;                      /**< an occurrence is skipped */
    uint16_t skipMinute;
    uint8_t skipWeekday;
    int8_t missed;                      /**< an alarm that rang unanswered, shown until the knob is used; -1 none */
    uint16_t missedMinute;
    // The list.
    uint8_t cursor;                     /**< the row (of the alarms set up) */
    // The skip question.
    bool undoSkip;                      /**< the question is "ring it after all?" */
    // Ringing or snoozed.
    int8_t ringing;                     /**< the alarm */
    uint32_t animMs;                    /**< for the bells */
    uint32_t snoozeLeft;                /**< seconds */
    bool radioFallback;                 /**< the radio didn't play: a chime instead */
};

void alm_Draw(const Alm_View_t& v);

#endif
