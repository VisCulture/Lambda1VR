/*
Copyright (C) 2026 VisCulture
Part of Lambda1VR Teleport Comfort Version (unofficial), a modified version of
Lambda1VR (Team Beef Studios) and Xash3D FWGS.

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/
/*
vr_trainskip.h - Lambda1VR: skip automatic train / tram rides

While the player stands on a moving func_train or func_tracktrain that they
are not driving, an on-screen prompt offers to skip the ride. Holding the
button fades the view to black, mutes the sound and fast-forwards the game
until the train stops (level changes on the way are followed). Holding it
again while skipping stops early.

Single-player only. The game is simulated normally, just faster, so every
trigger, scripted sequence and level transition still happens in order.
*/

#ifndef VR_TRAINSKIP_H
#define VR_TRAINSKIP_H

typedef enum
{
	VRTS_HIDDEN = 0,	// no prompt
	VRTS_AVAILABLE,		// on a moving train: prompt shown
	VRTS_SKIPPING		// fast-forwarding
} vrts_state_t;

// server (sv_vrtrain.c)
void SV_VRTrainSkip_InitCvars( void );	// at startup, so the menu can find the cvars
vrts_state_t SV_VRTrainSkip_State( void );
void SV_VRTrainSkip_Frame( void );	// once per server frame, after the normal tick

// client (cl_vrtrain.c)
extern float		vrTrainSkipHold;	// 0..1 hold progress, written by the VR input code
extern const char	*vrTrainSkipButton;	// button name shown in the prompt
extern float		vrBlinkAlpha;		// 0..1 short blackout (crouch blink), written by the VR input code
qboolean CL_VRTrainSkip_Request( void );	// toggles skipping, returns true if sent
float CL_VRTrainSkip_Blackout( void );	// 0..1, also used to mute sound
void SCR_DrawVRTrainSkip( void );

#endif // VR_TRAINSKIP_H
