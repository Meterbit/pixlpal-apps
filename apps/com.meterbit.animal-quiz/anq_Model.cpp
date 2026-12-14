// Animal Quiz: levels and questions. No panel or sound here (tested on a PC).
#include "anq_Model.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

void anq_Settings_Default(Anq_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = ANQ_SETTINGS_MAGIC;
    s.startLevel = ANQ_BY_AGE;
    s.activities = ANQ_ALL_ACTIVITIES;
    memset(s.level, 0xFF, sizeof(s.level));
}

void anq_Settings_Clamp(Anq_Settings_t& s){
    if (s.startLevel >= ANQ_LEVELS && s.startLevel != ANQ_BY_AGE) s.startLevel = ANQ_BY_AGE;
    s.activities &= ANQ_ALL_ACTIVITIES;
    if (!s.activities) s.activities = ANQ_ALL_ACTIVITIES;
    for (int c = 0; c < ANQ_CHILDREN; c++){
        if (s.level[c] >= ANQ_LEVELS && s.level[c] != 0xFF) s.level[c] = 0xFF;
        s.known[c] &= (1u << ANQ_ANIMAL_COUNT) - 1;
    }
}

const char* anq_Article(uint8_t animal){
    const char c = ANQ_ANIMALS[animal % ANQ_ANIMAL_COUNT].name[0];
    return strchr("aeiou", c) ? "an" : "a";
}

// Levels ---------------------------------------------------------------------------------------------------------------
uint8_t anq_Level_For_Age(uint8_t age){
    if (age <= 4) return ANQ_FIND;
    if (age == 5) return ANQ_SOUND;
    if (age <= 7) return ANQ_NAME;
    return ANQ_PLACE;
}

const char* anq_Level_Name(uint8_t level){
    static const char* const N[ANQ_LEVELS] = {"FIND IT", "WHO SAYS", "NAME IT", "HOMES"};
    return N[level < ANQ_LEVELS ? level : 0];
}

uint8_t anq_Enabled_Level(uint8_t level, uint8_t activities){
    activities &= ANQ_ALL_ACTIVITIES;
    if (!activities) return ANQ_FIND;
    if (level >= ANQ_LEVELS) level = ANQ_LEVELS - 1;
    for (int d = 0; d < ANQ_LEVELS; d++){
        if (level >= d && (activities & (1u << (level - d)))) return (uint8_t)(level - d);
        if (level + d < ANQ_LEVELS && (activities & (1u << (level + d)))) return (uint8_t)(level + d);
    }
    return ANQ_FIND;
}

uint8_t anq_Next_Level(uint8_t level, uint8_t right, uint8_t activities){
    if (right >= 7){
        for (int l = level + 1; l < ANQ_LEVELS; l++) if (activities & (1u << l)) return (uint8_t)l;
    } else if (right <= 3){
        for (int l = (int)level - 1; l >= 0; l--) if (activities & (1u << l)) return (uint8_t)l;
    }
    return level;
}

uint16_t anq_Stars(uint8_t right){ return (uint16_t)(right + (right >= 7 ? 3 : right >= 5 ? 2 : right >= 3 ? 1 : 0)); }

