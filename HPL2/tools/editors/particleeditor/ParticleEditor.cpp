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

#include "hpl.h"
using namespace hpl;

#include "ParticleEditor.h"

#include "../common/DirectoryHandler.h"

#include "../common/EditorActionHandler.h"

#include "../common/EditorWindowFactory.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EditorWindowOptions.h"
#include "ParticleEditorWindowEmitters.h"
#include "ParticleEditorWindowEmitterParams.h"

#include "../common/EditorGrid.h"
#include "../common/EditorWorld.h"
#include "../common/EditorSelection.h"

#include "../common/EntityWrapper.h"
#include "EntityWrapperParticleEmitter.h"

#include "ParticleEditorWorld.h"
#include "../toolhub/ToolhubTheme.h"

#include <algorithm>
#include <cstdio>


//--------------------------------------------------------------------
//--------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////
// PARTICLE EDITOR
///////////////////////////////////////////////////////////////////////
//--------------------------------------------------------------------
//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

cParticleEditor::cParticleEditor() : iEditorBase(_W("Particle Systems"), _W("*.ps"))
{
	mpVPBarFrame = NULL;
	mpBtnReplay = NULL;
	mpBtnPause = NULL;
	for(int i = 0; i < 4; ++i) mpBtnSpeed[i] = NULL;
	mpBtnFloor = NULL;
	mpBtnWalls = NULL;
	mpBtnLight = NULL;
	mpBtnOrbit = NULL;
	mpLblBG = NULL;
	mpBGColorSwatch = NULL;
	mpLblStats = NULL;
	mBGColorPicker = cColor(0.04f, 0.05f, 0.07f, 1.0f);
	mfStatsTimer = 0.0f;
	mbSpaceWasDown = false;
}

cParticleEditor::~cParticleEditor()
{
	OnSaveConfig();
}

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

void cParticleEditor::AppSpecificReset()
{
	///////////////////////////////////////
	// Viewport Config
	mvViewports[0]->SetPreset(eEditorWindowViewportPreset_Perspective);
	mvViewports[0]->SetRenderMode(eRenderer_Main);
	SetFocusedViewport(mvViewports[0]);

	mpWEmitters->Reset();
}

//--------------------------------------------------------------------


//--------------------------------------------------------------------

//--------------------------------------------------------------------

//--------------------------------------------------------------------

//--------------------------------------------------------------------

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

