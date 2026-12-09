/* Modified 2026-12 by VisCulture for Lambda1VR Teleport Comfort Version (unofficial):
   teleport, train-skip and always-standing options; layout. */
/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/

#include <controls/CheckBox.h>
#include <controls/Slider.h>
#include "Framework.h"
#include "keydefs.h"
#include "Bitmap.h"
#include "PicButton.h"
#include "Action.h"
#include "YesNoMessageBox.h"
#include "MessageBox.h"
#include "Table.h"

#define ART_BANNER		"gfx/shell/head_controls"


class CMenuControllerModesModel : public CMenuBaseModel
{
public:
    void Update();
    int GetColumns() const { return 1; }
    int GetRows() const { return m_iNumModes; }
    const char *GetCellText(int line, int column) { return m_szModes[line]; }
private:
    int m_iNumModes;
    const char *m_szModes[8];
};

static class CMenuControls : public CMenuFramework
{
public:
	CMenuControls() : CMenuFramework("CMenuControls") { }

	void _Init();
    void _VidInit();
    void SetConfig( );
    void GetConfig( void );

private:
    void Cancel( void )
    {
        EngFuncs::CvarSetValue( "vr_control_scheme", prevMode );
        Hide();
    }
    
	CMenuBannerBitmap banner;

    CMenuCheckBox	hmdWalkDirection;
    CMenuCheckBox	mirrorWeapons;
    CMenuCheckBox	headTorch;
    CMenuCheckBox	reverseTorch;
    CMenuCheckBox	handModels;
    CMenuCheckBox	quickCrouchJump;
    CMenuCheckBox	useGesture;
    CMenuCheckBox	smoothTurn;
    CMenuCheckBox	teleportMovement;
    CMenuCheckBox	teleportMarker;
    CMenuCheckBox	trainSkip;
    CMenuCheckBox	forceStanding;
    CMenuSlider	snapTurnAngle;
    CMenuSlider useGestureBoundary;

    CMenuTable	controllerList;
    CMenuControllerModesModel controllerListModel;

    int prevMode;

} uiControls;


/*
=================
UI_Controls_Init
=================
*/
void CMenuControls::_Init( void )
{
	banner.SetPicture( ART_BANNER );

    controllerList.SetRect( 320, 230, -20, 200 );
    controllerList.SetupColumn( 0, "VR Controller Modes", 1.0f );
    controllerList.SetModel( &controllerListModel );

	AddItem( background );
	AddItem( banner );

    AddButton( "OK", "Apply changes and return to configuration menu", PC_OK, VoidCb( &CMenuControls::SetConfig ) );
	AddButton( "Cancel", "Return to configuration menu", PC_CANCEL,	VoidCb( &CMenuControls::Cancel ) );

    hmdWalkDirection.SetNameAndStatus( "Head-Directed Movement", "Check to move in the direction you are looking (off: the direction the off-hand controller points)" );
    hmdWalkDirection.SetCoord( 320, 450 );
    hmdWalkDirection.LinkCvar( "vr_walkdirection" );

    quickCrouchJump.SetNameAndStatus( "Quick Crouch-Jump", "Check to enable quick Crouch-Jump (by double clicking jump)" );
    quickCrouchJump.SetCoord( 720, 450 );
    quickCrouchJump.LinkCvar( "vr_quick_crouchjump" );

    mirrorWeapons.SetNameAndStatus( "Mirror Weapon Models", "Check to mirror weapon models (for left-handed play to avoid seeing missing sides)" );
    mirrorWeapons.SetCoord( 320, 492 );
    mirrorWeapons.LinkCvar( "vr_mirror_weapons" );

    handModels.SetNameAndStatus( "Draw Hand Models", "Check to enable controllers rendered as hand models" );
    handModels.SetCoord( 720, 492 );
    handModels.LinkCvar( "vr_hand_model" );

    headTorch.SetNameAndStatus( "Head-based Torch", "Check to enable head-torch (Half-life & Blueshift only)" );
    headTorch.SetCoord( 320, 534 );
    headTorch.LinkCvar( "vr_headtorch" );

    useGesture.SetNameAndStatus( "Gesture Triggered Use", "Toggles triggering of use action by gesture" );
    useGesture.SetCoord( 720, 534 );
    useGesture.LinkCvar( "vr_gesture_triggered_use" );

    reverseTorch.SetNameAndStatus( "Reverse Torch Direction", "Check to reverse torch direction" );
    reverseTorch.SetCoord( 320, 576 );
    reverseTorch.LinkCvar( "vr_reversetorch" );

    smoothTurn.SetNameAndStatus( "Smooth Turn", "Toggles smooth turning" );
    smoothTurn.SetCoord( 720, 576 );
    smoothTurn.LinkCvar( "vr_smoothturn" );

    teleportMovement.SetNameAndStatus( "Teleport Movement", "Hold the movement stick forward to aim, release to teleport (off: smooth thumbstick movement)" );
    teleportMovement.SetCoord( 320, 618 );
    teleportMovement.LinkCvar( "vr_movement_mode" );

    teleportMarker.SetNameAndStatus( "Show Teleport Marker", "Show the landing marker at the end of the teleport arc" );
    teleportMarker.SetCoord( 720, 618 );
    teleportMarker.LinkCvar( "vr_teleport_marker" );

    trainSkip.SetNameAndStatus( "Train Ride Skip Prompt", "While riding a train, show a prompt to skip the ride (hold X, or A when left-handed)" );
    trainSkip.LinkCvar( "vr_train_skip" );
    trainSkip.SetCoord( 320, 660 );

    forceStanding.SetNameAndStatus( "Always Standing Height", "In-game height stays at standing height when you sit or lie down (off: follows your real head height)" );
    forceStanding.LinkCvar( "vr_force_standing" );
    forceStanding.SetCoord( 720, 660 );

    snapTurnAngle.SetNameAndStatus( "Snap/Smooth Turn:", "Controller turn angle per frame" );
    snapTurnAngle.Setup( 0.0, 90.0, 1.0f );
    snapTurnAngle.onChanged = CMenuEditable::WriteCvarCb;
    snapTurnAngle.SetCoord( 320, 750 );
    snapTurnAngle.SetSize( 520, 40 );
    snapTurnAngle.SetDrawValue(true);
    snapTurnAngle.LinkCvar("vr_turn_angle");

    useGestureBoundary.SetNameAndStatus( "Use Gesture Boundary", "Configures how far you need to reach to activate use gesture" );
    useGestureBoundary.Setup( 0.2, 0.5, 0.01f );
    useGestureBoundary.onChanged = CMenuEditable::WriteCvarCb;
    useGestureBoundary.SetCoord( 320, 850 );
    useGestureBoundary.SetSize( 520, 40 );
    useGestureBoundary.SetDrawValue(true);
    useGestureBoundary.LinkCvar("vr_use_gesture_boundary");

    AddItem( controllerList );
    AddItem( hmdWalkDirection );
    AddItem( quickCrouchJump );
    AddItem( mirrorWeapons );
    AddItem( headTorch );
    AddItem( reverseTorch );
    AddItem( handModels );
    AddItem( snapTurnAngle );
    AddItem( smoothTurn );
    AddItem( useGesture );
    AddItem( useGestureBoundary );
    AddItem( teleportMovement );
    AddItem( teleportMarker );
    AddItem( trainSkip );
    AddItem( forceStanding );

}

