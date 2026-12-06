// Pixlpal compat: the focus sounds' numbers and names (the sounds are made by Pixlpal: pxl_ambient, API 0.12).
#pragma once
#include <stdint.h>
enum Snd_Ambient_Kind_t : uint8_t { SND_AMB_OFF = 0, SND_AMB_RAIN, SND_AMB_CAFE, SND_AMB_BROWN, SND_AMB_PINK, SND_AMB_WHITE,
                                    SND_AMB_OCEAN, SND_AMB_FIRE, SND_AMBIENTS };
const char* snd_Ambient_Name(uint8_t kind);
