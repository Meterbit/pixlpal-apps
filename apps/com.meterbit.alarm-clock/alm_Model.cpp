#include "alm_Model.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static void copy(char* d, size_t n, const char* s){
    if (n == 0) return;
    size_t k = 0;
    if (s) while (s[k] && k + 1 < n) k++;
    if (k) memmove(d, s, k);
    d[k] = '\0';
}

void alm_Alarm_Default(Alm_Alarm_t& a){
    memset(&a, 0, sizeof(a));
    a.minute = 7 * 60;
    a.days = ALM_WEEKDAYS;
    a.chosen = 0x3E;                // Monday to Friday
    a.sound = ALM_SND_SUNRISE;
    a.volume = 6;
    a.fade = 1;
}

void alm_Settings_Default(Alm_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = ALM_SETTINGS_MAGIC;
    for (int i = 0; i < ALM_COUNT; i++) alm_Alarm_Default(s.alarms[i]);
    s.snoozeMin = 9;
    s.autoStopMin = 15;
    s.speak = 1;
    s.night = 1;
    s.nightLevel = 2;
    s.nightFrom = 22 * 60;
    s.nightTo = 6 * 60 + 30;
}

void alm_Settings_Clamp(Alm_Settings_t& s){
    for (int i = 0; i < ALM_COUNT; i++){
        Alm_Alarm_t& a = s.alarms[i];
        a.used = a.used ? 1 : 0;
        a.on = a.on && a.used ? 1 : 0;
        if (a.minute >= 1440) a.minute = 7 * 60;
        if (a.days >= ALM_DAYS_MODES) a.days = ALM_EVERY_DAY;
        a.chosen &= 0x7F;
        if (a.sound >= ALM_SOUNDS) a.sound = ALM_SND_SUNRISE;
        if (a.volume < 1) a.volume = 1;
        if (a.volume > 10) a.volume = 10;
        if (a.fade > 5) a.fade = 5;
        a.label[ALM_LABEL_LEN - 1] = '\0';
        a.url[ALM_URL_LEN - 1] = '\0';
        if (a.url[0] && !alm_Url_Ok(a.url)) a.url[0] = '\0';     // a radio alarm without a good link rings a chime
    }
    if (s.snoozeAlarm >= ALM_COUNT){ s.snoozeAlarm = 0; s.snoozeUntil = 0; }
    if (s.snoozeMin < 1) s.snoozeMin = 1;
    if (s.snoozeMin > 30) s.snoozeMin = 30;
    if (s.autoStopMin < 1) s.autoStopMin = 1;
    if (s.autoStopMin > 60) s.autoStopMin = 60;
    s.speak = s.speak ? 1 : 0;
    s.night = s.night ? 1 : 0;
    if (s.nightLevel < 1 || s.nightLevel > 3) s.nightLevel = 2;
    if (s.nightFrom >= 1440) s.nightFrom = 22 * 60;
    if (s.nightTo >= 1440) s.nightTo = 6 * 60 + 30;
}

bool alm_Day_Matches(const Alm_Alarm_t& a, uint8_t weekday){
    weekday %= 7;
    switch (a.days){
        case ALM_WEEKDAYS: return weekday >= 1 && weekday <= 5;
        case ALM_WEEKENDS: return weekday == 0 || weekday == 6;
        case ALM_CHOSEN: return (a.chosen >> weekday) & 1;
        default: return true;      // every day, once
    }
}

bool alm_Due(const Alm_Settings_t& s, uint8_t i, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp){
    if (i >= ALM_COUNT) return false;
    const Alm_Alarm_t& a = s.alarms[i];
    return a.used && a.on && a.minute == minuteOfDay && alm_Day_Matches(a, weekday) && s.lastRung[i] != stamp;
}

