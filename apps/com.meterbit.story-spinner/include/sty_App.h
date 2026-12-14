/**
 * @file sty_App.h
 * @brief Story Spinner's screens (sty_Ui.cpp, sty_Art.cpp) and what the app task (storySpinner.cpp) shows.
 */
#ifndef STY_APP_H
#define STY_APP_H

#include "sty_Model.h"
#include "kk_Kids.h"

#define STY_STORY_LEN 224

enum Sty_Screen_t : uint8_t { STY_SCR_PICK = 0, STY_SCR_SPIN, STY_SCR_TOLD, STY_SCR_STOP };

struct Sty_View_t {
    uint8_t screen;
    const Sty_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    uint8_t sel;                        /**< 0 all three reels, 1-3 one of them */
    bool spun;                          /**< there is a story (else the reels show "?") */
    uint8_t items[STY_REELS];           /**< what each reel shows (or lands on) */
    bool spinning[STY_REELS];
    uint8_t from[STY_REELS];            /**< a spinning reel: where it started */
    uint32_t pos[STY_REELS];            /**< ... and how far it has turned, in items x 256 */
    char story[STY_STORY_LEN];
    bool telling;                       /**< story time: the child tells it */
    uint32_t tellLeftMs, tellTotalMs;
    uint32_t frame;
    uint32_t confettiMs;
};

void sty_Draw(const Sty_View_t& v);
/** @brief Reel @p reel's picture @p item at @p scale, its colours at @p level (255 as drawn), rows outside
 *         @p clipTop..@p clipBottom left out. */
void sty_Draw_Art(int16_t x, int16_t y, uint8_t reel, uint8_t item, int scale, uint8_t level, int16_t clipTop, int16_t clipBottom);

#endif
