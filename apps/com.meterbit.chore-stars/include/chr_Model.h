/**
 * @file chr_Model.h
 * @brief Chore Stars {19,14} (KIDS, ages 3-12): a chore chart. Up to eight chores a parent sets from the phone (a name,
 *        a picture, the stars it earns, which children, which days), each child's chores done today and in the last
 *        7 days. No panel, no sound: tested on a PC.
 *
 * Children are Kids Learning's, by their place in its list (0-2). Each child's week: done[c][0] is the chores done on
 * day[c] (bit per chore), done[c][1] the day before, and so on; it moves on when a new local day starts.
 */
#ifndef CHR_MODEL_H
#define CHR_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define CHR_SETTINGS_MAGIC  0x43485231u     // "CHR1"
#define CHR_NVS_KEY         "chrSet"
#define CHR_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define CHR_CHORES          8
#define CHR_NAME_LEN        22
#define CHR_ALL_KIDS        0x07
#define CHR_EVERY_DAY       0x7F

enum Chr_Icon_t : uint8_t {
    CHR_IC_BED = 0, CHR_IC_TEETH, CHR_IC_TOYS, CHR_IC_PLATE, CHR_IC_PLANT, CHR_IC_PET, CHR_IC_BOOK, CHR_IC_BIN,
    CHR_IC_CLOTHES, CHR_IC_SHOES, CHR_IC_HOMEWORK, CHR_IC_STAR, CHR_ICONS,
    CHR_IC_WEEK = CHR_ICONS                 /**< not a chore's: the "my week" card */
};
enum Chr_Days_t : uint8_t { CHR_DAYS_ALL = 0, CHR_DAYS_WEEKDAYS, CHR_DAYS_WEEKENDS, CHR_DAYS_CHOSEN, CHR_DAYS_MODES };

struct Chr_Chore_t {
    uint8_t used;
    uint8_t icon;                           /**< Chr_Icon_t */
    uint8_t stars;                          /**< 1-5 */
    uint8_t kids;                           /**< bit per child (Kids Learning's place) */
    uint8_t daysMode;                       /**< Chr_Days_t */
    uint8_t chosen;                         /**< CHR_DAYS_CHOSEN: bit per weekday, bit 0 Sunday */
    char name[CHR_NAME_LEN];                /**< "" the picture's own name */
};

struct Chr_Settings_t {
    uint32_t magic;
    Chr_Chore_t chores[CHR_CHORES];
    uint8_t bonus;                          /**< a bonus star when all of a day's chores are done */
    uint8_t readAloud;                      /**< a chore's name said when the knob stops on it */
    uint8_t reserved0[2];
    uint32_t day[CHR_CHILDREN];             /**< local days since 1970 of done[c][0] */
    uint8_t done[CHR_CHILDREN][7];
    uint8_t reserved[11];
};

void chr_Settings_Default(Chr_Settings_t& s);
void chr_Settings_Clamp(Chr_Settings_t& s);
void chr_Chore_Default(Chr_Chore_t& c);

/** @brief A picture's own words ("MAKE YOUR BED"), and the words to show for a chore (its name, else its picture's). */
const char* chr_Icon_Name(uint8_t icon);
const char* chr_Chore_Name(const Chr_Chore_t& c);
/** @brief The weekdays a chore is on (bit 0 Sunday). */
uint8_t chr_Days(const Chr_Chore_t& c);
/** @brief "Mon Wed Fri" to weekday bits (0 if none), and back ("Mon Wed Fri"). */
uint8_t chr_Parse_Days(const char* text);
void chr_Days_Text(char* out, size_t size, uint8_t bits);

/** @brief Chore @p i is @p child's on @p weekday. */
bool chr_Due(const Chr_Settings_t& s, int i, uint8_t child, uint8_t weekday);
/** @brief @p child's chores on @p weekday, in order, into @p out. @return how many. */
int chr_List(const Chr_Settings_t& s, uint8_t child, uint8_t weekday, uint8_t* out);

/** @brief The child's week moved on to @p today. */
void chr_Move_To(Chr_Settings_t& s, uint8_t child, uint32_t today);
/** @brief Chore @p i done today. @return false if it already was. */
bool chr_Mark(Chr_Settings_t& s, uint8_t child, uint32_t today, int i);
bool chr_Done(const Chr_Settings_t& s, uint8_t child, uint32_t today, uint8_t daysAgo, int i);
/** @brief Chores done @p daysAgo (of those still set up). */
uint8_t chr_Done_Count(const Chr_Settings_t& s, uint8_t child, uint32_t today, uint8_t daysAgo);
/** @brief A chore's ticks cleared everywhere (it was deleted or added). */
void chr_Forget(Chr_Settings_t& s, int i);

#endif
