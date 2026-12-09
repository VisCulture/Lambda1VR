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

Filename	:	VrCrouch.c
Content		:	Crouch button: press-to-toggle, and a quick blink instead of the
				crouch animation

	Every control scheme sends "+duck"/"-duck" through sendButtonAction, so
	this works for all of them (and for quick crouch-jump) in one place.

	Toggle (vr_crouch_toggle 1): a press crouches, the next press stands.
	Releasing the button does nothing.

	By default crouching is an instant cut, like teleporting (the game ducks
	instantly, see pm_shared.c).

	Blink (vr_crouch_blink 1, optional): the view fades to black, the crouch or stand
	happens while it is black (the game ducks instantly, see pm_shared.c),
	then the view fades back in. About a quarter of a second in total.

*************************************************************************************/

#include <common/common.h>
#include <common/cvardef.h>
#include <common/xash3d_types.h>
#include <client/client.h>
#include <common/vr_trainskip.h>

#include "VrInput.h"
#include "VrCvars.h"
#include "VrCommon.h"
#include "VrCrouch.h"

#define BLINK_OUT_MS	70.0
#define BLINK_HOLD_MS	70.0	// covers the frame or two before the server applies the duck
#define BLINK_IN_MS		110.0

convar_t	*vr_crouch_toggle;
convar_t	*vr_crouch_blink;

static bool		s_toggled = false;		// toggle mode: crouch is on
static bool		s_engineDown = false;	// last state sent to the game
static bool		s_pending = false;		// a change waiting for the screen to go black
static bool		s_pendingDown = false;
static double	s_blinkStart = -1.0;

void VR_Crouch_InitCvars( void )
{
	vr_crouch_toggle = Cvar_Get( "vr_crouch_toggle", "1", CVAR_ARCHIVE, "Crouch button: 1 - press to crouch, press again to stand, 0 - hold to crouch" );
	vr_crouch_blink = Cvar_Get( "vr_crouch_blink", "0", CVAR_ARCHIVE, "Crouching and standing up: 0 - instant cut, 1 - hidden behind a quick blink" );
}

static void sendDuck( bool down )
{
	if( down == s_engineDown )
		return;

	s_engineDown = down;
	Cbuf_AddText( down ? "+duck\n" : "-duck\n" ); // not sendButtonAction: that would come back here
}

static void requestDuck( bool down )
{
	double now;

	if( !vr_crouch_blink->integer || cls.state != ca_active )
	{
		s_pending = false;
		sendDuck( down );
		return;
	}

	now = TBXR_GetTimeInMilliSeconds( );
	s_pending = true;
	s_pendingDown = down;

	if( s_blinkStart < 0.0 )
		s_blinkStart = now;					// start a blink
	else if( now - s_blinkStart > BLINK_OUT_MS )
		s_blinkStart = now - BLINK_OUT_MS;	// already black or fading in: go back to black
}

static void setDuckedState( bool down )
{
	// "ducked" also scales room-scale movement while crouched, so keep it
	// matching the toggled state. Real-world crouching has its own value.
	if( ducked != DUCK_CROUCHED )
		ducked = down ? DUCK_BUTTON : DUCK_NOTDUCKED;
}

bool VR_Crouch_Filter( const char *action, bool down )
{
	bool want;

	if( Q_strcmp( action + 1, "duck" ) || ( action[0] != '+' && action[0] != '-' ))
		return false;

	if( action[0] == '-' )
		down = false;

	if( vr_crouch_toggle->integer )
	{
		if( !down )
		{
			// Releasing the button does nothing in toggle mode
			setDuckedState( s_toggled );
			return true;
		}

		s_toggled = !s_toggled;
		want = s_toggled;
	}
	else
	{
		s_toggled = false;
		want = down;
	}

	setDuckedState( want );
	requestDuck( want );
	return true;
}

void VR_Crouch_Frame( void )
{
	double	now = TBXR_GetTimeInMilliSeconds( );
	float	alpha = 0.0f;

	// Stand up again after dying, or if toggle mode is switched off while crouched
	if(( isPlayerDead( ) || !vr_crouch_toggle->integer ) && s_toggled )
	{
		s_toggled = false;
		s_pending = false;
		setDuckedState( false );
		sendDuck( false );
	}

	if( s_blinkStart >= 0.0 )
	{
		double t = now - s_blinkStart;

		if( t >= BLINK_OUT_MS && s_pending )
		{
			s_pending = false;
			sendDuck( s_pendingDown );
		}

		if( t < BLINK_OUT_MS )
			alpha = (float)( t / BLINK_OUT_MS );
		else if( t < BLINK_OUT_MS + BLINK_HOLD_MS )
			alpha = 1.0f;
		else if( t < BLINK_OUT_MS + BLINK_HOLD_MS + BLINK_IN_MS )
			alpha = 1.0f - (float)(( t - BLINK_OUT_MS - BLINK_HOLD_MS ) / BLINK_IN_MS );
		else
			s_blinkStart = -1.0;
	}

	if( s_pending && s_blinkStart < 0.0 )
	{
		s_pending = false;
		sendDuck( s_pendingDown );
	}

	vrBlinkAlpha = alpha;
}
