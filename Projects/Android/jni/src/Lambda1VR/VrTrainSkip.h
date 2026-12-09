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

Filename	:	VrTrainSkip.h
Content		:	Skip automatic train rides - controller input side
					(prompt, fade and fast-forward live in the engine, see
					engine/common/vr_trainskip.h)

*************************************************************************************/

#ifndef VRTRAINSKIP_H
#define VRTRAINSKIP_H

// Call once per controller update, BEFORE the control scheme handler
void VR_TrainSkip_PreInput( void );

#endif //VRTRAINSKIP_H