bool cParticleEditor::MainMenu_ItemClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	///////////////////////////////////////////////
	// Menu Item "File.New"
	if(apWidget==mpMainMenuNew)
	{
		Command_New();
	}
	///////////////////////////////////////////////
	// Menu Item "Save"
	else if(apWidget==mpMainMenuSave)
	{
		Command_Save();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Save As"
	else if(apWidget==mpMainMenuSaveAs)
	{
		Command_SaveAs();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Open"
	else if(apWidget==mpMainMenuLoad)
	{
		Command_Load();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Exit"
	else if(apWidget==mpMainMenuExit)
	{
		Command_Exit();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Undo / Redo"
	else if(apWidget==mpMainMenuUndo)
	{
		mpActionHandler->Undo();
		((cParticleEditorWorld*)mpEditorWorld)->UpdateParticleSystem();
		SetLayoutNeedsUpdate(true);
	}
	else if(apWidget==mpMainMenuRedo)
	{
		mpActionHandler->Redo();
		((cParticleEditorWorld*)mpEditorWorld)->UpdateParticleSystem();
		SetLayoutNeedsUpdate(true);
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Options"
	else if(apWidget==mpMainMenuOptions)
	{
		mpWindowOptions->SetActive(true);
	}
	///////////////////////////////////////////////
	// Menu Item "View.Room.ShowFloor"
	else if(apWidget==mpMIShowFloor)
	{
		bool bChecked = mpMIShowFloor->IsChecked();
		((cParticleEditorWorld*)mpEditorWorld)->SetShowFloor(!bChecked);
	}
	///////////////////////////////////////////////
	// Menu Item "View.Room.ShowWalls"
	else if(apWidget==mpMIShowWalls)
	{
		bool bChecked = mpMIShowWalls->IsChecked();
		((cParticleEditorWorld*)mpEditorWorld)->SetShowWalls(!bChecked);
	}
	///////////////////////////////////////////////
	// Menu Item "View.BG Color"
	else if(apWidget==mpMISetColor[0] ||
			apWidget==mpMISetColor[1] ||
			apWidget==mpMISetColor[2])
	{
		cColor col[] = { cColor(0,1), cColor(0.5f, 1), cColor(1) };
		int i=0;
		for(;i<3;++i)
			if(apWidget==mpMISetColor[i])
				break;

		((cParticleEditorWorld*)mpEditorWorld)->SetBGColor(col[i]);
	}

	UpdateMenu();
	SyncViewportToolbar();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditor, MainMenu_ItemClick);

//--------------------------------------------------------------------

//--------------------------------------------------------------------

void cParticleEditor::OnNew()
{
	((cParticleEditorWorld*)mpEditorWorld)->AddEmitter();
	mpWEmitters->Update(0);
	mpWEmitters->SelectEntry(0);
	SyncViewportToolbar();
}

//--------------------------------------------------------------------

void cParticleEditor::OnPostWorldLoad()
{
	mpWEmitters->Update(0);
	mpWEmitters->SelectEntry(0);
	SyncViewportToolbar();
}

//--------------------------------------------------------------------

void cParticleEditor::AppSpecificLoad(iXmlDocument* apDoc)
{
	cXmlElement* pXmlSession = apDoc->GetFirstElement("EditorSession");
	if(pXmlSession==NULL) return;

	/*
	///////////////////////////////////////
	// Viewport Config
	cXmlElement* pXmlViewportConfig = pXmlSession->GetFirstElement("ViewportConfig");
	cXmlNodeListIterator it = pXmlViewportConfig->GetChildIterator();
	cXmlElement* pXmlViewport = it.Next()->ToElement();
	mvViewport->Load(pXmlViewport);
*/
	///////////////////////////////////////
	// Global Lighting
}

void cParticleEditor::AppSpecificSave(iXmlDocument* apDoc)
{
	apDoc->SetValue("ParticleSystem");
	//iEditorBase::AppSpecificSave(apDoc);
	/*
	cXmlElement* pXmlSession = apDoc->GetFirstElement("EditorSession");
	if(pXmlSession==NULL)
		pXmlSession = apDoc->CreateChildElement("EditorSession");

	///////////////////////////////////////
	// Viewport Config
	cXmlElement* pXmlViewportConfig = pXmlSession->CreateChildElement("ViewportConfig");
	cXmlElement* pXmlViewport = pXmlViewportConfig->CreateChildElement("Viewport");
	mvViewport->Save(pXmlViewport);
	SetFocusedViewport(mvViewport);
	*/
	///////////////////////////////////////
	// Grid Config
	/*cXmlElement* pXmlGridConfig = pXmlSession->CreateChildElement("GridConfig");
	pXmlGridConfig->SetAttributeBool("Snap", mpGrid->GetSnapToGrid());
	pXmlGridConfig->SetAttributeFloat("Height", mpGrid->GetHeight());
	pXmlGridConfig->SetAttributeFloat("SnapSeparation",mpGrid->GetSnapSeparation());
	pXmlGridConfig->SetAttributeInt("GridPlane", (int)mpGrid->GetPlaneAxis());*/

	///////////////////////////////////////
	// Global lights Config
}

//--------------------------------------------------------------------

void cParticleEditor::UpdateEditMenu()
{
	mpMainMenuUndo->SetEnabled( !mpActionHandler->IsDoneActionsListEmpty());
	mpMainMenuRedo->SetEnabled( !mpActionHandler->IsUndoneActionsListEmpty());
}

//--------------------------------------------------------------------

void cParticleEditor::UpdateMenu()
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	mpMIShowFloor->SetChecked(pWorld->GetShowFloor());
	mpMIShowWalls->SetChecked(pWorld->GetShowWalls());

	cColor col[] = { cColor(0,1), cColor(0.5f, 1), cColor(1) };
	cColor colBG = pWorld->GetBGColor();
	for(int i=0;i<3;++i)
	{
		bool bChecked = colBG==col[i];
		mpMISetColor[i]->SetChecked(bChecked);
	}
}

//--------------------------------------------------------------------

void cParticleEditor::OnInit()
{
	iEntityWrapperType* pType = hplNew(cEntityWrapperTypeParticleEmitter,());

	mpEditorWorld->AddEntityType(pType);
}

//--------------------------------------------------------------------

cWidgetMainMenu* cParticleEditor::CreateMainMenu()
{
	/////////////////////////////////
	// Setup main menu
	cWidgetMenuItem* pItem = NULL;
	cWidgetMenuItem* pSubItem = NULL;

	mpMainMenu = mpSet->CreateWidgetMainMenu();

	// File menu
	pItem = mpMainMenu->AddMenuItem(_W("File"));
	mpMainMenuNew = pItem->AddMenuItem(_W("New"));
	mpMainMenuNew->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	mpMainMenuLoad = pItem->AddMenuItem(_W("Open"));
	mpMainMenuLoad->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	mpMainMenuSave = pItem->AddMenuItem(_W("Save"));
	mpMainMenuSave->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	mpMainMenuSave->AddShortcut(eKeyModifier_Ctrl, eKey_S);

	mpMainMenuSaveAs = pItem->AddMenuItem(_W("Save as"));
	mpMainMenuSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	mpMainMenuRecent = pItem->AddMenuItem(_W("Open Recent"));

	pItem->AddSeparator();

	mpMainMenuExit = pItem->AddMenuItem(_W("Quit"));
	mpMainMenuExit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
#if defined(WIN32)
	mpMainMenuExit->AddShortcut(eKeyModifier_Alt, eKey_F4);
#elif defined(__linux__)
	mpMainMenuExit->AddShortcut(eKeyModifier_Ctrl, eKey_Q);
#elif defined(__APPLE__)
	mpMainMenuExit->AddShortcut(eKeyModifier_Ctrl, eKey_Q);
#endif
    
	// Edit menu
	pItem = mpMainMenu->AddMenuItem(_W("Edit"));
	mpMainMenuUndo =  pItem->AddMenuItem(_W("Undo"));
	mpMainMenuUndo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	mpMainMenuUndo->AddShortcut(eKeyModifier_Ctrl, eKey_Z);
	mpMainMenuRedo = pItem->AddMenuItem(_W("Redo"));
	mpMainMenuRedo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	mpMainMenuRedo->AddShortcut(eKeyModifier_Ctrl, eKey_Y);
	pItem->AddSeparator();
	mpMainMenuOptions = pItem->AddMenuItem(_W("Options"));
	mpMainMenuOptions->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	// View Menu
	tWString sColors[] = { _W("Black"),_W("Grey"), _W("White") };
	pItem = mpMainMenu->AddMenuItem(_W("View"));
	pSubItem = pItem->AddMenuItem(_W("Room"));
	mpMIShowFloor = pSubItem->AddMenuItem(_W("Show floor"));
	mpMIShowFloor->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	mpMIShowWalls = pSubItem->AddMenuItem(_W("Show walls"));
	mpMIShowWalls->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	pSubItem = pItem->AddMenuItem(_W("BG Color"));
	for(int i=0;i<3;++i)
	{
		mpMISetColor[i] = pSubItem->AddMenuItem(sColors[i]);
		mpMISetColor[i]->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	}

	return mpMainMenu;

}

void cParticleEditor::SetUpWindowAreas()
{
	float fTop = mfTopOffset + mpMainMenu->GetSize().y + 3;
	const float kVPBarH = 34.0f;
	if(mbToolhubManaged)
	{
		SetLayoutVec3f(eLayoutVec3_ViewportAreaPos, cVector3f(516, fTop + kVPBarH + 2.0f, 1));
		float fW = mvScreenSize.x - 520;
		float fH = mvScreenSize.y - (fTop + kVPBarH + 2.0f) - 6;
		SetLayoutVec2f(eLayoutVec2_ViewportAreaSize, cVector2f(fW > 320 ? fW : 320, fH > 260 ? fH : 260));
	}
	else
	{
		SetLayoutVec3f(eLayoutVec3_ViewportAreaPos, cVector3f(512, fTop + kVPBarH + 2.0f, 1));
		SetLayoutVec2f(eLayoutVec2_ViewportAreaSize, cVector2f(512, 512 - kVPBarH));
	}
}

void cParticleEditor::CreateViewports()
{
	///////////////////////////////////
	// Viewport Setup
	cEditorWindowViewport* pViewport = hplNew(cEditorWindowViewport,(this, mpFrameBuffer, false));
	pViewport->Init();

	cVector2l vFBSize = mpFrameBuffer ? mpFrameBuffer->GetSize() : GetLayoutVec2l(eLayoutVec2_ViewportAreaSize);
	pViewport->SetEngineViewportPositionAndSize(0, vFBSize);
	
	pViewport->SetNormalPosition(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos));
	pViewport->SetNormalSize(mbToolhubManaged ? GetLayoutVec2f(eLayoutVec2_ViewportAreaSize)
											  : (GetLayoutVec2f(eLayoutVec2_ViewportAreaSize) + cVector2f(0,200)));
	pViewport->SetEngineViewportNormalPosition(cVector2l(0));
	pViewport->SetEngineViewportNormalSize(vFBSize);

	pViewport->SetActive(true);
	pViewport->SetDrawDebug(false);

	pViewport->GetVCamera()->LockToGrid(false);
	
	AddWindow(pViewport);

	mvViewports.push_back(pViewport);
}

void cParticleEditor::ResizeViewports()
{
	if(mvViewports.empty() || mpFrameBuffer == NULL)
		return;

	cEditorWindowViewport* pViewport = mvViewports[0];
	cVector2l vFBSize = mpFrameBuffer->GetSize();
	pViewport->SetFrameBuffer(mpFrameBuffer);
	pViewport->SetNormalPosition(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos));
	pViewport->SetNormalSize(GetLayoutVec2f(eLayoutVec2_ViewportAreaSize));
	pViewport->SetEngineViewportNormalPosition(cVector2l(0));
	pViewport->SetEngineViewportNormalSize(vFBSize);
	pViewport->SetEnlarged(false);
	pViewport->SetViewportActive(mbEditorActive);
}

void cParticleEditor::OnResizeLayout()
{
	// Keep emitter list, params panel, and viewport playback bar sized cleanly
	if(mpWEmitters)
		mpWEmitters->UpdateLayoutForScreenSize();
	LayoutViewportToolbar();
}

void cParticleEditor::CreateViewportToolbar()
{
	if(mpVPBarFrame != NULL || mpSet == NULL) return;

	mpVPBarFrame = mpSet->CreateWidgetFrame(cVector3f(516, 29.0f, 2.0f), cVector2f(600, 34), true, mpBGFrame);
	mpVPBarFrame->SetDrawBackground(true);

	auto SetBtnIcon = [&](cWidgetButton* apBtn, const char* asName)
	{
		if(apBtn == NULL || mpEngine == NULL) return;
		if(cGuiGfxElement* pGfx = cToolhubTheme::LoadHiDpiIcon(mpEngine, asName, cVector2f(13.0f, 13.0f)))
			apBtn->SetImage(pGfx, false);
	};

	float fX = 5.0f;
	const float fY = 5.0f;
	const float fH = 24.0f;

	mpBtnReplay = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(62, fH), _W("Replay"), mpVPBarFrame, false);
	SetBtnIcon(mpBtnReplay, "ui_reload");
	mpBtnReplay->SetToolTip(_W("Restart particle system from t=0 (Space)"));
	mpBtnReplay->SetToolTipEnabled(true);
	mpBtnReplay->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 65.0f;

	mpBtnPause = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(54, fH), _W("Pause"), mpVPBarFrame, true);
	mpBtnPause->SetToolTip(_W("Freeze / Resume particles in mid-air"));
	mpBtnPause->SetToolTipEnabled(true);
	mpBtnPause->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 58.0f;

	static const wchar_t* kSpeedLbls[4] = { L".25x", L".5x", L"1x", L"2x" };
	static const float kSpeedWidths[4]  = { 34.0f, 30.0f, 26.0f, 26.0f };
	for(int i = 0; i < 4; ++i)
	{
		mpBtnSpeed[i] = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(kSpeedWidths[i], fH), kSpeedLbls[i], mpVPBarFrame, true);
		mpBtnSpeed[i]->SetUserValue(i);
		mpBtnSpeed[i]->SetToolTip(_W("Simulation playback speed"));
		mpBtnSpeed[i]->SetToolTipEnabled(true);
		mpBtnSpeed[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
		fX += kSpeedWidths[i] + 2.0f;
	}
	fX += 6.0f;

	mpBtnFloor = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(42, fH), _W("Floor"), mpVPBarFrame, true);
	mpBtnFloor->SetToolTip(_W("Toggle preview floor plane (for bounce/collision testing)"));
	mpBtnFloor->SetToolTipEnabled(true);
	mpBtnFloor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 44.0f;

	mpBtnWalls = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(42, fH), _W("Walls"), mpVPBarFrame, true);
	mpBtnWalls->SetToolTip(_W("Toggle preview room walls"));
	mpBtnWalls->SetToolTipEnabled(true);
	mpBtnWalls->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 44.0f;

	mpBtnLight = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(42, fH), _W("Light"), mpVPBarFrame, true);
	mpBtnLight->SetToolTip(_W("Toggle studio preview lighting (makes non-additive smoke/dust visible)"));
	mpBtnLight->SetToolTipEnabled(true);
	mpBtnLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 44.0f;

	mpBtnOrbit = mpSet->CreateWidgetButton(cVector3f(fX, fY, 1.0f), cVector2f(42, fH), _W("Orbit"), mpVPBarFrame, true);
	mpBtnOrbit->SetToolTip(_W("Orbit emitter in a circle to preview moving trails & World vs Local coords"));
	mpBtnOrbit->SetToolTipEnabled(true);
	mpBtnOrbit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(VPBar_ButtonPressed));
	fX += 46.0f;

	mpLblBG = mpSet->CreateWidgetLabel(cVector3f(fX, 9.0f, 1.0f), cVector2f(22, 16), _W("BG:"), mpVPBarFrame);
	mpLblBG->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fX += 22.0f;

	mpBGColorSwatch = mpSet->CreateWidgetFrame(cVector3f(fX, 7.0f, 1.0f), cVector2f(24, 20), true, mpVPBarFrame);
	mpBGColorSwatch->SetDrawBackground(true);
	mpBGColorSwatch->SetToolTip(_W("Click to pick custom viewport background color"));
	mpBGColorSwatch->SetToolTipEnabled(true);
	mpBGColorSwatch->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(VPBar_BGSwatchClicked));
	fX += 28.0f;

	mpLblStats = mpSet->CreateWidgetLabel(cVector3f(fX, 9.0f, 1.0f), cVector2f(140, 16), _W("Particles: 0"), mpVPBarFrame);
	mpLblStats->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpLblStats->SetTextAlign(eFontAlign_Right);

	LayoutViewportToolbar();
	SyncViewportToolbar();
}

