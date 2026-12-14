// Number Garden: levels, questions and the garden. No panel or sound here (tested on a PC).
#include "ngd_Model.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

void ngd_Settings_Default(Ngd_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = NGD_SETTINGS_MAGIC;
    s.startLevel = NGD_BY_AGE;
    s.activities = NGD_ALL_ACTIVITIES;
    memset(s.level, 0xFF, sizeof(s.level));
}

void ngd_Settings_Clamp(Ngd_Settings_t& s){
    if (s.startLevel >= NGD_LEVELS && s.startLevel != NGD_BY_AGE) s.startLevel = NGD_BY_AGE;
    s.activities &= NGD_ALL_ACTIVITIES;
    if (!s.activities) s.activities = NGD_ALL_ACTIVITIES;
    for (int c = 0; c < NGD_CHILDREN; c++){
        if (s.level[c] >= NGD_LEVELS && s.level[c] != 0xFF) s.level[c] = 0xFF;
        for (int i = 0; i < NGD_SPOTS; i++){
            uint8_t& p = s.garden[c].plant[i];
            if (ngd_Stage(p) == 0 || ngd_Stage(p) > NGD_BLOOM || ngd_Kind(p) >= NGD_KINDS) p = 0;
        }
    }
}

// Levels ---------------------------------------------------------------------------------------------------------------
uint8_t ngd_Level_For_Age(uint8_t age){
    if (age <= 4) return NGD_COUNT;
    if (age == 5) return NGD_MORE;
    if (age == 6) return NGD_ADD10;
    if (age == 7) return NGD_SUB10;
    return NGD_ADD20;
}

const char* ngd_Level_Name(uint8_t level){
    static const char* const N[NGD_LEVELS] = {"COUNT", "MORE", "ADD", "TAKE AWAY", "ADD TO 20"};
    return N[level < NGD_LEVELS ? level : 0];
}

const char* ngd_Level_Hint(uint8_t level){
    static const char* const N[NGD_LEVELS] = {"COUNT UP TO 10", "MOST AND FEWEST", "ADD UP TO 10", "TAKE AWAY FROM 10", "ADD UP TO 20"};
    return N[level < NGD_LEVELS ? level : 0];
}

uint8_t ngd_Enabled_Level(uint8_t level, uint8_t activities){
    activities &= NGD_ALL_ACTIVITIES;
    if (!activities) return NGD_COUNT;
    if (level >= NGD_LEVELS) level = NGD_LEVELS - 1;
    for (int d = 0; d < NGD_LEVELS; d++){
        if (level >= d && (activities & (1u << (level - d)))) return (uint8_t)(level - d);
        if (level + d < NGD_LEVELS && (activities & (1u << (level + d)))) return (uint8_t)(level + d);
    }
    return NGD_COUNT;
}

uint8_t ngd_Next_Level(uint8_t level, uint8_t right, uint8_t activities){
    if (right >= 7){
        for (int l = level + 1; l < NGD_LEVELS; l++) if (activities & (1u << l)) return (uint8_t)l;
    } else if (right <= 3){
        for (int l = (int)level - 1; l >= 0; l--) if (activities & (1u << l)) return (uint8_t)l;
    }
    return level;
}

uint16_t ngd_Stars(uint8_t right){ return (uint16_t)(right + (right >= 7 ? 3 : right >= 5 ? 2 : right >= 3 ? 1 : 0)); }

// Questions ------------------------------------------------------------------------------------------------------------
uint32_t ngd_Random(uint32_t& s){
    if (!s) s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}
static int range(uint32_t& rng, int lo, int hi){ return hi <= lo ? lo : lo + (int)(ngd_Random(rng) % (uint32_t)(hi - lo + 1)); }

static void sort3(uint8_t* c){
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2 - i; j++) if (c[j] > c[j + 1]){ const uint8_t t = c[j]; c[j] = c[j + 1]; c[j + 1] = t; }
}

