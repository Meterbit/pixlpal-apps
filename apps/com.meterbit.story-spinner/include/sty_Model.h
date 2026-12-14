/**
 * @file sty_Model.h
 * @brief Story Spinner {19,15} (KIDS, ages 3-10): three reels, who, where and what, that spin into the start of a
 *        story to tell. The words for little ones and for bigger children, the story starters, the spinning reels'
 *        motion, and what a parent sets. No panel, no sound: tested on a PC.
 */
#ifndef STY_MODEL_H
#define STY_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define STY_SETTINGS_MAGIC  0x53545931u     // "STY1"
#define STY_NVS_KEY         "stySet"
#define STY_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define STY_REELS           3
#define STY_ITEMS           10
#define STY_BY_AGE          255

enum Sty_Reel_t : uint8_t { STY_WHO = 0, STY_WHERE, STY_WHAT };
enum Sty_Band_t : uint8_t { STY_LITTLE = 0, STY_BIG };

struct Sty_Settings_t {
    uint32_t magic;
    uint8_t band;                           /**< Sty_Band_t, or STY_BY_AGE (6 and under: little) */
    uint8_t speak;                          /**< the story read aloud (when Kids Learning allows speaking) */
    uint8_t storyMinutes;                   /**< 0 no story time, 1-3 minutes to tell it */
    uint8_t reserved0;
    uint16_t spun[STY_CHILDREN];            /**< stories spun, each child (Kids Learning's place) */
    uint16_t told[STY_CHILDREN];            /**< story times finished */
    uint8_t reserved[8];
};

void sty_Settings_Default(Sty_Settings_t& s);
void sty_Settings_Clamp(Sty_Settings_t& s);
/** @brief The band for a child of @p age with the parent's choice. */
uint8_t sty_Band(const Sty_Settings_t& s, uint8_t age);

/** @brief A reel's name ("WHO"), an item's word on its reel ("DRAGON"), and its phrase for the band ("a sleepy dragon"). */
const char* sty_Reel_Name(uint8_t reel);
const char* sty_Word(uint8_t reel, uint8_t item);
const char* sty_Phrase(uint8_t reel, uint8_t item, uint8_t band);
/** @brief The story's beginning from the three items: one of the band's starters (@p starter, any number). */
void sty_Story(char* out, size_t size, const uint8_t items[STY_REELS], uint8_t band, uint8_t starter);

/** @brief A spin: how far a reel turns (in items) to land on @p target from @p from, going round at least @p rounds. */
uint16_t sty_Spin_Steps(uint8_t from, uint8_t target, uint8_t rounds);
/** @brief The reel's position @p ms into a spin of @p steps lasting @p durationMs, easing to a stop (in items, x 256). */
uint32_t sty_Spin_Position(uint32_t ms, uint32_t durationMs, uint16_t steps);

#endif
