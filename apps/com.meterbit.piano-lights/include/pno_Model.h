/**
 * @file pno_Model.h
 * @brief Piano Lights {19,21} (KIDS, ages 4-12): a light-up piano of two octaves (C4 to C6, 25 keys). Free Play with a
 *        few sounds, Learn a Song (traditional tunes, the next note falls onto its key and waits), and Echo (copy a
 *        short phrase). The keys, their notes, colours and computer-keyboard letters, the songs, the echo phrases, the
 *        stars and what a parent sets. No panel, no sound: tested on a PC.
 *
 * A key is its semitone above middle C (0 = C4 ... 24 = C6). A USB keyboard plays it the way most computer pianos do:
 * the bottom letter row Z X C V B N M is C4 to B4 (S D G H J the black keys between), the top row Q W E R T Y U I
 * is C5 to C6 (2 3 5 6 7 the black keys).
 */
#ifndef PNO_MODEL_H
#define PNO_MODEL_H

#include <stdint.h>
#include <stddef.h>

#define PNO_SETTINGS_MAGIC  0x504E4F31u     // "PNO1"
#define PNO_NVS_KEY         "pnoSet"
#define PNO_CHILDREN        3               // as Kids Learning (KID_CHILDREN)
#define PNO_KEYS            25
#define PNO_WHITE           15
#define PNO_SONGS           6
#define PNO_SONG_MAX        48
#define PNO_PHRASE_MAX      8
#define PNO_SOUNDS          4

enum Pno_Labels_t : uint8_t { PNO_LABEL_AUTO = 0, PNO_LABEL_NOTES, PNO_LABEL_LETTERS, PNO_LABEL_NONE };
enum Pno_Sound_t : uint8_t { PNO_PIANO = 0, PNO_BELLS, PNO_ROBOT, PNO_BIRD };

struct Pno_Settings_t {
    uint32_t magic;
    uint8_t labels;                         /**< Pno_Labels_t: what the keys say on them */
    uint8_t sound;                          /**< Pno_Sound_t: Free Play's sound when the app opens */
    uint8_t easyKnob;                       /**< 1: in Learn a Song, the knob jumps to the next note by itself */
    uint8_t slow;                           /**< 1: songs and phrases are played back slowly */
    uint8_t songStars[PNO_CHILDREN][PNO_SONGS];     /**< the most stars (0-3) each child has had for each song */
    uint8_t echoBest[PNO_CHILDREN];         /**< the most phrases copied in a row */
    uint16_t songsPlayed[PNO_CHILDREN];     /**< songs finished */
    uint16_t echoGames[PNO_CHILDREN];
    uint8_t reserved[4];
};

void pno_Settings_Default(Pno_Settings_t& s);
void pno_Settings_Clamp(Pno_Settings_t& s);

// The keys ---------------------------------------------------------------------------------------------------------------
bool pno_Is_Black(uint8_t key);
/** @brief The white key's place (0-14) of a white key, or of the white key left of a black one. */
uint8_t pno_White_Index(uint8_t key);
/** @brief The key of the @p white-th white key. */
uint8_t pno_White_Key(uint8_t white);
float pno_Hz(uint8_t key);
const char* pno_Note_Name(uint8_t key);         /**< "C", "C#"... */
/** @brief The key's colour (RGB888): one colour for each note name, as on children's bells; black keys share their
 *         left neighbour's. */
uint32_t pno_Colour(uint8_t key);
/** @brief The key a computer keyboard's key plays: by its HID code, else its character. -1 none. */
int pno_Key_For_Hid(uint8_t hid, char ch);
/** @brief The letter on the computer keyboard for @p key ("Z", "2"...). */
const char* pno_Key_Letter(uint8_t key);

/** @brief A sound for @p key held @p ms, as notes (Hz, ms) into @p hz / @p dur. @return how many (at most 24). */
int pno_Sound_Notes(uint8_t sound, uint8_t key, int ms, float* hz, int* dur);
const char* pno_Sound_Name(uint8_t sound);

// The songs: traditional tunes, in C, within the two octaves. Lengths are in half beats. -----------------------------------
struct Pno_Song_t {
    const char* name;           /**< upper case, for the panel */
    const char* spoken;
    uint8_t count;
    const uint8_t* keys;
    const uint8_t* halves;
};
const Pno_Song_t& pno_Song(uint8_t i);
/** @brief Stars for a song finished with @p mistakes wrong keys: 3 (up to 2), 2 (up to 6), else 1. */
uint8_t pno_Song_Stars(uint8_t mistakes);
/** @brief Stars to add to the child's total: the stars, and 2 more the first time a song is finished. */
uint16_t pno_Song_Reward(uint8_t stars, bool firstTime);

// Echo -----------------------------------------------------------------------------------------------------------------------
uint32_t pno_Random(uint32_t& state);
/** @brief A phrase of @p length notes to copy: tuneful (a pentatonic scale), steps mostly small, the wider keys only in
 *         long phrases. @return the length. */
uint8_t pno_Phrase(uint8_t* keys, uint8_t length, uint32_t& rng);
/** @brief How long a phrase is after @p copied phrases copied: 3 at first, one more every two, up to PNO_PHRASE_MAX. */
uint8_t pno_Phrase_Length(uint8_t copied);
uint8_t pno_Echo_Tries(void);
/** @brief Stars for copying @p copied phrases: one each, at most 10, and 2 more for a new best of 3 or more. */
uint16_t pno_Echo_Stars(uint8_t copied, bool newBest);

#endif
