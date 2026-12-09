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

Filename	:	VrTeleport.c
Content		:	Teleport locomotion - controller input side

	Hold the activation control to show the arc from the off-hand controller,
	release to teleport to the marker. Teleport mode replaces thumbstick
	locomotion only. Room-scale movement, turning, weapons, jump, crouch,
	flashlight and stabilisation keep working as before.

	This file only decides *when* to aim and *when* to commit. The arc,
	validation and drawing are in the engine (client/cl_vrteleport.c and
	server/sv_vrteleport.c).

*************************************************************************************/

#include <common/common.h>
#include <common/cvardef.h>
#include <common/xash3d_types.h>
#include <client/client.h>
#include <common/vr_teleport.h>

#include "VrInput.h"
#include "VrCvars.h"
#include "VrTeleport.h"

vrteleport_state_t vrTeleport;

convar_t	*vr_movement_mode;
convar_t	*vr_teleport_button;
convar_t	*vr_teleport_arc_length;
convar_t	*vr_teleport_arc_strength;
convar_t	*vr_teleport_arc_gravity;
convar_t	*vr_teleport_max_distance;
convar_t	*vr_teleport_marker;
convar_t	*vr_teleport_cooldown;
convar_t	*vr_teleport_step_distance;
convar_t	*vr_teleport_jump;

// Push past this to start aiming. Releasing below the lower value commits.
// The gap stops the arc flickering on and off around one threshold.
#define TELEPORT_STICK_ENGAGE	0.75f
#define TELEPORT_STICK_RELEASE	0.35f

// Grip activation only with hands further apart than this.
// Closer together, grip engages weapon stabilisation.
#define TELEPORT_GRIP_MIN_HAND_DISTANCE	0.5f

static bool	s_suppressStick = false;

void VR_Teleport_InitCvars( void )
{
	vr_movement_mode = Cvar_Get( "vr_movement_mode", "1", CVAR_ARCHIVE, "Locomotion: 0 - smooth (thumbstick), 1 - teleport" );
	vr_teleport_button = Cvar_Get( "vr_teleport_button", "0", CVAR_ARCHIVE, "Teleport activation: 0 - movement thumbstick forward, 1 - off-hand trigger, 2 - off-hand grip (hands apart)" );
	vr_teleport_arc_length = Cvar_Get( "vr_teleport_arc_length", "1200", CVAR_ARCHIVE, "Maximum length of the teleport arc path (game units)" );
	vr_teleport_arc_strength = Cvar_Get( "vr_teleport_arc_strength", "720", CVAR_ARCHIVE, "Launch speed of the teleport arc. Higher reaches further (units/sec)" );
	vr_teleport_arc_gravity = Cvar_Get( "vr_teleport_arc_gravity", "800", CVAR_ARCHIVE, "Gravity applied to the teleport arc. Higher curves down sooner (units/sec^2)" );
	vr_teleport_max_distance = Cvar_Get( "vr_teleport_max_distance", "500", CVAR_ARCHIVE, "Maximum horizontal teleport distance (game units, about 40 per metre), 0 = limited by arc only" );
	vr_teleport_marker = Cvar_Get( "vr_teleport_marker", "1", CVAR_ARCHIVE, "Show the teleport landing marker" );
	vr_teleport_cooldown = Cvar_Get( "vr_teleport_cooldown", "0.25", CVAR_ARCHIVE, "Minimum seconds between teleports" );
	vr_teleport_step_distance = Cvar_Get( "vr_teleport_step_distance", "32", CVAR_ARCHIVE, "How far pulling the teleport stick back steps you backwards (game units, about 40 per metre)" );
	vr_teleport_jump = Cvar_Get( "vr_teleport_jump", "0", CVAR_ARCHIVE, "Allow jumping in teleport mode (0 - jump button does nothing, 1 - jump works)" );
}

static bool isTwoHandedScheme( void )
{
	int scheme = vr_control_scheme->integer;
	return scheme != ONE_CONTROLLER_RIGHT && scheme != ONE_CONTROLLER_LEFT;
}

// Alt 2 schemes put locomotion on the dominant stick and weapon selection on the off-hand stick
static bool isAlt2Scheme( void )
{
	int scheme = vr_control_scheme->integer;
	return scheme == RIGHT_HANDED_ALT2 || scheme == LEFT_HANDED_ALT_2;
}

static bool isLeftHandedScheme( void )
{
	return vr_control_scheme->integer >= 10;
}

