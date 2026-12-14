/**
 * @file vrk_App.h
 * @brief Voice Rocket's screens (vrk_Ui.cpp) and what the app task (voiceRocket.cpp) shows.
 */
#ifndef VRK_APP_H
#define VRK_APP_H

#include "vrk_Model.h"
#include "kk_Kids.h"

enum Vrk_Screen_t : uint8_t { VRK_SCR_PICK = 0, VRK_SCR_MENU, VRK_SCR_CALIBRATE, VRK_SCR_LAUNCH, VRK_SCR_FLY, VRK_SCR_QUIET,
                              VRK_SCR_RESULT, VRK_SCR_NO_MIC, VRK_SCR_STOP };
enum Vrk_Mode_t : uint8_t { VRK_LAUNCH = 0, VRK_FLY, VRK_QUIET };

#define VRK_FLY_TOP 22
#define VRK_FLY_BOTTOM 117              // the ground is below
#define VRK_ROCKET_X 52                 // Fly: where the rocket is across the screen
#define VRK_GATE_EVERY 96               // Fly: pixels between clouds
#define VRK_GATE_W 22

struct Vrk_Gate_t {
    float x;                            /**< the left of the cloud column, on the screen */
    int16_t centre, gap;                /**< the gap's middle and height */
    bool star, caught, bumped;
};

struct Vrk_View_t {
    uint8_t screen;
    uint8_t mode;                       /**< Vrk_Mode_t, of the game being played */
    const Vrk_Settings_t* s;
    const Kk_Session_t* k;
    uint32_t ms;
    uint8_t menu, pick, stop;
    float lift;                         /**< the voice now, 0-1 (smoothed) */
    float calibrate;                    /**< 0-1 through measuring the room */
    // Launch.
    float fuel;                         /**< 0-1; full lifts off */
    bool flying;
    float altitude;                     /**< 0 - VRK_SPACE */
    uint32_t flightMs;
    // Fly.
    const Vrk_Gate_t* gates;
    uint8_t gateCount;
    float rocketY;
    float travelled;                    /**< pixels flown (the stars behind move with it) */
    uint8_t passed, caught, bumps;
    uint32_t blinkUntil;
    // Quiet.
    float quietMs;                      /**< quiet so far */
    float hover;                        /**< how far the noise has lifted the rocket off its pad, pixels */
    bool noisy;
    // The result.
    uint16_t stars;
    bool newBest;
    uint16_t best;
    uint32_t confettiMs;
};

void vrk_Draw(const Vrk_View_t& v);

#endif
