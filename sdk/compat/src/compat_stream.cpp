// Pixlpal compat: the microphones' sound (API 0.13) on pixlpal.h. In a file of its own, so the apps that don't use it
// build exactly as before (and don't need "api": "0.13").
#include "mtb_audio_stream.h"
#include "pixlpal.h"

static int streamState = PXL_MIC_STARTING;
static bool stream_Ok(int r){ return r != PXL_MIC_NOT_ALLOWED && r != PXL_MIC_UNAVAILABLE; }

bool mtb_Audio_Stream_Start(void){
    uint8_t b;
    streamState = pxl_mic_bands(&b, 1);      // the first call starts it (and says if it can't)
    return stream_Ok(streamState);
}
bool mtb_Audio_Stream_Running(void){ return stream_Ok(streamState); }
void mtb_Audio_Stream_Stop(void){}
size_t mtb_Audio_Stream_Read(int16_t* out, size_t max){
    if (!out || !max) return 0;
    const int n = pxl_mic_read(out, max > 0x3FFFFFFF ? 0x3FFFFFFF : (int)max);
    if (n < 0){ streamState = n; return 0; }
    return (size_t)n;
}
uint32_t mtb_Audio_Stream_Dropped(void){ return 0; }      // not known to apps
bool mtb_Audio_Stream_Bands(uint8_t* out, int count){
    const int r = pxl_mic_bands(out, count);
    if (r < 0){ if (r != PXL_MIC_STARTING) streamState = r; return false; }
    return true;
}
bool mtb_Audio_Stream_Level(float* db){
    const int r = pxl_mic_level();
    if (r < 0) return false;
    *db = r / 10.0f;
    return true;
}
