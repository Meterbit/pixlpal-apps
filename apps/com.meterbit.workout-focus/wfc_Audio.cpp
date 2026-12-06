// Workout & Focus Coach's sounds, on Pixlpal's sound mixer (snd_Mix.h; App API 0.12: pxl_ambient, pxl_mix): the focus
// sound is made by Pixlpal, the timing tones are mixed into it, and spoken cues come between (the sound fades for them).
#include "wfc_App.h"
#include "snd_Mix.h"

typedef Snd_Note_t Note_t;
struct Tone_Seq_t { const Note_t* notes; uint8_t count; };
static const Note_t TICK[] = {{1046.5f, 90}};
static const Note_t GO[] = {{1318.5f, 110}, {0, 40}, {1760.0f, 260}};
static const Note_t REST[] = {{880.0f, 160}, {659.25f, 300}};
static const Note_t DONE[] = {{523.25f, 140}, {659.25f, 140}, {783.99f, 140}, {1046.5f, 420}, {0, 90}, {783.99f, 140}, {1046.5f, 600}};
static const Note_t CHIME[] = {{659.25f, 280}, {783.99f, 280}, {1046.5f, 600}};
static const Note_t GOAL[] = {{783.99f, 150}, {987.77f, 150}, {1174.66f, 150}, {1567.98f, 700}};
static const Tone_Seq_t SEQS[] = {{TICK, 1}, {GO, 3}, {REST, 2}, {DONE, 7}, {CHIME, 3}, {GOAL, 4}};

bool wfc_Audio_Start(void){ return snd_Mix_Start(); }
void wfc_Audio_Stop(void){ snd_Mix_Stop(); }
void wfc_Audio_Ambient(uint8_t kind, uint8_t level){ snd_Mix_Ambient(kind < WFC_AMBIENTS ? kind : (uint8_t)WFC_AMB_OFF, level); }
void wfc_Audio_Tone(uint8_t tone, uint8_t volume){
    if (tone < sizeof(SEQS) / sizeof(SEQS[0])) snd_Mix_Tone(SEQS[tone].notes, SEQS[tone].count, volume);
}
void wfc_Audio_Melody(const Wfc_Note_t* notes, uint16_t count, uint8_t volume, bool soft){
    static Note_t n[SND_MIX_MELODY_NOTES];
    if (count > SND_MIX_MELODY_NOTES) count = SND_MIX_MELODY_NOTES;
    for (uint16_t i = 0; i < count; i++) n[i] = {notes[i].f, notes[i].ms};
    snd_Mix_Melody(n, count, volume, soft);
}
void wfc_Audio_Keep_Open(bool on){ snd_Mix_Keep_Open(on); }
bool wfc_Audio_Melody_Busy(void){ return snd_Mix_Melody_Busy(); }
void wfc_Audio_Say(const char* text, const char* language){ snd_Mix_Say(text, language); }
bool wfc_Audio_Speaking(void){ return snd_Mix_Speaking(); }
void wfc_Audio_Hush(void){ snd_Mix_Hush(); }
