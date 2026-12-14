/**
 * @file pno_App.h
 * @brief Piano Lights' screens (pno_Ui.cpp) and what the app task (pianoLights.cpp) shows.
 */
#ifndef PNO_APP_H
#define PNO_APP_H

#include "pno_Model.h"
#include "kk_Kids.h"

enum Pno_Screen_t : uint8_t { PNO_SCR_PICK = 0, PNO_SCR_MENU, PNO_SCR_FREE, PNO_SCR_SONGS, PNO_SCR_LEARN, PNO_SCR_SONG_DONE,
                              PNO_SCR_ECHO, PNO_SCR_ECHO_DONE, PNO_SCR_STOP };
enum Pno_Echo_Phase_t : uint8_t { PNO_ECHO_READY = 0, PNO_ECHO_LISTEN, PNO_ECHO_TURN, PNO_ECHO_GOOD, PNO_ECHO_FAIL };

#define PNO_LIGHTS 16

/** @brief A light rising from a key played in Free Play: from @p start, held until @p end (0 still held). */
struct Pno_Light_t { int8_t key; uint32_t start, end; };

struct Pno_View_t {
    uint8_t screen;
    const Pno_Settings_t* s;
    const Kk_Session_t* k;
    uint32_t ms;
    uint8_t menu;                       /**< 0 free play, 1 songs, 2 echo */
    uint8_t pick;                       /**< who is playing: the child selected */
    uint8_t stop;                       /**< Kk_Stop_t */
    bool keyboard;                      /**< a USB keyboard is in */
    // The piano.
    uint8_t glow[PNO_KEYS];             /**< how brightly each key is lit, 0-255 */
    int8_t wrong;                       /**< a key played that wasn't the one wanted, -1 none */
    uint8_t cursor;                     /**< the white key the knob is on */
    bool showCursor;
    uint8_t sound;                      /**< Pno_Sound_t */
    int8_t lastKey;                     /**< the key played last, -1 none */
    const Pno_Light_t* lights;
    // Learn a Song.
    uint8_t song, pos, mistakes;
    float scroll;                       /**< where the falling notes are, in half beats (follows pos smoothly) */
    bool demo;                          /**< the song is being played to the child */
    int8_t demoKey;
    // Echo.
    uint8_t phase;                      /**< Pno_Echo_Phase_t */
    uint8_t phrase[PNO_PHRASE_MAX], length, input, tries, copied, best;
    // Results.
    uint8_t songStars;
    uint16_t stars;
    bool newBest, firstTime;
    uint32_t confettiMs;                /**< since the celebration began, 0 none */
};

void pno_Draw(const Pno_View_t& v);

#endif