void cParticleEditor::LayoutViewportToolbar()
{
	if(mpVPBarFrame == NULL) return;

	// mpVPBarFrame is a child of mpBGFrame (which already sits at y = mfTopOffset), so use local Y directly!
	float fTop = (mpMainMenu ? mpMainMenu->GetSize().y : 26.0f) + 3.0f;
	float fBarX = mbToolhubManaged ? 516.0f : 512.0f;
	float fBarW = mbToolhubManaged ? cMath::Max(320.0f, mvScreenSize.x - 520.0f) : 512.0f;
	mpVPBarFrame->SetPosition(cVector3f(fBarX, fTop, 2.0f));
	mpVPBarFrame->SetSize(cVector2f(fBarW, 34.0f));

	const cToolhubThemePalette& pal = cToolhubTheme::GetActivePalette();
	mpVPBarFrame->SetBackGroundColor(pal.mHeaderBar);
	if(mpLblBG) mpLblBG->SetDefaultFontColor(pal.mTextMuted);
	if(mpLblStats) mpLblStats->SetDefaultFontColor(pal.mAccentBright);

	if(mpLblStats && mpBGColorSwatch)
	{
		float fRightEdge = mpBGColorSwatch->GetLocalPosition().x + mpBGColorSwatch->GetSize().x + 8.0f;
		float fAvail = fBarW - fRightEdge - 8.0f;
		if(fAvail >= 72.0f)
		{
			mpLblStats->SetVisible(true);
			mpLblStats->SetPosition(cVector3f(fRightEdge, 9.0f, 1.0f));
			mpLblStats->SetSize(cVector2f(fAvail, 16.0f));
		}
		else
		{
			mpLblStats->SetVisible(false);
		}
	}
}

