// Pixlpal compat: the sound mixer (the firmware's snd_Mix.h) through pxl_ambient, pxl_mix and pxl_say (API 0.12).
// Pixlpal runs the mixer; it stops when the app closes, so snd_Mix_Start and _Keep_Open have nothing to do.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "snd_Sound.h"
#include "snd_Ambient.h"
#define SND_MIX_TONE_NOTES   12
#define SND_MIX_MELODY_NOTES 64
bool snd_Mix_Start(void);
void snd_Mix_Stop(void);
bool snd_Mix_Running(void);
void snd_Mix_Ambient(uint8_t kind, uint8_t level);
void snd_Mix_Tone(const Snd_Note_t* notes, int count, uint8_t volume);
void snd_Mix_Melody(const Snd_Note_t* notes, int count, uint8_t volume, bool soft);
bool snd_Mix_Melody_Busy(void);
void snd_Mix_Say(const char* text, const char* language);
bool snd_Mix_Speaking(void);
void snd_Mix_Hush(void);
void snd_Mix_Keep_Open(bool on);