void CMenuControls::_VidInit()
{
    prevMode = (int)EngFuncs::GetCvarFloat( "vr_control_scheme" );

    if (prevMode > 10)
        prevMode = (prevMode-10) + 4;
    controllerList.SetCurrentIndex( prevMode );
}


/*
=================
UI_VidModes_SetConfig
=================
*/
void CMenuControls::SetConfig( )
{
    int index = controllerList.GetCurrentIndex();
    int mode = (index < 4) ? index : (index - 4) + 10;
    EngFuncs::CvarSetValue( "vr_control_scheme", mode );

    hmdWalkDirection.WriteCvar();
    quickCrouchJump.WriteCvar();
    mirrorWeapons.WriteCvar();
    headTorch.WriteCvar();
    reverseTorch.WriteCvar();
    handModels.WriteCvar();
    snapTurnAngle.WriteCvar();
    smoothTurn.WriteCvar();
    useGesture.WriteCvar();
    useGestureBoundary.WriteCvar();
    teleportMovement.WriteCvar();
    teleportMarker.WriteCvar();
    trainSkip.WriteCvar();
    forceStanding.WriteCvar();

    // We're done now, just close
    Hide();
}
/*
=================
UI_VidModes_GetModesList
=================
*/
void CMenuControllerModesModel::Update( void )
{
    unsigned int i;

    m_szModes[0] = "Right Handed Default";
    m_szModes[1] = "Right Handed Alt 1 - Hold Y Button to open weapon selector";
    m_szModes[2] = "Right Handed Alt 2 - Movement & Button controls are switched hands";
    m_szModes[3] = "Right Handed One Controller - Flashlight control is on left-hand controller";
    m_szModes[4] = "Left Handed Default";
    m_szModes[5] = "Left Handed Alt 1 - Hold B Button to open weapon selector";
    m_szModes[6] = "Left Handed Alt 2 - Movement controls are switched hands";
    m_szModes[7] = "Left Handed One Controller - Flashlight is on right-hand controller";
    m_iNumModes = 8;
}
/*
=================
UI_Controls_Precache
=================
*/
void UI_Controls_Precache( void )
{
	EngFuncs::PIC_Load( ART_BANNER );
}

/*
=================
UI_Controls_Menu
=================
*/
void UI_Controls_Menu( void )
{
	uiControls.Show();
}
ADD_MENU( menu_controls, UI_Controls_Precache, UI_Controls_Menu );