void cParticleEditor::SyncViewportToolbar()
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	if(pWorld == NULL || mpVPBarFrame == NULL) return;

	if(mpBtnPause)
	{
		bool bP = pWorld->GetPaused();
		mpBtnPause->SetPressed(bP, false);
		mpBtnPause->SetText(bP ? _W("Resume") : _W("Pause"));
	}

	static const float kSpeeds[4] = { 0.25f, 0.5f, 1.0f, 2.0f };
	float fSpd = pWorld->GetSimSpeed();
	for(int i = 0; i < 4; ++i)
	{
		if(mpBtnSpeed[i])
			mpBtnSpeed[i]->SetPressed(cMath::Abs(fSpd - kSpeeds[i]) < 0.05f, false);
	}

	if(mpBtnFloor) mpBtnFloor->SetPressed(pWorld->GetShowFloor(), false);
	if(mpBtnWalls) mpBtnWalls->SetPressed(pWorld->GetShowWalls(), false);
	if(mpBtnLight) mpBtnLight->SetPressed(pWorld->GetShowPreviewLight(), false);
	if(mpBtnOrbit) mpBtnOrbit->SetPressed(pWorld->GetOrbitMotion(), false);
	if(mpBGColorSwatch) mpBGColorSwatch->SetBackGroundColor(pWorld->GetBGColor());
}