// The answer and two numbers near it (from lo to hi, all different), smallest first.
static void near_Choices(Ngd_Question_t& q, int value, int lo, int hi, uint32_t& rng){
    int c[3] = {value, -1, -1};
    for (int k = 1; k < 3; k++){
        for (int tries = 0; tries < 30 && c[k] < 0; tries++){
            const int d = range(rng, 1, 3);
            const int v = (ngd_Random(rng) & 1) ? value + d : value - d;
            if (v < lo || v > hi || v == c[0] || v == c[1]) continue;
            c[k] = v;
        }
        if (c[k] < 0) for (int v = lo; v <= hi; v++) if (v != c[0] && v != c[1]){ c[k] = v; break; }
    }
    for (int i = 0; i < 3; i++) q.choice[i] = (uint8_t)c[i];
    sort3(q.choice);
    for (uint8_t i = 0; i < 3; i++) if (q.choice[i] == value) q.answer = i;
}

static bool same(const Ngd_Question_t& a, const Ngd_Question_t& b){ return a.kind == b.kind && a.a == b.a && a.b == b.b && a.most == b.most; }

void ngd_Make(Ngd_Question_t& q, uint8_t level, const Ngd_Question_t* last, uint32_t& rng){
    for (int attempt = 0; attempt < 8; attempt++){
        memset(&q, 0, sizeof(q));
        q.kind = level < NGD_LEVELS ? level : NGD_COUNT;
        q.thing = (uint8_t)range(rng, 0, NGD_THINGS_COUNT - 1);
        switch (q.kind){
            case NGD_COUNT:
                q.a = (uint8_t)range(rng, 1, 10);
                near_Choices(q, q.a, 1, 10, rng);
                break;
            case NGD_MORE: {
                // Three groups, at least 2 apart so the difference can be seen.
                uint8_t c[3];
                for (;;){
                    for (int i = 0; i < 3; i++) c[i] = (uint8_t)range(rng, 1, 10);
                    sort3(c);
                    if (c[1] >= c[0] + 2 && c[2] >= c[1] + 2) break;
                }
                // Shuffled, so the answer isn't always at one end.
                for (int i = 2; i > 0; i--){ const int j = range(rng, 0, i); const uint8_t t = c[i]; c[i] = c[j]; c[j] = t; }
                memcpy(q.choice, c, 3);
                q.most = (ngd_Random(rng) & 1) != 0;
                q.answer = 0;
                for (uint8_t i = 1; i < 3; i++) if (q.most ? q.choice[i] > q.choice[q.answer] : q.choice[i] < q.choice[q.answer]) q.answer = i;
                q.a = q.choice[q.answer];
                break;
            }
            case NGD_ADD10:
                q.a = (uint8_t)range(rng, 1, 8);
                q.b = (uint8_t)range(rng, 1, 10 - q.a);
                near_Choices(q, q.a + q.b, 0, 10, rng);
                break;
            case NGD_SUB10:
                q.a = (uint8_t)range(rng, 2, 10);
                q.b = (uint8_t)range(rng, 1, q.a);
                near_Choices(q, q.a - q.b, 0, 10, rng);
                break;
            default:    // add to 20: across ten
                q.a = (uint8_t)range(rng, 3, 10);
                q.b = (uint8_t)range(rng, 11 - q.a > 1 ? 11 - q.a : 1, 10);
                near_Choices(q, q.a + q.b, 0, 20, rng);
                break;
        }
        if (!last || !same(q, *last)) return;
    }
}

void ngd_Prompt(const Ngd_Question_t& q, char* out, size_t n){
    const Ngd_Thing_t& t = NGD_THINGS[q.thing % NGD_THINGS_COUNT];
    switch (q.kind){
        case NGD_COUNT: snprintf(out, n, "How many %s?", t.many); break;
        case NGD_MORE: snprintf(out, n, "Which has the %s %s?", q.most ? "most" : "fewest", t.many); break;
        case NGD_SUB10: snprintf(out, n, "What is %u take away %u?", q.a, q.b); break;
        default: snprintf(out, n, "What is %u plus %u?", q.a, q.b); break;
    }
}