static int effectiveActivation( void )
{
	int button = vr_teleport_button->integer;

	if( button < VR_TELEPORT_BUTTON_THUMBSTICK || button > VR_TELEPORT_BUTTON_GRIP )
		button = VR_TELEPORT_BUTTON_THUMBSTICK;

	// The off-hand stick selects weapons in Alt 2, so fall back to the trigger
	if( button == VR_TELEPORT_BUTTON_THUMBSTICK && isAlt2Scheme( ))
		button = VR_TELEPORT_BUTTON_TRIGGER;

	return button;
}

/*
 * Off-hand pose relative to the HMD, rotated into the game view's yaw.
 * Done the same way as flashlightoffset/flashlightangles in VrInputDefault.c,
 * so the arc leaves the hand model the player sees.
 */
static void updateHandPose( ovrTrackedController *offTracking )
{
	const XrQuaternionf	q = offTracking->Pose.orientation;
	float				yawDelta = cl.refdef.cl_viewangles[YAW] - hmdorientation[YAW];
	vec3_t				dir;
	vec2_t				v;

	vrTeleport.handOffset[0] = offTracking->Pose.position.x - hmdPosition[0];
	vrTeleport.handOffset[1] = offTracking->Pose.position.y - hmdPosition[1];
	vrTeleport.handOffset[2] = offTracking->Pose.position.z - hmdPosition[2];

	rotateAboutOrigin( vrTeleport.handOffset[0], vrTeleport.handOffset[2], -yawDelta, v );
	vrTeleport.handOffset[0] = v[0];
	vrTeleport.handOffset[2] = v[1];

	// Aim-pose forward is -Z: rotate (0, 0, -1) by the controller quaternion
	dir[0] = -( 2.0f * ( q.x * q.z + q.w * q.y ));
	dir[1] = -( 2.0f * ( q.y * q.z - q.w * q.x ));
	dir[2] = -( 1.0f - 2.0f * ( q.x * q.x + q.y * q.y ));

	rotateAboutOrigin( dir[0], dir[2], -yawDelta, v );
	vrTeleport.handDir[0] = v[0];
	vrTeleport.handDir[1] = dir[1];
	vrTeleport.handDir[2] = v[1];
}

static bool isActivationHeld( int activation, ovrInputStateTrackedRemote *offState,
							  ovrTrackedController *offTracking, ovrTrackedController *domTracking,
							  float stickY, bool alreadyAiming )
{
	switch( activation )
	{
	case VR_TELEPORT_BUTTON_TRIGGER:
		return ( offState->Buttons & xrButton_Trigger ) != 0;

	case VR_TELEPORT_BUTTON_GRIP:
	{
		float dx = offTracking->Pose.position.x - domTracking->Pose.position.x;
		float dy = offTracking->Pose.position.y - domTracking->Pose.position.y;
		float dz = offTracking->Pose.position.z - domTracking->Pose.position.z;
		bool apart = sqrtf( dx * dx + dy * dy + dz * dz ) >= TELEPORT_GRIP_MIN_HAND_DISTANCE;

		if( !( offState->Buttons & xrButton_GripTrigger ))
			return false;

		// Hands must be apart to *start*. Once aiming, bringing them closer doesn't cancel.
		return alreadyAiming || apart;
	}

	case VR_TELEPORT_BUTTON_THUMBSTICK:
	default:
		return alreadyAiming ? ( stickY > TELEPORT_STICK_RELEASE ) : ( stickY > TELEPORT_STICK_ENGAGE );
	}
}

bool VR_Teleport_SuppressStickMovement( void )
{
	return s_suppressStick;
}

bool VR_Teleport_JumpBlocked( void )
{
	// Same conditions as stick suppression: on ladders and in water (where the
	// stick moves the player again) jump still works, so the player can climb
	// off a ladder or swim up.
	return s_suppressStick && !vr_teleport_jump->integer;
}

