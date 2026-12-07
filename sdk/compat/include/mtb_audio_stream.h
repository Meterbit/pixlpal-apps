// Pixlpal compat: the microphones' sound (the firmware's mtb_audio_stream.h) through pxl_mic_read, pxl_mic_bands and
// pxl_mic_level (API 0.13, permission "micRaw" in app.json). Pixlpal stops listening when the app closes, so _Stop has
// nothing to do.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define MTB_STREAM_RATE      16000
#define MTB_STREAM_RING      16000
#define MTB_STREAM_FFT       512
#define MTB_STREAM_BANDS_MAX 64
bool mtb_Audio_Stream_Start(void);
bool mtb_Audio_Stream_Running(void);
void mtb_Audio_Stream_Stop(void);
size_t mtb_Audio_Stream_Read(int16_t* out, size_t max);
uint32_t mtb_Audio_Stream_Dropped(void);
bool mtb_Audio_Stream_Bands(uint8_t* out, int count);
bool mtb_Audio_Stream_Level(float* db);
