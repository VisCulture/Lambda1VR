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
cl_vrtrain.c - Lambda1VR: skip automatic train / tram rides (prompt and fade)
*/

#include "common.h"
#include "client.h"
#include "gl_local.h"
#include "vr_trainskip.h"

#define VRTS_FADE_SECONDS	0.4f

float		vrTrainSkipHold = 0.0f;
float		vrBlinkAlpha = 0.0f;
const char	*vrTrainSkipButton = "X";

static float	s_blackout = 0.0f;
static double	s_lastTime = 0.0;

int GetStereoDepthOffset( void ); // cl_scrn.c

qboolean CL_VRTrainSkip_Request( void )
{
	vrts_state_t state;

	if( cls.state != ca_active )
		return false;

	state = SV_VRTrainSkip_State();
	if( state == VRTS_HIDDEN )
		return false;

	BF_WriteByte( &cls.netchan.message, clc_stringcmd );
	BF_WriteString( &cls.netchan.message, "vr_skiptrain" );
	return true;
}

float CL_VRTrainSkip_Blackout( void )
{
	return s_blackout;
}

static void VRTS_DrawCentered( const char *text, int y, int r, int g, int b )
{
	rgba_t	color;
	int	len = 0;

	MakeRGBA( color, r, g, b, 255 );
	Con_DrawStringLen( text, &len, NULL );
	Con_DrawString(( scr_width->integer - len ) / 2 + GetStereoDepthOffset(), y, text, color );
}

void SCR_DrawVRTrainSkip( void )
{
	vrts_state_t	state = VRTS_HIDDEN;
	double		now = host.realtime;
	float		dt = bound( 0.0f, (float)( now - s_lastTime ), 0.1f ); // 0 on the second eye
	float		target;
	int		w = scr_width->integer;
	int		h = scr_height->integer;
	int		y = (int)( h * 0.62f );
	int		textHeight = 0;

	s_lastTime = now;

	if( cls.state == ca_active || SV_VRTrainSkip_State() == VRTS_SKIPPING )
		state = SV_VRTrainSkip_State();

	// Fade to black while skipping, back in when it ends
	target = ( state == VRTS_SKIPPING ) ? 1.0f : 0.0f;
	if( s_blackout < target )
		s_blackout = min( target, s_blackout + dt / VRTS_FADE_SECONDS );
	else if( s_blackout > target )
		s_blackout = max( target, s_blackout - dt / VRTS_FADE_SECONDS );

	if( cls.state != ca_active )
		return;

	if( s_blackout > 0.0f || vrBlinkAlpha > 0.0f )
	{
		GL_SetRenderMode( kRenderTransTexture );
		pglColor4f( 0.0f, 0.0f, 0.0f, max( s_blackout, bound( 0.0f, vrBlinkAlpha, 1.0f )));
		R_DrawStretchPic( 0, 0, w, h, 0, 0, 1, 1, tr.whiteTexture );
		pglColor4ub( 255, 255, 255, 255 );
	}

	if( state == VRTS_HIDDEN )
		return;

	if( state == VRTS_SKIPPING )
	{
		VRTS_DrawCentered( "Skipping ride...", y, 255, 255, 255 );
		VRTS_DrawCentered( va( "Hold %s to stop", vrTrainSkipButton ), y + 20, 170, 170, 170 );
	}
	else
	{
		VRTS_DrawCentered( va( "Hold %s to skip the ride", vrTrainSkipButton ), y, 255, 180, 60 );
	}

	// Hold progress bar
	if( vrTrainSkipHold > 0.0f )
	{
		float	frac = bound( 0.0f, vrTrainSkipHold, 1.0f );
		int	bw = w / 6;
		int	bx = ( w - bw ) / 2 + GetStereoDepthOffset();
		int	by;

		Con_DrawStringLen( "X", NULL, &textHeight );
		by = y + textHeight + (( state == VRTS_SKIPPING ) ? 24 : 6 );

		GL_SetRenderMode( kRenderTransTexture );
		pglColor4f( 0.0f, 0.0f, 0.0f, 0.6f );
		R_DrawStretchPic( bx, by, bw, 6, 0, 0, 1, 1, tr.whiteTexture );
		pglColor4f( 1.0f, 0.7f, 0.25f, 1.0f );
		R_DrawStretchPic( bx, by, bw * frac, 6, 0, 0, 1, 1, tr.whiteTexture );
		pglColor4ub( 255, 255, 255, 255 );
	}
}
