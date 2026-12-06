// Pixlpal compat: the sound mixer and the loudness meter (API 0.12) on pixlpal.h. In a file of its own, so the apps that
// don't use them build exactly as before.
#include "snd_Mix.h"
#include "mtb_audio_meter.h"
#include "pixlpal.h"

static int to_Pxl(const Snd_Note_t* notes, int count, pxl_note_t* out, int max){
    if (!notes || count <= 0) return 0;
    if (count > max) count = max;
    for (int i = 0; i < count; i++){ out[i].hz = (int32_t)(notes[i].f + 0.5f); out[i].ms = notes[i].ms; }
    return count;
}

bool snd_Mix_Start(void){ return true; }
void snd_Mix_Stop(void){ pxl_sound_stop(); pxl_ambient(PXL_AMB_OFF, 0); }
bool snd_Mix_Running(void){ return true; }
void snd_Mix_Ambient(uint8_t kind, uint8_t level){ pxl_ambient(kind, level); }
void snd_Mix_Tone(const Snd_Note_t* notes, int count, uint8_t volume){
    pxl_note_t n[SND_MIX_TONE_NOTES];
    const int c = to_Pxl(notes, count, n, SND_MIX_TONE_NOTES);
    if (c) pxl_mix(n, c, volume, 0);
}
void snd_Mix_Melody(const Snd_Note_t* notes, int count, uint8_t volume, bool soft){
    static pxl_note_t n[SND_MIX_MELODY_NOTES];
    const int c = to_Pxl(notes, count, n, SND_MIX_MELODY_NOTES);
    if (c) pxl_mix(n, c, volume, PXL_MIX_QUEUE | (soft ? PXL_MIX_SOFT : 0));
}
bool snd_Mix_Melody_Busy(void){ return (pxl_mix_state() & 1) != 0; }
void snd_Mix_Say(const char* text, const char* language){ if (text && text[0]) pxl_say(text, language ? language : "en"); }
bool snd_Mix_Speaking(void){ return (pxl_mix_state() & 2) != 0; }
void snd_Mix_Hush(void){ pxl_sound_stop(); }
void snd_Mix_Keep_Open(bool){}

const char* snd_Ambient_Name(uint8_t kind){
    static const char* const N[SND_AMBIENTS] = {"Off", "Rain", "Cafe", "Brown noise", "Pink noise", "White noise", "Ocean", "Fireplace"};
    return N[kind < SND_AMBIENTS ? kind : 0];
}

static int meterState = PXL_MIC_STARTING;
bool mtb_Audio_Meter_Start(void){
    meterState = pxl_mic_level();            // the first call starts it (and says if it can't)
    return meterState != PXL_MIC_NOT_ALLOWED && meterState != PXL_MIC_UNAVAILABLE;
}
bool mtb_Audio_Meter_Running(void){ return meterState != PXL_MIC_NOT_ALLOWED && meterState != PXL_MIC_UNAVAILABLE; }
void mtb_Audio_Meter_Stop(void){}
bool mtb_Audio_Meter_Read(float* db){
    meterState = pxl_mic_level();
    if (meterState < 0) return false;
    *db = meterState / 10.0f;
    return true;
}
