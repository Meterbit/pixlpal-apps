/**
 * @file flx_App.h
 * @brief Flag Explorer's screens (flx_Ui.cpp) and what the app task (flagExplorer.cpp) shows.
 */
#ifndef FLX_APP_H
#define FLX_APP_H

#include "flx_Model.h"
#include "kk_Kids.h"
#include "mtb_kit_image.h"

enum Flx_Screen_t : uint8_t { FLX_SCR_PICK = 0, FLX_SCR_MENU, FLX_SCR_EXPLORE, FLX_SCR_ASK, FLX_SCR_RESULT, FLX_SCR_PASSPORT, FLX_SCR_STOP };
enum Flx_Phase_t : uint8_t { FLX_ASKING = 0, FLX_RIGHT, FLX_WRONG, FLX_SHOW };
enum Flx_Menu_t : uint8_t { FLX_MENU_EXPLORE = 0, FLX_MENU_QUIZ, FLX_MENU_PASSPORT, FLX_MENU_COUNT };

/** @brief Draws country @p country's flag fitted into @p box (or "loading" / "no flag" there). Set by the app task. */
typedef void (*Flx_Flag_Fn)(int country, Mtb_Kit_Box_t box);

struct Flx_View_t {
    uint8_t screen;
    const Flx_Settings_t* s;
    const Kk_Session_t* k;
    Flx_Flag_Fn flag;
    uint8_t real;                       /**< the child's place in Kids Learning (passport, level) */
    uint8_t level;                      /**< the child's level now */
    uint8_t menu;                       /**< Flx_Menu_t the knob is on */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    bool speak;                         /**< speaking on */
    // Explore and the passport: a country in a list.
    int16_t country;                    /**< -1 none */
    int16_t position, total;            /**< 1-based place in the list */
    uint32_t animMs;                    /**< since the page changed (a short slide in), 0 still */
    int8_t direction;                   /**< which way it slides */
    // The quiz.
    const Flx_Question_t* q;
    uint8_t number;                     /**< 1-8 */
    uint8_t cursor;                     /**< the choice the knob is on */
    uint8_t phase;                      /**< Flx_Phase_t */
    int8_t wrong;                       /**< the choice picked wrongly, -1 none */
    bool flash;                         /**< the answer lit (it flashes when shown) */
    bool newStamp;                      /**< this answer stamped a new country in the passport */
    // The result.
    uint8_t right, newStamps;
    uint16_t stars;
    bool levelUp, levelDown;
    uint32_t confettiMs;                /**< since the celebration began, 0 none */
};

void flx_Draw(const Flx_View_t& v);

#endif
