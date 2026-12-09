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
sv_vrteleport.c - Lambda1VR teleport locomotion: authoritative validation

Every check uses the engine's own collision (SV_Move, with the same hulls
pmove uses), so a destination that passes here is one the player's normal
movement code accepts too. The client's preview calls the same functions,
so the landing marker always matches what the server will do.
*/

#include "common.h"
#include "server.h"
#include "const.h"
#include "vr_teleport.h"

#define VRTP_STEPSIZE		18.0f	// pmove default sv_stepsize
#define VRTP_FLOOR_PROBE_UP	4.0f
#define VRTP_FLOOR_PROBE_DOWN	8.0f
#define VRTP_RIDE_OFF_GRACE	0.5	// seconds off the vehicle (a jump) that still count as riding
#define VRTP_RIDE_STOP_GRACE	1.0	// seconds a vehicle must stand still before the player may leave it

static vec3_t vrtp_zero = { 0.0f, 0.0f, 0.0f };

/*
==================
VRTP_Player

The local single-player edict, or NULL if teleporting is not allowed now
==================
*/
static edict_t *VRTP_Player( void )
{
	sv_client_t	*cl;
	edict_t		*ent;

	if( !SV_Active() || sv.state != ss_active || sv.background || sv.paused )
		return NULL;

	// Single-player only. In multiplayer the server could not trust the
	// client's arc, and the preview could not trace the server world.
	if( !sv_maxclients || sv_maxclients->integer != 1 || !svs.clients )
		return NULL;

	cl = &svs.clients[0];
	if( cl->state != cs_spawned )
		return NULL;

	ent = cl->edict;
	if( !SV_IsValidEdict( ent ))
		return NULL;

	if( ent->v.health <= 0.0f || ent->v.deadflag != DEAD_NO )
		return NULL;

	// Normal walking only: not noclip, observer or scripted movement
	if( ent->v.movetype != MOVETYPE_WALK )
		return NULL;

	// Camera sequences and train controls
	if( ent->v.flags & ( FL_FROZEN|FL_ONTRAIN ))
		return NULL;

	return ent;
}

static void VRTP_GetHull( edict_t *ent, vec3_t mins, vec3_t maxs )
{
	// hull 0 = standing, hull 1 = fully ducked (game DLL supplies the sizes)
	int hull = ( ent->v.flags & FL_DUCKING ) ? 1 : 0;

	VectorCopy( svgame.player_mins[hull], mins );
	VectorCopy( svgame.player_maxs[hull], maxs );
}

static qboolean VRTP_IsBlockingEntity( edict_t *hit )
{
	if( !hit || hit == svgame.edicts )
		return false; // world

	return ( hit->v.flags & ( FL_MONSTER|FL_CLIENT|FL_FAKECLIENT )) != 0;
}

/*
==================
Moving train / platform tracking

While the player rides a moving pusher (func_train, func_tracktrain,
func_plat, elevator doors...), teleports must land on that same entity.
Otherwise an open window lets the arc reach the scenery rushing past and
strand the player on the track. Once the vehicle has stood still for
VRTP_RIDE_STOP_GRACE (e.g. doors open at the end of a ride) the player can
teleport off normally. Short stops along the route don't count.
==================
*/
static struct
{
	int	spawncount;
	int	index;		// edict number of the last pusher stood on, 0 = none
	double	lastOn;		// sv.time last seen standing on it
	double	lastMoving;	// sv.time last seen moving
} vrtp_ride;

static void VRTP_ResetRide( void )
{
	vrtp_ride.index = 0;
	vrtp_ride.lastOn = vrtp_ride.lastMoving = -1000.0;
}

void SV_VRTeleport_Frame( void )
{
	edict_t	*ent, *ground;

	if( vrtp_ride.spawncount != svs.spawncount || vrtp_ride.lastOn > sv.time )
	{
		// New map or a loaded save (sv.time restarts)
		vrtp_ride.spawncount = svs.spawncount;
		VRTP_ResetRide();
	}

	if( !SV_Active() || sv.state != ss_active || !svs.clients || svs.clients[0].state != cs_spawned )
		return;

	ent = svs.clients[0].edict;
	if( !SV_IsValidEdict( ent ) || !( ent->v.flags & FL_ONGROUND ))
		return;

	ground = ent->v.groundentity;
	if( !SV_IsValidEdict( ground ) || ground == svgame.edicts || ground->v.movetype != MOVETYPE_PUSH )
		return;

	if( NUM_FOR_EDICT( ground ) != vrtp_ride.index )
	{
		vrtp_ride.index = NUM_FOR_EDICT( ground );
		vrtp_ride.lastMoving = -1000.0;
	}

	vrtp_ride.lastOn = sv.time;
	if( !VectorIsNull( ground->v.velocity ) || !VectorIsNull( ground->v.avelocity ))
		vrtp_ride.lastMoving = sv.time;
}

