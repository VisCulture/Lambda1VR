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
cl_vrteleport.c - Lambda1VR teleport locomotion: arc preview and rendering

The arc is simulated once per displayed frame (on the left-eye pass) and
reused for the right eye. Each segment is one point trace against the
authoritative server world (single-player only, see vr_teleport.h). Drawing
uses the engine's existing immediate-mode GL path with the white texture:
one triangle strip for the arc, two for the marker. All storage is static,
so nothing is allocated per frame.
*/

#include "common.h"
#include "client.h"
#include "gl_local.h"
#include "vr_teleport.h"

#define VRTP_ARC_TIMESTEP	0.03f	// seconds per arc segment
#define VRTP_ARC_HALFWIDTH	0.9f	// units
#define VRTP_MARKER_RADIUS	16.0f	// player hull half-width, so the ring shows the footprint
#define VRTP_MARKER_RING	2.5f
#define VRTP_MARKER_LIFT	1.5f	// above the surface, avoids z-fighting
#define VRTP_CIRCLE_SEGS	24

extern convar_t	*vr_worldscale;
extern convar_t	*vr_stereo_side;
extern convar_t	*vr_teleport_arc_strength;
extern convar_t	*vr_teleport_arc_gravity;
extern convar_t	*vr_teleport_arc_length;
extern convar_t	*vr_teleport_marker;

static float	vrtp_circle[VRTP_CIRCLE_SEGS + 1][2];
static qboolean	vrtp_circleInit = false;

// VR space (x right, y up, z back) to Half-Life space (x forward, y left, z up).
// Same mapping as convertFromVRtoHL in cl_view.c.
static void VRTP_VRtoHL( const vec3_t in, float scale, vec3_t out )
{
	out[0] = -in[2] * scale;
	out[1] = -in[0] * scale;
	out[2] = in[1] * scale;
}

static void VRTP_ClearArc( void )
{
	vrTeleport.numPoints = 0;
	vrTeleport.hit = false;
	vrTeleport.valid = false;
	vrTeleport.result = VRTP_NO_HIT;
}

/*
==================
CL_VRTeleport_UpdateArc

Simulate the projectile arc from the off-hand and validate where it lands
==================
*/
void CL_VRTeleport_UpdateArc( void )
{
	vec3_t	pos, vel, next, offset, dir, hitPos, hitNormal, origin;
	float	strength, gravity, maxLength, length, segLength, dt;
	int	n;

	VRTP_ClearArc();

	if( !vrTeleport.aiming || !SV_VRTeleport_Available( ))
	{
		vrTeleport.result = VRTP_UNAVAILABLE;
		return;
	}

	strength = bound( 100.0f, vr_teleport_arc_strength->value, 2000.0f );
	gravity = bound( 50.0f, vr_teleport_arc_gravity->value, 3000.0f );
	maxLength = bound( 64.0f, vr_teleport_arc_length->value, 4096.0f );
	dt = VRTP_ARC_TIMESTEP;

	// Start at the off-hand: view origin plus the hand's offset from the HMD.
	// The hand model is drawn the same way, so the arc leaves the visible hand.
	VRTP_VRtoHL( vrTeleport.handOffset, vr_worldscale->value, offset );
	VectorAdd( cl.refdef.vieworg, offset, pos );

	VRTP_VRtoHL( vrTeleport.handDir, 1.0f, dir );
	if( VectorNormalizeLength( dir ) < 0.001f )
	{
		vrTeleport.result = VRTP_NO_HIT;
		return;
	}

	VectorScale( dir, strength, vel );
	VectorCopy( pos, vrTeleport.points[0] );
	n = 1;
	length = 0.0f;

	while( n < VRTP_MAX_ARC_POINTS && length < maxLength )
	{
		next[0] = pos[0] + vel[0] * dt;
		next[1] = pos[1] + vel[1] * dt;
		next[2] = pos[2] + vel[2] * dt - 0.5f * gravity * dt * dt;
		vel[2] -= gravity * dt;

		segLength = VectorDistance( pos, next );
		if( length + segLength > maxLength && segLength > 0.0f )
		{
			// Clip the last segment to the configured arc length
			float frac = ( maxLength - length ) / segLength;
			VectorLerp( pos, frac, next, next );
			segLength = maxLength - length;
		}

		if( SV_VRTeleport_TraceSegment( pos, next, hitPos, hitNormal ))
		{
			VectorCopy( hitPos, vrTeleport.points[n] );
			n++;
			vrTeleport.hit = true;
			VectorCopy( hitPos, vrTeleport.hitPos );
			VectorCopy( hitNormal, vrTeleport.hitNormal );
			break;
		}

		VectorCopy( next, vrTeleport.points[n] );
		n++;
		VectorCopy( next, pos );
		length += segLength;
	}

	vrTeleport.numPoints = n;

	if( !vrTeleport.hit )
	{
		vrTeleport.result = VRTP_NO_HIT;
		return;
	}

	// Walls, ceilings and steep slopes fail early. The marker still shows there, in red.
	if( vrTeleport.hitNormal[2] < VRTP_MIN_FLOOR_NORMAL )
	{
		vrTeleport.result = VRTP_TOO_STEEP;
		return;
	}

	vrTeleport.result = SV_VRTeleport_Resolve( vrTeleport.hitPos, origin );
	vrTeleport.valid = ( vrTeleport.result == VRTP_OK );
}

