/*
 * Copyright © 2009-2020 Frictional Games
 * 
 * This file is part of Amnesia: The Dark Descent.
 * 
 * Amnesia: The Dark Descent is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version. 

 * Amnesia: The Dark Descent is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with Amnesia: The Dark Descent.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "EditorWindowLowerToolbar.h"
#include "EditorKeybindings.h"

#include "EditorBaseClasses.h"
#include "EditorInput.h"

#include "../common/EditorActionHandler.h"

#include "../common/EditorWindowViewport.h"
#include "../common/EditorSelection.h"
#include "../common/EditorGrid.h"
#include "../common/EditorClipPlane.h"
#include "../common/EditorWorld.h"
#include "../common/EditorActionMisc.h"

//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

namespace
{
	static const float kfSnapPresets[iEditorWindowLowerToolbar::kGridSnapPresetCount] = { 0.05f, 0.25f, 0.50f, 1.0f };
	static const wchar_t* kwSnapPresetLabels[iEditorWindowLowerToolbar::kGridSnapPresetCount] = { L"0.05", L"0.25", L"0.50", L"1.0" };
}

iEditorWindowLowerToolbar::iEditorWindowLowerToolbar(iEditorBase* apEditor) : iEditorWindow(apEditor, "Lower Toolbar" )
{	
	mpGridControlsGroup = NULL;
	mpBPlaneSwitch = NULL;
	mpBSnap = NULL;
	mpInpPlaneHeight = NULL;
	mpInpSnapSep = NULL;
	for(int i=0; i<kGridSnapPresetCount; ++i) mvBSnapPresets[i] = NULL;
	
	mpHandleViewportControls = NULL;
	mpBEnlargeViewport = NULL;

	mpHandleLighting =NULL;
	mpBGlobalAmbientLight = NULL;
	mpBGlobalPointLight = NULL;
	mpBFullbright = NULL;

	mpHandleCamera = NULL;
	mpBCameraLockToGrid = NULL;

	mpHandleDevPlay = NULL;
	mpBPlayDev = NULL;

	mpGClipPlanes = NULL;

	mbClipPlaneAdded = false;
	mbClipPlaneRemoved = false;
	mbClipPlaneVecUpdated = false;
	mpBCloseSidePanel = NULL;
	mbSidePanelMode = false;
}

//---------------------------------------------------------------

iEditorWindowLowerToolbar::~iEditorWindowLowerToolbar()
{
}

//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

void iEditorWindowLowerToolbar::OnInitLayout()
{
	//////////////////////////////
	// Set up layout
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	SetSize(cVector2f(mpEditor->GetLayoutVec2f(eLayoutVec2_ViewportAreaSize).x-4, bModern ? 74.0f : 50.0f));
}

//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

iWidget* iEditorWindowLowerToolbar::AddGridControls()
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());

	// Grid Controls group
	mpGridControlsGroup = mpSet->CreateWidgetGroup(0, cVector2f(bModern ? 270.0f : 272.0f, bModern ? 58.0f : 43.0f), _W("Grid Controls"), mpBGFrame);
	mpGridControlsGroup->SetDefaultFontSize(iEditorInput::GetFontSize());

	// Plane switch
	mpBPlaneSwitch = mpSet->CreateWidgetButton(cVector3f(6, 12, 0.1f), bModern ? cVector2f(28, 26) : cVector2f(25, 25), _W(""), mpGridControlsGroup);
	mpBPlaneSwitch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBPlaneSwitch->SetToolTip(_W("Cycle through grid planes"));
	mpBPlaneSwitch->SetToolTipEnabled(true);

	////////////////////
	// Snap controls
	cGuiGfxElement* pImg = mpEditor->LoadIconGfx("button_snap.tga", cVector2f(18, 18));
	mpBSnap = mpSet->CreateWidgetButton(cVector3f(bModern ? 37.0f : 33.0f, bModern ? 12.0f : 10.0f, 0.1f), bModern ? cVector2f(26, 26) : cVector2f(25, 25), _W(""), mpGridControlsGroup);
	mpBSnap->SetToggleable(true);
	mpBSnap->SetImage(pImg);
	mpBSnap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBSnap->SetToolTip(_W("Toggle grid snapping"));
	mpBSnap->SetToolTipEnabled(true);

	// Height and sep.
	mpInpPlaneHeight = CreateInputNumber(cVector3f(bModern ? 68.0f : 65.0f, 6, 0.1f), _W("Height"), "", mpGridControlsGroup, bModern ? 54 : 50, 0.25f);
	mpInpSnapSep = CreateInputNumber(cVector3f(bModern ? 126.0f : 120.0f, 6, 0.1f), _W("Snap sep."), "", mpGridControlsGroup, bModern ? 60 : 50, 0.25f);
	mpInpSnapSep->SetLowerBound(true, 0.01f);
	mpInpSnapSep->SetUpperBound(true, 10.0f);

	// Quick grid snap preset buttons (2x2 compact cluster right next to Snap sep.)
	float fPresetBaseX = bModern ? 190.0f : 182.0f;
	float fPresetBtnW = 34.0f;
	float fPresetBtnH = 17.0f;
	for(int i=0; i<kGridSnapPresetCount; ++i)
	{
		int lCol = i % 2;
		int lRow = i / 2;
		float fBX = fPresetBaseX + lCol * (fPresetBtnW + 2.0f);
		float fBY = (lRow == 0) ? 6.0f : 24.0f;
		mvBSnapPresets[i] = mpSet->CreateWidgetButton(cVector3f(fBX, fBY, 0.1f), cVector2f(fPresetBtnW, fPresetBtnH), kwSnapPresetLabels[i], mpGridControlsGroup, true);
		mvBSnapPresets[i]->SetDefaultFontSize(cVector2f(10.5f));
		mvBSnapPresets[i]->SetUserValue(i);
		mvBSnapPresets[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
		mvBSnapPresets[i]->SetToolTip(tWString(_W("Set grid snap separation to ")) + kwSnapPresetLabels[i]);
		mvBSnapPresets[i]->SetToolTipEnabled(true);
	}

	return mpGridControlsGroup;
}

iWidget* iEditorWindowLowerToolbar::AddLightingControls()
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	mpHandleLighting = mpSet->CreateWidgetDummy(0, mpBGFrame);

	if(bModern)
	{
		mpBGlobalAmbientLight = mpSet->CreateWidgetButton(cVector3f(0, 2, 0.1f), cVector2f(58, 20), _W("Ambient"), mpHandleLighting);
		mpBGlobalAmbientLight->SetDefaultFontSize(cVector2f(11.5f));
		mpBGlobalPointLight = mpSet->CreateWidgetButton(cVector3f(0, 24, 0.1f), cVector2f(58, 20), _W("Point"), mpHandleLighting);
		mpBGlobalPointLight->SetDefaultFontSize(cVector2f(11.5f));
		mpBFullbright = mpSet->CreateWidgetButton(cVector3f(62, 2, 0.1f), cVector2f(66, 42), _W("Fullbright"), mpHandleLighting);
		mpBFullbright->SetDefaultFontSize(cVector2f(11.0f));
	}
	else
	{
		mpBGlobalAmbientLight = mpSet->CreateWidgetButton(cVector3f(0, 0, 0.1f), 19, _W("A"), mpHandleLighting);
		mpBGlobalPointLight = mpSet->CreateWidgetButton(cVector3f(0, 21, 0.1f), 19, _W("P"), mpHandleLighting);
		mpBFullbright = mpSet->CreateWidgetButton(cVector3f(21, 0, 0.1f), cVector2f(22, 40), _W("FB"), mpHandleLighting);
	}

	mpBGlobalAmbientLight->SetToolTip(_W("Toggle global ambient light"));
	mpBGlobalAmbientLight->SetToolTipEnabled(true);
	mpBGlobalAmbientLight->SetToggleable(true);
	mpBGlobalAmbientLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBGlobalPointLight->SetToolTip(_W("Toggle global point light"));
	mpBGlobalPointLight->SetToolTipEnabled(true);
	mpBGlobalPointLight->SetToggleable(true);
	mpBGlobalPointLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBFullbright->SetToolTip(_W("Fullbright Builder Mode (F8): bright neutral light + hide fog while building (not saved to .map)"));
	mpBFullbright->SetToolTipEnabled(true);
	mpBFullbright->SetToggleable(true);
	mpBFullbright->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Fullbright, mpSet->AddGlobalShortcut(0, eKey_F8, mpBFullbright, eGuiMessage_ButtonPressed));

	return mpHandleLighting;
}

iWidget* iEditorWindowLowerToolbar::AddViewportControls()
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	mpHandleViewportControls = mpSet->CreateWidgetDummy(0, mpBGFrame);

	cGuiGfxElement* pImg = mpEditor->LoadIconGfx("button_enlarge.tga", cVector2f(24, 24));
	mpBEnlargeViewport = mpSet->CreateWidgetButton(cVector3f(0, bModern ? 2.0f : 0.0f, 0.1f), bModern ? cVector2f(42, 42) : cVector2f(40, 40), _W(""), mpHandleViewportControls);
	mpBEnlargeViewport->SetToggleable(true);
	mpBEnlargeViewport->SetImage(pImg);
	mpBEnlargeViewport->AddCallback(eGuiMessage_ButtonPressed,this, kGuiCallback(InputCallback));
	mpBEnlargeViewport->SetToolTip(_W("Enlarge current viewport (Space)"));
	mpBEnlargeViewport->SetToolTipEnabled(true);

	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_View_Enlarge, mpSet->AddGlobalShortcut(0, eKey_Space, mpBEnlargeViewport, eGuiMessage_ButtonPressed));
	
	return mpHandleViewportControls;
}

iWidget* iEditorWindowLowerToolbar::AddCameraControls()
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	mpHandleCamera = mpSet->CreateWidgetDummy(0, mpBGFrame);

	if(bModern)
	{
		mpBCameraLockToGrid = mpSet->CreateWidgetButton(cVector3f(0, 2, 0.1f), cVector2f(64, 20), _W("Lock Grid"), mpHandleCamera);
		mpBCameraLockToGrid->SetDefaultFontSize(cVector2f(11.5f));
		mpBCameraFocusOnSelection = mpSet->CreateWidgetButton(cVector3f(0, 24, 0.1f), cVector2f(64, 20), _W("Focus"), mpHandleCamera);
		mpBCameraFocusOnSelection->SetDefaultFontSize(cVector2f(11.5f));
	}
	else
	{
		mpBCameraLockToGrid = mpSet->CreateWidgetButton(0, 19, _W("LT"), mpHandleCamera);
		mpBCameraFocusOnSelection = mpSet->CreateWidgetButton(cVector3f(0, 21, 0), 19, _W("F"), mpHandleCamera);
	}

	mpBCameraLockToGrid->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBCameraLockToGrid->SetToggleable(true);
	mpBCameraLockToGrid->SetToolTip(_W("Lock camera tracking to grid"));
	mpBCameraLockToGrid->SetToolTipEnabled(true);

	mpBCameraFocusOnSelection->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBCameraFocusOnSelection->SetToolTip(_W("Focus on selection (F)"));
	mpBCameraFocusOnSelection->SetToolTipEnabled(true);
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_View_Focus, mpSet->AddGlobalShortcut(0, eKey_F, mpBCameraFocusOnSelection, eGuiMessage_ButtonPressed));

	return mpHandleCamera;
}

iWidget* iEditorWindowLowerToolbar::AddDevPlayControls()
{
	if(mpEditor == NULL || mpEditor->GetToolhubHost() == NULL)
		return NULL;

	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	mpHandleDevPlay = mpSet->CreateWidgetDummy(0, mpBGFrame);

	mpBPlayDev = mpSet->CreateWidgetButton(cVector3f(0, bModern ? 2.0f : 0.0f, 0.1f),
		bModern ? cVector2f(68, 42) : cVector2f(58, 40), _W("Play Dev"), mpHandleDevPlay);
	mpBPlayDev->SetDefaultFontSize(cVector2f(11.0f));
	mpBPlayDev->SetToolTip(_W("Save & launch current map directly in Amnesia Dev Mode (F5)"));
	mpBPlayDev->SetToolTipEnabled(true);
	mpBPlayDev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_PlayDev, mpSet->AddGlobalShortcut(0, eKey_F5, mpBPlayDev, eGuiMessage_ButtonPressed));

	return mpHandleDevPlay;
}

iWidget* iEditorWindowLowerToolbar::AddClipPlaneControls()
{
	mbClipPlaneVecUpdated = true;
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());

	mpGClipPlanes = mpSet->CreateWidgetGroup(0, cVector2f(bModern ? 276.0f : 275.0f, bModern ? 58.0f : 43.0f), _W("Clip planes"), mpBGFrame);
	mpGClipPlanes->SetDefaultFontSize(iEditorInput::GetFontSize());

	mpInpClipPlanes = CreateInputEnum(cVector3f(6, 2, 0.1f), _W(""), "", tWStringList(), mpGClipPlanes, bModern ? 44 : 50);
	mpInpClipPlanes->SetMaxShownItems(3);
	mpBAddClipPlane = mpSet->CreateWidgetButton(cVector3f(bModern ? 54.0f : 60.0f, 6, 0.1f), bModern ? cVector2f(18, 17) : cVector2f(15, 15), _W("+"), mpGClipPlanes);

	mpBAddClipPlane->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBRemClipPlane = mpSet->CreateWidgetButton(cVector3f(bModern ? 54.0f : 60.0f, bModern ? 24.0f : 21.0f, 0.1f), bModern ? cVector2f(18, 17) : cVector2f(15, 15), _W("-"), mpGClipPlanes);
	mpBRemClipPlane->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	// Buttons
	mpBClipNormalSwitch = mpSet->CreateWidgetButton(cVector3f(bModern ? 76.0f : 100.0f, bModern ? 12.0f : 10.0f, 0.1f), bModern ? cVector2f(28, 26) : cVector2f(25, 25), _W(""), mpGClipPlanes);
	mpBClipNormalSwitch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBClipNormalSwitch->SetToolTip(_W("Cycle through clip plane alignments"));
	mpBClipNormalSwitch->SetToolTipEnabled(true);

	mpInpClipPlaneHeight = CreateInputNumber(cVector3f(bModern ? 108.0f : 130.0f, 6, 0.1f), _W("Height"), "", mpGClipPlanes, bModern ? 52 : 50, 0.25f);
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Clip_Raise, mpSet->AddGlobalShortcut(0, eKey_O, mpInpClipPlaneHeight->GetInputWidget(), eGuiMessage_TextBoxValueUp));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Clip_Lower, mpSet->AddGlobalShortcut(0, eKey_L, mpInpClipPlaneHeight->GetInputWidget(), eGuiMessage_TextBoxValueDown));

	mpBClipPlaneCullSide = mpSet->CreateWidgetButton(cVector3f(bModern ? 164.0f : 185.0f, bModern ? 12.0f : 5.0f, 0.1f), bModern ? cVector2f(32, 26) : cVector2f(25, 25), _W(""), mpGClipPlanes);
	mpBClipPlaneCullSide->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBClipPlaneCullSide->SetToolTip(_W("Set culled plane side"));
	mpBClipPlaneCullSide->SetToolTipEnabled(true);

	mpInpClipPlaneActive = CreateInputBool(cVector3f(bModern ? 200.0f : 215.0f, bModern ? 17.0f : 5.0f, 0.1f), _W("Active"), "", mpGClipPlanes);

	return mpGClipPlanes;
}

//---------------------------------------------------------------

void iEditorWindowLowerToolbar::BuildSidePanelLayout()
{
	mbSidePanelMode = true;
	mbClipPlaneVecUpdated = true;

	mpBGFrame->SetSize(cVector2f(206.0f, 680.0f));
	mpBGFrame->SetDrawBackground(true);
	if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
		mpBGFrame->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mPanelSurface);

	auto AddSectionHeader = [&](float& afY, const tWString& asTitle, const cColor& aAccent)
	{
		cWidgetFrame* pBar = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 1.0f, 0.2f), cVector2f(3.0f, 13.0f), false, mpBGFrame);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccent);

		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(17.0f, afY, 0.2f), cVector2f(176.0f, 15.0f), asTitle, mpBGFrame);
		pLbl->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLbl->SetDefaultFontColor(aAccent);

		cWidgetFrame* pLine = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 16.0f, 0.2f), cVector2f(186.0f, 1.0f), false, mpBGFrame);
		pLine->SetDrawBackground(true);
		pLine->SetBackGroundColor(cColor(aAccent.r, aAccent.g, aAccent.b, 0.28f));

		afY += 22.0f;
	};

	const cColor colCyan  (0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colBlue  (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colAmber (0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);
	const cColor colCrim  (0.90f, 0.28f, 0.34f, 1.0f);
	const cColor colGrn   (0.18f, 0.82f, 0.50f, 1.0f);

	float fY = 12.0f;

	// Compact close button in upper-right corner so users can dismiss Grid & View cleanly
	mpBCloseSidePanel = mpSet->CreateWidgetButton(cVector3f(174.0f, 6.0f, 0.4f), cVector2f(22.0f, 18.0f), _W("X"), mpBGFrame);
	mpBCloseSidePanel->SetDefaultFontSize(cVector2f(10.0f));
	mpBCloseSidePanel->SetToolTip(_W("Close Grid & View panel"));
	mpBCloseSidePanel->SetToolTipEnabled(true);
	mpBCloseSidePanel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	// ---- Section 1: Grid & Snapping ----
	AddSectionHeader(fY, _W("GRID & SNAPPING"), colCyan);
	mpGridControlsGroup = mpSet->CreateWidgetGroup(cVector3f(0, 0, 0), cVector2f(1, 1), _W(""), mpBGFrame);
	mpGridControlsGroup->SetVisible(false); // Non-null sentinel for OnUpdate sync

	mpBPlaneSwitch = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(88.0f, 26.0f), _W("XZ"), mpBGFrame);
	mpBPlaneSwitch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBPlaneSwitch->SetToolTip(_W("Cycle active grid plane (XZ / XY / YZ)"));
	mpBPlaneSwitch->SetToolTipEnabled(true);

	cGuiGfxElement* pSnapImg = mpEditor->LoadIconGfx("button_snap.tga", cVector2f(16, 16));
	mpBSnap = mpSet->CreateWidgetButton(cVector3f(104.0f, fY, 0.2f), cVector2f(92.0f, 26.0f), _W("Snap Grid"), mpBGFrame, true);
	mpBSnap->SetImage(pSnapImg);
	mpBSnap->SetDefaultFontSize(cVector2f(11.0f));
	mpBSnap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBSnap->SetToolTip(_W("Toggle snapping to grid"));
	mpBSnap->SetToolTipEnabled(true);
	fY += 32.0f;

	// Quick Snap Preset Chips (4-across!)
	for(int i = 0; i < kGridSnapPresetCount; ++i)
	{
		float fBX = 10.0f + (float)i * 47.0f;
		mvBSnapPresets[i] = mpSet->CreateWidgetButton(cVector3f(fBX, fY, 0.2f), cVector2f(44.0f, 22.0f), kwSnapPresetLabels[i], mpBGFrame, true);
		mvBSnapPresets[i]->SetDefaultFontSize(cVector2f(10.5f));
		mvBSnapPresets[i]->SetUserValue(i);
		mvBSnapPresets[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
		mvBSnapPresets[i]->SetToolTip(tWString(_W("Set grid snap separation to ")) + kwSnapPresetLabels[i]);
		mvBSnapPresets[i]->SetToolTipEnabled(true);
	}
	fY += 30.0f;

	mpInpPlaneHeight = CreateInputNumber(cVector3f(10.0f, fY, 0.2f), _W("Grid Height (m)"), "", mpBGFrame, 186.0f, 0.25f);
	fY += mpInpPlaneHeight->GetSize().y + 10.0f;

	mpInpSnapSep = CreateInputNumber(cVector3f(10.0f, fY, 0.2f), _W("Snap Separation (m)"), "", mpBGFrame, 186.0f, 0.25f);
	mpInpSnapSep->SetLowerBound(true, 0.01f);
	mpInpSnapSep->SetUpperBound(true, 10.0f);
	fY += mpInpSnapSep->GetSize().y + 18.0f;

	// ---- Section 2: Viewport & Camera ----
	AddSectionHeader(fY, _W("VIEWPORT & CAMERA"), colBlue);
	mpHandleViewportControls = mpSet->CreateWidgetDummy(0, mpBGFrame);
	mpHandleCamera = mpSet->CreateWidgetDummy(0, mpBGFrame);

	cGuiGfxElement* pEnlImg = mpEditor->LoadIconGfx("button_enlarge.tga", cVector2f(15, 15));
	mpBEnlargeViewport = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(186.0f, 26.0f), _W("Enlarge Viewport (Space)"), mpBGFrame, true);
	mpBEnlargeViewport->SetImage(pEnlImg);
	mpBEnlargeViewport->SetDefaultFontSize(cVector2f(11.0f));
	mpBEnlargeViewport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_View_Enlarge,
		mpSet->AddGlobalShortcut(0, eKey_Space, mpBEnlargeViewport, eGuiMessage_ButtonPressed, true, true));
	fY += 32.0f;

	mpBCameraLockToGrid = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(90.0f, 26.0f), _W("Lock Grid"), mpBGFrame, true);
	mpBCameraLockToGrid->SetDefaultFontSize(cVector2f(11.0f));
	mpBCameraLockToGrid->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBCameraFocusOnSelection = mpSet->CreateWidgetButton(cVector3f(106.0f, fY, 0.2f), cVector2f(90.0f, 26.0f), _W("Focus (F)"), mpBGFrame, false);
	mpBCameraFocusOnSelection->SetDefaultFontSize(cVector2f(11.0f));
	mpBCameraFocusOnSelection->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_View_Focus,
		mpSet->AddGlobalShortcut(0, eKey_F, mpBCameraFocusOnSelection, eGuiMessage_ButtonPressed, true, true));
	fY += 40.0f;

	// ---- Section 3: Editor Lighting ----
	AddSectionHeader(fY, _W("EDITOR LIGHTING"), colAmber);
	mpHandleLighting = mpSet->CreateWidgetDummy(0, mpBGFrame);

	mpBGlobalAmbientLight = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(90.0f, 26.0f), _W("Ambient"), mpBGFrame, true);
	mpBGlobalAmbientLight->SetDefaultFontSize(cVector2f(11.0f));
	mpBGlobalAmbientLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBGlobalPointLight = mpSet->CreateWidgetButton(cVector3f(106.0f, fY, 0.2f), cVector2f(90.0f, 26.0f), _W("Point Light"), mpBGFrame, true);
	mpBGlobalPointLight->SetDefaultFontSize(cVector2f(11.0f));
	mpBGlobalPointLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	fY += 32.0f;

	mpBFullbright = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(186.0f, 26.0f), _W("Fullbright Mode (F8)"), mpBGFrame, true);
	mpBFullbright->SetDefaultFontSize(cVector2f(11.0f));
	mpBFullbright->SetToolTip(_W("Bright neutral lighting + hide fog while building (not saved to .map)"));
	mpBFullbright->SetToolTipEnabled(true);
	mpBFullbright->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Fullbright,
		mpSet->AddGlobalShortcut(0, eKey_F8, mpBFullbright, eGuiMessage_ButtonPressed, true, true));
	fY += 40.0f;

	// ---- Section 4: Clip Planes ----
	AddSectionHeader(fY, _W("CLIP PLANES"), colViolet);
	mpGClipPlanes = mpSet->CreateWidgetGroup(cVector3f(0, 0, 0), cVector2f(1, 1), _W(""), mpBGFrame);
	mpGClipPlanes->SetVisible(false); // Non-null sentinel for OnUpdate sync

	mpInpClipPlanes = CreateInputEnum(cVector3f(10.0f, fY, 0.2f), _W(""), "", tWStringList(), mpBGFrame, 74.0f);
	mpInpClipPlanes->SetMaxShownItems(5);

	mpBAddClipPlane = mpSet->CreateWidgetButton(cVector3f(90.0f, fY + 2.0f, 0.2f), cVector2f(50.0f, 24.0f), _W("+ Add"), mpBGFrame);
	mpBAddClipPlane->SetAccentColor(colGrn);
	mpBAddClipPlane->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBRemClipPlane = mpSet->CreateWidgetButton(cVector3f(144.0f, fY + 2.0f, 0.2f), cVector2f(52.0f, 24.0f), _W("- Del"), mpBGFrame);
	mpBRemClipPlane->SetAccentColor(colCrim);
	mpBRemClipPlane->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	fY += 34.0f;

	mpBClipNormalSwitch = mpSet->CreateWidgetButton(cVector3f(10.0f, fY, 0.2f), cVector2f(54.0f, 25.0f), _W("Y"), mpBGFrame);
	mpBClipNormalSwitch->SetToolTip(_W("Cycle clip plane alignment (X / Y / Z)"));
	mpBClipNormalSwitch->SetToolTipEnabled(true);
	mpBClipNormalSwitch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBClipPlaneCullSide = mpSet->CreateWidgetButton(cVector3f(68.0f, fY, 0.2f), cVector2f(54.0f, 25.0f), _W("Pos"), mpBGFrame);
	mpBClipPlaneCullSide->SetToolTip(_W("Flip culled side (Positive / Negative)"));
	mpBClipPlaneCullSide->SetToolTipEnabled(true);
	mpBClipPlaneCullSide->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpInpClipPlaneActive = CreateInputBool(cVector3f(128.0f, fY + 3.0f, 0.2f), _W("Active"), "", mpBGFrame);
	fY += 34.0f;

	mpInpClipPlaneHeight = CreateInputNumber(cVector3f(10.0f, fY, 0.2f), _W("Clip Height (O / L)"), "", mpBGFrame, 186.0f, 0.25f);
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Clip_Raise,
		mpSet->AddGlobalShortcut(0, eKey_O, mpInpClipPlaneHeight->GetInputWidget(), eGuiMessage_TextBoxValueUp, true, true));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Clip_Lower,
		mpSet->AddGlobalShortcut(0, eKey_L, mpInpClipPlaneHeight->GetInputWidget(), eGuiMessage_TextBoxValueDown, true, true));

	// Start hidden until user toggles 'Grid & View' on the left sidebar (all global shortcuts stay active!)
	SetActive(false);
}

//---------------------------------------------------------------

void iEditorWindowLowerToolbar::SetFocusedClipPlane(int alX)
{
	if(mpInpClipPlanes)
		mpInpClipPlanes->SetValue(alX);
}

//---------------------------------------------------------------

int iEditorWindowLowerToolbar::GetFocusedClipPlane()
{
	if(mpInpClipPlanes)
		return mpInpClipPlanes->GetValue();

	return -1;
}

//---------------------------------------------------------------

//---------------------------------------------------------------

void iEditorWindowLowerToolbar::OnUpdate(float afTimeStep)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	cEditorWindowViewport* pViewport = mpEditor->GetFocusedViewport();
	cEditorGrid* pGrid = pViewport->GetGrid();

	bool bCameraIsOrtho = pViewport->GetVCamera()->IsOrtho();
    
	float fHeight = pGrid->GetHeight();
	float fSnapSeparation = pGrid->GetSnapSeparation();

	if(mbSidePanelMode && mpBGFrame && mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
	{
		mpBGFrame->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mPanelSurface);
	}

	if(mpGridControlsGroup)
	{
		mpBPlaneSwitch->SetText(pGrid->GetPlaneString());
		mpBPlaneSwitch->SetEnabled(bCameraIsOrtho==false);

		mpInpPlaneHeight->SetValue(fHeight, false);
		mpInpSnapSep->SetValue(fSnapSeparation, false);
		mpBSnap->SetPressed(pGrid->GetSnapToGrid(), false);

		for(int i=0; i<kGridSnapPresetCount; ++i)
		{
			if(mvBSnapPresets[i])
			{
				bool bMatch = cMath::Abs(fSnapSeparation - kfSnapPresets[i]) < 0.001f;
				mvBSnapPresets[i]->SetPressed(bMatch, false);
			}
		}
	}

	if(mpHandleLighting)
	{
		mpBGlobalAmbientLight->SetPressed(pWorld->GetGlobalAmbientLightEnabled(), false);
		mpBGlobalPointLight->SetPressed(pWorld->GetGlobalPointLightEnabled(), false);
		if(mpBFullbright)
			mpBFullbright->SetPressed(pWorld->GetFullbrightMode(), false);
	}

	if(mpHandleViewportControls)
	{
		mpBEnlargeViewport->SetPressed(mpEditor->GetFlags(eEditorFlag_ViewportEnlarged), false);
	}

	if(mpHandleCamera)
	{
		mpBCameraLockToGrid->SetEnabled(bCameraIsOrtho==false);
		mpBCameraLockToGrid->SetPressed(mpEditor->GetFocusedViewport()->GetVCamera()->IsLockedToGrid(), false);
	}

	if(mpGClipPlanes)
	{
		int lPrevIndex = mpInpClipPlanes->GetValue();
		tEditorClipPlaneVec& vClipPlanes = pWorld->GetClipPlanes();
		bool bClipPlaneNumUpdated = pWorld->ClipPlaneNumUpdated();
		if(bClipPlaneNumUpdated)
		{
			mpInpClipPlanes->ClearValues();
			for(int i=0;i<(int)vClipPlanes.size();++i)
				mpInpClipPlanes->AddValue(cString::ToStringW(i+1));

			int lIndex = -1;

			if(mbClipPlaneAdded)
			{
				mbClipPlaneAdded = false;
				lIndex = (int)vClipPlanes.size()-1;
			}
			if(mbClipPlaneRemoved)
			{
				mbClipPlaneRemoved = false;
				lIndex = lPrevIndex-1;
				if(lIndex<0 && vClipPlanes.empty()==false)
					lIndex=0;
			}

			mpInpClipPlanes->SetValue(lIndex, false);
		}
		UpdateClipPlaneControls();
	}
}

//---------------------------------------------------------------

bool iEditorWindowLowerToolbar::WindowSpecificInputCallback(iEditorInput* apInput)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	cEditorGrid* pGrid = mpEditor->GetFocusedViewport()->GetGrid();
	ePlaneNormal plane = pGrid->GetPlaneNormal();
	iEditorAction* pAction = NULL;

	int lClipPlaneIdx = -1;
	if(mpInpClipPlanes) lClipPlaneIdx = mpInpClipPlanes->GetValue();
	cEditorClipPlane* pClipPlane = pWorld->GetClipPlane(lClipPlaneIdx);

	if(apInput==mpInpPlaneHeight)
	{
		cVector3f vHeight = pGrid->GetHeights();
		vHeight.v[pGrid->GetPlaneNormal()] = mpInpPlaneHeight->GetValue();
		pAction = hplNew(cEditorActionPlaneChangeHeight,(pGrid, vHeight));
	}
	else if(apInput==mpInpSnapSep)
	{
		pAction = hplNew(cEditorActionGridChangeSnapSeparation,(pGrid, mpInpSnapSep->GetValue()));
	}
	else if(apInput==mpInpClipPlanes)
	{
		UpdateClipPlaneControls();
	}
	else if(apInput==mpInpClipPlaneHeight)
	{
		if(pClipPlane)
		{
			cVector3f vHeight = pClipPlane->GetHeights();
			vHeight.v[pClipPlane->GetPlaneNormal()] = mpInpClipPlaneHeight->GetValue();
			
			pAction = hplNew(cEditorActionClipPlaneSetHeight,(pWorld, lClipPlaneIdx, vHeight));
		}
	}
	else if(apInput==mpInpClipPlaneActive)
	{
		if(pClipPlane)
		{
			pAction = hplNew(cEditorActionClipPlaneSetActive,(pWorld, lClipPlaneIdx, mpInpClipPlaneActive->GetValue()));
		}
	}

	mpEditor->AddAction(pAction);

	return pAction!=NULL;
}

bool iEditorWindowLowerToolbar::InputCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	cEditorGrid* pGrid = mpEditor->GetFocusedViewport()->GetGrid();
	float fSnap = pGrid->GetSnapSeparation();
	float fHeight = pGrid->GetHeight();

	int lClipPlaneIdx = -1;
	cEditorClipPlane* pClipPlane = NULL;
	if(mpGClipPlanes)
	{
		lClipPlaneIdx = mpInpClipPlanes->GetValue();
		pClipPlane = pWorld->GetClipPlane(lClipPlaneIdx);
	}

	iEditorAction* pAction = NULL;

	///////////////////////////
	// Enlarge Viewport
	if(apWidget==mpBEnlargeViewport)
	{
		bool bEnlarged = mpEditor->GetFlags(eEditorFlag_ViewportEnlarged);
		mpEditor->SetFlags(eEditorFlag_ViewportEnlarged, !bEnlarged);
	}
	///////////////////////////
	// GridPlane switch button
	else if(apWidget==mpBPlaneSwitch)
	{
		int currentPlane = (int)pGrid->GetPlaneNormal();
		currentPlane = ((currentPlane+1) %(int)ePlaneNormal_LastEnum);

		pAction = hplNew(cEditorActionPlaneChangeNormal,(pGrid,(ePlaneNormal) currentPlane));
	}
	///////////////////////////
	// Grid snap button
	else if(apWidget==mpBSnap)
		pGrid->SetSnapToGrid(mpBSnap->IsPressed());
	else if(apWidget==mvBSnapPresets[0] || apWidget==mvBSnapPresets[1] ||
			apWidget==mvBSnapPresets[2] || apWidget==mvBSnapPresets[3])
	{
		int lIdx = apWidget->GetUserValue();
		if(lIdx >= 0 && lIdx < kGridSnapPresetCount)
		{
			pAction = hplNew(cEditorActionGridChangeSnapSeparation, (pGrid, kfSnapPresets[lIdx]));
			// Keep toggle state synced cleanly even if already at this value
			for(int i=0; i<kGridSnapPresetCount; ++i)
			{
				if(mvBSnapPresets[i])
					mvBSnapPresets[i]->SetPressed(i == lIdx, false);
			}
			if(mpSet) mpSet->SetFocusedWidget(NULL);
		}
	}
	///////////////////////////
	// Close Side Panel button
	if(apWidget==mpBCloseSidePanel)
	{
		mpEditor->CloseSidePanelLowerToolbar();
		return true;
	}
	///////////////////////////
	// Ambient light button
	else if(apWidget==mpBGlobalAmbientLight)
		mpEditor->GetEditorWorld()->SetGlobalAmbientLightEnabled(mpBGlobalAmbientLight->IsPressed());
	///////////////////////////
	// Point light button
	else if(apWidget==mpBGlobalPointLight)
		mpEditor->GetEditorWorld()->SetGlobalPointLightEnabled(mpBGlobalPointLight->IsPressed());
	///////////////////////////
	// Fullbright Builder Mode button (works both via mouse click AND global F8 shortcut!)
	else if(apWidget==mpBFullbright)
	{
		bool bNewFB = !mpEditor->GetEditorWorld()->GetFullbrightMode();
		mpEditor->GetEditorWorld()->SetFullbrightMode(bNewFB);
		mpBFullbright->SetPressed(bNewFB, false);
	}
	///////////////////////////
	// Quick Launch Map in Dev Mode (F5)
	else if(apWidget==mpBPlayDev)
	{
		if(mpEditor->GetToolhubHost() == NULL)
			return true;

		const tWString& sMapPath = mpEditor->GetSaveFilename();
		if(sMapPath.empty() || !cPlatform::FileExists(sMapPath))
		{
			mpEditor->ShowMessageBox(_W("Play in Dev Mode"),
				_W("Please save your map first (Ctrl+S) before launching Dev Mode!"),
				_W("OK"), _W(""), NULL, NULL);
			return true;
		}
		if(mpEditor->HasUnsavedChanges())
			mpEditor->Save();

		tWString sErr;
		if(!mpEditor->GetToolhubHost()->LaunchMapInDevMode(mpEditor->GetSaveFilename(), &sErr))
		{
			if(sErr.empty()) sErr = _W("Could not launch Amnesia Dev Mode for this map.");
			mpEditor->ShowMessageBox(_W("Dev Mode Launch Failed"), sErr, _W("OK"), _W(""), NULL, NULL);
		}
	}
	///////////////////////////
	// Camera lock to grid button
	else if(apWidget==mpBCameraLockToGrid)
	{
		mpEditor->GetFocusedViewport()->GetVCamera()->LockToGrid(mpBCameraLockToGrid->IsPressed());
	}
	else if(apWidget==mpBCameraFocusOnSelection)
	{
		pAction = mpEditor->CreateFocusOnSelectionAction();
	}
	else if(apWidget==mpBAddClipPlane)
	{
		mbClipPlaneAdded = true;
		pAction = hplNew(cEditorActionClipPlaneAdd,(mpEditor->GetEditorWorld()));
	}
	else if(apWidget==mpBRemClipPlane)
	{
		mbClipPlaneRemoved = true;
		if(lClipPlaneIdx!=-1)
		{
			mbClipPlaneVecUpdated = true;
			pAction = hplNew(cEditorActionClipPlaneRemove,(pWorld, lClipPlaneIdx));
		}
	}

	else if(apWidget==mpBClipNormalSwitch)
	{
		if(pClipPlane)
		{
			int currentPlane = (int)pClipPlane->GetPlaneNormal();
			currentPlane = ((currentPlane+1) %(int)ePlaneNormal_LastEnum);

			pAction = hplNew(cEditorActionClipPlaneSetNormal,(pWorld, lClipPlaneIdx, currentPlane));
		}
	}
	else if(apWidget==mpBClipPlaneCullSide)
	{
		if(pClipPlane)
		{
			pAction = hplNew(cEditorActionClipPlaneSetCullingOnPositiveSide,(pWorld, lClipPlaneIdx, !pClipPlane->GetCullingOnPositiveSide()));
		}
	}
	
	mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(iEditorWindowLowerToolbar,InputCallback);

//---------------------------------------------------------------

void iEditorWindowLowerToolbar::UpdateClipPlaneControls()
{
	if(mpGClipPlanes)
	{
		int lPlaneIdx = mpInpClipPlanes->GetValue();
		iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	
		cEditorClipPlane* pPlane = pWorld->GetClipPlane(lPlaneIdx);
		bool bEnabled = (pPlane!=NULL);

		mpInpClipPlaneHeight->GetHandle()->SetEnabled(bEnabled);
		mpBClipNormalSwitch->SetEnabled(bEnabled);
		mpBClipPlaneCullSide->SetEnabled(bEnabled);
		mpInpClipPlaneActive->GetHandle()->SetEnabled(bEnabled);

        if(pPlane)
		{
			mpInpClipPlaneHeight->SetValue(pPlane->GetHeight(),false);
			mpBClipNormalSwitch->SetText(pPlane->GetPlaneString());
			mpBClipPlaneCullSide->SetText(pPlane->GetCullingOnPositiveSide()?_W("Pos"):_W("Neg"));
			mpInpClipPlaneActive->SetValue(pPlane->IsActive(), false);
		}
	}

}

//---------------------------------------------------------------

//---------------------------------------------------------------