// The vehicle a teleport has to stay on, or NULL if the player isn't riding one
static edict_t *VRTP_RideVehicle( void )
{
	edict_t	*vehicle;

	if( !vrtp_ride.index || vrtp_ride.spawncount != svs.spawncount )
		return NULL;

	if( sv.time - vrtp_ride.lastOn > VRTP_RIDE_OFF_GRACE || sv.time - vrtp_ride.lastMoving > VRTP_RIDE_STOP_GRACE )
		return NULL;

	vehicle = EDICT_NUM( vrtp_ride.index );
	if( !SV_IsValidEdict( vehicle ) || vehicle->v.movetype != MOVETYPE_PUSH )
		return NULL;

	return vehicle;
}

qboolean SV_VRTeleport_Available( void )
{
	return VRTP_Player() != NULL;
}

/*
==================
SV_VRTeleport_NeedsStickMovement

True while the player is swimming (head under water) or the hull (plus a
small margin) touches a func_ladder. Both are moved with stick input in
Half-Life, so teleport mode hands the stick back to normal movement here,
or the player could get stuck on a ladder or be unable to surface.
==================
*/
qboolean SV_VRTeleport_NeedsStickMovement( void )
{
	edict_t	*ent = VRTP_Player();
	vec3_t	mins, maxs, p;
	float	heights[2];
	int	x, y, h;

	if( !ent )
		return false;

	if( ent->v.waterlevel >= 2 )
		return true;

	VRTP_GetHull( ent, mins, maxs );
	heights[0] = ent->v.origin[2];			// body centre
	heights[1] = ent->v.origin[2] + mins[2] + 2.0f;	// feet, for mounting from the top

	for( h = 0; h < 2; h++ )
	{
		for( x = -1; x <= 1; x++ )
		{
			for( y = -1; y <= 1; y++ )
			{
				p[0] = ent->v.origin[0] + x * ( maxs[0] + 2.0f );
				p[1] = ent->v.origin[1] + y * ( maxs[1] + 2.0f );
				p[2] = heights[h];
				if( SV_TruePointContents( p ) == CONTENTS_LADDER )
					return true;
			}
		}
	}
	return false;
}

/*
==================
SV_VRTeleport_TraceSegment

One arc segment. Point trace, but it still collides with monsters and
solid brush entities (MOVE_NORMAL). Triggers are not solid and are ignored.
==================
*/
qboolean SV_VRTeleport_TraceSegment( const vec3_t start, const vec3_t end, vec3_t hitPos, vec3_t hitNormal )
{
	edict_t	*ent = VRTP_Player();
	trace_t	tr;

	if( !ent )
	{
		VectorCopy( end, hitPos );
		VectorClear( hitNormal );
		return false;
	}

	tr = SV_Move( start, vrtp_zero, vrtp_zero, end, MOVE_NORMAL, ent );

	if( tr.allsolid || tr.startsolid )
	{
		// The arc starts inside something, e.g. the hand is pushed through a wall.
		// Report a hit with a null normal so the result is always invalid.
		VectorCopy( start, hitPos );
		VectorClear( hitNormal );
		return true;
	}

	if( tr.fraction >= 1.0f )
	{
		VectorCopy( end, hitPos );
		VectorClear( hitNormal );
		return false;
	}

	VectorCopy( tr.endpos, hitPos );
	VectorCopy( tr.plane.normal, hitNormal );
	return true;
}