bool cParticleEditor::VPBar_ButtonPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	if(pWorld == NULL) return true;

	if(apWidget == mpBtnReplay)
	{
		pWorld->RestartParticleSystem();
	}
	else if(apWidget == mpBtnPause)
	{
		pWorld->SetPaused(!pWorld->GetPaused());
	}
	else if(apWidget == mpBtnFloor)
	{
		pWorld->SetShowFloor(!pWorld->GetShowFloor());
	}
	else if(apWidget == mpBtnWalls)
	{
		pWorld->SetShowWalls(!pWorld->GetShowWalls());
	}
	else if(apWidget == mpBtnLight)
	{
		pWorld->SetShowPreviewLight(!pWorld->GetShowPreviewLight());
	}
	else if(apWidget == mpBtnOrbit)
	{
		pWorld->SetOrbitMotion(!pWorld->GetOrbitMotion());
	}
	else
	{
		static const float kSpeeds[4] = { 0.25f, 0.5f, 1.0f, 2.0f };
		for(int i = 0; i < 4; ++i)
		{
			if(apWidget == mpBtnSpeed[i])
			{
				pWorld->SetSimSpeed(kSpeeds[i]);
				break;
			}
		}
	}

	UpdateMenu();
	SyncViewportToolbar();
	if(mpSet) mpSet->SetFocusedWidget(NULL);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditor, VPBar_ButtonPressed);

