/**
 * @file pet_Model.h
 * @brief Pixel Pet {19,11} (KIDS, ages 5-10): each child's own pet, a round little sprout-headed critter that hatches
 *        from an egg and grows with care. Its needs (food, fun, clean, rest) go down slowly in real time; learning in
 *        the kids apps earns treats (stars earned since the last visit). It never dies or runs away: a pet left alone
 *        only gets hungry, bored, grubby or sleepy, and never below a floor. No panel, no sound: tested on a PC.
 */
#ifndef PET_MODEL_H
#define PET_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define PET_SETTINGS_MAGIC  0x50455431u     // "PET1"
#define PET_NVS_KEY         "petSet"
#define PET_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define PET_NAME_LEN        12
#define PET_COLOURS         5
#define PET_TREATS_MAX      30
#define PET_FLOOR_AWAY      20              // a need never drops below this while the app is closed
#define PET_FLOOR_OPEN      5               // nor below this while it is open
#define PET_NO_STARS        0xFFFF          // the stars seen: not yet (the first visit gives no treats)

enum Pet_Stage_t : uint8_t { PET_EGG = 0, PET_BABY, PET_CHILD, PET_GROWN, PET_STAGES };
enum Pet_Need_t : uint8_t { PET_FOOD = 0, PET_FUN, PET_CLEAN, PET_REST, PET_NEEDS };
enum Pet_Mood_t : uint8_t { PET_HAPPY = 0, PET_OK, PET_HUNGRY, PET_BORED, PET_GRUBBY, PET_SLEEPY };

struct Pet_t {
    char name[PET_NAME_LEN];
    uint8_t colour;                         /**< 0-4: mint, peach, sky, lilac, sunny */
    uint8_t stage;                          /**< Pet_Stage_t */
    uint8_t need[PET_NEEDS];                /**< 0-100 */
    uint8_t treats;                         /**< treats in the stash */
    uint8_t hatchTaps;                      /**< the egg: taps so far */
    uint16_t care;                          /**< care points (growing) */
    uint16_t starsSeen;                     /**< the child's stars at the last visit (PET_NO_STARS: none yet) */
    uint32_t born;                          /**< when it hatched (unix seconds), 0 still an egg */
    uint32_t lastSeen;                      /**< when the needs were last brought up to date */
    uint16_t played, fed;                   /**< all time, for the phone */
    uint16_t carry[PET_NEEDS];              /**< seconds towards each need's next point down */
};

struct Pet_Settings_t {
    uint32_t magic;
    Pet_t pets[PET_CHILDREN];               /**< by Kids Learning's place */
    uint8_t perTreat;                       /**< stars for one treat, 1-5 */
    uint8_t editing;                        /**< the child the phone edits */
    uint8_t reserved[6];
};

void pet_Settings_Default(Pet_Settings_t& s);
void pet_Settings_Clamp(Pet_Settings_t& s);
/** @brief A fresh egg (name and colour kept unless empty). */
void pet_New_Egg(Pet_t& p, uint8_t child);
const char* pet_Default_Name(uint8_t child);
const char* pet_Colour_Name(uint8_t colour);
uint32_t pet_Colour(uint8_t colour);        /**< RGB888 */
const char* pet_Stage_Name(uint8_t stage);

/** @brief Needs go down for the time since lastSeen: food 6, fun 5, clean 3, rest 4 an hour (rest only while awake),
 *         never below @p floor (a need already lower stays). Sets lastSeen to @p now. */
void pet_Decay(Pet_t& p, uint32_t now, uint8_t floor, bool asleep);
/** @brief Stars earned since the last visit become treats (@p perTreat stars each, the stash at most 30); the first
 *         visit only notes the stars. @return treats given. */
uint8_t pet_Collect_Treats(Pet_t& p, uint16_t stars, uint8_t perTreat);

// Care: each returns the care points given (what grows the pet).
uint8_t pet_Feed(Pet_t& p);                 /**< food +30 */
uint8_t pet_Treat(Pet_t& p);                /**< a treat: food +15, fun +20 (0 if none left) */
uint8_t pet_Play(Pet_t& p, uint8_t caught); /**< after the game: fun up with what was caught, rest a little down */
uint8_t pet_Wash(Pet_t& p);                 /**< clean to 100 */
uint8_t pet_Rest(Pet_t& p, uint8_t amount); /**< asleep: rest up */
/** @brief The egg: one more tap. @return true when it hatches (at the 5th). */
bool pet_Tap_Egg(Pet_t& p, uint32_t now);
/** @brief Grows a stage when cared for enough and old enough: baby to child at 40 care and 1 day, to grown at 150
 *         care and 4 days. @return true if it grew. */
bool pet_Grow(Pet_t& p, uint32_t now);

/** @brief How it feels: the lowest need under 40 says (hungry, bored, grubby, sleepy); all 70 and up, happy. */
uint8_t pet_Mood(const Pet_t& p);
/** @brief What it says about it ("I'm hungry!"). */
const char* pet_Says(uint8_t mood);

#endif