/*
==================
CL_VRTeleport_Commit

Called when the activation button is released. Sends the request if the
last previewed destination is still valid. The server validates it again.
==================
*/
qboolean CL_VRTeleport_Commit( void )
{
	vec3_t	origin;
	char	cmd[128];

	if( cls.state != ca_active || cls.demoplayback )
		return false;

	// The arc may not have been drawn yet (e.g. a very short press)
	if( vrTeleport.numPoints == 0 )
		CL_VRTeleport_UpdateArc();

	if( !vrTeleport.valid || !vrTeleport.hit )
		return false;

	// Check again, in case the world changed since the preview
	if( SV_VRTeleport_Resolve( vrTeleport.hitPos, origin ) != VRTP_OK )
		return false;

	Q_snprintf( cmd, sizeof( cmd ), "vr_teleport %.3f %.3f %.3f",
		vrTeleport.hitPos[0], vrTeleport.hitPos[1], vrTeleport.hitPos[2] );

	BF_WriteByte( &cls.netchan.message, clc_stringcmd );
	BF_WriteString( &cls.netchan.message, cmd );

	VRTP_ClearArc();
	return true;
}

/*
==================
CL_VRTeleport_StepBack

Teleport one step backwards from the way the player is facing (yaw in
degrees). Same validation as an aimed teleport. The view direction is kept.
==================
*/
qboolean CL_VRTeleport_StepBack( float yaw, float distance )
{
	vec3_t	floorPoint;
	char	cmd[128];

	if( cls.state != ca_active || cls.demoplayback )
		return false;

	if( !SV_VRTeleport_FindStepBack( yaw, distance, floorPoint ))
		return false;

	Q_snprintf( cmd, sizeof( cmd ), "vr_teleport %.3f %.3f %.3f", floorPoint[0], floorPoint[1], floorPoint[2] );

	BF_WriteByte( &cls.netchan.message, clc_stringcmd );
	BF_WriteString( &cls.netchan.message, cmd );
	return true;
}

static void VRTP_InitCircle( void )
{
	int	i;

	for( i = 0; i <= VRTP_CIRCLE_SEGS; i++ )
	{
		float a = ( 2.0f * M_PI * i ) / VRTP_CIRCLE_SEGS;
		vrtp_circle[i][0] = cos( a );
		vrtp_circle[i][1] = sin( a );
	}
	vrtp_circleInit = true;
}

static void VRTP_DrawArc( const float *color )
{
	vec3_t	tangent, toEye, side, prevSide;
	int	i, last = vrTeleport.numPoints - 1;

	VectorSet( prevSide, 0.0f, 0.0f, VRTP_ARC_HALFWIDTH );

	pglBegin( GL_TRIANGLE_STRIP );
	for( i = 0; i <= last; i++ )
	{
		const float	*p = vrTeleport.points[i];
		const float	*a = vrTeleport.points[( i > 0 ) ? i - 1 : 0];
		const float	*b = vrTeleport.points[( i < last ) ? i + 1 : last];
		float		t = (float)i / (float)( last > 0 ? last : 1 );
		float		alpha;

		// Ribbon faces the eye being rendered
		VectorSubtract( b, a, tangent );
		VectorSubtract( RI.vieworg, p, toEye );
		CrossProduct( tangent, toEye, side );
		if( VectorNormalizeLength( side ) > 0.0001f )
		{
			VectorScale( side, VRTP_ARC_HALFWIDTH, side );
			VectorCopy( side, prevSide );
		}
		else VectorCopy( prevSide, side );

		// Fade in from the hand so the arc does not cover the hand model
		alpha = color[3] * bound( 0.15f, t * 4.0f, 1.0f );
		pglColor4f( color[0], color[1], color[2], alpha );
		pglVertex3f( p[0] + side[0], p[1] + side[1], p[2] + side[2] );
		pglVertex3f( p[0] - side[0], p[1] - side[1], p[2] - side[2] );
	}
	pglEnd();
}

