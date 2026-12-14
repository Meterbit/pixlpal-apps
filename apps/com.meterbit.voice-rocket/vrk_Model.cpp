#include "vrk_Model.h"
#include <string.h>
#include <math.h>

void vrk_Settings_Default(Vrk_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = VRK_SETTINGS_MAGIC;
    s.voice = VRK_VOICE_NORMAL;
    s.quietSeconds = 20;
    s.speed = VRK_BY_AGE;
}

void vrk_Settings_Clamp(Vrk_Settings_t& s){
    if (s.voice > VRK_VOICE_LOUD) s.voice = VRK_VOICE_NORMAL;
    if (s.quietSeconds != 10 && s.quietSeconds != 20 && s.quietSeconds != 30 && s.quietSeconds != 60) s.quietSeconds = 20;
    if (s.speed >= VRK_SPEEDS && s.speed != VRK_BY_AGE) s.speed = VRK_BY_AGE;
    for (int c = 0; c < VRK_CHILDREN; c++) if (s.flyBest[c] > VRK_GATES) s.flyBest[c] = VRK_GATES;
}

// The voice ---------------------------------------------------------------------------------------------------------------
float vrk_Range_Db(uint8_t voice){
    static const float R[3] = {14.0f, 22.0f, 30.0f};
    return R[voice <= VRK_VOICE_LOUD ? voice : 1];
}

float vrk_Quiet_Level(float* levels, int count){
    if (count <= 0) return 40.0f;
    for (int i = 1; i < count; i++){                    // a few dozen at most: insertion sort
        const float x = levels[i];
        int j = i - 1;
        while (j >= 0 && levels[j] > x){ levels[j + 1] = levels[j]; j--; }
        levels[j + 1] = x;
    }
    return levels[(count * 3) / 10];
}

float vrk_Lift(float db, float quietDb, uint8_t voice){
    const float l = (db - quietDb - 4.0f) / vrk_Range_Db(voice);
    return l < 0 ? 0 : l > 1 ? 1 : l;
}

float vrk_Smooth(float level, float target, uint32_t dtMs){
    const float tau = target > level ? 90.0f : 260.0f;
    const float a = 1.0f - expf(-(float)dtMs / tau);
    return level + (target - level) * a;
}

// Launch ------------------------------------------------------------------------------------------------------------------
float vrk_Fuel(float fuel, float lift, uint32_t dtMs){
    if (lift >= 0.22f) fuel += dtMs / 3000.0f * (0.7f + lift * 0.6f);
    else fuel -= dtMs / 8000.0f;
    return fuel < 0 ? 0 : fuel > 1 ? 1 : fuel;
}

float vrk_Climb(float lift){ return 28.0f + lift * 150.0f; }

const char* vrk_Layer_Name(float a){
    if (a < 120) return "LIFT OFF!";
    if (a < 420) return "THROUGH THE CLOUDS";
    if (a < 680) return "HIGH IN THE SKY";
    if (a < 900) return "EDGE OF SPACE";
    return "SPACE!";
}

uint16_t vrk_Launch_Stars(bool newBest){ return (uint16_t)(3 + (newBest ? 1 : 0)); }

// Fly ---------------------------------------------------------------------------------------------------------------------
uint8_t vrk_Speed_For_Age(uint8_t age){ return age <= 6 ? VRK_GENTLE : age <= 9 ? VRK_STEADY : VRK_QUICK; }
const char* vrk_Speed_Name(uint8_t speed){
    static const char* const N[VRK_SPEEDS] = {"GENTLE", "STEADY", "QUICK"};
    return N[speed < VRK_SPEEDS ? speed : 0];
}
float vrk_Scroll(uint8_t speed){ static const float S[VRK_SPEEDS] = {22.0f, 30.0f, 40.0f}; return S[speed < VRK_SPEEDS ? speed : 0]; }
int vrk_Gap(uint8_t speed){ static const int G[VRK_SPEEDS] = {50, 42, 36}; return G[speed < VRK_SPEEDS ? speed : 0]; }

uint32_t vrk_Random(uint32_t& s){
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

int vrk_Next_Gap(int last, int top, int bottom, int gap, uint32_t& rng){
    const int lo = top + gap / 2, hi = bottom - gap / 2;
    int c;
    if (vrk_Random(rng) % 4 == 0) c = hi;                                // a rest near the ground
    else c = last + (int)(vrk_Random(rng) % 71) - 35;
    if (c - last > 40) c = last + 40;
    if (last - c > 40) c = last - 40;
    return c < lo ? lo : c > hi ? hi : c;
}

uint16_t vrk_Fly_Stars(uint8_t caught, bool newBest){ return (uint16_t)((caught + 1) / 2 + (newBest && caught >= 4 ? 2 : 0)); }

// The Quiet Challenge ----------------------------------------------------------------------------------------------------
float vrk_Quiet_Limit(void){ return 0.2f; }
uint16_t vrk_Quiet_Stars(uint8_t seconds){ return (uint16_t)(seconds >= 60 ? 4 : seconds >= 30 ? 3 : 2); }
