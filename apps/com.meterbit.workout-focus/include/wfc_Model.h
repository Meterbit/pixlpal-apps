/**
 * @file wfc_Model.h
 * @brief Workout & Focus Coach {14,1}: the workouts (five built in, three the user makes), their timeline of phases,
 *        the spoken cues in five languages, the focus (Pomodoro) settings, and the week's log and streaks.
 *        No Arduino, so it can be tested on a PC.
 */
#ifndef WFC_MODEL_H
#define WFC_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define WFC_NVS_KEY         "wfcSet"
#define WFC_LOG_KEY         "wfcLog"
#define WFC_SETTINGS_MAGIC  0xF0C14001u

#define WFC_EX_MAX          12          /**< Exercises in a workout (taken in turn, round by round) */
#define WFC_EX_LEN          32
#define WFC_PRESETS         5
#define WFC_CUSTOM          3
#define WFC_PLANS           (WFC_PRESETS + WFC_CUSTOM)
#define WFC_FOCUS           WFC_PLANS   /**< The activity number of focus (after the eight workouts) */
#define WFC_ACTIVITIES      (WFC_PLANS + 1)
#define WFC_PHASES_MAX      260

enum Wfc_Style_t : uint8_t { WFC_INTERVALS = 0, WFC_STRETCH };   // stretching: "hold" and "switch" instead of work and rest
enum Wfc_Phase_Type_t : uint8_t { WFC_WARMUP = 0, WFC_WORK, WFC_REST, WFC_SET_REST, WFC_COOLDOWN };
enum Wfc_Language_t : uint8_t { WFC_EN = 0, WFC_FR, WFC_ES, WFC_DE, WFC_PT, WFC_LANGUAGES };
enum Wfc_Ambient_t : uint8_t { WFC_AMB_OFF = 0, WFC_AMB_RAIN, WFC_AMB_CAFE, WFC_AMB_BROWN, WFC_AMB_PINK, WFC_AMB_WHITE, WFC_AMB_OCEAN,
                               WFC_AMB_FIRE, WFC_AMBIENTS };

/** @brief A workout, with its exercises' names in the chosen language. */
struct Wfc_Plan_t {
    char name[24];
    uint16_t warmup, work, rest, setRest, cooldown;     /**< Seconds (work 5-600, the others 0-600) */
    uint8_t rounds;                                     /**< Work intervals in a set (1-30) */
    uint8_t sets;                                       /**< 1-10 */
    uint8_t style;                                      /**< Wfc_Style_t */
    uint8_t exCount;
    char ex[WFC_EX_MAX][WFC_EX_LEN];
};

struct Wfc_Settings_t {
    uint32_t magic;
    Wfc_Plan_t custom[WFC_CUSTOM];
    uint8_t activity;                   /**< What the knob and the phone's START start: 0-7 a workout, 8 focus */
    uint8_t editSlot;                   /**< The custom workout the phone edits */
    // Voice and sound.
    uint8_t voice;                      /**< Spoken cues (they need the internet; beeps do not) */
    uint8_t language;                   /**< Wfc_Language_t */
    uint8_t beeps;                      /**< 3, 2, 1 */
    uint8_t tenSeconds;                 /**< "10 seconds" and "halfway" during work */
    uint8_t volume;                     /**< 1-10 */
    // Focus.
    uint8_t focusMin, shortMin, longMin;
    uint8_t longEvery;                  /**< A long break after this many focus sessions (2-8) */
    uint8_t goal;                       /**< Focus sessions a day (1-16) */
    uint8_t autoStart;                  /**< Breaks and focus follow on by themselves */
    uint8_t ambient;                    /**< Wfc_Ambient_t */
    uint8_t ambientLevel;               /**< 1-10 */
    uint8_t ambientInBreaks;
    uint8_t endVoice;                   /**< Say "time for a break" etc. (else a chime only) */
    char task[40];                      /**< What the user is focusing on */
};

void wfc_Settings_Default(Wfc_Settings_t& s);
void wfc_Settings_Clamp(Wfc_Settings_t& s);
void wfc_Plan_Clamp(Wfc_Plan_t& p);

