#include "chr_Model.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

void chr_Chore_Default(Chr_Chore_t& c){
    memset(&c, 0, sizeof(c));
    c.icon = CHR_IC_STAR;
    c.stars = 1;
    c.kids = CHR_ALL_KIDS;
    c.daysMode = CHR_DAYS_ALL;
    c.chosen = CHR_EVERY_DAY;
}

void chr_Settings_Default(Chr_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = CHR_SETTINGS_MAGIC;
    for (Chr_Chore_t& c : s.chores) chr_Chore_Default(c);
    // A first chart to start from: the parent changes it on the phone.
    static const uint8_t START[4] = {CHR_IC_BED, CHR_IC_TOYS, CHR_IC_PLATE, CHR_IC_CLOTHES};
    for (int i = 0; i < 4; i++){ s.chores[i].used = 1; s.chores[i].icon = START[i]; }
    s.chores[1].stars = 2;
    s.bonus = 1;
    s.readAloud = 1;
}

void chr_Settings_Clamp(Chr_Settings_t& s){
    s.magic = CHR_SETTINGS_MAGIC;
    for (Chr_Chore_t& c : s.chores){
        c.used = c.used ? 1 : 0;
        if (c.icon >= CHR_ICONS) c.icon = CHR_IC_STAR;
        if (c.stars < 1 || c.stars > 5) c.stars = 1;
        c.kids &= CHR_ALL_KIDS;
        if (c.daysMode >= CHR_DAYS_MODES) c.daysMode = CHR_DAYS_ALL;
        c.chosen &= CHR_EVERY_DAY;
        if (!c.chosen) c.chosen = CHR_EVERY_DAY;
        c.name[CHR_NAME_LEN - 1] = '\0';
    }
    s.bonus = s.bonus ? 1 : 0;
    s.readAloud = s.readAloud ? 1 : 0;
}

const char* chr_Icon_Name(uint8_t icon){
    static const char* const N[CHR_ICONS + 1] = {"MAKE YOUR BED", "BRUSH TEETH", "TIDY YOUR TOYS", "CLEAR YOUR PLATE", "WATER THE PLANTS",
                                                 "FEED THE PET", "READ A BOOK", "EMPTY THE BIN", "CLOTHES AWAY", "SHOES AWAY", "HOMEWORK",
                                                 "HELP OUT", "MY WEEK"};
    return N[icon <= CHR_ICONS ? icon : CHR_IC_STAR];
}

const char* chr_Chore_Name(const Chr_Chore_t& c){ return c.name[0] ? c.name : chr_Icon_Name(c.icon); }

uint8_t chr_Days(const Chr_Chore_t& c){
    switch (c.daysMode){
        case CHR_DAYS_WEEKDAYS: return 0x3E;
        case CHR_DAYS_WEEKENDS: return 0x41;
        case CHR_DAYS_CHOSEN: return c.chosen & CHR_EVERY_DAY;
        default: return CHR_EVERY_DAY;
    }
}

static const char* const DAY_NAMES[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

uint8_t chr_Parse_Days(const char* text){
    if (!text) return 0;
    uint8_t bits = 0;
    const char* p = text;
    while (*p){
        while (*p && !isalpha((unsigned char)*p)) p++;
        if (!*p) break;
        char w[4] = {0};
        int n = 0;
        while (isalpha((unsigned char)*p)){ if (n < 3) w[n++] = (char)tolower((unsigned char)*p); p++; }
        if (n < 2) continue;
        for (int d = 0; d < 7; d++){
            const char* name = DAY_NAMES[d];
            if (tolower((unsigned char)name[0]) == w[0] && tolower((unsigned char)name[1]) == w[1] && (n < 3 || name[2] == w[2])){ bits |= (uint8_t)(1 << d); break; }
        }
    }
    return bits;
}

void chr_Days_Text(char* out, size_t size, uint8_t bits){
    if (!size) return;
    out[0] = '\0';
    size_t at = 0;
    for (int i = 1; i <= 7; i++){                   // Monday first
        const int d = i % 7;
        if (!((bits >> d) & 1)) continue;
        const int n = snprintf(out + at, size - at, "%s%s", at ? " " : "", DAY_NAMES[d]);
        if (n < 0 || (size_t)n >= size - at) break;
        at += (size_t)n;
    }
}

bool chr_Due(const Chr_Settings_t& s, int i, uint8_t child, uint8_t weekday){
    if (i < 0 || i >= CHR_CHORES) return false;
    const Chr_Chore_t& c = s.chores[i];
    return c.used && ((c.kids >> (child % CHR_CHILDREN)) & 1) && ((chr_Days(c) >> (weekday % 7)) & 1);
}

int chr_List(const Chr_Settings_t& s, uint8_t child, uint8_t weekday, uint8_t* out){
    int n = 0;
    for (int i = 0; i < CHR_CHORES; i++) if (chr_Due(s, i, child, weekday)) out[n++] = (uint8_t)i;
    return n;
}

void chr_Move_To(Chr_Settings_t& s, uint8_t child, uint32_t today){
    child %= CHR_CHILDREN;
    uint32_t& day = s.day[child];
    uint8_t* d = s.done[child];
    if (day == today) return;
    if (!day || today < day || today - day >= 7) memset(d, 0, 7);
    else {
        const uint32_t gap = today - day;
        for (int i = 6; i >= 0; i--) d[i] = (uint32_t)i >= gap ? d[i - gap] : 0;
    }
    day = today;
}

bool chr_Mark(Chr_Settings_t& s, uint8_t child, uint32_t today, int i){
    if (i < 0 || i >= CHR_CHORES) return false;
    child %= CHR_CHILDREN;
    chr_Move_To(s, child, today);
    if ((s.done[child][0] >> i) & 1) return false;
    s.done[child][0] |= (uint8_t)(1 << i);
    return true;
}

bool chr_Done(const Chr_Settings_t& s, uint8_t child, uint32_t today, uint8_t daysAgo, int i){
    child %= CHR_CHILDREN;
    const uint32_t day = s.day[child];
    if (!day || today < day || i < 0 || i >= CHR_CHORES) return false;
    const uint32_t gap = today - day;
    if (daysAgo < gap || daysAgo - gap >= 7) return false;
    return (s.done[child][daysAgo - gap] >> i) & 1;
}

uint8_t chr_Done_Count(const Chr_Settings_t& s, uint8_t child, uint32_t today, uint8_t daysAgo){
    uint8_t n = 0;
    for (int i = 0; i < CHR_CHORES; i++) if (s.chores[i].used && chr_Done(s, child, today, daysAgo, i)) n++;
    return n;
}

void chr_Forget(Chr_Settings_t& s, int i){
    if (i < 0 || i >= CHR_CHORES) return;
    for (int k = 0; k < CHR_CHILDREN; k++) for (int d = 0; d < 7; d++) s.done[k][d] &= (uint8_t)~(1 << i);
}
