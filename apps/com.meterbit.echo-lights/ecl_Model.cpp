#include "ecl_Model.h"
#include <string.h>

void ecl_Settings_Default(Ecl_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = ECL_SETTINGS_MAGIC;
    s.startLevel = ECL_BY_AGE;
    s.names = ECL_NAMES_COLOURS;
    memset(s.level, 0xFF, sizeof(s.level));
}

void ecl_Settings_Clamp(Ecl_Settings_t& s){
    if (s.startLevel >= ECL_LEVELS && s.startLevel != ECL_BY_AGE) s.startLevel = ECL_BY_AGE;
    if (s.names > ECL_NAMES_NOTES) s.names = ECL_NAMES_COLOURS;
    for (int c = 0; c < ECL_CHILDREN; c++){
        if (s.level[c] >= ECL_LEVELS && s.level[c] != 0xFF) s.level[c] = 0xFF;
        for (int l = 0; l < ECL_LEVELS; l++) if (s.best[c][l] > ECL_SEQ_MAX) s.best[c][l] = ECL_SEQ_MAX;
    }
}

uint8_t ecl_Level_For_Age(uint8_t age){
    if (age <= 5) return ECL_STARTER;
    if (age <= 8) return ECL_CLASSIC;
    if (age <= 10) return ECL_QUICK;
    return ECL_MASTER;
}

const char* ecl_Level_Name(uint8_t level){
    static const char* const N[ECL_LEVELS] = {"STARTER", "CLASSIC", "QUICK", "MASTER"};
    return N[level < ECL_LEVELS ? level : 0];
}

uint8_t ecl_Pads(uint8_t level){
    static const uint8_t P[ECL_LEVELS] = {3, 4, 4, 6};
    return P[level < ECL_LEVELS ? level : 0];
}

uint16_t ecl_On_Ms(uint8_t level, uint8_t length){
    static const uint16_t BASE[ECL_LEVELS] = {700, 560, 440, 460}, LOW[ECL_LEVELS] = {460, 330, 250, 260};
    const uint8_t l = level < ECL_LEVELS ? level : 0;
    const int ms = BASE[l] - 15 * (length > 1 ? length - 1 : 0);
    return (uint16_t)(ms > LOW[l] ? ms : LOW[l]);
}

uint16_t ecl_Gap_Ms(uint8_t level, uint8_t length){ return (uint16_t)(ecl_On_Ms(level, length) / 3 + 40); }

// Six pads: C D E G A C (a pentatonic scale). Fewer pads take the notes of a chord, so they sound well together too.
static const float NOTES[ECL_PADS_MAX] = {523.25f, 587.33f, 659.25f, 783.99f, 880.0f, 1046.5f};
static const char* const NOTE_NAMES[ECL_PADS_MAX] = {"C", "D", "E", "G", "A", "C"};
static const uint32_t COLOURS[ECL_PADS_MAX] = {0xF02828, 0xFF8C00, 0xFFD200, 0x28D25A, 0x3C78FF, 0xB450FF};
static const char* const COLOUR_NAMES[ECL_PADS_MAX] = {"RED", "ORANGE", "YELLOW", "GREEN", "BLUE", "PURPLE"};

static uint8_t slot(uint8_t pads, uint8_t pad){
    static const uint8_t THREE[3] = {0, 2, 3}, FOUR[4] = {0, 2, 3, 5};          // C E G, C E G C
    if (pads == 3) return THREE[pad % 3];
    if (pads == 4) return FOUR[pad % 4];
    return (uint8_t)(pad % ECL_PADS_MAX);
}
static uint8_t colour_Slot(uint8_t pads, uint8_t pad){
    static const uint8_t THREE[3] = {0, 3, 4}, FOUR[4] = {0, 2, 3, 4};     // red green blue; red yellow green blue
    if (pads == 3) return THREE[pad % 3];
    if (pads == 4) return FOUR[pad % 4];
    return (uint8_t)(pad % ECL_PADS_MAX);
}

float ecl_Note(uint8_t pads, uint8_t pad){ return NOTES[slot(pads, pad)]; }
const char* ecl_Note_Name(uint8_t pads, uint8_t pad){ return NOTE_NAMES[slot(pads, pad)]; }
uint32_t ecl_Colour(uint8_t pads, uint8_t pad){ return COLOURS[colour_Slot(pads, pad)]; }
const char* ecl_Colour_Name(uint8_t pads, uint8_t pad){ return COLOUR_NAMES[colour_Slot(pads, pad)]; }

uint32_t ecl_Random(uint32_t& s){
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

uint8_t ecl_Extend(uint8_t* seq, uint8_t length, uint8_t pads, uint32_t& rng){
    if (length >= ECL_SEQ_MAX || pads == 0) return length;
    uint8_t p = (uint8_t)(ecl_Random(rng) % pads);
    if (length >= 2 && seq[length - 1] == seq[length - 2] && p == seq[length - 1]) p = (uint8_t)((p + 1 + ecl_Random(rng) % (pads - 1)) % pads);
    seq[length] = p;
    return (uint8_t)(length + 1);
}

uint8_t ecl_Tries(uint8_t level){ return level == ECL_STARTER ? 3 : 2; }

uint16_t ecl_Stars(uint8_t score, bool newBest){
    uint16_t s = (uint16_t)((score + 1) / 2);         // a star for every two lights, rounded up
    if (s > 10) s = 10;
    return (uint16_t)(s + (newBest && score >= 3 ? 2 : 0));
}

uint8_t ecl_Up_At(uint8_t level){
    static const uint8_t UP[ECL_LEVELS] = {6, 9, 10, 0};
    return UP[level < ECL_LEVELS ? level : 0];
}

uint8_t ecl_Next_Level(uint8_t level, uint8_t score){
    const uint8_t up = ecl_Up_At(level);
    if (up && score >= up && level + 1 < ECL_LEVELS) return (uint8_t)(level + 1);
    if (score <= 2 && level > 0) return (uint8_t)(level - 1);
    return level;
}
