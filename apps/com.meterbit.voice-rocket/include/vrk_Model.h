/**
 * @file vrk_Model.h
 * @brief Voice Rocket {19,22} (KIDS, ages 4-12): the louder the child sings, hums or shouts, the higher a pixel rocket
 *        flies. Launch (make noise for about 3 seconds to lift off, then fly up through the sky to space), Fly (steer
 *        between clouds with your voice, collecting stars) and the Quiet Challenge (keep the rocket on its pad by being
 *        still and quiet). Only the room's loudness is used: nothing is recorded. The settings, the voice-to-height
 *        sums, the clouds, the stars and the bests. No panel, no microphone: tested on a PC.
 */
#ifndef VRK_MODEL_H
#define VRK_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define VRK_SETTINGS_MAGIC  0x56524B31u     // "VRK1"
#define VRK_NVS_KEY         "vrkSet"
#define VRK_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define VRK_BY_AGE          255
#define VRK_SPEEDS          3
#define VRK_GATES           16              // clouds to fly through in a game of Fly
#define VRK_SPACE           1000            // how high space is (Launch)

enum Vrk_Voice_t : uint8_t { VRK_VOICE_SOFT = 0, VRK_VOICE_NORMAL, VRK_VOICE_LOUD };
enum Vrk_Speed_t : uint8_t { VRK_GENTLE = 0, VRK_STEADY, VRK_QUICK };

struct Vrk_Settings_t {
    uint32_t magic;
    uint8_t voice;                          /**< Vrk_Voice_t: how loud it takes to fly to the top */
    uint8_t quietSeconds;                   /**< the Quiet Challenge: 10, 20, 30 or 60 */
    uint8_t speed;                          /**< Vrk_Speed_t for Fly, or VRK_BY_AGE */
    uint8_t reserved0;
    uint16_t launches[VRK_CHILDREN];
    uint16_t bestLaunch[VRK_CHILDREN];      /**< the quickest trip to space, tenths of a second (0 none yet) */
    uint8_t flyBest[VRK_CHILDREN];          /**< the most stars caught in a game of Fly */
    uint16_t flyGames[VRK_CHILDREN];
    uint16_t quietWins[VRK_CHILDREN];
    uint8_t reserved[4];
};

void vrk_Settings_Default(Vrk_Settings_t& s);
void vrk_Settings_Clamp(Vrk_Settings_t& s);

// The voice ---------------------------------------------------------------------------------------------------------------
/** @brief dB above the room's quiet that fly the rocket to the top. */
float vrk_Range_Db(uint8_t voice);
/** @brief The room's quiet from the levels heard while it was calibrated (dB): the 30th percentile, so a cough or a
 *         chair scraping doesn't count. Sorts @p levels. */
float vrk_Quiet_Level(float* levels, int count);
/** @brief How high the voice lifts the rocket, 0-1: nothing for the first 4 dB over the room, the top at the range. */
float vrk_Lift(float db, float quietDb, uint8_t voice);
/** @brief A level moved towards @p target: quickly up (a voice starting), more slowly down. @p dtMs since the last. */
float vrk_Smooth(float level, float target, uint32_t dtMs);

// Launch ------------------------------------------------------------------------------------------------------------------
/** @brief Fuel added for @p dtMs at @p lift: about 3 seconds of a good noise fill it; quiet lets it drain slowly. */
float vrk_Fuel(float fuel, float lift, uint32_t dtMs);
/** @brief Climbing speed (units a second, space at VRK_SPACE): always a little, much more with a voice. */
float vrk_Climb(float lift);
const char* vrk_Layer_Name(float altitude);
/** @brief Stars for reaching space: 3, and 1 more for a new best time. */
uint16_t vrk_Launch_Stars(bool newBest);

// Fly ---------------------------------------------------------------------------------------------------------------------
uint8_t vrk_Speed_For_Age(uint8_t age);
const char* vrk_Speed_Name(uint8_t speed);
/** @brief Pixels a second the clouds come at, and the gap between them (pixels). */
float vrk_Scroll(uint8_t speed);
int vrk_Gap(uint8_t speed);
uint32_t vrk_Random(uint32_t& state);
/** @brief Where the next gap is (its middle), between @p top and @p bottom: never far from the last one, so a voice can
 *         follow, and now and then low down, to rest the voice. */
int vrk_Next_Gap(int last, int top, int bottom, int gap, uint32_t& rng);
/** @brief Stars to the child's total for catching @p caught of VRK_GATES: one for every two, 2 more for a new best. */
uint16_t vrk_Fly_Stars(uint8_t caught, bool newBest);

// The Quiet Challenge ----------------------------------------------------------------------------------------------------
/** @brief Above this lift, the room isn't quiet: the rocket wobbles and the time waits. */
float vrk_Quiet_Limit(void);
uint16_t vrk_Quiet_Stars(uint8_t seconds);

#endif
