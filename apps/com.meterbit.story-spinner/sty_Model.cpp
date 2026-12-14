#include "sty_Model.h"
#include <stdio.h>
#include <string.h>

void sty_Settings_Default(Sty_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = STY_SETTINGS_MAGIC;
    s.band = STY_BY_AGE;
    s.speak = 1;
    s.storyMinutes = 1;
}

void sty_Settings_Clamp(Sty_Settings_t& s){
    s.magic = STY_SETTINGS_MAGIC;
    if (s.band != STY_BY_AGE && s.band > STY_BIG) s.band = STY_BY_AGE;
    s.speak = s.speak ? 1 : 0;
    if (s.storyMinutes > 3) s.storyMinutes = 1;
}

uint8_t sty_Band(const Sty_Settings_t& s, uint8_t age){
    if (s.band != STY_BY_AGE) return s.band;
    return age <= 6 ? STY_LITTLE : STY_BIG;
}

const char* sty_Reel_Name(uint8_t reel){
    static const char* const N[STY_REELS] = {"WHO", "WHERE", "WHAT"};
    return N[reel % STY_REELS];
}

// Each item: its word on the reel, a phrase for little ones, a phrase for bigger children. Same order as sty_Art.cpp.
struct Item_t { const char* word; const char* little; const char* big; };

static const Item_t ITEMS[STY_REELS][STY_ITEMS] = {
    {   // who
        {"DRAGON", "a sleepy dragon", "a dragon who was scared of the dark"},
        {"BUNNY", "a little bunny", "a bunny who could run faster than the wind"},
        {"ROBOT", "a friendly robot", "a rusty old robot who loved to dance"},
        {"CAT", "a silly cat", "a curious cat with one white paw"},
        {"BEAR", "a cuddly bear", "a grumpy bear who couldn't sleep"},
        {"PIRATE", "a jolly pirate", "a pirate who was afraid of water"},
        {"OWL", "a wise owl", "an owl who forgot how to fly"},
        {"MONSTER", "a kind monster", "a tiny monster with a giant sneeze"},
        {"PRINCESS", "a brave princess", "a princess who wanted to be a knight"},
        {"ALIEN", "a green alien", "an alien who had never seen snow"},
    },
    {   // where
        {"SEA", "under the sea", "deep under the stormy sea"},
        {"CASTLE", "in a big castle", "in a castle made of glass"},
        {"FOREST", "in the forest", "in a forest where the trees could talk"},
        {"MOON", "on the moon", "on the far side of the moon"},
        {"JUNGLE", "in the jungle", "in a steamy jungle full of noises"},
        {"CLOUDS", "up in the clouds", "high above the clouds"},
        {"SNOW", "on a snowy hill", "on a mountain covered in snow"},
        {"ISLAND", "on a tiny island", "on an island that wasn't on any map"},
        {"CITY", "in a busy city", "in a city where it never stopped raining"},
        {"CAVE", "in a dark cave", "in a cave full of glowing crystals"},
    },
    {   // what
        {"KEY", "a golden key", "a golden key that opened every door"},
        {"EGG", "a spotty egg", "a spotty egg that was starting to hatch"},
        {"MAP", "a treasure map", "a treasure map with a piece missing"},
        {"HAT", "a magic hat", "a magic hat that granted silly wishes"},
        {"BALLOON", "a red balloon", "a red balloon that could talk"},
        {"CROWN", "a shiny crown", "a crown that belonged to nobody"},
        {"LAMP", "a glowing lamp", "a lamp that always showed the way home"},
        {"BOX", "a secret box", "a locked box that hummed a tune"},
        {"SHELL", "a pink shell", "a shell that whispered secrets"},
        {"CAKE", "a giant cake", "a cake as big as a house"},
    },
};

const char* sty_Word(uint8_t reel, uint8_t item){ return ITEMS[reel % STY_REELS][item % STY_ITEMS].word; }

const char* sty_Phrase(uint8_t reel, uint8_t item, uint8_t band){
    const Item_t& i = ITEMS[reel % STY_REELS][item % STY_ITEMS];
    return band == STY_BIG ? i.big : i.little;
}

void sty_Story(char* out, size_t size, const uint8_t items[STY_REELS], uint8_t band, uint8_t starter){
    const char* who = sty_Phrase(STY_WHO, items[STY_WHO], band);
    const char* where = sty_Phrase(STY_WHERE, items[STY_WHERE], band);
    const char* what = sty_Phrase(STY_WHAT, items[STY_WHAT], band);
    if (band != STY_BIG){
        switch (starter % 3){
            case 0: snprintf(out, size, "Once upon a time, %s %s found %s.", who, where, what); break;
            case 1: snprintf(out, size, "One day, %s %s saw %s.", who, where, what); break;
            default: snprintf(out, size, "Once there was %s %s who had %s.", who, where, what); break;
        }
        return;
    }
    switch (starter % 3){
        case 0: snprintf(out, size, "Once upon a time, %s lived %s. One morning, they found %s...", who, where, what); break;
        case 1: snprintf(out, size, "Nobody knew that %s, %s, was looking for %s...", who, where, what); break;
        default: snprintf(out, size, "Long ago, %s %s dreamed of %s...", who, where, what); break;
    }
}

uint16_t sty_Spin_Steps(uint8_t from, uint8_t target, uint8_t rounds){
    return (uint16_t)(rounds * STY_ITEMS + (target + STY_ITEMS - from % STY_ITEMS) % STY_ITEMS);
}

uint32_t sty_Spin_Position(uint32_t ms, uint32_t durationMs, uint16_t steps){
    if (!durationMs || ms >= durationMs) return (uint32_t)steps * 256u;
    // Ease out (cubic): quick at first, slowing to a stop.
    const float t = (float)ms / (float)durationMs, u = 1.0f - t;
    const float p = 1.0f - u * u * u;
    return (uint32_t)(p * (float)steps * 256.0f);
}
