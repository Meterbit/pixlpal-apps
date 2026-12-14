// Memory Match: levels, the deal, turning cards and the stars. No panel or sound here (tested on a PC).
#include "mem_Model.h"
#include <string.h>

void mem_Settings_Default(Mem_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = MEM_SETTINGS_MAGIC;
    s.startLevel = MEM_BY_AGE;
    s.peek = MEM_PEEK_SMALL;
    s.themes = MEM_ALL_THEMES;
    s.twoPlayer = 1;
    memset(s.level, 0xFF, sizeof(s.level));
}

void mem_Settings_Clamp(Mem_Settings_t& s){
    if (s.startLevel >= MEM_LEVELS && s.startLevel != MEM_BY_AGE) s.startLevel = MEM_BY_AGE;
    if (s.peek > MEM_PEEK_ALWAYS) s.peek = MEM_PEEK_SMALL;
    s.themes &= MEM_ALL_THEMES;
    if (!s.themes) s.themes = MEM_ALL_THEMES;
    s.twoPlayer = s.twoPlayer ? 1 : 0;
    for (int c = 0; c < MEM_CHILDREN; c++){
        if (s.level[c] >= MEM_LEVELS && s.level[c] != 0xFF) s.level[c] = 0xFF;
        if (s.goodRun[c] > 1) s.goodRun[c] = 0;
        if (s.theme[c] >= MEM_THEMES) s.theme[c] = MEM_ANIMALS;
    }
}

const char* mem_Theme_Name(uint8_t theme){
    static const char* const N[MEM_THEMES] = {"ANIMALS", "FRUIT", "VEHICLES", "SHAPES"};
    return N[theme < MEM_THEMES ? theme : 0];
}

uint8_t mem_Enabled_Theme(uint8_t theme, uint8_t themes){
    themes &= MEM_ALL_THEMES;
    if (!themes) return MEM_ANIMALS;
    for (int i = 0; i < MEM_THEMES; i++){
        const uint8_t t = (uint8_t)((theme + i) % MEM_THEMES);
        if (themes & (1u << t)) return t;
    }
    return MEM_ANIMALS;
}

// Levels ---------------------------------------------------------------------------------------------------------------
static const uint8_t COLS[MEM_LEVELS] = {3, 4, 4, 5, 6};
static const uint8_t ROWS[MEM_LEVELS] = {2, 3, 4, 4, 4};

uint8_t mem_Level_For_Age(uint8_t age){
    if (age <= 4) return 0;
    if (age == 5) return 1;
    if (age <= 7) return 2;
    if (age <= 9) return 3;
    return 4;
}

const char* mem_Level_Name(uint8_t level){
    static const char* const N[MEM_LEVELS] = {"STARTER", "EASY", "MEDIUM", "HARD", "MASTER"};
    return N[level < MEM_LEVELS ? level : 0];
}

uint8_t mem_Cols(uint8_t level){ return COLS[level < MEM_LEVELS ? level : 0]; }
uint8_t mem_Rows(uint8_t level){ return ROWS[level < MEM_LEVELS ? level : 0]; }
uint8_t mem_Pairs(uint8_t level){ return (uint8_t)(mem_Cols(level) * mem_Rows(level) / 2); }

uint8_t mem_Rating(uint8_t pairs, uint16_t tries){
    if (tries * 2u <= pairs * 3u) return 3;
    if (tries * 2u <= pairs * 5u) return 2;
    return 1;
}

uint16_t mem_Stars(uint8_t pairs, uint16_t tries){ return (uint16_t)(mem_Rating(pairs, tries) + (pairs + 2) / 3); }

uint8_t mem_Next_Level(uint8_t level, uint8_t pairs, uint16_t tries, uint8_t& goodRun){
    const uint8_t r = mem_Rating(pairs, tries);
    if (r == 3 || (r == 2 && goodRun)){
        goodRun = 0;
        return level + 1 < MEM_LEVELS ? (uint8_t)(level + 1) : level;
    }
    if (r == 2){ goodRun = 1; return level; }
    goodRun = 0;
    if (tries > pairs * 3u && level > 0) return (uint8_t)(level - 1);
    return level;
}

