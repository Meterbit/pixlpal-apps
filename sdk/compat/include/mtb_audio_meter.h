// Pixlpal compat: the room's loudness (the firmware's mtb_audio_meter.h) through pxl_mic_level (API 0.12, permission
// "micLevel" in app.json). Pixlpal stops listening when the app closes, so _Stop has nothing to do.
#pragma once
#include <stdbool.h>
bool mtb_Audio_Meter_Start(void);
bool mtb_Audio_Meter_Running(void);
void mtb_Audio_Meter_Stop(void);
bool mtb_Audio_Meter_Read(float* db);