int alm_Take_Due(Alm_Settings_t& s, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp, bool* skipped){
    if (skipped) *skipped = false;
    int found = -1;
    for (uint8_t i = 0; i < ALM_COUNT; i++){
        if (!alm_Due(s, i, minuteOfDay, weekday, stamp)) continue;
        s.lastRung[i] = stamp;
        const bool once = s.alarms[i].days == ALM_ONCE;
        if (s.skipAt && s.skipAt == stamp){
            s.skipAt = 0;
            if (once) s.alarms[i].on = 0;
            if (skipped) *skipped = true;
            continue;
        }
        if (once) s.alarms[i].on = 0;
        if (found < 0) found = i;          // two at the same minute: the first rings, the other is counted as rung
    }
    return found;
}

int alm_Next(const Alm_Settings_t& s, uint16_t minuteOfDay, uint8_t weekday, uint32_t stamp, uint32_t* minutesAway, uint32_t* atStamp,
             bool ignoreSkip){
    int best = -1;
    uint32_t bestAway = 0;
    for (uint8_t i = 0; i < ALM_COUNT; i++){
        const Alm_Alarm_t& a = s.alarms[i];
        if (!a.used || !a.on) continue;
        for (int day = 0; day <= 8; day++){
            const uint8_t wd = (uint8_t)((weekday + day) % 7);
            if (!alm_Day_Matches(a, wd)) continue;
            const int32_t away = day * 1440 + (int32_t)a.minute - (int32_t)minuteOfDay;
            if (away < 0) continue;
            const uint32_t at = stamp + (uint32_t)away;
            if (away == 0 && s.lastRung[i] == stamp) continue;            // rung this minute already
            if (!ignoreSkip && s.skipAt && at == s.skipAt) continue;     // this one is skipped
            if (best < 0 || (uint32_t)away < bestAway){ best = i; bestAway = (uint32_t)away; }
            break;
        }
    }
    if (minutesAway) *minutesAway = best >= 0 ? bestAway : 0;
    if (atStamp) *atStamp = best >= 0 ? stamp + bestAway : 0;
    return best;
}

uint8_t alm_Parse_Days(const char* text){
    if (!text) return 0;
    static const char* const NAMES[7] = {"su", "mo", "tu", "we", "th", "fr", "sa"};
    uint8_t bits = 0;
    const char* p = text;
    while (*p){
        while (*p && !isalpha((unsigned char)*p)) p++;
        char word[16];
        size_t n = 0;
        while (*p && isalpha((unsigned char)*p)){ if (n + 1 < sizeof(word)) word[n++] = (char)tolower((unsigned char)*p); p++; }
        word[n] = '\0';
        if (n < 2) continue;
        if (strncmp(word, "weekday", 7) == 0){ bits |= 0x3E; continue; }
        if (strncmp(word, "weekend", 7) == 0){ bits |= 0x41; continue; }
        if (strcmp(word, "every") == 0 || strcmp(word, "daily") == 0){ bits |= 0x7F; continue; }
        for (int d = 0; d < 7; d++) if (strncmp(word, NAMES[d], 2) == 0){ bits |= (uint8_t)(1u << d); break; }
    }
    return bits;
}

void alm_Days_Text(const Alm_Alarm_t& a, char* dest, size_t size){
    switch (a.days){
        case ALM_EVERY_DAY: copy(dest, size, "Every day"); return;
        case ALM_WEEKDAYS: copy(dest, size, "Weekdays"); return;
        case ALM_WEEKENDS: copy(dest, size, "Weekends"); return;
        case ALM_ONCE: copy(dest, size, "Once"); return;
        default: break;
    }
    if (a.chosen == 0){ copy(dest, size, "No days"); return; }
    if (a.chosen == 0x7F){ copy(dest, size, "Every day"); return; }
    static const char* const D[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};   // Monday first
    size_t w = 0;
    if (size) dest[0] = '\0';
    for (int k = 0; k < 7; k++){
        const int bit = (k + 1) % 7;
        if (!((a.chosen >> bit) & 1)) continue;
        const int r = snprintf(dest + w, size > w ? size - w : 0, "%s%s", w ? " " : "", D[k]);
        if (r < 0) break;
        w += (size_t)r;
        if (w >= size){ w = size - 1; break; }
    }
}

