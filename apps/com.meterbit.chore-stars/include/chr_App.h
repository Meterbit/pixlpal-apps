/**
 * @file chr_App.h
 * @brief Chore Stars' screens (chr_Ui.cpp, chr_Art.cpp) and what the app task (choreStars.cpp) shows.
 */
#ifndef CHR_APP_H
#define CHR_APP_H

#include "chr_Model.h"
#include "kk_Kids.h"

enum Chr_Screen_t : uint8_t { CHR_SCR_PICK = 0, CHR_SCR_TODAY, CHR_SCR_WEEK, CHR_SCR_ALL_DONE };

struct Chr_View_t {
    uint8_t screen;
    const Chr_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t pick;                       /**< who is doing chores: the child selected */
    uint8_t child;                      /**< their place in Kids Learning */
    bool timeKnown;
    uint32_t today;
    uint8_t weekday;                    /**< today, 0 Sunday */
    uint8_t list[CHR_CHORES];           /**< today's chores for the child */
    uint8_t count;
    uint8_t cursor;                     /**< 0..count-1 a chore, count the week card */
    uint32_t frame;                     /**< animation steps (about 20 a second) */
    uint32_t popMs;                     /**< since a chore was ticked (0 none) */
    uint8_t popStars;
    bool bonus;                         /**< ALL_DONE: a bonus star was given */
    uint32_t confettiMs;
};

void chr_Draw(const Chr_View_t& v);
/** @brief A picture (Chr_Icon_t) at @p scale, its colours at @p level (255 as drawn). */
void chr_Draw_Art(int16_t x, int16_t y, uint8_t icon, int scale, uint8_t level);

#endif