bool cParticleEditor::VPBar_BGSwatchClicked(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	if(pWorld == NULL || mpSet == NULL) return true;

	mBGColorPicker = pWorld->GetBGColor();
	mBGColorPicker.a = 1.0f;
	cVector2f vScreen = mpSet->GetVirtualSize();
	cVector3f vPos = apWidget->GetGlobalPosition() + cVector3f(-160.0f, 28.0f, 30.0f);
	vPos.x = cMath::Clamp(vPos.x, 8.0f, cMath::Max(8.0f, vScreen.x - 438.0f));
	vPos.y = cMath::Clamp(vPos.y, 8.0f, cMath::Max(8.0f, vScreen.y - 388.0f));
	mpSet->CreatePopUpColorPicker(&mBGColorPicker, vPos, this, kGuiCallback(BGColorPicker_Callback));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditor, VPBar_BGSwatchClicked);

bool cParticleEditor::BGColorPicker_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	if(pWorld)
	{
		mBGColorPicker.a = 1.0f;
		pWorld->SetBGColor(mBGColorPicker);
		UpdateMenu();
		SyncViewportToolbar();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cParticleEditor, BGColorPicker_Callback);

void cParticleEditor::OnInitLayout()
{
	mpWindowOptions = hplNew(cEditorWindowOptions,(this));
	mpWindowOptions->Init();
	mpWindowOptions->SetActive(false);
	AddWindow(mpWindowOptions);

	mpWEmitters = hplNew(cParticleEditorWindowEmitters,(this));
	mpWEmitters->Init();
	mpWEmitters->SetActive(true);
	AddWindow(mpWEmitters);

	CreateViewportToolbar();
	UpdateMenu();
}

//--------------------------------------------------------------------

void cParticleEditor::OnSetUpDirectories()
{
}

//--------------------------------------------------------------------