void ngd_Shown(const Ngd_Question_t& q, char* out, size_t n){
    const Ngd_Thing_t& t = NGD_THINGS[q.thing % NGD_THINGS_COUNT];
    switch (q.kind){
        case NGD_COUNT: snprintf(out, n, "HOW MANY %s?", t.many); break;
        case NGD_MORE: snprintf(out, n, "WHICH HAS THE %s?", q.most ? "MOST" : "FEWEST"); break;
        case NGD_SUB10: snprintf(out, n, "%u - %u = ?", q.a, q.b); break;
        default: snprintf(out, n, "%u + %u = ?", q.a, q.b); break;
    }
    for (char* p = out; *p; p++) *p = (char)toupper((unsigned char)*p);
}

void ngd_Answer_Text(const Ngd_Question_t& q, char* out, size_t n){
    const Ngd_Thing_t& t = NGD_THINGS[q.thing % NGD_THINGS_COUNT];
    const uint8_t v = q.choice[q.answer < 3 ? q.answer : 0];
    switch (q.kind){
        case NGD_COUNT: snprintf(out, n, "%u %s!", v, v == 1 ? t.one : t.many); break;
        case NGD_MORE: snprintf(out, n, "This one, with %u %s!", v, v == 1 ? t.one : t.many); break;
        case NGD_SUB10: snprintf(out, n, "%u take away %u is %u!", q.a, q.b, v); break;
        default: snprintf(out, n, "%u plus %u is %u!", q.a, q.b, v); break;
    }
}

// The garden -----------------------------------------------------------------------------------------------------------
uint8_t ngd_Stage(uint8_t p){ return (uint8_t)(p & 0x0F); }
uint8_t ngd_Kind(uint8_t p){ return (uint8_t)(p >> 4); }

uint8_t ngd_New_Day(Ngd_Garden_t& g, uint32_t today){
    if (!today || g.day == today) return 0;
    const bool first = g.day == 0;
    g.day = today;
    if (first) return 0;
    uint8_t grew = 0;
    for (int i = 0; i < NGD_SPOTS; i++){
        const uint8_t s = ngd_Stage(g.plant[i]);
        if (s && s < NGD_BLOOM){
            g.plant[i]++;
            grew++;
            if (s + 1 == NGD_BLOOM && g.bloomed < 0xFFFF) g.bloomed++;
        }
    }
    return grew;
}

int ngd_Water(Ngd_Garden_t& g, uint32_t& rng){
    int growing = 0, empty = 0, youngest = -1;
    for (int i = 0; i < NGD_SPOTS; i++){
        const uint8_t s = ngd_Stage(g.plant[i]);
        if (!s) empty++;
        else if (s < NGD_BLOOM){
            growing++;
            if (youngest < 0 || s < ngd_Stage(g.plant[youngest])) youngest = i;
        }
    }
    if (empty && (growing < 3 || youngest < 0)){
        // A seed in an empty place, chosen at random, with a random colour.
        int pick = (int)(ngd_Random(rng) % (uint32_t)empty);
        for (int i = 0; i < NGD_SPOTS; i++){
            if (ngd_Stage(g.plant[i])) continue;
            if (pick-- == 0){ g.plant[i] = (uint8_t)(((ngd_Random(rng) % NGD_KINDS) << 4) | 1); return i; }
        }
    }
    if (youngest < 0) return -1;
    g.plant[youngest]++;
    if (ngd_Stage(g.plant[youngest]) == NGD_BLOOM && g.bloomed < 0xFFFF) g.bloomed++;
    return youngest;
}

uint8_t ngd_Blooms(const Ngd_Garden_t& g){
    uint8_t n = 0;
    for (int i = 0; i < NGD_SPOTS; i++) if (ngd_Stage(g.plant[i]) == NGD_BLOOM) n++;
    return n;
}

bool ngd_Complete(const Ngd_Garden_t& g){ return ngd_Blooms(g) == NGD_SPOTS; }

void ngd_Fresh(Ngd_Garden_t& g){
    memset(g.plant, 0, sizeof(g.plant));
    if (g.gardens < 0xFFFF) g.gardens++;
}
