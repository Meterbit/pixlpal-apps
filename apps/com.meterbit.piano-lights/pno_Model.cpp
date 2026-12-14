#include "pno_Model.h"
#include <string.h>
#include <math.h>

void pno_Settings_Default(Pno_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = PNO_SETTINGS_MAGIC;
    s.labels = PNO_LABEL_AUTO;
    s.sound = PNO_PIANO;
    s.easyKnob = 0;
    s.slow = 0;
}

void pno_Settings_Clamp(Pno_Settings_t& s){
    if (s.labels > PNO_LABEL_NONE) s.labels = PNO_LABEL_AUTO;
    if (s.sound >= PNO_SOUNDS) s.sound = PNO_PIANO;
    s.easyKnob = s.easyKnob ? 1 : 0;
    s.slow = s.slow ? 1 : 0;
    for (int c = 0; c < PNO_CHILDREN; c++){
        for (int i = 0; i < PNO_SONGS; i++) if (s.songStars[c][i] > 3) s.songStars[c][i] = 3;
        if (s.echoBest[c] > 99) s.echoBest[c] = 99;
    }
}

// The keys -----------------------------------------------------------------------------------------------------------------
static const uint8_t WHITE_SEMI[7] = {0, 2, 4, 5, 7, 9, 11};

bool pno_Is_Black(uint8_t key){
    const uint8_t s = key % 12;
    return s == 1 || s == 3 || s == 6 || s == 8 || s == 10;
}

