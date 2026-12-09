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

Filename	:	VrCrouch.h
Content		:	Crouch button: press-to-toggle, and a quick blink instead of the
				crouch animation

*************************************************************************************/

#ifndef VRCROUCH_H
#define VRCROUCH_H

#include <stdbool.h>

void VR_Crouch_InitCvars( void );

// Called by sendButtonAction/sendButtonActionSimple for every command.
// Returns true if it was a duck command and has been handled here.
bool VR_Crouch_Filter( const char *action, bool down );

// Once per controller update, after the control scheme handler
void VR_Crouch_Frame( void );

#endif //VRCROUCH_H