bool mem_Peeks(uint8_t peek, uint8_t level){ return peek == MEM_PEEK_ALWAYS || (peek == MEM_PEEK_SMALL && level <= 1); }

// A game -------------------------------------------------------------------------------------------------------------
uint32_t mem_Random(uint32_t& s){
    if (!s) s = 0x9E3779B9u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

void mem_Deal(Mem_Game_t& g, uint8_t level, uint8_t theme, uint8_t players, uint32_t& rng){
    memset(&g, 0, sizeof(g));
    g.level = level < MEM_LEVELS ? level : 0;
    g.cols = mem_Cols(g.level);
    g.rows = mem_Rows(g.level);
    g.count = (uint8_t)(g.cols * g.rows);
    g.pairs = (uint8_t)(g.count / 2);
    g.theme = theme < MEM_THEMES ? theme : 0;
    g.players = players == 2 ? 2 : 1;
    g.first = g.second = MEM_NONE;
    // The pictures: a random choice from the set.
    int n = 0;
    mem_Theme_Pics(g.theme, n);
    uint8_t pool[32];
    if (n > 32) n = 32;
    for (int i = 0; i < n; i++) pool[i] = (uint8_t)i;
    for (int i = n - 1; i > 0; i--){ const int j = (int)(mem_Random(rng) % (uint32_t)(i + 1)); const uint8_t t = pool[i]; pool[i] = pool[j]; pool[j] = t; }
    for (int p = 0; p < g.pairs; p++) g.pic[p * 2] = g.pic[p * 2 + 1] = pool[p % n];
    for (int i = g.count - 1; i > 0; i--){ const int j = (int)(mem_Random(rng) % (uint32_t)(i + 1)); const uint8_t t = g.pic[i]; g.pic[i] = g.pic[j]; g.pic[j] = t; }
}

uint8_t mem_Step(const Mem_Game_t& g, uint8_t from, int dir){
    if (!g.count) return 0;
    for (int i = 1; i <= g.count; i++){
        const int c = ((int)from + dir * i + g.count * 4) % g.count;
        if (g.state[c] == MEM_DOWN) return (uint8_t)c;
    }
    return from;
}

uint8_t mem_First_Down(const Mem_Game_t& g){
    for (uint8_t c = 0; c < g.count; c++) if (g.state[c] == MEM_DOWN) return c;
    return 0;
}

bool mem_Turn(Mem_Game_t& g, uint8_t c){
    if (c >= g.count || g.state[c] != MEM_DOWN || g.second != MEM_NONE) return false;
    g.state[c] = MEM_UP;
    if (g.first == MEM_NONE) g.first = c;
    else g.second = c;
    return true;
}

bool mem_Check(Mem_Game_t& g){
    if (g.first == MEM_NONE || g.second == MEM_NONE) return false;
    if (g.tries < 0xFFFF) g.tries++;
    if (g.pic[g.first] != g.pic[g.second]) return false;
    g.state[g.first] = g.state[g.second] = MEM_MATCHED;
    g.owner[g.first] = g.owner[g.second] = g.turn;
    g.found++;
    g.score[g.turn & 1]++;
    g.first = g.second = MEM_NONE;           // a match: the same player goes again
    return true;
}

void mem_Hide(Mem_Game_t& g){
    if (g.first != MEM_NONE && g.state[g.first] == MEM_UP) g.state[g.first] = MEM_DOWN;
    if (g.second != MEM_NONE && g.state[g.second] == MEM_UP) g.state[g.second] = MEM_DOWN;
    g.first = g.second = MEM_NONE;
    if (g.players == 2) g.turn ^= 1;
}

bool mem_Done(const Mem_Game_t& g){ return g.count && g.found >= g.pairs; }