/** @brief Workout @p index (0-4 built in, 5-7 the user's) with names in @p language. False if out of range. */
bool wfc_Plan(const Wfc_Settings_t& s, uint8_t index, Wfc_Plan_t& plan);
const char* wfc_Activity_Name(const Wfc_Settings_t& s, uint8_t index);
/** @brief A custom workout is in use when it has at least one exercise. */
bool wfc_Custom_Used(const Wfc_Plan_t& p);
/** @brief "Squats, push-ups, lunges" into the plan's exercises (at most 12); false if none. */
bool wfc_Parse_Exercises(const char* text, Wfc_Plan_t& p);
/** @brief The plan's exercises joined by ", ". */
void wfc_Join_Exercises(const Wfc_Plan_t& p, char* dest, size_t size);

/** @brief One step of a workout. */
struct Wfc_Phase_t {
    uint8_t type;                       /**< Wfc_Phase_Type_t */
    uint16_t seconds;
    uint8_t round, set;                 /**< 1-based */
    uint8_t ex;                         /**< The exercise (work), or the next one (rest) */
};
/** @brief The workout's phases in order: warm-up, work and rest round by round, a rest between sets, cool-down. */
int wfc_Phases(const Wfc_Plan_t& p, Wfc_Phase_t* out, int max);
uint32_t wfc_Total_Seconds(const Wfc_Phase_t* phases, int count);

// Spoken cues ------------------------------------------------------------------------------------------------------
enum Wfc_Cue_t : uint8_t {
    WFC_CUE_WARMUP = 0, WFC_CUE_GO, WFC_CUE_LAST, WFC_CUE_REST_NEXT, WFC_CUE_SET_DONE, WFC_CUE_COOLDOWN, WFC_CUE_TEN, WFC_CUE_TEN_LAST,
    WFC_CUE_HALF, WFC_CUE_DONE, WFC_CUE_HOLD, WFC_CUE_SWITCH_NEXT, WFC_CUE_FOCUS, WFC_CUE_SHORT, WFC_CUE_LONG, WFC_CUE_BACK, WFC_CUE_GOAL,
    WFC_CUES
};
/** @brief The cue's words in @p language; %s (an exercise) or %d (a set) filled in from @p text / @p number. */
void wfc_Cue(char* dest, size_t size, uint8_t language, uint8_t cue, const char* text, int number);
/** @brief Google's speech language code: "en", "fr"... */
const char* wfc_Language_Code(uint8_t language);
const char* wfc_Phase_Name(uint8_t type, uint8_t style);
const char* wfc_Ambient_Name(uint8_t ambient);

// The week ---------------------------------------------------------------------------------------------------------
struct Wfc_Day_t {
    uint32_t day;                       /**< Days since 1970 (0: unused) */
    uint16_t workoutMin, focusMin;
    uint8_t workouts, sessions;
};
struct Wfc_Log_t {
    uint32_t magic;
    Wfc_Day_t days[7];
    uint32_t lastWorkoutDay, lastFocusDay;
    uint16_t workoutStreak, focusStreak, bestWorkoutStreak, bestFocusStreak;
    uint32_t totalWorkouts, totalFocusMin;
};
void wfc_Log_Clear(Wfc_Log_t& log);
/** @brief The day's entry (made, replacing the oldest, if new). */
Wfc_Day_t& wfc_Log_Day(Wfc_Log_t& log, uint32_t day);
/** @brief The day's entry, or nullptr. */
const Wfc_Day_t* wfc_Log_Find(const Wfc_Log_t& log, uint32_t day);
/** @brief A workout: its minutes, and (if @p counts: finished, or most of it done) the streak. */
void wfc_Log_Workout(Wfc_Log_t& log, uint32_t day, uint32_t seconds, bool counts);
/** @brief Focus minutes, and a finished session (for the streak and the goal). */
void wfc_Log_Focus(Wfc_Log_t& log, uint32_t day, uint32_t minutes, bool session);
/** @brief The streak as of @p today: kept while the last day was today or yesterday, else 0. */
uint16_t wfc_Streak(uint32_t lastDay, uint16_t streak, uint32_t today);

/** @brief "1:05", "12:00", "1:02:30" */
void wfc_Clock(char* dest, size_t size, uint32_t seconds);

#endif