/*
==================
SV_VRTeleport_Resolve

Turn the floor point under the marker into a player origin, running every
check. Returns VRTP_OK and fills outOrigin only if the teleport is safe.
==================
*/
vrtp_result_t SV_VRTeleport_Resolve( const vec3_t floorPoint, vec3_t outOrigin )
{
	edict_t	*ent = VRTP_Player();
	vec3_t	mins, maxs, start, end, floor, origin, eye, point;
	float	maxDist, dx, dy;
	trace_t	tr;
	int	contents;

	if( !ent )
		return VRTP_UNAVAILABLE;

	// 1. Range, measured horizontally from the current origin
	maxDist = Cvar_VariableValue( "vr_teleport_max_distance" );
	dx = floorPoint[0] - ent->v.origin[0];
	dy = floorPoint[1] - ent->v.origin[1];
	if( maxDist > 0.0f && ( dx * dx + dy * dy ) > ( maxDist * maxDist ))
		return VRTP_TOO_FAR;

	// 2. A real floor surface right at the marker
	VectorSet( start, floorPoint[0], floorPoint[1], floorPoint[2] + VRTP_FLOOR_PROBE_UP );
	VectorSet( end, floorPoint[0], floorPoint[1], floorPoint[2] - VRTP_FLOOR_PROBE_DOWN );
	tr = SV_Move( start, vrtp_zero, vrtp_zero, end, MOVE_NORMAL, ent );

	if( tr.allsolid || tr.startsolid || tr.fraction >= 1.0f )
		return VRTP_NO_FLOOR;
	if( tr.plane.normal[2] < VRTP_MIN_FLOOR_NORMAL )
		return VRTP_TOO_STEEP;
	if( VRTP_IsBlockingEntity( tr.ent ))
		return VRTP_BLOCKED_ENTITY;

	VectorCopy( tr.endpos, floor );

	// 3. Not a sky brush, which would put the player outside the map
	VectorSet( point, floor[0], floor[1], floor[2] - 2.0f );
	if( SV_TruePointContents( point ) == CONTENTS_SKY )
		return VRTP_HAZARD;

	// 4. Drop the real player hull onto the floor, the way pmove places
	// the player on steps and slopes: start one step above, trace down.
	VRTP_GetHull( ent, mins, maxs );

	VectorSet( start, floor[0], floor[1], floor[2] - mins[2] + VRTP_STEPSIZE );
	VectorSet( end, floor[0], floor[1], floor[2] - mins[2] - VRTP_STEPSIZE );
	tr = SV_Move( start, mins, maxs, end, MOVE_NORMAL, ent );

	if( tr.allsolid || tr.startsolid )
	{
		// Low ceiling above the step height. Try from just above the floor.
		start[2] = floor[2] - mins[2] + 1.0f;
		tr = SV_Move( start, mins, maxs, end, MOVE_NORMAL, ent );
		if( tr.allsolid || tr.startsolid )
			return VRTP_NO_FIT;
	}

	if( tr.fraction >= 1.0f )
		return VRTP_NO_FLOOR; // e.g. a railing top or beam narrower than the hull
	if( tr.plane.normal[2] < VRTP_MIN_FLOOR_NORMAL )
		return VRTP_TOO_STEEP;
	if( VRTP_IsBlockingEntity( tr.ent ))
		return VRTP_BLOCKED_ENTITY;

	// While riding a moving train or platform, only land on that same vehicle
	{
		edict_t *vehicle = VRTP_RideVehicle();
		if( vehicle && tr.ent != vehicle )
			return VRTP_OFF_VEHICLE;
	}

	VectorCopy( tr.endpos, origin );

	// Keep the result honest to the marker: the feet must rest within
	// one step of the point the player aimed at.
	if( fabs(( origin[2] + mins[2] ) - floor[2] ) > VRTP_STEPSIZE )
		return VRTP_NO_FLOOR;

	// 5. The hull at its final resting place must not overlap anything,
	// including monsters, players and solid brush entities.
	tr = SV_Move( origin, mins, maxs, origin, MOVE_NORMAL, ent );
	if( tr.allsolid || tr.startsolid )
		return ( tr.ent && VRTP_IsBlockingEntity( tr.ent )) ? VRTP_BLOCKED_ENTITY : VRTP_NO_FIT;

	// 6. Hazardous or deep liquid
	VectorSet( point, origin[0], origin[1], origin[2] + mins[2] + 1.0f );
	contents = SV_PointContents( point );
	if( contents == CONTENTS_LAVA || contents == CONTENTS_SLIME || contents == CONTENTS_SKY )
		return VRTP_HAZARD;

	VectorAdd( origin, ent->v.view_ofs, eye );
	contents = SV_PointContents( eye );
	if( contents == CONTENTS_WATER || contents == CONTENTS_SLIME || contents == CONTENTS_LAVA )
		return VRTP_WATER;

	// 7. Reachability: there must be a clear line from the player's eye
	// to the destination eye point. Together with the arc trace, this stops
	// teleports through walls, closed windows and doors. Monsters are skipped
	// here; step 5 already handles them.
	VectorAdd( ent->v.origin, ent->v.view_ofs, start );
	tr = SV_Move( start, vrtp_zero, vrtp_zero, eye, MOVE_NOMONSTERS, ent );
	if( tr.allsolid || tr.startsolid || tr.fraction < 1.0f )
		return VRTP_NO_LINE_OF_SIGHT;

	VectorCopy( origin, outOrigin );
	return VRTP_OK;
}

