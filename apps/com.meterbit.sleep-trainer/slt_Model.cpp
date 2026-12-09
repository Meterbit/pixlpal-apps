#include "slt_Model.h"
#include <stdio.h>
#include <string.h>

void slt_Settings_Default(Slt_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = SLT_SETTINGS_MAGIC;
    s.bedSchool = 19 * 60 + 30; s.wakeSchool = 7 * 60;
    s.bedWeekend = 20 * 60;     s.wakeWeekend = 7 * 60 + 30;
    s.napOn = 0; s.napStart = 13 * 60; s.napMinutes = 60;
    s.window = 15;
    s.light = SLT_LIGHT_AMBER; s.lightLevel = 3;
    s.nightBrightness = 10;
    s.lullaby = 1;
    s.ambient = 6;                          // the sea (SND_AMB_OCEAN)
    s.ambientLevel = 3;
    s.soundMinutes = 30;
    s.speak = 1; s.chime = 1;
    s.child = 0xFF;
}

static uint16_t clamp_Range(uint16_t m, uint16_t lo, uint16_t hi, uint16_t fallback){ return m >= lo && m <= hi ? m : fallback; }

void slt_Settings_Clamp(Slt_Settings_t& s){
    s.bedSchool = clamp_Range(s.bedSchool, 16 * 60, 24 * 60 - 1, 19 * 60 + 30);
    s.bedWeekend = clamp_Range(s.bedWeekend, 16 * 60, 24 * 60 - 1, 20 * 60);
    s.wakeSchool = clamp_Range(s.wakeSchool, 4 * 60, 12 * 60 - 1, 7 * 60);
    s.wakeWeekend = clamp_Range(s.wakeWeekend, 4 * 60, 12 * 60 - 1, 7 * 60 + 30);
    s.napStart = clamp_Range(s.napStart, 9 * 60, 17 * 60, 13 * 60);
    s.napOn = s.napOn ? 1 : 0;
    if (s.napMinutes < 15 || s.napMinutes > 180) s.napMinutes = 60;
    if (s.window > 60) s.window = 15;
    if (s.light > SLT_LIGHT_AMBER) s.light = SLT_LIGHT_AMBER;
    if (s.lightLevel < 1 || s.lightLevel > 10) s.lightLevel = 3;
    if (s.nightBrightness > 50) s.nightBrightness = 10;
    s.lullaby = s.lullaby ? 1 : 0;
    if (s.ambient > 7) s.ambient = 0;
    if (s.ambientLevel < 1 || s.ambientLevel > 10) s.ambientLevel = 3;
    if (s.soundMinutes > 120) s.soundMinutes = 30;
    s.speak = s.speak ? 1 : 0;
    s.chime = s.chime ? 1 : 0;
    if (s.child >= SLT_CHILDREN && s.child != 0xFF) s.child = 0xFF;
    for (int c = 0; c < SLT_CHILDREN; c++) s.stayed[c] &= 0x7F;
    s.dimmed = s.dimmed ? 1 : 0;
    if (s.ownerBrightness > 100) s.ownerBrightness = 0;
}

