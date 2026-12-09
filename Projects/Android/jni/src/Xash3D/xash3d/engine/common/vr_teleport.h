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
vr_teleport.h - Lambda1VR teleport locomotion, shared between the VR input
layer (Lambda1VR/VrTeleport.c), the client (client/cl_vrteleport.c) and the
server validator (server/sv_vrteleport.c).

Design notes
------------
* The server owns the player origin. The client only previews the arc and
  asks the server to move the player with the "vr_teleport x y z" command,
  where x y z is the floor point under the landing marker. The server
  re-validates that point with the same code before moving the player.
* Lambda1VR never adds the HMD's horizontal position to the view: room-scale
  motion is turned into per-frame move commands. The view is the player
  origin + view_ofs + HMD height, so changing the server origin is all a
  teleport needs. There is no tracking-space offset to fix up afterwards.
* Teleport only works in a local single-player game (maxclients == 1), where
  client and server share the process, so the preview can trace against the
  authoritative server world.
*/

#ifndef VR_TELEPORT_H
#define VR_TELEPORT_H

#define VRTP_MAX_ARC_POINTS	64

// Matches the pm_shared walkable-ground threshold (plane normal z >= 0.7).
#define VRTP_MIN_FLOOR_NORMAL	0.7f

typedef enum
{
	VRTP_OK = 0,
	VRTP_UNAVAILABLE,	// not single-player, dead, noclip, frozen, on a train...
	VRTP_NO_HIT,		// arc hit nothing in range
	VRTP_TOO_STEEP,		// wall, ceiling or slope steeper than the walk limit
	VRTP_NO_FLOOR,		// no floor the hull can rest on near the marker
	VRTP_NO_FIT,		// player hull does not fit (geometry, ceiling or an entity)
	VRTP_BLOCKED_ENTITY,	// landing on a monster or another player
	VRTP_HAZARD,		// sky, lava or slime
	VRTP_WATER,		// destination would put the head under water
	VRTP_TOO_FAR,		// beyond vr_teleport_max_distance
	VRTP_NO_LINE_OF_SIGHT,	// a wall between the player and the destination
	VRTP_OFF_VEHICLE	// riding a moving train/platform: the destination must be on it
} vrtp_result_t;

typedef struct
{
	// Written by the VR input layer every controller frame
	qboolean	aiming;			// activation held and teleport allowed
	vec3_t		handOffset;		// VR space (metres) from HMD to off-hand, yaw-aligned to the game view
	vec3_t		handDir;		// VR space unit aim direction, yaw-aligned to the game view

	// Written by the client arc update
	int		numPoints;
	vec3_t		points[VRTP_MAX_ARC_POINTS];
	qboolean	hit;			// arc ended on a surface
	vec3_t		hitPos;
	vec3_t		hitNormal;
	qboolean	valid;			// a teleport would succeed right now
	vrtp_result_t	result;
} vrteleport_state_t;

extern vrteleport_state_t vrTeleport;

// server/sv_vrteleport.c
qboolean SV_VRTeleport_Available( void );
void SV_VRTeleport_Frame( void );
qboolean SV_VRTeleport_FindStepBack( float yaw, float distance, vec3_t floorPoint );	// once per server frame: tracks the moving train/platform under the player
qboolean SV_VRTeleport_NeedsStickMovement( void );
qboolean SV_VRTeleport_TraceSegment( const vec3_t start, const vec3_t end, vec3_t hitPos, vec3_t hitNormal );
vrtp_result_t SV_VRTeleport_Resolve( const vec3_t floorPoint, vec3_t outOrigin );

// client/cl_vrteleport.c
void CL_VRTeleport_UpdateArc( void );
qboolean CL_VRTeleport_Commit( void );
qboolean CL_VRTeleport_StepBack( float yaw, float distance );
void R_DrawVRTeleport( void );

#endif // VR_TELEPORT_H
