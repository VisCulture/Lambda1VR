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

Filename	:	VrTeleport.h
Content		:	Teleport locomotion - controller input side
					(arc / validation / rendering live in the engine, see
					engine/common/vr_teleport.h)

*************************************************************************************/

#ifndef VRTELEPORT_H
#define VRTELEPORT_H

#include <stdbool.h>

// vr_movement_mode values
#define VR_MOVEMENT_SMOOTH		0
#define VR_MOVEMENT_TELEPORT	1

// vr_teleport_button values
#define VR_TELEPORT_BUTTON_THUMBSTICK	0	// push the movement stick forward, release to teleport
#define VR_TELEPORT_BUTTON_TRIGGER		1	// off-hand trigger (the run button, which teleport mode doesn't need)
#define VR_TELEPORT_BUTTON_GRIP			2	// off-hand grip, only with hands apart (close together = weapon stabilisation)

void VR_Teleport_InitCvars( void );

// Call once per controller update, after the control scheme handler has run
void VR_Teleport_Frame( void );

// True when teleport mode is in charge and thumbstick locomotion must be ignored.
// Room-scale (positional) movement still applies.
bool VR_Teleport_SuppressStickMovement( void );

// True when the jump button must do nothing (teleport mode, unless vr_teleport_jump is on)
bool VR_Teleport_JumpBlocked( void );

#endif //VRTELEPORT_H