uint8_t pno_White_Index(uint8_t key){
    static const uint8_t W[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    return (uint8_t)((key / 12) * 7 + W[key % 12]);
}

uint8_t pno_White_Key(uint8_t white){
    if (white >= PNO_WHITE) white = PNO_WHITE - 1;
    return (uint8_t)((white / 7) * 12 + WHITE_SEMI[white % 7]);
}

float pno_Hz(uint8_t key){ return 261.63f * powf(2.0f, key / 12.0f); }

const char* pno_Note_Name(uint8_t key){
    static const char* const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return N[key % 12];
}

uint32_t pno_Colour(uint8_t key){
    static const uint32_t C[7] = {0xF02828, 0xFF8C00, 0xFFD200, 0x28D25A, 0x00C8C8, 0x3C78FF, 0xB450FF};
    static const uint8_t NOTE[12] = {0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6};
    return C[NOTE[key % 12]];
}

// A computer keyboard: the HID code, its character, and the key it plays.
struct Map_t { uint8_t hid; char ch; uint8_t key; };
static const Map_t MAP[] = {
    {29, 'z', 0}, {22, 's', 1}, {27, 'x', 2}, {7, 'd', 3}, {6, 'c', 4}, {25, 'v', 5}, {10, 'g', 6}, {5, 'b', 7},
    {11, 'h', 8}, {17, 'n', 9}, {13, 'j', 10}, {16, 'm', 11},
    {20, 'q', 12}, {31, '2', 13}, {26, 'w', 14}, {32, '3', 15}, {8, 'e', 16}, {21, 'r', 17}, {34, '5', 18},
    {23, 't', 19}, {35, '6', 20}, {28, 'y', 21}, {36, '7', 22}, {24, 'u', 23}, {12, 'i', 24},
    // Also where some computer pianos put them: , l . ; / go on from M.
    {54, ',', 12}, {15, 'l', 13}, {55, '.', 14}, {51, ';', 15}, {56, '/', 16},
};

int pno_Key_For_Hid(uint8_t hid, char ch){
    for (const Map_t& m : MAP) if (hid && m.hid == hid) return m.key;
    if (ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
    for (const Map_t& m : MAP) if (ch && m.ch == ch) return m.key;
    return -1;
}

const char* pno_Key_Letter(uint8_t key){
    static const char* const L[PNO_KEYS] = {"Z", "S", "X", "D", "C", "V", "G", "B", "H", "N", "J", "M",
                                            "Q", "2", "W", "3", "E", "R", "5", "T", "6", "Y", "7", "U", "I"};
    return key < PNO_KEYS ? L[key] : "";
}

const char* pno_Sound_Name(uint8_t sound){
    static const char* const N[PNO_SOUNDS] = {"PIANO", "BELLS", "ROBOT", "BIRD"};
    return N[sound < PNO_SOUNDS ? sound : 0];
}

int pno_Sound_Notes(uint8_t sound, uint8_t key, int ms, float* hz, int* dur){
    const float f = pno_Hz(key);
    int n = 0;
    auto add = [&](float h, int d){ if (n < 24 && d > 0){ hz[n] = h; dur[n] = d; n++; } };
    switch (sound){
        case PNO_BELLS: {
            // A bright strike, then the note ringing in shorter and shorter echoes.
            add(f * 2.0f, 25);
            int left = ms - 25, on = 150;
            while (left > 0 && n < 22){
                add(f, on < left ? on : left);
                left -= on;
                if (left <= 0) break;
                add(0, 35); left -= 35;
                on = on * 3 / 4; if (on < 40) on = 40;
            }
            break;
        }
        case PNO_ROBOT: {
            // The note and its fifth, quickly in turn: a buzzy robot voice.
            int left = ms;
            for (int i = 0; left > 0 && n < 24; i++){ add((i & 1) ? f * 1.5f : f, left < 35 ? left : 35); left -= 35; }
            break;
        }
        case PNO_BIRD: {
            // A quick rise to the note, then a twitter.
            add(f * 0.8f, 20); add(f * 0.9f, 20);
            int left = ms - 40;
            add(f, left < 90 ? left : 90); left -= 90;
            for (int i = 0; left > 0 && n < 24; i++){ add((i & 1) ? f : f * 1.12f, left < 30 ? left : 30); left -= 30; }
            break;
        }
        default: add(f, ms); break;
    }
    return n;
}

// The songs --------------------------------------------------------------------------------------------------------------
// Twinkle Twinkle Little Star
static const uint8_t TW_K[] = {0, 0, 7, 7, 9, 9, 7, 5, 5, 4, 4, 2, 2, 0, 7, 7, 5, 5, 4, 4, 2, 7, 7, 5, 5, 4, 4, 2,
                               0, 0, 7, 7, 9, 9, 7, 5, 5, 4, 4, 2, 2, 0};
static const uint8_t TW_H[] = {2, 2, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 4,
                               2, 2, 2, 2, 2, 2, 4, 2, 2, 2, 2, 2, 2, 4};
// Mary Had a Little Lamb
static const uint8_t MA_K[] = {4, 2, 0, 2, 4, 4, 4, 2, 2, 2, 4, 7, 7, 4, 2, 0, 2, 4, 4, 4, 4, 2, 2, 4, 2, 0};
static const uint8_t MA_H[] = {2, 2, 2, 2, 2, 2, 4, 2, 2, 4, 2, 2, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 8};
// Hot Cross Buns
static const uint8_t HC_K[] = {4, 2, 0, 4, 2, 0, 0, 0, 0, 0, 2, 2, 2, 2, 4, 2, 0};
static const uint8_t HC_H[] = {2, 2, 4, 2, 2, 4, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 4};
// Ode to Joy (Beethoven's Ninth Symphony)
static const uint8_t OD_K[] = {4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 4, 2, 2, 4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4, 2, 0, 0};
static const uint8_t OD_H[] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 1, 4, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 1, 4};
// Frere Jacques (an octave up, so its low G fits)
static const uint8_t FJ_K[] = {12, 14, 16, 12, 12, 14, 16, 12, 16, 17, 19, 16, 17, 19, 19, 21, 19, 17, 16, 12,
                               19, 21, 19, 17, 16, 12, 12, 7, 12, 12, 7, 12};
static const uint8_t FJ_H[] = {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4, 2, 2, 4, 1, 1, 1, 1, 2, 2, 1, 1, 1, 1, 2, 2, 2, 2, 4, 2, 2, 4};
// London Bridge
static const uint8_t LB_K[] = {7, 9, 7, 5, 4, 5, 7, 2, 4, 5, 4, 5, 7, 7, 9, 7, 5, 4, 5, 7, 2, 7, 4, 0};
static const uint8_t LB_H[] = {3, 1, 2, 2, 2, 2, 4, 2, 2, 4, 2, 2, 4, 3, 1, 2, 2, 2, 2, 4, 4, 4, 2, 6};

#define SONG(n, s, k, h) {n, s, (uint8_t)sizeof(k), k, h}
static_assert(sizeof(TW_K) == sizeof(TW_H) && sizeof(MA_K) == sizeof(MA_H) && sizeof(HC_K) == sizeof(HC_H) &&
              sizeof(OD_K) == sizeof(OD_H) && sizeof(FJ_K) == sizeof(FJ_H) && sizeof(LB_K) == sizeof(LB_H), "song lengths");
static const Pno_Song_t SONGS[PNO_SONGS] = {
    SONG("HOT CROSS BUNS", "Hot Cross Buns", HC_K, HC_H),
    SONG("MARY'S LAMB", "Mary Had a Little Lamb", MA_K, MA_H),
    SONG("TWINKLE TWINKLE", "Twinkle Twinkle Little Star", TW_K, TW_H),
    SONG("LONDON BRIDGE", "London Bridge", LB_K, LB_H),
    SONG("FRERE JACQUES", "Frere Jacques", FJ_K, FJ_H),
    SONG("ODE TO JOY", "Ode to Joy", OD_K, OD_H),
};

const Pno_Song_t& pno_Song(uint8_t i){ return SONGS[i < PNO_SONGS ? i : 0]; }

uint8_t pno_Song_Stars(uint8_t mistakes){ return mistakes <= 2 ? 3 : mistakes <= 6 ? 2 : 1; }
uint16_t pno_Song_Reward(uint8_t stars, bool firstTime){ return (uint16_t)(stars + (firstTime ? 2 : 0)); }

// Echo ---------------------------------------------------------------------------------------------------------------------
uint32_t pno_Random(uint32_t& s){
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

uint8_t pno_Phrase(uint8_t* keys, uint8_t length, uint32_t& rng){
    static const uint8_t POOL[8] = {0, 2, 4, 7, 9, 12, 14, 16};     // C D E G A C D E
    if (length > PNO_PHRASE_MAX) length = PNO_PHRASE_MAX;
    const int span = length <= 4 ? 5 : length <= 6 ? 6 : 8;
    int at = (int)(pno_Random(rng) % 4);
    for (uint8_t i = 0; i < length; i++){
        if (i){
            // Mostly a step or two along the scale, now and then the same note again.
            int step = (int)(pno_Random(rng) % 5) - 2;
            if (step == 0 && pno_Random(rng) % 3) step = (pno_Random(rng) & 1) ? 1 : -1;
            at += step;
            if (at < 0) at = -at;
            if (at >= span) at = 2 * (span - 1) - at;
            if (at < 0) at = 0;
        }
        keys[i] = POOL[at];
    }
    return length;
}

uint8_t pno_Phrase_Length(uint8_t copied){
    const int n = 3 + copied / 2;
    return (uint8_t)(n > PNO_PHRASE_MAX ? PNO_PHRASE_MAX : n);
}

uint8_t pno_Echo_Tries(void){ return 3; }

uint16_t pno_Echo_Stars(uint8_t copied, bool newBest){
    uint16_t s = copied > 10 ? 10 : copied;
    return (uint16_t)(s + (newBest && copied >= 3 ? 2 : 0));
}
