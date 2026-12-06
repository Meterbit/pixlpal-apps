/**
 * @file wfc_App.h
 * @brief Workout & Focus Coach's parts talking to each other: its sounds (wfc_Audio.cpp) and the app task
 *        (workoutFocus.cpp).
 *
 * Pixlpal's sound mixer (App API 0.12) plays the focus sound and mixes the timing tones into it (one stream, so a
 * beep never waits for anything and lands on the second). For spoken cues it fades the sound out, speaks (Google's
 * text to speech, which needs the internet), and fades back in.
 */
#ifndef WFC_APP_H
#define WFC_APP_H

#include "wfc_Model.h"

enum Wfc_Tone_t : uint8_t {
    WFC_TONE_TICK = 0,      /**< 3, 2, 1 */
    WFC_TONE_GO,            /**< Work starts */
    WFC_TONE_REST,          /**< Rest starts */
    WFC_TONE_DONE,          /**< The workout is over */
    WFC_TONE_CHIME,         /**< A focus session or a break ends */
    WFC_TONE_GOAL,          /**< The day's focus goal */
};

/** @brief A note for wfc_Audio_Melody(): Hz (0 a rest) and milliseconds. */
struct Wfc_Note_t { float f; uint16_t ms; };

bool wfc_Audio_Start(void);
void wfc_Audio_Stop(void);
/** @brief The focus sound to fade to (WFC_AMB_OFF fades out), at @p level 1-10. */
void wfc_Audio_Ambient(uint8_t kind, uint8_t level);
/** @brief Tones at @p volume 1-10, mixed in at once. */
void wfc_Audio_Tone(uint8_t tone, uint8_t volume);
/**
 * @brief A melody (the caller keeps @p notes alive: a static array) at @p volume 1-10, after the tones already queued.
 *        @p soft: each note rings and fades like a music box. A new melody replaces one waiting.
 */
void wfc_Audio_Melody(const Wfc_Note_t* notes, uint16_t count, uint8_t volume, bool soft);
/** @brief Keeps the stream going (silence when there is nothing to play), as echo cancelling needs. */
void wfc_Audio_Keep_Open(bool on);
/** @brief A melody is playing or waiting. */
bool wfc_Audio_Melody_Busy(void);
/** @brief Words after the tones already queued (the focus sound pauses meanwhile). A newer one replaces one waiting. */
void wfc_Audio_Say(const char* text, const char* language);
/** @brief Words are being fetched or spoken. */
bool wfc_Audio_Speaking(void);
/** @brief Stop the words and the tones (pause, stop). */
void wfc_Audio_Hush(void);

#endif
