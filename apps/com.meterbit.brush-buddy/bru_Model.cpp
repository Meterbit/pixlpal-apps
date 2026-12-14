#include "bru_Model.h"
#include <string.h>

void bru_Settings_Default(Bru_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = BRU_SETTINGS_MAGIC;
    s.minutes = 2;
    s.cues = 1;
    s.backing = BRU_MUSIC;
}

void bru_Settings_Clamp(Bru_Settings_t& s){
    s.magic = BRU_SETTINGS_MAGIC;
    if (s.minutes < 1 || s.minutes > 3) s.minutes = 2;
    s.cues = s.cues ? 1 : 0;
    if (s.backing > BRU_MUSIC) s.backing = BRU_MUSIC;
    for (Bru_Record_t& r : s.rec){ r.am &= 0x7F; r.pm &= 0x7F; }
}

uint8_t bru_Zone(uint32_t elapsedMs, uint32_t totalMs){
    if (!totalMs || elapsedMs >= totalMs) return BRU_ZONES;
    return (uint8_t)((uint64_t)elapsedMs * BRU_ZONES / totalMs);
}

const char* bru_Zone_Word(uint8_t zone, bool second){
    static const char* const W[BRU_ZONES][2] = {{"TOP", "LEFT"}, {"TOP", "RIGHT"}, {"BOTTOM", "LEFT"}, {"BOTTOM", "RIGHT"}};
    return W[zone % BRU_ZONES][second ? 1 : 0];
}

const char* bru_Zone_Say(uint8_t zone){
    static const char* const S[BRU_ZONES] = {"the top left", "the top right", "the bottom left", "the bottom right"};
    return S[zone % BRU_ZONES];
}

bool bru_Evening(uint16_t minute){ return minute >= BRU_EVENING_FROM; }

void bru_Move_To(Bru_Record_t& r, uint32_t today){
    if (r.day == today) return;
    if (!r.day || today < r.day || today - r.day >= 7){ r.am = r.pm = 0; }      // nothing kept, or the clock went back
    else {
        const uint32_t d = today - r.day;
        r.am = (uint8_t)((r.am << d) & 0x7F);
        r.pm = (uint8_t)((r.pm << d) & 0x7F);
    }
    r.day = today;
}

uint8_t bru_Brushed(Bru_Record_t& r, uint32_t today, bool evening, bool& fullDay){
    fullDay = false;
    bru_Move_To(r, today);
    if (r.total < 60000) r.total++;
    uint8_t& bits = evening ? r.pm : r.am;
    if (bits & 1) return 0;
    bits |= 1;
    if ((r.am & 1) && (r.pm & 1)){
        r.streak = (uint16_t)(r.fullDay && r.fullDay + 1 == today ? r.streak + 1 : 1);
        r.fullDay = today;
        fullDay = true;
        return 2;
    }
    return 1;
}

bool bru_Done(const Bru_Record_t& r, uint32_t today, uint8_t daysAgo, bool evening){
    if (!r.day || today < r.day) return false;
    const uint32_t gap = today - r.day;               // days since the record's last day
    if (daysAgo < gap) return false;                  // after it: nothing brushed
    const uint32_t at = daysAgo - gap;                // the bit for that day
    if (at >= 7) return false;
    return ((evening ? r.pm : r.am) >> at) & 1;
}

uint16_t bru_Streak(const Bru_Record_t& r, uint32_t today){
    if (!r.fullDay || r.fullDay > today || today - r.fullDay > 1) return 0;
    return r.streak;
}

uint8_t bru_Week_Count(const Bru_Record_t& r, uint32_t today){
    uint8_t n = 0;
    for (uint8_t d = 0; d < 7; d++) n = (uint8_t)(n + bru_Done(r, today, d, false) + bru_Done(r, today, d, true));
    return n;
}
