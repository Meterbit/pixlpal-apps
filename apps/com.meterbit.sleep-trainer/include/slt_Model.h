/**
 * @file slt_Model.h
 * @brief Sleep Trainer {19,10} (KIDS, ages 2-7): an "OK to wake" clock for a child's bedroom. The schedule (school
 *        nights and weekend nights, a nap, the "nearly time" window), what the parent sets, and the mornings a child
 *        stayed in bed. No panel, no sound: tested on a PC.
 *
 * A night belongs to the evening it starts: Friday and Saturday nights use the weekend times (waking on Saturday and
 * Sunday), the other five the school-night times. Bedtimes are evening times (16:00-23:59), wake times morning ones
 * (04:00-11:59), so a night always crosses midnight.
 */
#ifndef SLT_MODEL_H
#define SLT_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define SLT_SETTINGS_MAGIC  0x534C5431u     // "SLT1"
#define SLT_NVS_KEY         "sltSet"
#define SLT_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define SLT_MORNING_MIN     60              // the good-morning screen stays this long after the wake time
#define SLT_NAP_WAKE_MIN    10              // and this long after a nap

enum Slt_Phase_t : uint8_t { SLT_DAY = 0, SLT_SLEEP, SLT_NEARLY, SLT_WAKE };
enum Slt_Light_t : uint8_t { SLT_LIGHT_OFF = 0, SLT_LIGHT_RED, SLT_LIGHT_AMBER };

struct Slt_Settings_t {
    uint32_t magic;
    uint16_t bedSchool, wakeSchool;         /**< minutes after midnight: Sunday to Thursday nights */
    uint16_t bedWeekend, wakeWeekend;       /**< Friday and Saturday nights */
    uint16_t napStart;
    uint8_t napOn, napMinutes;
    uint8_t window;                         /**< minutes of "nearly time" before waking (0 none) */
    uint8_t light, lightLevel;              /**< Slt_Light_t, 1-10 */
    uint8_t nightBrightness;                /**< the panel at night, %, 0 leave it as it is */
    uint8_t lullaby;                        /**< a lullaby at bedtime */
    uint8_t ambient, ambientLevel;          /**< a focus sound at bedtime (SND_AMB_..., 0 none), 1-10 */
    uint8_t soundMinutes;                   /**< how long it plays, 0 all night */
    uint8_t speak, chime;                   /**< "Good morning" spoken; a chime at the wake time */
    uint8_t child;                          /**< the child who sleeps here (Kids Learning's place), 0xFF not chosen */
    // Mornings stayed in bed, each child: bit 0 is starDay, bit 1 the day before... (7 days kept).
    uint32_t starDay[SLT_CHILDREN];
    uint8_t stayed[SLT_CHILDREN];
    // The owner's brightness while the app dims the panel at night (put back if Pixlpal restarted meanwhile).
    uint8_t ownerBrightness, dimmed;
    uint8_t reserved[4];
};

void slt_Settings_Default(Slt_Settings_t& s);
void slt_Settings_Clamp(Slt_Settings_t& s);

/** @brief "19:30" to a minute of the day, or -1. */
int slt_Parse_Time(const char* text);
void slt_Time_Text(char* dest, size_t size, uint16_t minute, bool h24);

/** @brief The night starting on the evening of @p weekday (0 Sunday ... 6 Saturday) uses the weekend times. */
bool slt_Weekend_Night(uint8_t weekday);
uint16_t slt_Bed(const Slt_Settings_t& s, uint8_t weekday);
/** @brief The wake time the morning after the night of @p weekday. */
uint16_t slt_Wake(const Slt_Settings_t& s, uint8_t weekday);

struct Slt_Now_t {
    uint8_t phase;                          /**< Slt_Phase_t */
    bool nap;                               /**< the sleep (or its waking) is a nap */
    uint16_t wakeAt;                        /**< SLEEP, NEARLY, WAKE: the wake time (minute of the day) */
    int minutes;                            /**< SLEEP/NEARLY: to waking; WAKE: since waking; DAY: to the next sleep */
    bool nextIsNap;                         /**< DAY: the next sleep is a nap */
    uint8_t progress;                       /**< NEARLY: 0-255 through the window (the sunrise) */
};
/** @brief Where in the day local time @p weekday + @p minute is. */
Slt_Now_t slt_Now(const Slt_Settings_t& s, uint8_t weekday, uint16_t minute);

/** @brief A star for staying in bed on local day @p day (days since 1970). @return false if already given that day. */
bool slt_Stayed(Slt_Settings_t& s, uint8_t child, uint32_t day);
/** @brief Mornings stayed in bed in the 7 days to @p today. */
uint8_t slt_Stayed_Week(const Slt_Settings_t& s, uint8_t child, uint32_t today);
bool slt_Stayed_Today(const Slt_Settings_t& s, uint8_t child, uint32_t today);

/** @brief The night light's colour at @p level (0-255): red or amber (RGB888), black when off. */
uint32_t slt_Night_Colour(uint8_t light, uint8_t level);

#endif