// Questions ------------------------------------------------------------------------------------------------------------
uint32_t anq_Random(uint32_t& s){
    if (!s) s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

// Whether an animal can be asked in an activity: a noise for "who says", a home for "where".
static bool fits(uint8_t kind, uint8_t a){
    if (kind == ANQ_SOUND) return ANQ_ANIMALS[a].says[0] != 0;
    if (kind == ANQ_PLACE) return ANQ_ANIMALS[a].place != ANQ_NOWHERE;
    return true;
}

// Places an animal could also be said to live, never offered as a wrong answer (ducks on farms, polar bears on ice).
static bool also_Lives(uint8_t a, uint8_t place){
    static const struct { const char* name; uint8_t places; } ALSO[] = {
        {"cat", 1u << ANQ_FARM}, {"dog", 1u << ANQ_FARM}, {"duck", 1u << ANQ_FARM}, {"frog", (1u << ANQ_JUNGLE) | (1u << ANQ_WOODS)},
        {"snake", (1u << ANQ_WOODS) | (1u << ANQ_SAVANNA) | (1u << ANQ_POND)}, {"elephant", 1u << ANQ_JUNGLE},
        {"bear", (1u << ANQ_ICE) | (1u << ANQ_JUNGLE)}, {"fish", 1u << ANQ_POND}, {"penguin", 1u << ANQ_SEA},
        {"owl", (1u << ANQ_FARM) | (1u << ANQ_JUNGLE)}, {"monkey", 1u << ANQ_WOODS}, {"lion", 0}, {"whale", 1u << ANQ_ICE}};
    for (const auto& e : ALSO) if (!strcmp(e.name, ANQ_ANIMALS[a].name)) return (e.places >> place) & 1;
    return false;
}

void anq_Make(Anq_Question_t& q, uint8_t kind, uint32_t& used, uint32_t& rng){
    memset(&q, 0, sizeof(q));
    q.kind = kind < ANQ_LEVELS ? kind : ANQ_FIND;
    // The animal: one that fits and wasn't asked yet this round (all again once every one has been).
    uint8_t pool[ANQ_ANIMAL_COUNT];
    int n = 0;
    for (int pass = 0; pass < 2 && !n; pass++){
        if (pass) used = 0;
        for (uint8_t a = 0; a < ANQ_ANIMAL_COUNT; a++) if (fits(q.kind, a) && !(used & (1u << a))) pool[n++] = a;
    }
    q.animal = pool[anq_Random(rng) % (uint32_t)n];
    used |= 1u << q.animal;
    // Two wrong choices, all different (and, for noises, a different noise).
    uint8_t c[3] = {q.animal, 0xFF, 0xFF};
    if (q.kind == ANQ_PLACE){
        c[0] = ANQ_ANIMALS[q.animal].place;
        for (int k = 1; k < 3; k++){
            for (;;){
                const uint8_t p = (uint8_t)(anq_Random(rng) % ANQ_PLACE_COUNT);
                if (p != c[0] && p != c[1] && !also_Lives(q.animal, p)){ c[k] = p; break; }
            }
        }
    } else {
        for (int k = 1; k < 3; k++){
            for (;;){
                const uint8_t a = (uint8_t)(anq_Random(rng) % ANQ_ANIMAL_COUNT);
                if (a == c[0] || a == c[1]) continue;
                if (q.kind == ANQ_SOUND && !strcmp(ANQ_ANIMALS[a].says, ANQ_ANIMALS[q.animal].says)) continue;
                c[k] = a;
                break;
            }
        }
    }
    const int at = (int)(anq_Random(rng) % 3);
    const uint8_t t = c[0]; c[0] = c[at]; c[at] = t;
    memcpy(q.choice, c, 3);
    q.answer = (uint8_t)at;
}

static void upper(char* s){ for (; *s; s++) *s = (char)toupper((unsigned char)*s); }

void anq_Prompt(const Anq_Question_t& q, char* out, size_t n){
    const Anq_Animal_t& a = ANQ_ANIMALS[q.animal % ANQ_ANIMAL_COUNT];
    switch (q.kind){
        case ANQ_FIND: snprintf(out, n, "Where is the %s?", a.name); break;
        case ANQ_SOUND: snprintf(out, n, "Who says %s", a.says); { const size_t l = strlen(out); if (l && out[l - 1] == '!') out[l - 1] = '?'; } break;
        case ANQ_NAME: snprintf(out, n, "What animal is this?"); break;
        default: snprintf(out, n, "Where does the %s live?", a.name); break;
    }
}

void anq_Shown(const Anq_Question_t& q, char* out, size_t n){
    const Anq_Animal_t& a = ANQ_ANIMALS[q.animal % ANQ_ANIMAL_COUNT];
    switch (q.kind){
        case ANQ_FIND: snprintf(out, n, "FIND THE %s!", a.name); break;
        case ANQ_SOUND: anq_Prompt(q, out, n); break;
        case ANQ_NAME: snprintf(out, n, "WHAT ANIMAL IS THIS?"); break;
        default: snprintf(out, n, "WHERE DOES IT LIVE?"); break;
    }
    upper(out);
}

void anq_Answer_Text(const Anq_Question_t& q, char* out, size_t n){
    const Anq_Animal_t& a = ANQ_ANIMALS[q.animal % ANQ_ANIMAL_COUNT];
    char says[40];
    snprintf(says, sizeof(says), "%s", a.says);
    for (char* p = says; *p; p++) *p = (char)tolower((unsigned char)*p);
    switch (q.kind){
        case ANQ_FIND: snprintf(out, n, "That's the %s!", a.name); break;
        case ANQ_SOUND: snprintf(out, n, "The %s says %s", a.name, says); break;
        case ANQ_NAME: snprintf(out, n, "It's %s %s!", anq_Article(q.animal), a.name); break;
        default: snprintf(out, n, "The %s lives %s!", a.name, a.place < ANQ_PLACE_COUNT ? ANQ_PLACES[a.place].where : "here"); break;
    }
}
