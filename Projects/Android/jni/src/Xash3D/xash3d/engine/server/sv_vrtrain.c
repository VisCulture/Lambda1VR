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
sv_vrtrain.c - Lambda1VR: skip automatic train / tram rides (server side)

Skipping runs extra server physics ticks each frame. Nothing is teleported
or scripted: trains move along their paths, the player is carried by them
as usual (SV_PushMove), and triggers and level changes fire in order.
*/

#include "common.h"
#include "server.h"
#include "const.h"
#include "vr_trainskip.h"

#define VRTS_STEP		0.025f	// simulated seconds per extra tick
#define VRTS_BUDGET		0.006	// real seconds per frame allowed for extra ticks
#define VRTS_MAX_EXTRA_TICKS	64
#define VRTS_STOPPED_TIME	2.0f	// train still this long (game time) = ride over
#define VRTS_INTRO_STOPPED_TIME	45.0f	// opening tram ride: longer, so a skip runs through every stop to the last one
#define VRTS_OFF_TRAIN_GRACE	0.4	// real seconds off the train before the prompt goes
#define VRTS_LEVEL_GRACE	3.0	// real seconds after a level change to find the train again
#define VRTS_MIN_RIDE		1.0f	// game seconds riding before the prompt shows (ignores quick platform hops)

static convar_t	*vr_train_skip;
static convar_t	*vr_train_skip_speed;

static struct
{
	qboolean	visible;	// prompt allowed this frame
	qboolean	skipping;
	qboolean	carry;		// skipping when a level change started
	int		spawncount;
	int		trainIndex;
	double		lastOnTrain;	// host.realtime
	double		levelStart;	// host.realtime
	float		stoppedFor;	// game seconds the train has been still
	float		rodeFor;	// game seconds on a moving train
	float		health;		// a drop cancels skipping
} vrts;

void SV_VRTrainSkip_InitCvars( void )
{
	if( vr_train_skip )
		return;

	vr_train_skip = Cvar_Get( "vr_train_skip", "1", CVAR_ARCHIVE, "Offer to skip automatic train rides (0 - off, 1 - on)" );
	vr_train_skip_speed = Cvar_Get( "vr_train_skip_speed", "20", CVAR_ARCHIVE, "How many times faster than normal a skipped train ride runs (2 - 50)" );
}

static edict_t *VRTS_Player( void )
{
	sv_client_t	*cl;
	edict_t		*ent;

	if( !SV_Active() || sv.state != ss_active || sv.background || sv.paused )
		return NULL;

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

	return ent;
}

// The train the player is standing on, or NULL
static edict_t *VRTS_Train( edict_t *pl )
{
	edict_t		*ground = pl->v.groundentity;
	const char	*classname;

	if( !( pl->v.flags & FL_ONGROUND ) || !SV_IsValidEdict( ground ) || ground == svgame.edicts )
		return NULL;

	if( ground->v.movetype != MOVETYPE_PUSH )
		return NULL;

	classname = SV_ClassName( ground );
	if( Q_strcmp( classname, "func_train" ) && Q_strcmp( classname, "func_tracktrain" ))
		return NULL;

	return ground;
}

// The opening tram ride (c0a0 to c0a0e) stops several times on the way.
// A skip there goes all the way to the final stop rather than ending at the first.
static float VRTS_StopTime( void )
{
	if( !Q_strnicmp( sv.name, "c0a0", 4 ))
		return VRTS_INTRO_STOPPED_TIME;
	return VRTS_STOPPED_TIME;
}

static qboolean VRTS_Moving( edict_t *train )
{
	return !VectorIsNull( train->v.velocity ) || !VectorIsNull( train->v.avelocity );
}

static qboolean VRTS_ChangingLevel( void )
{
	return svs.changelevel_next_time > host.realtime;
}

static void VRTS_Stop( void )
{
	vrts.skipping = false;
	vrts.carry = false;
}

vrts_state_t SV_VRTrainSkip_State( void )
{
	SV_VRTrainSkip_InitCvars();

	if( vrts.skipping )
		return VRTS_SKIPPING;

	if( !vr_train_skip->integer || !vrts.visible || !VRTS_Player( ))
		return VRTS_HIDDEN;

	return VRTS_AVAILABLE;
}

