/**
 * @file mem_App.h
 * @brief Memory Match's screens (mem_Ui.cpp) and what the app task (memoryMatch.cpp) shows.
 */
#ifndef MEM_APP_H
#define MEM_APP_H

#include "mem_Model.h"
#include "kk_Kids.h"

enum Mem_Screen_t : uint8_t { MEM_SCR_PICK = 0, MEM_SCR_MENU, MEM_SCR_PARTNER, MEM_SCR_GAME, MEM_SCR_RESULT, MEM_SCR_STOP };
enum Mem_Phase_t : uint8_t { MEM_PEEK = 0, MEM_PLAY, MEM_MATCH, MEM_MISS, MEM_SWAP };

#define MEM_MENU_TWO  MEM_THEMES            // the menu's last tile: two players

struct Mem_View_t {
    uint8_t screen;
    const Mem_Settings_t* s;
    const Kk_Session_t* k;
    uint8_t level;                      /**< the child's level now */
    uint8_t menu;                       /**< the tile the knob is on: a set, or MEM_MENU_TWO */
    bool twoTile;                       /**< the two-player tile shows */
    uint8_t pick;                       /**< who is playing / the partner: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    // A game.
    const Mem_Game_t* g;
    uint8_t phase;                      /**< Mem_Phase_t */
    uint8_t cursor;
    uint8_t matchA, matchB;             /**< the pair just found (MEM_NONE none) */
    uint8_t flipCard[2];                /**< cards turning over (MEM_NONE none) */
    uint8_t flipT;                      /**< 0-255: how far they have turned */
    bool flipUp;                        /**< turning face up (else face down) */
    bool flipAll;                       /**< every card is turning (after the peek) */
    uint8_t names[2];                   /**< two players: their places in the session */
    uint32_t ms;                        /**< for the glow on a match */
    // The result.
    uint8_t rating;
    uint16_t stars;                     /**< one player */
    uint16_t starsP[2];                 /**< two players: each one's */
    bool newBest, levelUp, levelDown;
    uint16_t best;
    uint32_t confettiMs;                /**< since the celebration began, 0 none */
};

void mem_Draw(const Mem_View_t& v);

#endif
