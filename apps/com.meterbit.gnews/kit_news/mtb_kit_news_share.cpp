// The headlines on Pixlpal's shared board (App API 0.9 pxl_share), for the assistant and the morning briefing:
// {"headlines": [{"title", "source"}]}, the newest few across the feeds, within the board's 2 KB.
#include "mtb_kit_news.h"
#include "pixlpal.h"
#include <ArduinoJson.h>
#include <string.h>

#define SHARE_HEADLINES 8
#define SHARE_MAX       1900            // the board takes 2048 bytes

void mtb_Kit_News_Share(const Mtb_Kit_News_Data_t& d){
    if (d.storyCount == 0) return;
    bool taken[KIT_NEWS_STORIES] = {};
    JsonDocument doc;
    JsonArray list = doc["headlines"].to<JsonArray>();
    for (int n = 0; n < SHARE_HEADLINES; n++){
        int best = -1;
        for (int i = 0; i < d.storyCount && i < KIT_NEWS_STORIES; i++){
            if (taken[i] || !d.stories[i].title[0]) continue;
            if (best < 0 || d.stories[i].published > d.stories[best].published) best = i;
        }
        if (best < 0) break;
        taken[best] = true;
        JsonObject h = list.add<JsonObject>();
        h["title"] = d.stories[best].title;
        if (d.stories[best].source[0]) h["source"] = d.stories[best].source;
        if (measureJson(doc) > SHARE_MAX){ list.remove(list.size() - 1); break; }
    }
    if (list.size() == 0) return;
    char json[SHARE_MAX + 64];
    const size_t n = serializeJson(doc, json, sizeof(json));
    if (n > 0 && n < sizeof(json)) pxl_share("news", json);
}
