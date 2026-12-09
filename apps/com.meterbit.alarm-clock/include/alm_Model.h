/**
 * @file alm_Model.h
 * @brief Alarm Clock {0,5}: up to eight alarms (time, days, label, sound, volume, fade-up), snooze, skipping the next
 *        one, night colours, and when each alarm is due. No panel, no sound: tested on a PC.
 *
 * Times are local: minutes after midnight and a weekday (0 Sunday). "Minute stamps" are Unix seconds / 60, so an
 * alarm rings once in its minute even if the app opens again within it, and a skipped or snoozed one is known again.
 */
#ifndef ALM_MODEL_H
#define ALM_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define ALM_SETTINGS_MAGIC  0x414C4D31u     // "ALM1"
#define ALM_NVS_KEY         "almSet"
#define ALM_COUNT           8
#define ALM_LABEL_LEN       24
#define ALM_URL_LEN         200

enum Alm_Days_t : uint8_t { ALM_EVERY_DAY = 0, ALM_WEEKDAYS, ALM_WEEKENDS, ALM_CHOSEN, ALM_ONCE, ALM_DAYS_MODES };
enum Alm_Sound_t : uint8_t { ALM_SND_SUNRISE = 0, ALM_SND_MEADOW, ALM_SND_MUSIC_BOX, ALM_SND_BEEP, ALM_SND_OCEAN, ALM_SND_RAIN,
                             ALM_SND_RADIO, ALM_SOUNDS };

struct Alm_Alarm_t {
    uint8_t used;                   /**< set up from the phone (a deleted one is not) */
    uint8_t on;
    uint16_t minute;                /**< after midnight */
    uint8_t days;                   /**< Alm_Days_t */
    uint8_t chosen;                 /**< ALM_CHOSEN: bit 0 Sunday ... bit 6 Saturday */
    uint8_t sound;                  /**< Alm_Sound_t */
    uint8_t volume;                 /**< 1-10 */
    uint8_t fade;                   /**< minutes to rise from quiet to the volume, 0 at once */
    uint8_t reserved[3];
    char label[ALM_LABEL_LEN];
    char url[ALM_URL_LEN];          /**< ALM_SND_RADIO: the stream */
};

struct Alm_Settings_t {
    uint32_t magic;
    Alm_Alarm_t alarms[ALM_COUNT];
    uint32_t lastRung[ALM_COUNT];   /**< the minute stamp each last rang (or was skipped) */
    uint32_t skipAt;                /**< the minute stamp of an occurrence to skip, 0 none */
    uint32_t snoozeUntil;           /**< Unix seconds the snoozed alarm rings again, 0 none */
    uint8_t snoozeAlarm;
    uint8_t snoozeMin;              /**< 1-30 */
    uint8_t autoStopMin;            /**< 1-60: ringing stops by itself after this (a missed alarm) */
    uint8_t speak;                  /**< say the time and date after the sound starts */
    uint8_t night;                  /**< dim red digits between nightFrom and nightTo */
    uint8_t nightLevel;             /**< 1 dim, 2 dimmer, 3 darkest */
    uint16_t nightFrom, nightTo;    /**< minutes after midnight */
    uint8_t reserved[4];
};

void alm_Alarm_Default(Alm_Alarm_t& a);
void alm_Settings_Default(Alm_Settings_t& s);
void alm_Settings_Clamp(Alm_Settings_t& s);

/** @brief The alarm rings on this weekday (0 Sunday). A once alarm rings on any day (and then turns itself off). */
bool alm_Day_Matches(const Alm_Alarm_t& a, uint8_t weekday);
/** @brief Due now: on, its day, its minute, and not already rung (or skipped) in this minute. */
bool alm_Due(const Alm_Settings_t& s, uint8_t i, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp);
/** @brief The first alarm due now (-1 none). A skipped occurrence is marked rung, its skip cleared (and a once alarm
 *  turned off) and is not returned; @p skipped tells that it happened. A returned once alarm is turned off. */
int alm_Take_Due(Alm_Settings_t& s, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp, bool* skipped);
/** @brief The next alarm to ring after now, skipping the skipped occurrence: its index (-1 none) and how many minutes
 *  away (0 this minute, if not rung yet) in @p minutesAway; @p atStamp its minute stamp. Looks 8 days ahead. */
int alm_Next(const Alm_Settings_t& s, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp, uint32_t* minutesAway, uint32_t* atStamp,
             bool ignoreSkip = false);

/** @brief "Mon Wed Fri", "weekdays", "mon,tue,sat", "Sa Su" to day bits (0 none understood). */
uint8_t alm_Parse_Days(const char* text);
/** @brief The days as words: "Every day", "Weekdays", "Weekends", "Mon Wed Fri", "Once". */
void alm_Days_Text(const Alm_Alarm_t& a, char* dest, size_t size);
/** @brief "07:30" or "7:30 AM". */
void alm_Time_Text(uint16_t minute, bool h24, char* dest, size_t size);
/** @brief "7 h 12 min", "45 min", "2 days". */
void alm_Until_Text(uint32_t minutes, char* dest, size_t size);
/** @brief "Good morning. It's 7:00, Tuesday the 9th of December." (and the label, if any). */
void alm_Speech(uint16_t minute, bool h24, uint8_t weekday, uint8_t day, uint8_t month, const char* label, char* dest, size_t size);
const char* alm_Sound_Name(uint8_t sound);
/** @brief "HH:MM" to minutes after midnight, or -1. */
int alm_Parse_Time(const char* text);
/** @brief The minute is in [from, to) (wrapping past midnight); from == to is never. */
bool alm_In_Window(uint16_t from, uint16_t to, uint16_t minute);
/** @brief The volume (1-10) @p seconds into ringing, rising over the alarm's fade minutes. */
uint8_t alm_Volume_At(const Alm_Alarm_t& a, uint32_t seconds);
/** @brief A stream address: http(s)://, no spaces, fits. */
bool alm_Url_Ok(const char* url);

#endif
