#include "pet_Model.h"
#include <string.h>

static void copy(char* d, size_t n, const char* s){
    if (n == 0) return;
    size_t k = 0;
    if (s) while (s[k] && k + 1 < n) k++;
    if (k) memmove(d, s, k);
    d[k] = '\0';
}

const char* pet_Default_Name(uint8_t child){
    static const char* const N[PET_CHILDREN] = {"Pip", "Dot", "Bean"};
    return N[child % PET_CHILDREN];
}

const char* pet_Colour_Name(uint8_t c){
    static const char* const N[PET_COLOURS] = {"Mint", "Peach", "Sky", "Lilac", "Sunny"};
    return N[c % PET_COLOURS];
}

uint32_t pet_Colour(uint8_t c){
    static const uint32_t C[PET_COLOURS] = {0x5EE0A0, 0xFF9C7A, 0x6CC4FF, 0xC69CFF, 0xFFD34E};
    return C[c % PET_COLOURS];
}

const char* pet_Stage_Name(uint8_t s){
    static const char* const N[PET_STAGES] = {"egg", "baby", "young", "grown-up"};
    return N[s < PET_STAGES ? s : 0];
}

void pet_New_Egg(Pet_t& p, uint8_t child){
    char name[PET_NAME_LEN];
    copy(name, sizeof(name), p.name[0] ? p.name : pet_Default_Name(child));
    const uint8_t colour = p.colour < PET_COLOURS ? p.colour : (uint8_t)(child % PET_COLOURS);
    const uint16_t stars = p.starsSeen, played = p.played, fed = p.fed;
    const uint8_t treats = p.treats;
    memset(&p, 0, sizeof(p));
    copy(p.name, sizeof(p.name), name);
    p.colour = colour;
    p.stage = PET_EGG;
    for (int i = 0; i < PET_NEEDS; i++) p.need[i] = 80;
    p.starsSeen = stars;                    // a new egg doesn't hand out the stars again
    p.treats = treats;
    p.played = played; p.fed = fed;
}

void pet_Settings_Default(Pet_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = PET_SETTINGS_MAGIC;
    s.perTreat = 1;
    for (uint8_t c = 0; c < PET_CHILDREN; c++){
        Pet_t& p = s.pets[c];
        p.colour = c;
        p.starsSeen = PET_NO_STARS;
        pet_New_Egg(p, c);
        p.starsSeen = PET_NO_STARS;
    }
}

void pet_Settings_Clamp(Pet_Settings_t& s){
    if (s.perTreat < 1) s.perTreat = 1;
    if (s.perTreat > 5) s.perTreat = 5;
    if (s.editing >= PET_CHILDREN) s.editing = 0;
    for (uint8_t c = 0; c < PET_CHILDREN; c++){
        Pet_t& p = s.pets[c];
        p.name[PET_NAME_LEN - 1] = '\0';
        if (p.name[0] == '\0') copy(p.name, sizeof(p.name), pet_Default_Name(c));
        if (p.colour >= PET_COLOURS) p.colour = 0;
        if (p.stage >= PET_STAGES) p.stage = PET_EGG;
        for (int i = 0; i < PET_NEEDS; i++) if (p.need[i] > 100) p.need[i] = 100;
        if (p.treats > PET_TREATS_MAX) p.treats = PET_TREATS_MAX;
        if (p.hatchTaps > 5) p.hatchTaps = 5;
    }
}

void pet_Decay(Pet_t& p, uint32_t now, uint8_t floor, bool asleep){
    if (p.lastSeen == 0 || now <= p.lastSeen || p.stage == PET_EGG){ p.lastSeen = now; return; }
    uint32_t elapsed = now - p.lastSeen;
    if (elapsed > 30u * 86400u) elapsed = 30u * 86400u;
    p.lastSeen = now;
    static const uint16_t STEP[PET_NEEDS] = {600, 720, 1200, 900};      // seconds a point: 6, 5, 3, 4 an hour
    for (int i = 0; i < PET_NEEDS; i++){
        if (i == PET_REST && asleep) continue;
        const uint32_t t = elapsed + p.carry[i];
        const uint32_t drop = t / STEP[i];
        p.carry[i] = (uint16_t)(t % STEP[i]);
        if (drop == 0) continue;
        const int v = (int)p.need[i] - (int)(drop > 100 ? 100 : drop);
        const uint8_t low = p.need[i] < floor ? p.need[i] : floor;
        p.need[i] = (uint8_t)(v < low ? low : v);
    }
}