/*
==================
SV_VRTeleport_FindStepBack

Floor point one step behind the player (opposite to yaw), checked with
SV_VRTeleport_Resolve. Tries the full distance, then half of it, so a step
back next to a wall or ledge still moves as far as is safe.
==================
*/
qboolean SV_VRTeleport_FindStepBack( float yaw, float distance, vec3_t floorPoint )
{
	edict_t	*ent = VRTP_Player();
	vec3_t	mins, maxs, start, end, origin;
	float	rad, back[2];
	int	attempt;
	trace_t	tr;

	if( !ent )
		return false;

	distance = bound( 8.0f, distance, 128.0f );
	rad = DEG2RAD( yaw );
	back[0] = -cos( rad );
	back[1] = -sin( rad );

	VRTP_GetHull( ent, mins, maxs );

	for( attempt = 0; attempt < 2; attempt++, distance *= 0.5f )
	{
		// Look for the floor under the spot, from one step above the feet
		// to one step below them (stairs and slopes going either way)
		VectorSet( start, ent->v.origin[0] + back[0] * distance, ent->v.origin[1] + back[1] * distance,
			ent->v.origin[2] + mins[2] + VRTP_STEPSIZE );
		VectorSet( end, start[0], start[1], ent->v.origin[2] + mins[2] - VRTP_STEPSIZE );

		tr = SV_Move( start, vrtp_zero, vrtp_zero, end, MOVE_NORMAL, ent );
		if( tr.allsolid || tr.startsolid || tr.fraction >= 1.0f )
			continue;

		if( SV_VRTeleport_Resolve( tr.endpos, origin ) == VRTP_OK )
		{
			VectorCopy( tr.endpos, floorPoint );
			return true;
		}
	}
	return false;
}

/*
==================
SV_VRTeleport_f

"vr_teleport <x> <y> <z>" - client asks to land on the given floor point
==================
*/
void SV_VRTeleport_f( sv_client_t *cl )
{
	static double	lastTeleportTime = -1.0;
	edict_t		*ent;
	vec3_t		floorPoint, origin;
	float		cooldown;
	vrtp_result_t	result;

	if( Cmd_Argc() != 4 )
		return;

	ent = VRTP_Player();
	if( !ent || !cl || cl != &svs.clients[0] || cl->edict != ent )
		return;

	// Reset the cooldown across map changes and loads (sv.time restarts)
	if( lastTeleportTime > sv.time )
		lastTeleportTime = -1.0;

	cooldown = Cvar_VariableValue( "vr_teleport_cooldown" );
	if( cooldown < 0.0f ) cooldown = 0.0f;
	if( lastTeleportTime >= 0.0 && ( sv.time - lastTeleportTime ) < cooldown )
		return;

	floorPoint[0] = Q_atof( Cmd_Argv( 1 ));
	floorPoint[1] = Q_atof( Cmd_Argv( 2 ));
	floorPoint[2] = Q_atof( Cmd_Argv( 3 ));

	// Reject NaN, infinity and anything outside the BSP coordinate range
	if( !VectorIsNAN( floorPoint ) && fabs( floorPoint[0] ) < 16384.0f
		&& fabs( floorPoint[1] ) < 16384.0f && fabs( floorPoint[2] ) < 16384.0f )
		result = SV_VRTeleport_Resolve( floorPoint, origin );
	else result = VRTP_UNAVAILABLE;

	if( result != VRTP_OK )
	{
		MsgDev( D_INFO, "vr_teleport rejected (%i)\n", result );
		return;
	}

	// Move the player. Angles are not touched, so the view direction stays
	// the same and fixangle is not needed.
	VectorCopy( origin, ent->v.origin );

	// No leftover momentum, and no fall damage from the old velocity
	VectorClear( ent->v.velocity );
	VectorClear( ent->v.basevelocity );
	ent->v.flags &= ~FL_BASEVELOCITY;
	ent->v.flFallVelocity = 0.0f;

	// The next pmove recomputes ground state and touches triggers here
	SV_LinkEdict( ent, false );

	lastTeleportTime = sv.time;
}
