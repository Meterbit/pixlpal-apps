/**
 * @file mtb_transition.h
 * @brief The compat layer's screen transitions: the firmware's picture-change calls on pxl_transition (API 0.11).
 *        An app that calls them must say "api": "0.11" in app.json.
 *
 * mtb_Transition_Picture_Begin() asks for the next frame shown to come in with the owner's transition, and returns
 * false, so the app draws as usual and skips mtb_Transition_Picture_End(); Pixlpal plays the effect when the app's loop
 * next shows its frame (its delay()).
 */
#ifndef MTB_TRANSITION_H
#define MTB_TRANSITION_H

#include "pixlpal.h"

static inline bool mtb_Transition_Picture_Begin(void){ pxl_transition(); return false; }
static inline bool mtb_Transition_Picture_End(void){ return false; }

#endif