void cParticleEditor::OnUpdate(float afTimeStep)
{
	cParticleEditorWorld* pWorld = (cParticleEditorWorld*)mpEditorWorld;
	if(pWorld == NULL) return;

	pWorld->StepSimulation(afTimeStep);

	// Spacebar = instant Replay when active and not typing in a text box or using a popup (like Color Picker)
	if(mbEditorActive && mpEngine && mpSet && !GetFlags(eEditorFlag_PopUpActive) && !mpSet->PopUpIsActive())
	{
		iWidget* pFoc = mpSet->GetFocusedWidget();
		bool bTyping = (pFoc != NULL && pFoc->GetType() == eWidgetType_TextBox);
		bool bSpace = mpEngine->GetInput()->GetKeyboard()->KeyIsDown(eKey_Space);
		if(bSpace && !mbSpaceWasDown && !bTyping)
		{
			pWorld->RestartParticleSystem();
			SyncViewportToolbar();
		}
		mbSpaceWasDown = bSpace;
	}
	else
	{
		mbSpaceWasDown = false;
	}

	// Update live active particle counter ~6 times/sec
	mfStatsTimer += afTimeStep;
	if(mfStatsTimer >= 0.16f)
	{
		mfStatsTimer = 0.0f;
		if(mpLblStats && mpLblStats->IsVisible())
		{
			int lP = pWorld->GetActiveParticleCount();
			int lE = (int)pWorld->GetEntities().size();
			char buf[64];
			snprintf(buf, sizeof(buf), "Particles: %d  (%d em)", lP, lE);
			mpLblStats->SetText(cString::To16Char(buf));
		}
		if(mpBGColorSwatch)
			mpBGColorSwatch->SetBackGroundColor(pWorld->GetBGColor());
	}
}

//--------------------------------------------------------------------

void cParticleEditor::OnPostUpdateLayout()
{
	///////////////////////////////////////
	// Update Title Bar
	tString sTitlebarFilename;

	if(msSaveFilename ==_W(""))
		sTitlebarFilename = "Unnamed Particle System ";
	else
		sTitlebarFilename = cString::To8Char(cString::GetFileNameW(msSaveFilename));

	tString sModified = mpEditorWorld->IsModified()?"(modified)":"";

	SetWindowCaptionSafe(sTitlebarFilename + sModified + " - " + msCaption);

	///////////////////////////////////////
	// Update Recent Files
	mpMainMenuRecent->ClearMenuItems();
	mpMainMenuRecent->SetEnabled(mlstRecentFiles.empty()==false);
	for(tWStringListIt it=mlstRecentFiles.begin(); it!=mlstRecentFiles.end();++it)
	{
		tWString sRecent = *it;

		if(sRecent==_W(""))
			break;
		
		if(cPlatform::FileExists(sRecent))
		{
			cWidgetMenuItem* pItem = mpMainMenuRecent->AddMenuItem(sRecent);
			pItem->AddCallback(eGuiMessage_ButtonPressed,this, kGuiCallback(RecentFileCallback));
		}
	}
	UpdateEditMenu();
}

//--------------------------------------------------------------------

void cParticleEditor::OnInitInput()
{
	/////////////////////////////////////////////////////////
	// Set up Special input keys
	cInput* pInput = mpEngine->GetInput();
	if(pInput->GetAction("ViewMode") == NULL)
	{
		cAction *pAction = pInput->CreateAction("ViewMode",-1);
		pAction->AddKey(eKey_LeftAlt);
#if defined(__linux__)
		pAction->AddKey(eKey_LeftSuper);
		pAction->AddKey(eKey_Z);
#endif
	}
	if(pInput->GetAction("SelectToolActive") == NULL)
		pInput->CreateAction("SelectToolActive",-1)->AddKey(eKey_LeftShift);
	if(pInput->GetAction("AddToCurrentSelection") == NULL)
		pInput->CreateAction("AddToCurrentSelection",-1)->AddKey(eKey_LeftCtrl);
}

//--------------------------------------------------------------------