int slt_Parse_Time(const char* text){
    if (text == nullptr) return -1;
    int h = -1, m = -1;
    if (sscanf(text, "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}

void slt_Time_Text(char* dest, size_t size, uint16_t minute, bool h24){
    const int h = minute / 60 % 24, m = minute % 60;
    if (h24) snprintf(dest, size, "%02d:%02d", h, m);
    else snprintf(dest, size, "%d:%02d %s", (h + 11) % 12 + 1, m, h < 12 ? "AM" : "PM");
}

bool slt_Weekend_Night(uint8_t weekday){ return weekday == 5 || weekday == 6; }
uint16_t slt_Bed(const Slt_Settings_t& s, uint8_t weekday){ return slt_Weekend_Night(weekday % 7) ? s.bedWeekend : s.bedSchool; }
uint16_t slt_Wake(const Slt_Settings_t& s, uint8_t weekday){ return slt_Weekend_Night(weekday % 7) ? s.wakeWeekend : s.wakeSchool; }

// Asleep until wakeAt: sleeping, then "nearly time" for the window's last minutes.
static Slt_Now_t asleep(const Slt_Settings_t& s, int toWake, uint16_t wakeAt, bool nap){
    Slt_Now_t n = {};
    n.nap = nap;
    n.wakeAt = wakeAt;
    n.minutes = toWake;
    const int window = nap ? (s.window < 5 ? s.window : 5) : s.window;     // a nap's window is at most 5 minutes
    if (window && toWake <= window){
        n.phase = SLT_NEARLY;
        n.progress = (uint8_t)((window - toWake) * 255 / window);
    } else n.phase = SLT_SLEEP;
    return n;
}

Slt_Now_t slt_Now(const Slt_Settings_t& s, uint8_t weekday, uint16_t minute){
    weekday %= 7;
    minute %= 1440;
    const uint8_t yesterday = (uint8_t)((weekday + 6) % 7);
    Slt_Now_t n = {};
    // The morning: last night's wake time.
    const uint16_t wake = slt_Wake(s, yesterday);
    if (minute < 12 * 60){
        if (minute < wake) return asleep(s, wake - minute, wake, false);
        if (minute < wake + SLT_MORNING_MIN){ n.phase = SLT_WAKE; n.wakeAt = wake; n.minutes = minute - wake; return n; }
    }
    // Tonight.
    const uint16_t bed = slt_Bed(s, weekday);
    if (minute >= bed) return asleep(s, 1440 - minute + slt_Wake(s, weekday), slt_Wake(s, weekday), false);
    // The nap.
    if (s.napOn){
        const int end = s.napStart + s.napMinutes;
        if (minute >= s.napStart && minute < end) return asleep(s, end - minute, (uint16_t)end, true);
        if (minute >= end && minute < end + SLT_NAP_WAKE_MIN){ n.phase = SLT_WAKE; n.nap = true; n.wakeAt = (uint16_t)end; n.minutes = minute - end; return n; }
        if (minute < s.napStart){ n.phase = SLT_DAY; n.minutes = s.napStart - minute; n.nextIsNap = true; return n; }
    }
    n.phase = SLT_DAY;
    n.minutes = bed - minute;
    return n;
}

bool slt_Stayed(Slt_Settings_t& s, uint8_t child, uint32_t day){
    if (child >= SLT_CHILDREN) return false;
    uint32_t& last = s.starDay[child];
    uint8_t& bits = s.stayed[child];
    if (last && day == last && (bits & 1)) return false;
    if (last && day > last){ const uint32_t d = day - last; bits = d >= 7 ? 0 : (uint8_t)((bits << d) & 0x7F); }
    else if (last && day < last) bits = 0;              // the clock went back: start again
    last = day;
    bits |= 1;
    return true;
}

uint8_t slt_Stayed_Week(const Slt_Settings_t& s, uint8_t child, uint32_t today){
    if (child >= SLT_CHILDREN || !s.starDay[child] || today < s.starDay[child]) return 0;
    const uint32_t d = today - s.starDay[child];
    if (d >= 7) return 0;
    uint8_t bits = (uint8_t)((s.stayed[child] << d) & 0x7F), n = 0;
    for (; bits; bits &= (uint8_t)(bits - 1)) n++;
    return n;
}

bool slt_Stayed_Today(const Slt_Settings_t& s, uint8_t child, uint32_t today){
    return child < SLT_CHILDREN && s.starDay[child] == today && (s.stayed[child] & 1);
}

uint32_t slt_Night_Colour(uint8_t light, uint8_t level){
    if (light == SLT_LIGHT_RED) return (uint32_t)level << 16;
    if (light == SLT_LIGHT_AMBER) return ((uint32_t)level << 16) | ((uint32_t)(level * 45 / 100) << 8);
    return 0;
}
