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
/************************************************************************************

Filename	:	VrTrainSkip.c
Content		:	Skip automatic train rides - controller input side

	While the skip prompt is on screen, holding the button it names (X on
	the left controller, or A on the right for left-handed schemes) for
	TRAINSKIP_HOLD_MS skips the ride. A shorter tap is passed on to the
	control scheme as a normal press, so the button keeps its usual job.

*************************************************************************************/

#include <common/common.h>
#include <common/cvardef.h>
#include <common/xash3d_types.h>
#include <client/client.h>
#include <common/vr_trainskip.h>

#include "VrInput.h"
#include "VrCvars.h"
#include "VrTrainSkip.h"

#define TRAINSKIP_HOLD_MS	600.0

void VR_TrainSkip_PreInput( void )
{
	static bool	tracking = false;	// a press that started while the prompt was up
	static bool	fired = false;
	static bool	prevHeld = false;
	static double	pressStart = 0.0;

	int		scheme = vr_control_scheme->integer;
	bool		leftHanded = scheme >= 10;
	bool		oneController = scheme == ONE_CONTROLLER_RIGHT || scheme == ONE_CONTROLLER_LEFT;
	bool		buttonOnLeft = oneController ? leftHanded : !leftHanded;
	ovrInputStateTrackedRemote *state = buttonOnLeft ? &leftTrackedRemoteState_new : &rightTrackedRemoteState_new;
	ovrTrackedController *trk = buttonOnLeft ? &leftRemoteTracking_new : &rightRemoteTracking_new;
	int		button = buttonOnLeft ? xrButton_X : xrButton_A;
	bool		held = ( state->Buttons & button ) != 0;
	double		now = TBXR_GetTimeInMilliSeconds( );

	vrTrainSkipButton = buttonOnLeft ? "X" : "A";

	if( !tracking && held && !prevHeld )
	{
		// Leave the over-the-shoulder quick save/load gesture alone
		bool eligible = SV_VRTrainSkip_State( ) != VRTS_HIDDEN
			&& !VR_UseScreenLayer( )
			&& !isPlayerDead( )
			&& ( oneController || !isBackpack( trk ));

		if( eligible )
		{
			tracking = true;
			fired = false;
			pressStart = now;
		}
	}

	prevHeld = held;

	if( !tracking )
	{
		vrTrainSkipHold = 0.0f;
		return;
	}

	if( held )
	{
		// The control scheme doesn't see this press (yet)
		state->Buttons &= ~button;

		if( !fired && now - pressStart >= TRAINSKIP_HOLD_MS )
		{
			fired = true;
			if( CL_VRTrainSkip_Request( ) && vr_controller_tracking_haptic->value == 1.0f )
				TBXR_Vibrate( 40, buttonOnLeft ? 0 : 1, 0.5f );
		}

		vrTrainSkipHold = fired ? 0.0f : (float)(( now - pressStart ) / TRAINSKIP_HOLD_MS );
	}
	else
	{
		// Released. A short tap goes to the control scheme as a normal press:
		// it sees the press this frame and the release next frame.
		if( !fired )
			state->Buttons |= button;

		tracking = false;
		vrTrainSkipHold = 0.0f;
	}
}