void VR_Teleport_Frame( void )
{
	static bool		aiming = false;
	static bool		waitForRelease = false;	// after a cancel, the control must be released before aiming again
	static double	lastTeleportMs = 0.0;
	static bool		stepBackArmed = true;	// stick must return to centre between step-backs

	bool			leftHanded = isLeftHandedScheme( );
	ovrInputStateTrackedRemote *offState = leftHanded ? &rightTrackedRemoteState_new : &leftTrackedRemoteState_new;
	ovrTrackedController *offTracking = leftHanded ? &rightRemoteTracking_new : &leftRemoteTracking_new;
	ovrTrackedController *domTracking = leftHanded ? &leftRemoteTracking_new : &rightRemoteTracking_new;
	ovrInputStateTrackedRemote *moveStickState = isAlt2Scheme( ) ?
		( leftHanded ? &leftTrackedRemoteState_new : &rightTrackedRemoteState_new ) : offState;
	ovrInputStateTrackedRemote *turnStickState = ( moveStickState == &leftTrackedRemoteState_new ) ?
		&rightTrackedRemoteState_new : &leftTrackedRemoteState_new;

	bool	modeSelected = vr_movement_mode->integer == VR_MOVEMENT_TELEPORT && isTwoHandedScheme( );
	bool	engineAllows = modeSelected && SV_VRTeleport_Available( );
	bool	needsStick = engineAllows && SV_VRTeleport_NeedsStickMovement( );
	int		activation = effectiveActivation( );

	// The stick goes back to normal movement whenever teleporting can't happen
	// (multiplayer, noclip, a train, a ladder, swimming...), so the player is never stranded.
	s_suppressStick = engineAllows && !needsStick;

	// Teleport mode replaces stick locomotion, so stop the comfort vignette from
	// treating a stick push (e.g. aiming) as movement. Smooth turning still counts.
	if( s_suppressStick )
	{
		player_moving = ( vr_smoothturn->value != 0.0f ) && ( fabs( turnStickState->Joystick.x ) > 0.6f );
	}

	bool canAim = engineAllows
		&& !needsStick
		&& !VR_UseScreenLayer( )
		&& !isPlayerDead( )
		&& !isScopeEngaged( )
		&& !vr_weapon_stabilised->integer
		&& offTracking->Active;

	bool held = isActivationHeld( activation, offState, offTracking, domTracking,
								  moveStickState->Joystick.y, aiming );

	// Aiming can only *start* while teleporting is allowed. A control already held
	// when it becomes allowed (e.g. the stick pushed forward to climb a ladder,
	// still pushed on stepping off at the top) has to be released first.
	// Otherwise releasing it would teleport the player without warning.
	if( !aiming && !canAim && held )
		waitForRelease = true;

	if( waitForRelease )
	{
		if( !held )
			waitForRelease = false;
		held = false;
	}

	if( aiming )
	{
		if( !canAim )
		{
			// Cancelled by a state change. Never teleport in this case.
			aiming = false;
			waitForRelease = true;
		}
		else if( !held )
		{
			// Released: commit if the marker was valid and the cooldown has passed
			double now = TBXR_GetTimeInMilliSeconds( );
			double cooldownMs = ( vr_teleport_cooldown->value > 0.0f ? vr_teleport_cooldown->value : 0.0f ) * 1000.0;

			if( now - lastTeleportMs >= cooldownMs )
			{
				updateHandPose( offTracking );
				if( CL_VRTeleport_Commit( ))
				{
					lastTeleportMs = now;
					if( vr_controller_tracking_haptic->value == 1.0f )
					{
						int channel = leftHanded ? 1 : 0; // off-hand
						TBXR_Vibrate( 30, channel, 0.4f );
					}
				}
			}
			aiming = false;
		}
	}
	else if( canAim && held )
	{
		aiming = true;
	}

	// Pull the teleport stick back: hop one step backwards, facing the same way
	{
		float stickY = moveStickState->Joystick.y;

		if( stickY > -TELEPORT_STICK_RELEASE )
			stepBackArmed = true;

		if( !aiming && canAim && stepBackArmed && stickY < -TELEPORT_STICK_ENGAGE )
		{
			double now = TBXR_GetTimeInMilliSeconds( );
			double cooldownMs = ( vr_teleport_cooldown->value > 0.0f ? vr_teleport_cooldown->value : 0.0f ) * 1000.0;

			stepBackArmed = false;

			if( now - lastTeleportMs >= cooldownMs &&
				CL_VRTeleport_StepBack( cl.refdef.cl_viewangles[YAW], vr_teleport_step_distance->value ))
			{
				lastTeleportMs = now;
				if( vr_controller_tracking_haptic->value == 1.0f )
					TBXR_Vibrate( 20, leftHanded ? 1 : 0, 0.3f );
			}
		}
	}

	if( aiming )
		updateHandPose( offTracking );

	// The arc and marker are hidden the moment this goes false
	vrTeleport.aiming = aiming;
}