uint8_t pet_Collect_Treats(Pet_t& p, uint16_t stars, uint8_t perTreat){
    if (perTreat < 1) perTreat = 1;
    if (p.starsSeen == PET_NO_STARS || stars < p.starsSeen){ p.starsSeen = stars; return 0; }
    const uint16_t earned = (uint16_t)((stars - p.starsSeen) / perTreat);
    if (earned == 0) return 0;
    p.starsSeen = (uint16_t)(p.starsSeen + earned * perTreat);   // the remainder counts towards the next
    const uint16_t room = (uint16_t)(PET_TREATS_MAX - p.treats);
    const uint8_t given = (uint8_t)(earned < room ? earned : room);
    p.treats = (uint8_t)(p.treats + given);
    return given;
}

static void up(uint8_t& v, int by){ const int n = v + by; v = (uint8_t)(n > 100 ? 100 : n < 0 ? 0 : n); }

uint8_t pet_Feed(Pet_t& p){
    const bool hungry = p.need[PET_FOOD] < 80;
    up(p.need[PET_FOOD], 30);
    p.fed++;
    return hungry ? 1 : 0;
}

uint8_t pet_Treat(Pet_t& p){
    if (p.treats == 0) return 0;
    p.treats--;
    up(p.need[PET_FOOD], 15);
    up(p.need[PET_FUN], 20);
    p.fed++;
    return 3;
}

uint8_t pet_Play(Pet_t& p, uint8_t caught){
    up(p.need[PET_FUN], 15 + 3 * (caught > 20 ? 20 : caught));
    up(p.need[PET_REST], -6);
    up(p.need[PET_FOOD], -3);
    p.played++;
    return (uint8_t)(2 + (caught >= 8 ? 1 : 0));
}

uint8_t pet_Wash(Pet_t& p){
    const bool grubby = p.need[PET_CLEAN] < 70;
    p.need[PET_CLEAN] = 100;
    return grubby ? 1 : 0;
}

uint8_t pet_Rest(Pet_t& p, uint8_t amount){
    const bool tired = p.need[PET_REST] < 90;
    up(p.need[PET_REST], amount);
    return tired ? 1 : 0;
}

bool pet_Tap_Egg(Pet_t& p, uint32_t now){
    if (p.stage != PET_EGG) return false;
    if (++p.hatchTaps < 5) return false;
    p.stage = PET_BABY;
    p.born = now;
    p.lastSeen = now;
    p.care = 0;
    for (int i = 0; i < PET_NEEDS; i++) p.need[i] = 75;
    return true;
}

bool pet_Grow(Pet_t& p, uint32_t now){
    if (p.stage == PET_EGG || p.stage >= PET_GROWN || p.born == 0 || now < p.born) return false;
    const uint32_t days = (now - p.born) / 86400u;
    if (p.stage == PET_BABY && p.care >= 40 && days >= 1){ p.stage = PET_CHILD; return true; }
    if (p.stage == PET_CHILD && p.care >= 150 && days >= 4){ p.stage = PET_GROWN; return true; }
    return false;
}

uint8_t pet_Mood(const Pet_t& p){
    int low = 0;
    for (int i = 1; i < PET_NEEDS; i++) if (p.need[i] < p.need[low]) low = i;
    if (p.need[low] < 40){
        static const uint8_t M[PET_NEEDS] = {PET_HUNGRY, PET_BORED, PET_GRUBBY, PET_SLEEPY};
        return M[low];
    }
    return p.need[low] >= 70 ? PET_HAPPY : PET_OK;
}

const char* pet_Says(uint8_t mood){
    switch (mood){
        case PET_HAPPY: return "I love you!";
        case PET_HUNGRY: return "I'm hungry!";
        case PET_BORED: return "Play with me?";
        case PET_GRUBBY: return "I need a bath!";
        case PET_SLEEPY: return "So sleepy...";
        default: return "Hello!";
    }
}