static void VRTP_DrawMarker( const float *color )
{
	vec3_t	n, ref, u, v, center;
	float	inner = VRTP_MARKER_RADIUS - VRTP_MARKER_RING;
	int	i;

	VectorCopy( vrTeleport.hitNormal, n );
	if( VectorNormalizeLength( n ) < 0.001f )
		VectorSet( n, 0.0f, 0.0f, 1.0f );

	// Basis on the surface plane, so the marker lies flat on floors, walls and slopes
	if( fabs( n[2] ) < 0.9f ) VectorSet( ref, 0.0f, 0.0f, 1.0f );
	else VectorSet( ref, 1.0f, 0.0f, 0.0f );
	CrossProduct( n, ref, u );
	VectorNormalize( u );
	CrossProduct( n, u, v );

	VectorMA( vrTeleport.hitPos, VRTP_MARKER_LIFT, n, center );

	// Soft filled disc
	pglColor4f( color[0], color[1], color[2], color[3] * 0.3f );
	pglBegin( GL_TRIANGLE_FAN );
	pglVertex3fv( center );
	for( i = 0; i <= VRTP_CIRCLE_SEGS; i++ )
	{
		float c = vrtp_circle[i][0] * inner, s = vrtp_circle[i][1] * inner;
		pglVertex3f( center[0] + u[0] * c + v[0] * s,
			center[1] + u[1] * c + v[1] * s,
			center[2] + u[2] * c + v[2] * s );
	}
	pglEnd();

	// Solid ring
	pglColor4f( color[0], color[1], color[2], color[3] );
	pglBegin( GL_TRIANGLE_STRIP );
	for( i = 0; i <= VRTP_CIRCLE_SEGS; i++ )
	{
		float cx = vrtp_circle[i][0], sy = vrtp_circle[i][1];
		pglVertex3f( center[0] + ( u[0] * cx + v[0] * sy ) * VRTP_MARKER_RADIUS,
			center[1] + ( u[1] * cx + v[1] * sy ) * VRTP_MARKER_RADIUS,
			center[2] + ( u[2] * cx + v[2] * sy ) * VRTP_MARKER_RADIUS );
		pglVertex3f( center[0] + ( u[0] * cx + v[0] * sy ) * inner,
			center[1] + ( u[1] * cx + v[1] * sy ) * inner,
			center[2] + ( u[2] * cx + v[2] * sy ) * inner );
	}
	pglEnd();
}

/*
==================
R_DrawVRTeleport

Called from R_DrawEntitiesOnList after translucent entities, before the hands
==================
*/
void R_DrawVRTeleport( void )
{
	static const float validColor[4]   = { 0.35f, 1.0f, 0.45f, 0.6f };
	static const float invalidColor[4] = { 1.0f, 0.25f, 0.2f, 0.4f };	// dimmer than the valid arc
	const float	*color;

	if( !vrTeleport.aiming )
	{
		if( vrTeleport.numPoints )
			VRTP_ClearArc();
		return;
	}

	if( RI.refdef.onlyClientDraw || ( RI.params & RP_NONVIEWERREF ))
		return;

	if( cl.thirdperson || cl.refdef.health <= 0 || cl.refdef.viewentity != ( cl.playernum + 1 ))
		return;

	// Simulate once per frame on the left eye and reuse it for the right eye.
	// vr_stereo_side is 0/1, or 2/3 for mono while a scope is engaged.
	if(( vr_stereo_side->integer & 1 ) == 0 || vrTeleport.numPoints == 0 )
		CL_VRTeleport_UpdateArc();

	if( vrTeleport.numPoints < 2 )
		return;

	if( !vrtp_circleInit )
		VRTP_InitCircle();

	color = vrTeleport.valid ? validColor : invalidColor;

	GL_Bind( XASH_TEXTURE0, tr.whiteTexture );
	GL_SetRenderMode( kRenderTransTexture );
	GL_Cull( GL_NONE );
	pglDepthMask( GL_FALSE );
	pglShadeModel( GL_SMOOTH );

	VRTP_DrawArc( color );

	if( vrTeleport.hit && vr_teleport_marker->integer )
		VRTP_DrawMarker( color );

	pglShadeModel( GL_FLAT );
	pglDepthMask( GL_TRUE );
	GL_Cull( GL_FRONT );
	pglDisable( GL_BLEND );
	pglColor4f( 1.0f, 1.0f, 1.0f, 1.0f );
}