void cParticleEditor::OnLoadConfig()
{
	//////////////////////////////////////////////////////////////
	// Set up loading stuff that is specific to this editor, 
	// and stuff like log filename (this is done pre engine creation)
	tWString sConfigFile = GetHomeDir() + _W("ParticleEditor.cfg");

	mpLocalConfig = hplNew(cConfigFile, ( sConfigFile));
	mpLocalConfig->Load();

	SetSettingValue("ScreenWidth", mpLocalConfig->GetString("Screen","Width","1024"));
	SetSettingValue("ScreenHeight", mpLocalConfig->GetString("Screen","Height","768"));
	SetSettingValue("FullScreen", mpLocalConfig->GetString("Screen","Fullscreen","false"));

	 // Set Input config
	SetSettingValue("TumbleFactor", mpLocalConfig->GetString("Input", "TumbleSpeed", "0.005"));
	SetSettingValue("TrackFactor", mpLocalConfig->GetString("Input", "TrackFactor", "0.01"));
	SetSettingValue("ZoomFactor", mpLocalConfig->GetString("Input", "ZoomFactor", "0.001"));
	SetSettingValue("MouseWheelZoom", mpLocalConfig->GetString("Input", "MouseWheelZoom", "0.1"));

	SetSettingValue("RotateSnap", mpLocalConfig->GetString("Options","RotateSnap", cString::ToString(kPi2f/3)));
	SetSettingValue("ScaleSnap",  mpLocalConfig->GetString("Options","ScaleSnap", "0.5"));

	mpActionHandler->SetMaxUndoSize(mpLocalConfig->GetInt("Options","UndoStackSize", 10));

	/////////////////////////////////
	// Recent files setup
	for(int i=0;i<10;++i)
	{
		tWString sRecent = mpLocalConfig->GetStringW("RecentUsedFiles", "RecentFile" + cString::ToString(i+1), _W(""));

		if(sRecent==_W(""))
			break;

		if(cPlatform::FileExists(sRecent))
		{
			tWStringListIt itFoundString = find(mlstRecentFiles.begin(),mlstRecentFiles.end(), sRecent);
			if(itFoundString==mlstRecentFiles.end())
				mlstRecentFiles.push_back(sRecent);
		}
	}

	// Window caption
	msCaption = "HPL Particle Editor";
	
	if(mbToolhubManaged == false)
		SetLogFile(GetHomeDir() + _W("ParticleEditor.log"));

	msLastLoadPath = mpLocalConfig->GetStringW("Directories", "LastUsedPath", GetMainLookUpDir(eDir_Particles));
	if(msLastLoadPath==_W(""))
		msLastLoadPath = GetMainLookUpDir(eDir_Particles);
}

//--------------------------------------------------------------------

void cParticleEditor::OnSaveConfig()
{
	mpLocalConfig->SetString("Screen","Width", GetSetting("ScreenWidth"));
	mpLocalConfig->SetString("Screen","Height", GetSetting("ScreenHeight"));
	mpLocalConfig->SetString("Screen","Fullscreen", GetSetting("Fullscreen"));

	mpLocalConfig->SetString("Input", "TumbleFactor", GetSetting("TumbleFactor"));
	mpLocalConfig->SetString("Input", "TrackFactor", GetSetting("TrackFactor"));
	mpLocalConfig->SetString("Input", "ZoomFactor", GetSetting("ZoomFactor"));
	mpLocalConfig->SetString("Input", "MouseWheelZoom", GetSetting("MouseWheelZoom"));

	mpLocalConfig->SetString("Options", "RotateSnap", GetSetting("RotateSnap"));
	mpLocalConfig->SetString("Options", "ScaleSnap", GetSetting("ScaleSnap"));


	mpLocalConfig->SetInt("Options","UndoStackSize",(int)mpActionHandler->GetMaxUndoSize());

	// Save recent file names
	int i=0;
	for(tWStringListIt it=mlstRecentFiles.begin(); it!=mlstRecentFiles.end();++it)
	{
		tWString sRecent = *it;

		if(sRecent==_W(""))
			break;
		
		if(cPlatform::FileExists(sRecent))
		{
			mpLocalConfig->SetString("RecentUsedFiles", "RecentFile" + cString::ToString(++i), cString::To8Char(sRecent));
		}
	}
	// Save last used path
	mpLocalConfig->SetString("Directories", "LastUsedPath", (const tString&)cString::To8Char(msLastLoadPath));

	mpLocalConfig->Save();
	hplDelete(mpLocalConfig);
}

//--------------------------------------------------------------------

iEditorWorld* cParticleEditor::CreateSpecificWorld()
{
	return hplNew( cParticleEditorWorld, (this));
}