static void VRTS_FastForward( void )
{
	double	start = Sys_DoubleTime();
	float	savedFrametime = host.frametime;
	float	speed = bound( 2.0f, vr_train_skip_speed->value, 50.0f );
	float	extra = ( speed - 1.0f ) * savedFrametime; // extra simulated seconds for this frame
	int	ticks = 0;

	host.frametime = VRTS_STEP;
	svgame.globals->frametime = VRTS_STEP;

	while( extra > 0.0f && ticks < VRTS_MAX_EXTRA_TICKS )
	{
		edict_t	*pl, *train;

		if( VRTS_ChangingLevel( ))
		{
			vrts.carry = true;
			break;
		}

		pl = VRTS_Player();
		if( !pl || pl->v.health < vrts.health )
			break;

		train = VRTS_Train( pl );
		if( !train )
			break; // re-checked next frame with the off-train grace

		if( VRTS_Moving( train ))
			vrts.stoppedFor = 0.0f;
		else if(( vrts.stoppedFor += VRTS_STEP ) >= VRTS_StopTime( ))
			break;

		SV_Physics();
		sv.time += host.frametime;

		extra -= VRTS_STEP;
		ticks++;

		if( Sys_DoubleTime() - start > VRTS_BUDGET )
			break;
	}

	host.frametime = savedFrametime;
	svgame.globals->frametime = savedFrametime;
}

void SV_VRTrainSkip_Frame( void )
{
	edict_t		*pl, *train;
	qboolean	onTrain, rideActive;

	SV_VRTrainSkip_InitCvars();

	if( svs.spawncount != vrts.spawncount )
	{
		// New level. Only a level change reached while skipping keeps skipping
		// (loading a save or starting a new map never does).
		vrts.spawncount = svs.spawncount;
		vrts.levelStart = host.realtime;
		vrts.lastOnTrain = 0.0;
		vrts.trainIndex = 0;
		vrts.stoppedFor = 0.0f;
		vrts.rodeFor = 0.0f;
		vrts.visible = false;

		if( !vrts.carry )
			VRTS_Stop();
	}

	if( vrts.skipping && VRTS_ChangingLevel( ))
	{
		vrts.carry = true;
		return;
	}

	pl = VRTS_Player();
	if( !pl )
	{
		vrts.visible = false;
		if( !vrts.carry )
			VRTS_Stop();
		return;
	}

	train = VRTS_Train( pl );
	if( train )
	{
		int index = NUM_FOR_EDICT( train );

		if( index != vrts.trainIndex )
		{
			vrts.trainIndex = index;
			vrts.stoppedFor = 0.0f;
			vrts.rodeFor = 0.0f;
		}

		if( VRTS_Moving( train ))
		{
			vrts.stoppedFor = 0.0f;
			vrts.rodeFor += host.frametime;
		}
		else vrts.stoppedFor += host.frametime;

		vrts.lastOnTrain = host.realtime;
		vrts.carry = false; // found the train again after a level change
	}

	onTrain = ( train != NULL )
		|| ( vrts.trainIndex && host.realtime - vrts.lastOnTrain < VRTS_OFF_TRAIN_GRACE )
		|| ( vrts.carry && host.realtime - vrts.levelStart < VRTS_LEVEL_GRACE );

	// Not offered for trains the player drives (func_tracktrain controls)
	rideActive = onTrain && vrts.stoppedFor < VRTS_StopTime() && !( pl->v.flags & FL_ONTRAIN );

	if( !onTrain )
		vrts.rodeFor = 0.0f;

	vrts.visible = rideActive && ( vrts.rodeFor >= VRTS_MIN_RIDE || vrts.skipping );

	if( vrts.skipping )
	{
		if( !rideActive || pl->v.health < vrts.health )
			VRTS_Stop(); // ride over, stepped off, or taking damage
		else if( train )
			VRTS_FastForward();
	}

	vrts.health = pl->v.health;
}

/*
==================
SV_VRTrainSkip_f

"vr_skiptrain" from the local client: start skipping, or stop if already skipping
==================
*/
void SV_VRTrainSkip_f( sv_client_t *cl )
{
	edict_t	*pl = VRTS_Player();

	if( !pl || !cl || cl != &svs.clients[0] || cl->edict != pl )
		return;

	if( vrts.skipping )
	{
		VRTS_Stop();
		return;
	}

	if( SV_VRTrainSkip_State() != VRTS_AVAILABLE )
		return;

	vrts.skipping = true;
	vrts.carry = false;
	vrts.health = pl->v.health;
}