void alm_Time_Text(uint16_t minute, bool h24, char* dest, size_t size){
    const int h = minute / 60 % 24, m = minute % 60;
    if (h24) snprintf(dest, size, "%02d:%02d", h, m);
    else snprintf(dest, size, "%d:%02d %s", (h + 11) % 12 + 1, m, h < 12 ? "AM" : "PM");
}

void alm_Until_Text(uint32_t minutes, char* dest, size_t size){
    if (minutes < 60) snprintf(dest, size, "%u min", (unsigned)minutes);
    else if (minutes < 48 * 60){
        if (minutes % 60) snprintf(dest, size, "%u h %u min", (unsigned)(minutes / 60), (unsigned)(minutes % 60));
        else snprintf(dest, size, "%u h", (unsigned)(minutes / 60));
    }
    else snprintf(dest, size, "%u days", (unsigned)(minutes / 1440));
}

void alm_Speech(uint16_t minute, bool h24, uint8_t weekday, uint8_t day, uint8_t month, const char* label, char* dest, size_t size){
    static const char* const DAYS[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* const MONTHS[12] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                           "September", "October", "November", "December"};
    const int h = minute / 60 % 24;
    const char* greeting = h < 12 ? "Good morning" : h < 18 ? "Good afternoon" : "Good evening";
    char t[16];
    alm_Time_Text(minute, h24, t, sizeof(t));
    const char* suffix = "th";
    if (day % 100 < 11 || day % 100 > 13){ if (day % 10 == 1) suffix = "st"; else if (day % 10 == 2) suffix = "nd"; else if (day % 10 == 3) suffix = "rd"; }
    int n = snprintf(dest, size, "%s. It's %s, %s the %u%s of %s.", greeting, t, DAYS[weekday % 7], (unsigned)day, suffix,
                     MONTHS[(month >= 1 && month <= 12) ? month - 1 : 0]);
    if (label && label[0] && n > 0 && (size_t)n < size) snprintf(dest + n, size - n, " %s.", label);
}

const char* alm_Sound_Name(uint8_t sound){
    static const char* const N[ALM_SOUNDS] = {"Sunrise", "Meadow", "Music box", "Beep", "Ocean waves", "Rain", "Radio"};
    return N[sound < ALM_SOUNDS ? sound : 0];
}

int alm_Parse_Time(const char* text){
    if (!text) return -1;
    int h = -1, m = -1;
    if (sscanf(text, "%d:%d", &h, &m) != 2) return -1;
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    return h * 60 + m;
}

bool alm_In_Window(uint16_t from, uint16_t to, uint16_t minute){
    if (from == to) return false;
    if (from < to) return minute >= from && minute < to;
    return minute >= from || minute < to;
}

uint8_t alm_Volume_At(const Alm_Alarm_t& a, uint32_t seconds){
    const uint8_t top = a.volume < 1 ? 1 : a.volume > 10 ? 10 : a.volume;
    if (!a.fade) return top;
    const uint32_t span = a.fade * 60u;
    if (seconds >= span) return top;
    return (uint8_t)(1 + (top - 1) * seconds / span);
}

bool alm_Url_Ok(const char* url){
    if (!url) return false;
    const size_t skip = strncasecmp(url, "http://", 7) == 0 ? 7 : strncasecmp(url, "https://", 8) == 0 ? 8 : 0;
    const size_t n = strlen(url);
    if (!skip || n <= skip || n >= ALM_URL_LEN || url[skip] == '/') return false;
    for (const unsigned char* c = (const unsigned char*)url; *c; c++) if (*c <= ' ' || *c == 0x7F) return false;
    return true;
}
