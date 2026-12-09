/**
 * @file pet_App.h
 * @brief Pixel Pet's screens (pet_Ui.cpp) and what the app task (pixelPet.cpp) shows.
 */
#ifndef PET_APP_H
#define PET_APP_H

#include "pet_Model.h"
#include "kk_Kids.h"

enum Pet_Screen_t : uint8_t { PET_SCR_PICK = 0, PET_SCR_HOME, PET_SCR_FEED, PET_SCR_GAME, PET_SCR_INFO, PET_SCR_STOP };
/** What the pet is doing on the home screen. */
enum Pet_Act_t : uint8_t { PET_ACT_NONE = 0, PET_ACT_EAT, PET_ACT_TREAT, PET_ACT_WASH, PET_ACT_SLEEP, PET_ACT_JOY,
                           PET_ACT_HATCH, PET_ACT_TAP };
enum Pet_Menu_t : uint8_t { PET_MENU_FEED = 0, PET_MENU_PLAY, PET_MENU_WASH, PET_MENU_SLEEP, PET_MENU_INFO, PET_MENU_COUNT };

#define PET_DROPS 8
struct Pet_Drop_t { int16_t x, y; uint8_t live; };

struct Pet_View_t {
    uint8_t screen;
    const Pet_t* pet;
    const Kk_Session_t* k;
    uint8_t menu;                       /**< Pet_Menu_t */
    uint8_t feed;                       /**< 0 food, 1 a treat, 2 back */
    uint8_t pick;
    uint8_t stop;                       /**< Kk_Stop_t */
    uint8_t act;                        /**< Pet_Act_t */
    uint32_t actMs;                     /**< since the act began */
    uint32_t ms;                        /**< the animation clock */
    uint8_t look;                       /**< 0 ahead, 1 left, 2 right */
    const char* banner;                 /**< a line at the top of the scene, or nullptr */
    const char* line;                   /**< what the pet says now, or nullptr for its mood */
    // The catch game.
    int16_t gameX;
    uint8_t caught;
    uint16_t gameLeftMs;
    const Pet_Drop_t* drops;
};

void pet_Draw(const Pet_View_t& v);

#endif
