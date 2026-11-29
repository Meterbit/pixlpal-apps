// The weather on Pixlpal's shared board (App API 0.9 pxl_share), for the assistant and the morning briefing:
// {"place", "units", "now": {"temp", "text"}, "today": {"high", "low", "rain"}}.
#include "mtb_kit_weather.h"
#include "pixlpal.h"
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>

void mtb_Kit_Wx_Share(const Mtb_Kit_Wx_Data_t& d, const char* place){
    if (!d.current.valid && d.dayCount == 0) return;
    JsonDocument doc;
    doc["place"] = place && place[0] ? place : "Here";
    doc["units"] = d.imperial ? "F" : "C";
    if (d.current.valid){
        if (isfinite(d.current.temp)) doc["now"]["temp"] = (int)lroundf(d.current.temp);
        if (d.current.text[0]) doc["now"]["text"] = d.current.text;
    }
    // Today at the place: the first forecast day not before the place's date.
    const time_t local = (time_t)time(nullptr) + d.utcOffset;
    struct tm t;
    gmtime_r(&local, &t);
    const long today = (t.tm_year + 1900) * 10000L + (t.tm_mon + 1) * 100L + t.tm_mday;
    for (uint8_t i = 0; i < d.dayCount; i++){
        const Mtb_Kit_Wx_Day_t& day = d.days[i];
        if ((long)day.year * 10000L + day.month * 100L + day.mday < today) continue;
        if (isfinite(day.high)) doc["today"]["high"] = (int)lroundf(day.high);
        if (isfinite(day.low)) doc["today"]["low"] = (int)lroundf(day.low);
        doc["today"]["rain"] = day.rain;
        break;
    }
    char json[512];
    const size_t n = serializeJson(doc, json, sizeof(json));
    if (n > 0 && n < sizeof(json)) pxl_share("weather", json);
}
