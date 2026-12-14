/**
 * @file bru_Model.h
 * @brief Brush Buddy {19,13} (KIDS, ages 3-10): a tooth-brushing timer. The brushing time split into four zones of the
 *        mouth, what a parent sets, and each child's mornings and evenings brushed (the week, the streak). No panel,
 *        no sound: tested on a PC.
 *
 * A brush before 3 pm is the morning's, after it the evening's. Each child's chart keeps the last 7 days: bit 0 of am
 * and pm is the record's day, bit 1 the day before, and so on.
 */
#ifndef BRU_MODEL_H
#define BRU_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define BRU_SETTINGS_MAGIC  0x42525531u     // "BRU1"
#define BRU_NVS_KEY         "bruSet"
#define BRU_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define BRU_ZONES           4
#define BRU_EVENING_FROM    (15 * 60)       // a brush from 3 pm is the evening's

enum Bru_Backing_t : uint8_t { BRU_QUIET = 0, BRU_TICKS, BRU_MUSIC };
enum Bru_Zone_t : uint8_t { BRU_TOP_LEFT = 0, BRU_TOP_RIGHT, BRU_BOTTOM_LEFT, BRU_BOTTOM_RIGHT };

struct Bru_Record_t {
    uint32_t day;                           /**< local days since 1970 of bit 0 below, 0 none yet */
    uint8_t am, pm;                         /**< mornings and evenings brushed, 7 days */
    uint16_t streak;                        /**< days in a row brushed morning and evening */
    uint32_t fullDay;                       /**< the last of those days */
    uint16_t total;                         /**< brushes, all time */
    uint8_t reserved[2];
};

struct Bru_Settings_t {
    uint32_t magic;
    uint8_t minutes;                        /**< 1-3 */
    uint8_t cues;                           /**< "Now the top right!" spoken at each zone */
    uint8_t backing;                        /**< Bru_Backing_t: what plays while brushing */
    uint8_t reserved0;
    Bru_Record_t rec[BRU_CHILDREN];         /**< by Kids Learning's place */
    uint8_t reserved[8];
};

void bru_Settings_Default(Bru_Settings_t& s);
void bru_Settings_Clamp(Bru_Settings_t& s);

/** @brief The zone @p elapsedMs into a brush of @p totalMs (BRU_ZONES at the end). */
uint8_t bru_Zone(uint32_t elapsedMs, uint32_t totalMs);
const char* bru_Zone_Word(uint8_t zone, bool second);   /**< "TOP" / "LEFT" ... (first or second word) */
const char* bru_Zone_Say(uint8_t zone);                 /**< "the top left" */

bool bru_Evening(uint16_t minute);

/** @brief The chart moved on to @p today (older days shift along, past 7 days dropped). */
void bru_Move_To(Bru_Record_t& r, uint32_t today);
/** @brief A brush finished on @p today. @return the stars it earns: 1 for the morning's or evening's first, 1 more
 *         when that completes the day; 0 for a brush again. @p fullDay set when the day was just completed. */
uint8_t bru_Brushed(Bru_Record_t& r, uint32_t today, bool evening, bool& fullDay);
/** @brief Brushed @p daysAgo days before @p today, morning or evening. */
bool bru_Done(const Bru_Record_t& r, uint32_t today, uint8_t daysAgo, bool evening);
/** @brief Days in a row brushed morning and evening, up to today (or yesterday, while today isn't done yet). */
uint16_t bru_Streak(const Bru_Record_t& r, uint32_t today);
/** @brief Brushes in the 7 days to @p today (of 14). */
uint8_t bru_Week_Count(const Bru_Record_t& r, uint32_t today);

#endif
