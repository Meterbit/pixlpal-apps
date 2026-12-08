// Pixlpal compat: local time for the whole app. WASI's C library has no time zones, so its localtime_r, localtime and
// mktime work in UTC. mtb_engine.h maps localtime to the owner's zone, but only in the files that include it; a model
// or drawing file that calls the C library itself, and mktime everywhere, would be off by the owner's UTC offset.
// These take the C library's place in every compat app, with the zone Pixlpal gives (pxl_time: the offset now,
// daylight saving included; a date across a daylight-saving change is off by that hour, as the firmware's own was).
// A file of its own, so an app that never asks for local time builds exactly as before.
#include <time.h>
#include "pixlpal.h"

static time_t utc_Offset_Seconds(void){
    pxl_time_t now;
    pxl_time(&now);
    return (time_t)now.utc_offset_minutes * 60;
}

extern "C" struct tm* localtime_r(const time_t* t, struct tm* out){
    const time_t local = *t + utc_Offset_Seconds();
    return gmtime_r(&local, out);
}

extern "C" struct tm* localtime(const time_t* t){
    static struct tm result;
    return localtime_r(t, &result);
}

extern "C" time_t mktime(struct tm* lt){
    lt->tm_isdst = 0;
    return timegm(lt) - utc_Offset_Seconds();     // timegm also puts the fields right (tm_wday, tm_yday, overflows)
}
