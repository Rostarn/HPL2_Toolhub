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

#include "LevelEditor.h"

#include "../common/DirectoryHandler.h"

#include "../common/EditorActionHandler.h"
#include "../common/EditorActionMisc.h"

#include "../common/EditorEditModeStaticObjects.h"
#include "../common/EditorEditModeEntities.h"
#include "../common/EditorEditModeSelect.h"
#include "../common/EditorEditModeLights.h"
#include "../common/EditorEditModeAreas.h"
#include "../common/EditorEditModeBillboards.h"
#include "../common/EditorEditModeSounds.h"
#include "../common/EditorEditModeParticleSystems.h"
#include "../common/EditorEditModePrimitive.h"
#include "../common/EditorEditModeDecals.h"
#include "../common/EditorEditModeFogAreas.h"
#include "../common/EditorEditModeCombine.h"

#include "../common/EditorWindowFactory.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EditorWindowStaticObjects.h"
#include "../common/EditorWindowSelect.h"
#include "../common/EditorWindowEntitySearch.h"
#include "../common/EditorWindowTextureBrowser.h"
#include "../common/EditorWindowOptions.h"
#include "../common/EditorWindowLowerToolbar.h"
#include "../common/EditorKeybindings.h"
#include "../common/EditorWindowEditModeSidebar.h"


#include "../common/EditorGrid.h"
#include "../common/EditorClipPlane.h"
#include "../common/EditorSelection.h"

#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperCompoundObject.h"
#include "../common/EditorActionCompoundObject.h"
#include "../common/EditorHelper.h"
#include "../common/EditorUserClassDefinitionManager.h"

#include "../common/EngineEntity.h"

#include "LevelEditorWindowGroup.h"
#include "LevelEditorWindowLevelSettings.h"
#include "LevelEditorWindowReplaceAsset.h"
#include "../common/EditorWindowObjectBrowser.h"
#include "LevelEditorWindowMapDoctor.h"
#include "LevelEditorWindowPatrolDesigner.h"
#include "LevelEditorWorld.h"
#include "LevelEditorActions.h"

#include <algorithm>


unsigned int cLevelEditorGroup::mlGroupCounter = 1;

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// GROUP
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

cLevelEditorGroup::cLevelEditorGroup()
{
}

//--------------------------------------------------------------------

cLevelEditorGroup::cLevelEditorGroup(cLevelEditor* apEditor, unsigned int alID,const tString& asName)
{
	mpEditor = apEditor;
	mlID = alID;
	msName = asName;
}

//--------------------------------------------------------------------

void cLevelEditorGroup::SetVisibility(bool abX)
{
	mbVisibility = abX;

	tIntList lstEntityIDs;
	tEntityWrapperMapIt it = mpEditor->GetEditorWorld()->GetEntities().begin();

	for(;it!=mpEditor->GetEditorWorld()->GetEntities().end();++it)
	{
		iEntityWrapper* pEnt = it->second;
		cLevelEditorEntityExtData* pData = (cLevelEditorEntityExtData*)pEnt->GetEntityExtData();
        
		if(pData->mlGroupID==mlID)
			pEnt->SetVisible(abX);
	}
}

//--------------------------------------------------------------------
//--------------------------------------------------------------------
///////////////////////////////////////////////////////////////////////
// LEVEL EDITOR
///////////////////////////////////////////////////////////////////////
//--------------------------------------------------------------------
//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

cLevelEditor::cLevelEditor() : iEditorBase(_W("Maps"), _W("*.map"))
{
	mpMainMenuSnapToFloor = NULL;
	mpMainMenuReplaceAsset = NULL;
	mpMainMenuMapDoctor = NULL;
	mpMainMenuPatrolDesigner = NULL;
	mpMainMenuSoundDesigner = NULL;
	mpMainMenuFullbright = NULL;
	mpMainMenuPlayDev = NULL;
	mpWindowMapDoctor = NULL;
	mpWindowPatrolDesigner = NULL;
	mpBtnSidebarGridView = NULL;
	mpBtnSidebarPlayDev = NULL;
	mpBtnQuickGridArrow = NULL;
	mpQuickGridPopup = NULL;
	mpQuickGridPlane = NULL;
	mpQuickGridSnap = NULL;
	for(int i = 0; i < 4; ++i) mvQuickGridChips[i] = NULL;
	mpQuickGridHeight = NULL;
	mpQuickGridSnapSep = NULL;
	mbQuickGridSyncing = false;
}

cLevelEditor::~cLevelEditor()
{
	OnSaveConfig();
}

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

void cLevelEditor::AppSpecificReset()
{
	///////////////////////////////////////
	// Clear state
	// This sets select as the current edit mode.
	SetCurrentEditMode(GetEditMode("Select"));

	///////////////////////////////////////
	// Viewport Config
	// Reset all view ports to their presets
	for(int i=0;i<4;++i)
	{
		mvViewports[i]->SetPreset( (eEditorWindowViewportPreset)i ) ;
	}

	///////////////////////////////////////
	// Groups
	// Remove all previously created groups and create a "None" group. 
    mmapGroups.clear();
	cLevelEditorGroup group(this,0,"None");
	group.SetVisibility(true);
	mmapGroups.insert(pair<unsigned int, cLevelEditorGroup>(0,group));

	// Clear Map Doctor & Patrol Designer state so stale routes/entity IDs never leak across map loads
	if(mpWindowMapDoctor)
		mpWindowMapDoctor->Reset();
	if(mpWindowPatrolDesigner)
		mpWindowPatrolDesigner->Reset();
}

//--------------------------------------------------------------------

void cLevelEditor::LookAtEntity(int alEntityID)
{
	iEntityWrapper* pEntity = mpEditorWorld->GetEntity(alEntityID);

	if(pEntity==NULL)
		return;

	for(int i=0;i<4;++i)
	{
		mvViewports[i]->LookAtEntity(pEntity);
	}
}

//--------------------------------------------------------------------

void cLevelEditor::Command_Import()
{
	ShowLoadFilePicker(mvLoadFilenames, msLastImportPath, 
						this, kGuiCallback(ImportFileCallback), 
						_W("Exported objects"), tWStringList(1, _W("*.expobj")));
}

//--------------------------------------------------------------------

void cLevelEditor::Command_Export()
{
	SetFlags(eEditorFlag_PopUpActive, true);

	cGuiPopUpFilePicker* pPicker = mpSet->CreatePopUpSaveFilePicker(msLastImportFile, _W("Exported objects"), 
																	_W("*.expobj"), msLastSavePath, 
																	false, this, kGuiCallback(ExportFileCallback));
	pPicker->AddOnDestroyCallback(this, kGuiCallback(PopUpCloseCallback));
}

//--------------------------------------------------------------------

void cLevelEditor::AddGroup(unsigned int alID, const tString& asName)
{
	cLevelEditorGroup group(this,alID,asName);
	group.SetVisibility(true);

	mmapGroups.insert(pair<unsigned int, cLevelEditorGroup>(alID,group));
}

//--------------------------------------------------------------------

cLevelEditorGroup& cLevelEditor::GetGroup(unsigned int alID)
{
	return mmapGroups[alID];
}

//--------------------------------------------------------------------

void cLevelEditor::RemoveGroup(unsigned int alID)
{
	mmapGroups.erase(alID);
}

//--------------------------------------------------------------------

void cLevelEditor::ShowReplaceAssetWindow()
{
	cLevelEditorWindowReplaceAsset* pWindow = hplNew(cLevelEditorWindowReplaceAsset, (this));
	pWindow->Init();
	pWindow->SetActive(true);
	AddWindow(pWindow);
}

//--------------------------------------------------------------------

void cLevelEditor::ShowMapDoctorWindow()
{
	if(mpWindowMapDoctor == NULL)
	{
		mpWindowMapDoctor = hplNew(cLevelEditorWindowMapDoctor, (this));
		mpWindowMapDoctor->Init();
		AddWindow(mpWindowMapDoctor);
	}
	mpWindowMapDoctor->SetActive(true);
}

//--------------------------------------------------------------------

void cLevelEditor::ShowPatrolDesignerWindow()
{
	if(mpWindowPatrolDesigner == NULL)
	{
		mpWindowPatrolDesigner = hplNew(cLevelEditorWindowPatrolDesigner, (this));
		mpWindowPatrolDesigner->Init();
		AddWindow(mpWindowPatrolDesigner);
	}
	mpWindowPatrolDesigner->SetActive(true);
}

//--------------------------------------------------------------------

bool cLevelEditor::InterceptViewportMouseDown(cEditorWindowViewport* apViewport, int alButtons)
{
	if(mpWindowPatrolDesigner && mpWindowPatrolDesigner->IsPlacingWaypoints())
		return mpWindowPatrolDesigner->HandleViewportMouseDown(apViewport, alButtons);
	return false;
}

//--------------------------------------------------------------------

bool cLevelEditor::InterceptEscapeKey()
{
	if(mpWindowPatrolDesigner && mpWindowPatrolDesigner->IsPlacingWaypoints())
	{
		mpWindowPatrolDesigner->StopPlacingWaypoints();
		return true;
	}
	if(mpQuickGridPopup && mpQuickGridPopup->IsVisible())
	{
		mpQuickGridPopup->SetVisible(false);
		mpQuickGridPopup->SetEnabled(false);
		if(mpBtnQuickGridArrow)
		{
			mpBtnQuickGridArrow->SetPressed(false, false);
			mpBtnQuickGridArrow->SetText(_W("^"));
		}
		return true;
	}
	return false;
}

//--------------------------------------------------------------------

void cLevelEditor::DrawCustomOverlays(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{
	if(mpWindowPatrolDesigner && mpWindowPatrolDesigner->ShouldDrawOverlay())
		mpWindowPatrolDesigner->DrawViewportOverlay(apViewport, apFunctions);
}

//--------------------------------------------------------------------

void cLevelEditor::OnAssetPacksChanged()
{
	iEditorEditMode* pStaticMode = GetEditMode("Static Objects");
	if(pStaticMode && pStaticMode->GetEditorWindow())
		static_cast<cEditorWindowObjectBrowser*>(pStaticMode->GetEditorWindow())->RefreshForAssetPacks();

	iEditorEditMode* pEntMode = GetEditMode("Entities");
	if(pEntMode && pEntMode->GetEditorWindow())
		static_cast<cEditorWindowObjectBrowser*>(pEntMode->GetEditorWindow())->RefreshForAssetPacks();
}

//--------------------------------------------------------------------

void cLevelEditor::SetUpClassDefinitions(cEditorUserClassDefinitionManager* apManager)
{
	apManager->RegisterDefFilename(eUserClassDefinition_Entity, "EntityTypes.cfg", eEditorVarCategory_Instance|eEditorVarCategory_EditorSetup);
	apManager->RegisterDefFilename(eUserClassDefinition_Area, "AreaTypes.cfg", eEditorVarCategory_Instance|eEditorVarCategory_EditorSetup);
}

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

bool cLevelEditor::MainMenu_ItemClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	////////////////////////////////
	// Update Delete, Clone and Compound menu items
	if(mpCurrentEditMode==GetEditMode("Select"))
	{
		cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*) mpCurrentEditMode;

		tIntList lstEntityIDs = mpSelection->GetEntityIDs();

		if(apWidget==mpMainMenuDelete)
			AddAction(pEditMode->CreateDeleteEntitiesAction(lstEntityIDs));
		else if(apWidget==mpMainMenuClone)
			AddAction(pEditMode->CreateCloneEntitiesAction(lstEntityIDs));
		else if(apWidget==mpMainMenuCompound)
		{
			if(mpSelection->GetNumEntities()==1 && mpSelection->GetEntities().front()->GetTypeID()==eEditorEntityType_Compound)
			{
				cEntityWrapperCompoundObject* pObj = (cEntityWrapperCompoundObject*)mpSelection->GetEntities().front();
				tIntList lstSubEntityIDs;
				cEditorHelper::GetIDsFromEntityList(pObj->GetComponents(), lstSubEntityIDs);
				AddAction(hplNew(cEditorActionCompoundObjectRemoveEntities,(mpEditorWorld,lstSubEntityIDs)));
			}
			else
                AddAction(pEditMode->CreateCompoundObjectAction());
		}
		else if(apWidget==mpMainMenuSnapToFloor)
		{
			AddAction(pEditMode->CreateSnapToSurfaceAction(lstEntityIDs));
		}
	}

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
	// Menu Item "File.Import"
	else if(apWidget==mpMainMenuImport)
	{
		Command_Import();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Export"
	else if(apWidget==mpMainMenuExport)
	{
		Command_Export();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Exit"
	else if(apWidget==mpMainMenuPlayDev)
	{
		if(GetToolhubHost() == NULL) return true;
		const tWString& sMapPath = GetSaveFilename();
		if(sMapPath.empty() || !cPlatform::FileExists(sMapPath))
		{
			ShowMessageBox(_W("Play in Dev Mode"),
				_W("Please save your map first (Ctrl+S) before launching Dev Mode!"),
				_W("OK"), _W(""), NULL, NULL);
			return true;
		}
		if(HasUnsavedChanges())
			Save();
		tWString sErr;
		if(!GetToolhubHost()->LaunchMapInDevMode(GetSaveFilename(), &sErr))
		{
			if(sErr.empty()) sErr = _W("Could not launch Amnesia Dev Mode for this map.");
			ShowMessageBox(_W("Dev Mode Launch Failed"), sErr, _W("OK"), _W(""), NULL, NULL);
		}
	}
	else if(apWidget==mpMainMenuExit)
	{
		Command_Exit();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Entity Search"
	else if(apWidget==mpMainMenuSearch)
	{
		mpWindowSearch->SetActive(true);
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Find & Replace Asset"
	else if(apWidget==mpMainMenuReplaceAsset)
	{
		ShowReplaceAssetWindow();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Map Doctor"
	else if(apWidget==mpMainMenuMapDoctor)
	{
		ShowMapDoctorWindow();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Patrol Path Designer"
	else if(apWidget==mpMainMenuPatrolDesigner)
	{
		ShowPatrolDesignerWindow();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Sound Designer"
	else if(apWidget==mpMainMenuSoundDesigner)
	{
		ShowSoundDesigner();
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Fullbright Builder Mode"
	else if(apWidget==mpMainMenuFullbright)
	{
		if(mpEditorWorld)
			mpEditorWorld->SetFullbrightMode(!mpEditorWorld->GetFullbrightMode());
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Group Window"
	else if(apWidget==mpMainMenuGroup)
	{
		mpWindowGroup = hplNew( cLevelEditorWindowGroup, (this));
		mpWindowGroup->Init();
		mpWindowGroup->SetActive(true);
		AddWindow(mpWindowGroup);
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Level settings"
	else if(apWidget==mpMainMenuLevelSettings)
	{
		iEditorWindow* pWindow = hplNew(cLevelEditorWindowLevelSettings,(this));
		pWindow->Init();
		pWindow->SetActive(true);
		AddWindow(pWindow);
	}
	///////////////////////////////////////////////
	// Menu Item "Edit.Options"
	else if(apWidget==mpMainMenuOptions)
	{
		mpWindowOptions = hplNew(cEditorWindowOptions,(this));
		mpWindowOptions->Init();
		mpWindowOptions->SetActive(true);
		AddWindow(mpWindowOptions);
	}


	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, MainMenu_ItemClick);

bool cLevelEditor::Sidebar_PatrolDesigner(iWidget* apWidget, const cGuiMessageData& aData)
{
	ShowPatrolDesignerWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_PatrolDesigner);

bool cLevelEditor::Sidebar_SoundDesigner(iWidget* apWidget, const cGuiMessageData& aData)
{
	ShowSoundDesigner();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_SoundDesigner);

bool cLevelEditor::Sidebar_MapDoctor(iWidget* apWidget, const cGuiMessageData& aData)
{
	ShowMapDoctorWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_MapDoctor);

bool cLevelEditor::Sidebar_ReplaceAsset(iWidget* apWidget, const cGuiMessageData& aData)
{
	ShowReplaceAssetWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_ReplaceAsset);

bool cLevelEditor::Sidebar_LevelSettings(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEditorWindow* pWindow = hplNew(cLevelEditorWindowLevelSettings,(this));
	pWindow->Init();
	pWindow->SetActive(true);
	AddWindow(pWindow);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_LevelSettings);

void cLevelEditor::CloseSidePanelLowerToolbar()
{
	bool bWasOpen = (mpLowerToolbar && mpLowerToolbar->IsSidePanelMode() && mpLowerToolbar->IsActive());
	if(mpLowerToolbar && mpLowerToolbar->IsSidePanelMode())
		mpLowerToolbar->SetActive(false);
	if(mpBtnSidebarGridView)
		mpBtnSidebarGridView->SetPressed(false, false);
	// Restore the active EditMode right-side panel when Grid & View closes
	if(bWasOpen && mpCurrentEditMode && mpCurrentEditMode->GetEditorWindow())
		mpCurrentEditMode->GetEditorWindow()->SetActive(true);
}

bool cLevelEditor::Sidebar_GridView(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLowerToolbar == NULL) return true;
	bool bShow = !mpLowerToolbar->IsActive();
	if(bShow)
	{
		// Close compact quick-grid popup if full Grid & View side panel opens
		if(mpQuickGridPopup && mpQuickGridPopup->IsVisible())
		{
			mpQuickGridPopup->SetVisible(false);
			mpQuickGridPopup->SetEnabled(false);
			if(mpBtnQuickGridArrow)
			{
				mpBtnQuickGridArrow->SetPressed(false, false);
				mpBtnQuickGridArrow->SetText(_W("^"));
			}
		}
		// Hide the underlying EditMode right panel so nothing bleeds or clicks through Grid & View!
		if(mpCurrentEditMode && mpCurrentEditMode->GetEditorWindow())
			mpCurrentEditMode->GetEditorWindow()->SetActive(false);
		mpLowerToolbar->SetActive(true);
		if(mpBtnSidebarGridView)
			mpBtnSidebarGridView->SetPressed(true, false);

		const cVector3f& vVP = GetLayoutVec3f(eLayoutVec3_ViewportAreaPos);
		const cVector2f& vVS = GetLayoutVec2f(eLayoutVec2_ViewportAreaSize);
		cVector3f vEditWindowPos = vVP + cVector3f(vVS.x, -2, 2.0f);
		float fRightAvailH = cMath::Max(200.0f, mvScreenSize.y - vEditWindowPos.y - 4.0f);
		mpLowerToolbar->SetPosition(vEditWindowPos);
		mpLowerToolbar->SetSize(cVector2f(206.0f, fRightAvailH));
		mpLowerToolbar->Update(0);
	}
	else
	{
		CloseSidePanelLowerToolbar();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_GridView);

bool cLevelEditor::Sidebar_PlayDev(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(GetToolhubHost() == NULL) return true;
	const tWString& sMapPath = GetSaveFilename();
	if(sMapPath.empty() || !cPlatform::FileExists(sMapPath))
	{
		ShowMessageBox(_W("Play in Dev Mode"),
			_W("Please save your map first (Ctrl+S) before launching Dev Mode!"),
			_W("OK"), _W(""), NULL, NULL);
		return true;
	}
	if(HasUnsavedChanges())
		Save();
	tWString sErr;
	if(!GetToolhubHost()->LaunchMapInDevMode(GetSaveFilename(), &sErr))
	{
		if(sErr.empty()) sErr = _W("Could not launch Amnesia Dev Mode for this map.");
		ShowMessageBox(_W("Dev Mode Launch Failed"), sErr, _W("OK"), _W(""), NULL, NULL);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, Sidebar_PlayDev);

//--------------------------------------------------------------------

void cLevelEditor::BuildQuickGridPopup()
{
	if(mpSet == NULL || !UsesSidePanelLowerToolbar() || mpBtnQuickGridArrow != NULL)
		return;

	static const float kfChips[4] = { 0.05f, 0.25f, 0.50f, 1.00f };
	static const wchar_t* kwChips[4] = { L"0.05", L"0.25", L"0.5", L"1.0" };
	(void)kfChips;

	// Small subtle square arrow toggle tucked into the bottom-right corner of the viewport
	mpBtnQuickGridArrow = mpSet->CreateWidgetButton(cVector3f(0, 0, 12.0f), cVector2f(24.0f, 24.0f), _W("^"), NULL, true);
	mpBtnQuickGridArrow->SetDefaultFontSize(cVector2f(12.0f));
	mpBtnQuickGridArrow->SetToolTip(_W("Quick Grid & Snapping Popup"));
	mpBtnQuickGridArrow->SetToolTipEnabled(true);
	mpBtnQuickGridArrow->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(QuickGridToggle_Pressed));

	// Minimal sleek floating Grid & Snap card right above the arrow button
	mpQuickGridPopup = mpSet->CreateWidgetFrame(cVector3f(0, 0, 13.0f), cVector2f(456.0f, 52.0f), true, NULL);
	mpQuickGridPopup->SetDrawBackground(true);
	if(mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
		mpQuickGridPopup->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mPanelSurface);

	float x = 8.0f;
	mpQuickGridPlane = mpSet->CreateWidgetButton(cVector3f(x, 12.0f, 0.2f), cVector2f(36.0f, 28.0f), _W("XZ"), mpQuickGridPopup);
	mpQuickGridPlane->SetDefaultFontSize(cVector2f(10.5f));
	mpQuickGridPlane->SetToolTip(_W("Cycle grid plane (XZ / XY / YZ)"));
	mpQuickGridPlane->SetToolTipEnabled(true);
	mpQuickGridPlane->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(QuickGridControl_Action));
	x += 40.0f;

	mpQuickGridSnap = mpSet->CreateWidgetButton(cVector3f(x, 12.0f, 0.2f), cVector2f(52.0f, 28.0f), _W("Snap"), mpQuickGridPopup, true);
	mpQuickGridSnap->SetDefaultFontSize(cVector2f(10.5f));
	mpQuickGridSnap->SetToolTip(_W("Toggle grid snapping"));
	mpQuickGridSnap->SetToolTipEnabled(true);
	mpQuickGridSnap->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(QuickGridControl_Action));
	x += 58.0f;

	for(int i = 0; i < 4; ++i)
	{
		mvQuickGridChips[i] = mpSet->CreateWidgetButton(cVector3f(x, 14.0f, 0.2f), cVector2f(38.0f, 24.0f), kwChips[i], mpQuickGridPopup, true);
		mvQuickGridChips[i]->SetDefaultFontSize(cVector2f(10.0f));
		mvQuickGridChips[i]->SetUserValue(i);
		mvQuickGridChips[i]->SetToolTip(tWString(_W("Snap step: ")) + kwChips[i] + _W("m"));
		mvQuickGridChips[i]->SetToolTipEnabled(true);
		mvQuickGridChips[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(QuickGridControl_Action));
		x += 41.0f;
	}
	x += 4.0f;

	cWidgetLabel* pLblH = mpSet->CreateWidgetLabel(cVector3f(x, 3.0f, 0.2f), cVector2f(84.0f, 12.0f), _W("Height (m)"), mpQuickGridPopup);
	pLblH->SetDefaultFontSize(cVector2f(9.5f));
	mpQuickGridHeight = mpSet->CreateWidgetTextBox(cVector3f(x, 16.0f, 0.2f), cVector2f(84.0f, 20.0f), _W("0"), mpQuickGridPopup, eWidgetTextBoxInputType_Numeric, 0.25f, true);
	mpQuickGridHeight->SetDecimals(2);
	mpQuickGridHeight->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(QuickGridControl_Action));
	x += 90.0f;

	cWidgetLabel* pLblS = mpSet->CreateWidgetLabel(cVector3f(x, 3.0f, 0.2f), cVector2f(84.0f, 12.0f), _W("Snap (m)"), mpQuickGridPopup);
	pLblS->SetDefaultFontSize(cVector2f(9.5f));
	mpQuickGridSnapSep = mpSet->CreateWidgetTextBox(cVector3f(x, 16.0f, 0.2f), cVector2f(84.0f, 20.0f), _W("0.25"), mpQuickGridPopup, eWidgetTextBoxInputType_Numeric, 0.25f, true);
	mpQuickGridSnapSep->SetLowerBound(true, 0.01f);
	mpQuickGridSnapSep->SetUpperBound(true, 10.0f);
	mpQuickGridSnapSep->SetDecimals(2);
	mpQuickGridSnapSep->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(QuickGridControl_Action));

	mpQuickGridPopup->SetVisible(false);
	mpQuickGridPopup->SetEnabled(false);
	UpdateQuickGridPopupLayout();
}

void cLevelEditor::UpdateQuickGridPopupLayout()
{
	if(mpBtnQuickGridArrow == NULL || mpQuickGridPopup == NULL) return;
	const cVector3f& vVP = GetLayoutVec3f(eLayoutVec3_ViewportAreaPos);
	const cVector2f& vVS = GetLayoutVec2f(eLayoutVec2_ViewportAreaSize);

	float fBtnX = floorf(vVP.x + vVS.x - 28.0f);
	float fBtnY = floorf(vVP.y + vVS.y - 28.0f);
	mpBtnQuickGridArrow->SetPosition(cVector3f(fBtnX, fBtnY, 12.0f));

	cVector2f vPopSz = mpQuickGridPopup->GetSize();
	float fPopX = cMath::Max(vVP.x + 6.0f, floorf(vVP.x + vVS.x - vPopSz.x - 6.0f));
	float fPopY = floorf(fBtnY - vPopSz.y - 6.0f);
	mpQuickGridPopup->SetPosition(cVector3f(fPopX, fPopY, 13.0f));
}

void cLevelEditor::SyncQuickGridPopup()
{
	if(mpQuickGridPopup == NULL || !mpQuickGridPopup->IsVisible()) return;
	if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
		mpQuickGridPopup->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mPanelSurface);

	cEditorWindowViewport* pVP = GetFocusedViewport();
	if(pVP == NULL || pVP->GetGrid() == NULL) return;
	cEditorGrid* pGrid = pVP->GetGrid();

	mbQuickGridSyncing = true;
	bool bOrtho = pVP->GetVCamera()->IsOrtho();
	if(mpQuickGridPlane)
	{
		mpQuickGridPlane->SetText(pGrid->GetPlaneString());
		mpQuickGridPlane->SetEnabled(!bOrtho);
	}
	if(mpQuickGridSnap)
		mpQuickGridSnap->SetPressed(pGrid->GetSnapToGrid(), false);

	float fSep = pGrid->GetSnapSeparation();
	static const float kfChips[4] = { 0.05f, 0.25f, 0.50f, 1.00f };
	for(int i = 0; i < 4; ++i)
	{
		if(mvQuickGridChips[i])
			mvQuickGridChips[i]->SetPressed(cMath::Abs(fSep - kfChips[i]) < 0.001f, false);
	}
	if(mpQuickGridHeight && !mpQuickGridHeight->HasFocus())
		mpQuickGridHeight->SetNumericValue(pGrid->GetHeight());
	if(mpQuickGridSnapSep && !mpQuickGridSnapSep->HasFocus())
		mpQuickGridSnapSep->SetNumericValue(fSep);
	mbQuickGridSyncing = false;
}

bool cLevelEditor::QuickGridToggle_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpQuickGridPopup == NULL) return true;
	bool bShow = !mpQuickGridPopup->IsVisible();
	mpQuickGridPopup->SetVisible(bShow);
	mpQuickGridPopup->SetEnabled(bShow);
	if(mpBtnQuickGridArrow)
	{
		mpBtnQuickGridArrow->SetPressed(bShow, false);
		mpBtnQuickGridArrow->SetText(bShow ? _W("v") : _W("^"));
	}
	if(bShow)
	{
		UpdateQuickGridPopupLayout();
		SyncQuickGridPopup();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, QuickGridToggle_Pressed);

bool cLevelEditor::QuickGridControl_Action(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbQuickGridSyncing || apWidget == NULL) return true;
	cEditorWindowViewport* pVP = GetFocusedViewport();
	if(pVP == NULL || pVP->GetGrid() == NULL) return true;
	cEditorGrid* pGrid = pVP->GetGrid();

	if(apWidget == mpQuickGridPlane)
	{
		ePlaneNormal plane = (ePlaneNormal)((pGrid->GetPlaneNormal() + 1) % ePlaneNormal_LastEnum);
		AddAction(hplNew(cEditorActionPlaneChangeNormal, (pGrid, plane)));
	}
	else if(apWidget == mpQuickGridSnap)
	{
		pGrid->SetSnapToGrid(mpQuickGridSnap->IsPressed());
	}
	else if(apWidget == mpQuickGridHeight)
	{
		cVector3f vH = pGrid->GetHeights();
		vH.v[pGrid->GetPlaneNormal()] = mpQuickGridHeight->GetNumericValue();
		AddAction(hplNew(cEditorActionPlaneChangeHeight, (pGrid, vH)));
	}
	else if(apWidget == mpQuickGridSnapSep)
	{
		AddAction(hplNew(cEditorActionGridChangeSnapSeparation, (pGrid, cMath::Clamp(mpQuickGridSnapSep->GetNumericValue(), 0.01f, 10.0f))));
	}
	else
	{
		static const float kfChips[4] = { 0.05f, 0.25f, 0.50f, 1.00f };
		int idx = apWidget->GetUserValue();
		if(idx >= 0 && idx < 4)
		{
			AddAction(hplNew(cEditorActionGridChangeSnapSeparation, (pGrid, kfChips[idx])));
		}
	}
	SyncQuickGridPopup();
	SetLayoutNeedsUpdate(true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, QuickGridControl_Action);

//--------------------------------------------------------------------

bool cLevelEditor::MainMenu_UndoRedo(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget==mpMainMenuUndo)
		mpActionHandler->Undo();
	else if(apWidget==mpMainMenuRedo)
		mpActionHandler->Redo();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, MainMenu_UndoRedo);

//--------------------------------------------------------------------

iEditorWorld* cLevelEditor::CreateSpecificWorld()
{
	return hplNew(cLevelEditorWorld,(this));
}

//--------------------------------------------------------------------

void cLevelEditor::LoadEditorSession(iXmlDocument* apDoc, cXmlElement** apElement)
{
	iEditorBase::LoadEditorSession(apDoc, apElement);
	cXmlElement* pSession = *apElement;

	///////////////////////////////////////
	// Group Data
	cXmlElement* pGroups = pSession->GetFirstElement("Groups");
	if(pGroups)
	{
		cXmlNodeListIterator it = pGroups->GetChildIterator();
		while(it.HasNext())
		{
			cXmlElement* pGroup = it.Next()->ToElement();
			unsigned int lID = pGroup->GetAttributeInt("ID", 0);
			tString sName = pGroup->GetAttributeString("Name", "");
			bool bVisible = pGroup->GetAttributeBool("Visible", true);

			AddGroup(lID,sName);
			GetGroup(lID).SetVisibility(bVisible);
		}
	}

	cXmlElement* pClipPlanes = pSession->GetFirstElement("ClipPlanes");
	if(pClipPlanes)
	{
		cXmlNodeListIterator it = pClipPlanes->GetChildIterator();
		while(it.HasNext())
		{
			cXmlElement* pXmlPlane = it.Next()->ToElement();
			cEditorClipPlane* pPlane = mpEditorWorld->AddClipPlane();
			pPlane->Load(pXmlPlane);
		}

		mpLowerToolbar->SetFocusedClipPlane(pClipPlanes->GetAttributeInt("Focused",0));
	}
}

//--------------------------------------------------------------------

bool cLevelEditor::ImportFileCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal==1)
	{
		msLastImportFile = mvLoadFilenames.front();
		tIntList lstImportedIDs;
		mpEditorWorld->ImportObjects(cString::To8Char(msLastImportFile), lstImportedIDs);

		if(lstImportedIDs.empty()==false)
		{
			cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*)GetEditMode("Select");
			AddAction(pEditMode->CreateSelectEntityAction(tIntList(), eSelectActionType_Clear));
			AddAction(pEditMode->CreateSelectEntityAction(lstImportedIDs, eSelectActionType_Select));
		}
		SetLayoutNeedsUpdate(true);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, ImportFileCallback);

//--------------------------------------------------------------------

bool cLevelEditor::ExportFileCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal==1)
	{
		mpEditorWorld->ExportObjects(cString::To8Char(msLastImportFile), mpSelection->GetEntities());
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditor, ExportFileCallback);

//--------------------------------------------------------------------


void cLevelEditor::SaveEditorSession(iXmlDocument* apDoc, cXmlElement** apElement)
{
	iEditorBase::SaveEditorSession(apDoc, apElement);
	cXmlElement* pSession = *apElement;

	///////////////////////////////////////
	// Group Data
	cXmlElement* pXmlGroups = pSession->CreateChildElement("Groups");
	tGroupMapIt itGroups = mmapGroups.begin();
	for(;itGroups!=mmapGroups.end();++itGroups)
	{
		cLevelEditorGroup* pGroup = &(itGroups->second);
		cXmlElement* pXmlGroup = pXmlGroups->CreateChildElement("Group");

		pXmlGroup->SetAttributeInt("ID", pGroup->GetID());
		pXmlGroup->SetAttributeString("Name", pGroup->GetName());
		pXmlGroup->SetAttributeBool("Visible", pGroup->GetVisibility());
	}
	
	tEditorClipPlaneVec& vClipPlanes = mpEditorWorld->GetClipPlanes();
	if(vClipPlanes.empty()==false)
	{
		cXmlElement* pXmlClipPlanes = pSession->CreateChildElement("ClipPlanes");
		for(int i=0;i<(int)vClipPlanes.size();++i)
		{
			cEditorClipPlane* pPlane = vClipPlanes[i];
			cXmlElement* pXmlPlane = pXmlClipPlanes->CreateChildElement();
			
			pPlane->Save(pXmlPlane);
		}

		pXmlClipPlanes->SetAttributeInt("Focused", mpLowerToolbar->GetFocusedClipPlane());
	}
}

//--------------------------------------------------------------------

void cLevelEditor::UpdateEditMenu()
{
	mpMainMenuUndo->SetEnabled( !mpActionHandler->IsDoneActionsListEmpty());
	mpMainMenuRedo->SetEnabled( !mpActionHandler->IsUndoneActionsListEmpty());

	bool bHasSelectedObjects = (mpSelection->IsEmpty()==false);

	mpMainMenuDelete->SetEnabled(bHasSelectedObjects && mpSelection->IsDeletable());
	mpMainMenuClone->SetEnabled(bHasSelectedObjects && mpSelection->IsCloneable());
	mpMainMenuCompound->SetEnabled(mpSelection->GetNumEntities()>0);
	if(mpMainMenuSnapToFloor)
		mpMainMenuSnapToFloor->SetEnabled(bHasSelectedObjects && mpSelection->CanTranslate());
	if(mpMainMenuFullbright && mpEditorWorld)
		mpMainMenuFullbright->SetChecked(mpEditorWorld->GetFullbrightMode());
}

//--------------------------------------------------------------------


//--------------------------------------------------------------------

void cLevelEditor::OnInit()
{
	/////////////////////////////////////////////////////////
	// Add any extra dirs to resources!
	// static objects
	for(int i=0;i<(int)mvExtraSODirs.size();++i)
	{
		const tWString& sExtraDir = mvExtraSODirs[i];
		mpEngine->GetResources()->AddResourceDir(sExtraDir, true);
	}
	// entities
	for(int i=0;i<(int)mvExtraEntDirs.size();++i)
	{
		const tWString& sExtraDir = mvExtraEntDirs[i];
		mpEngine->GetResources()->AddResourceDir(sExtraDir, true);
	}
	///////////////////////////////////////////////////
	// Add EditModes here!
	mpEngine->GetPhysics()->LoadSurfaceData("materials.cfg");

	AddEditMode(hplNew(cEditorEditModeSelect,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeLights,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeBillboards,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeParticleSystems,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeSounds,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeStaticObjects,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeEntities,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeAreas,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModePrimitives,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeDecals,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeFogAreas,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeCombine, (this)));
}

//--------------------------------------------------------------------

void cLevelEditor::OnInitLayout()
{	
	///////////////////////////////////
	// EditMode Tool box + Level Tools Sidebar + Bottom Hero Play Dev Button
	mpEditModeSidebar->SetPosition(cVector3f(0, mfTopOffset + mpMainMenu->GetSize().y + 2, 1));
	mpEditModeSidebar->AddSectionSeparator(_W("LEVEL TOOLS"));
	mpBtnSidebarGridView = mpEditModeSidebar->AddToolButton(_W("Grid & View"), "editmode_gridview.tga",
									 _W("Grid, Snapping, Viewport Lighting & Clip Planes - Opens on the right panel"),
									 this, kGuiCallback(Sidebar_GridView), true);
	mpEditModeSidebar->AddToolButton(_W("Patrol Paths"), "editmode_patrol.tga",
									 _W("Patrol Path Designer - Visually plot enemy patrol routes and generate .hps waypoints"),
									 this, kGuiCallback(Sidebar_PatrolDesigner));
	mpEditModeSidebar->AddToolButton(_W("Sound Design"), "editmode_sounddesigner.tga",
									 _W("Visual .snt Sound Designer - Create, edit & audition .snt sound files"),
									 this, kGuiCallback(Sidebar_SoundDesigner));
	mpEditModeSidebar->AddToolButton(_W("Map Doctor"), "editmode_doctor.tga",
									 _W("Map Doctor - Scan this level for missing assets, leaks, lighting & scripting issues"),
									 this, kGuiCallback(Sidebar_MapDoctor));
	mpEditModeSidebar->AddToolButton(_W("Replace Asset"), "editmode_replace.tga",
									 _W("Find & Replace Asset - Swap static objects, entities, sounds or materials across the map"),
									 this, kGuiCallback(Sidebar_ReplaceAsset));
	mpEditModeSidebar->AddToolButton(_W("Level Settings"), "editmode_levelsettings.tga",
									 _W("Level Settings & Mood Presets - Configure skybox, global fog & lighting moods"),
									 this, kGuiCallback(Sidebar_LevelSettings));

	if(GetToolhubHost())
	{
		mpBtnSidebarPlayDev = mpEditModeSidebar->AddBottomHeroButton(
			_W("Play Dev"), "gui_icon_play.png",
			_W("Save & launch current map directly in Amnesia Dev Mode (F5)"),
			cColor(0.18f, 0.86f, 0.50f, 1.0f),
			this, kGuiCallback(Sidebar_PlayDev));
		cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_PlayDev,
			mpSet->AddGlobalShortcut(0, eKey_F5, mpBtnSidebarPlayDev, eGuiMessage_ButtonPressed, true, true));
	}

	///////////////////////////////////
	// Lower Toolbar -> Spacious Right Side Panel in Modern Mode (frees full bottom viewport!)
	bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
	if(bModern)
	{
		mpLowerToolbar->BuildSidePanelLayout();
		BuildQuickGridPopup();
	}
	else
	{
		float fToolbarH = 50.0f;
		float fGroupGap = 10.0f;
		mpLowerToolbar->SetPosition(cVector3f(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos).x, mvScreenSize.y - fToolbarH, 1));
		cVector3f vHandlePos = cVector3f(6, 5.0f, 0.1f);
		iWidget* pHandle = mpLowerToolbar->AddGridControls();
		pHandle->SetPosition(vHandlePos);
		vHandlePos = vHandlePos + cVector3f(pHandle->GetSize().x + fGroupGap, 0, 0);
		pHandle = mpLowerToolbar->AddViewportControls();
		pHandle->SetPosition(vHandlePos);
		vHandlePos = vHandlePos + cVector3f(pHandle->GetSize().x + fGroupGap, 0, 0);
		pHandle = mpLowerToolbar->AddLightingControls();
		pHandle->SetPosition(vHandlePos);
		vHandlePos += cVector3f(pHandle->GetSize().x + fGroupGap, 0, 0);
		pHandle = mpLowerToolbar->AddCameraControls();
		pHandle->SetPosition(vHandlePos);
		vHandlePos += cVector3f(pHandle->GetSize().x + fGroupGap, 0, 0);
		pHandle = mpLowerToolbar->AddClipPlaneControls();
		pHandle->SetPosition(vHandlePos);
		if(iWidget* pDevHandle = mpLowerToolbar->AddDevPlayControls())
		{
			vHandlePos += cVector3f(pHandle->GetSize().x + fGroupGap, 0, 0);
			pDevHandle->SetPosition(vHandlePos);
		}
	}

	////////////////////////////////////
	// Search Window
	mpWindowSearch = cEditorWindowFactory::CreateSearchWindow(this, (cEditorEditModeSelect*)GetEditMode("Select"));
}

//--------------------------------------------------------------------

void cLevelEditor::OnSetUpDirectories()
{
	const tWString& sWorkingDir = GetWorkingDir();

	mpDirHandler->AddLookUpDir(eDir_Maps, sWorkingDir + mpMainConfig->GetStringW("Directories", "MapsDir", _W("maps")), true); 
	mpDirHandler->AddLookUpDir(eDir_StaticObjects, sWorkingDir + mpMainConfig->GetStringW("Directories", "StaticObjectsDir", _W("static_objects")), true);
	mpDirHandler->AddLookUpDir(eDir_Entities, sWorkingDir + mpMainConfig->GetStringW("Directories", "EntitiesDir", _W("entities")), true);
	mpDirHandler->AddLookUpDir(eDir_Decals, sWorkingDir + mpMainConfig->GetStringW("Directories", "DecalsDir", _W("textures/decals")), true);
}

//--------------------------------------------------------------------

void cLevelEditor::OnUpdate(float afTimeStep)
{
	UpdateQuickGridPopupLayout();
	SyncQuickGridPopup();
}

//--------------------------------------------------------------------

void cLevelEditor::OnPostUpdateLayout()
{
	///////////////////////////////////////
	// Update Title Bar
	tString sTitlebarFilename;

	if(msSaveFilename ==_W(""))
		sTitlebarFilename = "Unnamed Map";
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
	UpdateQuickGridPopupLayout();
}

//--------------------------------------------------------------------

void cLevelEditor::OnInitInput()
{
	/////////////////////////////////////////////////////////
	// Set up Special input keys
}

//--------------------------------------------------------------------

void cLevelEditor::OnLoadConfig()
{
	//////////////////////////////////////////////////////////////
	// Set up loading stuff that is specific to this editor, 
	// and stuff like log filename (this is done pre engine creation)
	tWString sConfigFile = GetHomeDir() + _W("LevelEditor.cfg");

	mpLocalConfig = hplNew(cConfigFile, ( sConfigFile));
	mpLocalConfig->Load();

	SetSettingValue("ScreenWidth", mpLocalConfig->GetString("Screen","Width","1024"));
	SetSettingValue("ScreenHeight", mpLocalConfig->GetString("Screen","Height","768"));
	SetSettingValue("FullScreen", mpLocalConfig->GetString("Screen","Fullscreen","false"));

	SetSettingValue("TexQuality", mpLocalConfig->GetString("Screen", "TexQuality", "0"));

	 // Set Input config
	SetSettingValue("TumbleFactor", mpLocalConfig->GetString("Input", "TumbleSpeed", "0.005"));
	SetSettingValue("TrackFactor", mpLocalConfig->GetString("Input", "TrackFactor", "0.01"));
	SetSettingValue("ZoomFactor", mpLocalConfig->GetString("Input", "ZoomFactor", "0.001"));
	SetSettingValue("MouseWheelZoom", mpLocalConfig->GetString("Input", "MouseWheelZoom", "0.1"));

	cEditorSelection::SetRotateSnap(mpLocalConfig->GetFloat("Options","RotateSnap", kPi2f/6));
	cEditorSelection::SetScaleSnap(mpLocalConfig->GetFloat("Options","ScaleSnap", 0.25f));

	mpActionHandler->SetMaxUndoSize(mpLocalConfig->GetInt("Options","UndoStackSize", 50));
	iEngineEntityMesh::SetDisabledCoverage(mpLocalConfig->GetFloat("Options", "DisabledCoverage", 0.5f));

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
			if(itFoundString!=mlstRecentFiles.end())
				mlstRecentFiles.erase(itFoundString);
            
			mlstRecentFiles.push_back(sRecent);
		}
	}

	// Window caption
	msCaption = "HPL Level Editor";
	
	if(mbToolhubManaged == false)
		SetLogFile(GetHomeDir() + _W("LevelEditor.log"));

	msLastLoadPath = mpLocalConfig->GetStringW("Directories", "LastUsedPath", GetMainLookUpDir(eDir_Maps));

	///////////////////////////////////////////
	// Get extra dirs for static objects
	int j=1;
	while(true)
	{
		tWString sExtraDir = mpLocalConfig->GetStringW("Directories", "ExtraStaticObjectDir" + cString::ToString(j), _W(""));
		if(sExtraDir==_W(""))
		{
			break;
		}

		if(cPlatform::FolderExists(sExtraDir))
		{
			mvExtraSODirs.push_back(sExtraDir);
		}
		else
		{
			Log("Extra StaticObject Directory %ls does not exist\n", sExtraDir.c_str());
		}

		++j;
	}

	///////////////////////////////////////////
	// Get extra dirs for entities
	j=1;
	while(true)
	{
		tWString sExtraDir = mpLocalConfig->GetStringW("Directories", "ExtraEntityDir" + cString::ToString(j), _W(""));
		if(sExtraDir==_W(""))
		{
			break;
		}

		if(cPlatform::FolderExists(sExtraDir))
			mvExtraEntDirs.push_back(sExtraDir);
		else
			Log("Extra Entity Directory %ls does not exist\n", sExtraDir.c_str());

		++j;
	}
}

//--------------------------------------------------------------------

void cLevelEditor::OnSaveConfig()
{
	mpLocalConfig->SetString("Screen","Width", GetSetting("ScreenWidth"));
	mpLocalConfig->SetString("Screen","Height", GetSetting("ScreenHeight"));
	mpLocalConfig->SetString("Screen","Fullscreen", GetSetting("Fullscreen"));

	mpLocalConfig->SetString("Screen","TexQuality", GetSetting("TexQuality"));

	mpLocalConfig->SetString("Input", "TumbleFactor", GetSetting("TumbleFactor"));
	mpLocalConfig->SetString("Input", "TrackFactor", GetSetting("TrackFactor"));
	mpLocalConfig->SetString("Input", "ZoomFactor", GetSetting("ZoomFactor"));
	mpLocalConfig->SetString("Input", "MouseWheelZoom", GetSetting("MouseWheelZoom"));

	mpLocalConfig->SetFloat("Options", "RotateSnap", cEditorSelection::GetRotateSnap());
	mpLocalConfig->SetFloat("Options", "ScaleSnap", cEditorSelection::GetScaleSnap());

	mpLocalConfig->SetInt("Options","UndoStackSize",(int)mpActionHandler->GetMaxUndoSize());
	mpLocalConfig->SetFloat("Options", "DisabledCoverage", iEngineEntityMesh::GetDisabledCoverage());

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

	// Save extra dirs
	for(int j=0;j<(int)mvExtraSODirs.size();++j)
	{
		tString sExtraDir = cString::S16BitToUTF8(mvExtraSODirs[j]);
		
		mpLocalConfig->SetString("Directories", "ExtraStaticObjectDir" + cString::ToString(j+1), sExtraDir);
	}
	for(int j=0;j<(int)mvExtraEntDirs.size();++j)
	{
		tString sExtraDir = cString::S16BitToUTF8(mvExtraEntDirs[j]);
		
		mpLocalConfig->SetString("Directories", "ExtraEntityDir" + cString::ToString(j+1), sExtraDir);
	}

	mpLocalConfig->Save();
	hplDelete(mpLocalConfig);
}

//--------------------------------------------------------------------

cWidgetMainMenu* cLevelEditor::CreateMainMenu()
{
	/////////////////////////////////
	//Setup main menu
	cWidgetMenuItem* pItem = NULL;
	cWidgetMenuItem* pSubItem = NULL;
    
	mpMainMenu = mpSet->CreateWidgetMainMenu(mpBGFrame);

	//File menu
	pItem = mpMainMenu->AddMenuItem(_W("File"));
	// New
	mpMainMenuNew = pItem->AddMenuItem(_W("New"));
	mpMainMenuNew->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	// Open
	mpMainMenuLoad = pItem->AddMenuItem(_W("Open"));
	mpMainMenuLoad->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();
	// Save
	mpMainMenuSave = pItem->AddMenuItem(_W("Save"));
	mpMainMenuSave->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Save, mpMainMenuSave->AddShortcut(eKeyModifier_Ctrl, eKey_S), mpMainMenuSave);

	// Save As
	mpMainMenuSaveAs = pItem->AddMenuItem(_W("Save as"));
	mpMainMenuSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	// Open Recent
	mpMainMenuRecent = pItem->AddMenuItem(_W("Open Recent"));

	pItem->AddSeparator();

	// Import
	mpMainMenuImport = pItem->AddMenuItem(_W("Import objects"));
	mpMainMenuImport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	
	// Export
	mpMainMenuExport = pItem->AddMenuItem(_W("Export selection"));
	mpMainMenuExport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	if(GetToolhubHost())
	{
		pItem->AddSeparator();
		mpMainMenuPlayDev = pItem->AddMenuItem(_W("Test Map in Dev Mode (F5)"));
		mpMainMenuPlayDev->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	}

	pItem->AddSeparator();

	// Quit
	mpMainMenuExit = pItem->AddMenuItem(_W("Quit"));
	mpMainMenuExit->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
#if defined(WIN32)
	mpMainMenuExit->AddShortcut(eKeyModifier_Alt, eKey_F4);
#elif defined(__linux__)
	mpMainMenuExit->AddShortcut(eKeyModifier_Ctrl, eKey_Q);
#elif defined(__APPLE__)
	mpMainMenuExit->AddShortcut(eKeyModifier_Ctrl, eKey_Q);
#endif
    
	//Edit menu
	pItem = mpMainMenu->AddMenuItem(_W("Edit"));
	// Undo
	mpMainMenuUndo =  pItem->AddMenuItem(_W("Undo"));
	mpMainMenuUndo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_UndoRedo));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Undo, mpMainMenuUndo->AddShortcut(eKeyModifier_Ctrl, eKey_Z), mpMainMenuUndo);
	// Redo
	mpMainMenuRedo = pItem->AddMenuItem(_W("Redo"));
	mpMainMenuRedo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_UndoRedo));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Redo, mpMainMenuRedo->AddShortcut(eKeyModifier_Ctrl, eKey_Y), mpMainMenuRedo);

	pItem->AddSeparator();

	// Delete
	mpMainMenuDelete = pItem->AddMenuItem(_W("Delete"));
	mpMainMenuDelete->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	mpMainMenuDelete->AddShortcut(eKeyModifier_None, eKey_BackSpace);
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Delete, mpMainMenuDelete->AddShortcut(eKeyModifier_None, eKey_Delete), mpMainMenuDelete);
	// Duplicate
	mpMainMenuClone = pItem->AddMenuItem(_W("Duplicate"));
	mpMainMenuClone->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Clone, mpMainMenuClone->AddShortcut(eKeyModifier_Ctrl, eKey_D), mpMainMenuClone);
	// Create/Destroy compound
	mpMainMenuCompound = pItem->AddMenuItem(_W("Create/Destroy Compound object"));
	mpMainMenuCompound->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Compound, mpMainMenuCompound->AddShortcut(eKeyModifier_None, eKey_B), mpMainMenuCompound);
	// Snap to Floor / Surface
	mpMainMenuSnapToFloor = pItem->AddMenuItem(_W("Snap to Floor / Surface"));
	mpMainMenuSnapToFloor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_SnapToFloor, mpMainMenuSnapToFloor->AddShortcut(eKeyModifier_None, eKey_End), mpMainMenuSnapToFloor);

	pItem->AddSeparator();

	// Search
	mpMainMenuSearch = pItem->AddMenuItem(_W("Find objects"));
	mpMainMenuSearch->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	cEditorKeybindings::Get().RegisterShortcut(eKeyAct_Level_Search, mpMainMenuSearch->AddShortcut(eKeyModifier_Ctrl, eKey_F), mpMainMenuSearch);

	// Find & Replace Asset
	mpMainMenuReplaceAsset = pItem->AddMenuItem(_W("Find & Replace Asset..."));
	mpMainMenuReplaceAsset->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	// Map Doctor (Health & Bug Checker)
	mpMainMenuMapDoctor = pItem->AddMenuItem(_W("Map Doctor (Health Check)..."));
	mpMainMenuMapDoctor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	// Enemy Patrol Path Designer
	mpMainMenuPatrolDesigner = pItem->AddMenuItem(_W("Patrol Path Designer..."));
	mpMainMenuPatrolDesigner->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	// Groups
	mpMainMenuGroup = pItem->AddMenuItem(_W("Browse groups"));
	mpMainMenuGroup->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	// Level settings
	mpMainMenuLevelSettings = pItem->AddMenuItem(_W("Level settings & Mood Presets"));
	mpMainMenuLevelSettings->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	// Visual .snt Sound Designer
	mpMainMenuSoundDesigner = pItem->AddMenuItem(_W("Sound Designer (.snt)..."));
	mpMainMenuSoundDesigner->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	// Fullbright Builder Mode
	mpMainMenuFullbright = pItem->AddMenuItem(_W("Fullbright Builder Mode (F8)"));
	mpMainMenuFullbright->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	pItem->AddSeparator();

	// Options
	mpMainMenuOptions = pItem->AddMenuItem(_W("Options"));
	mpMainMenuOptions->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));

	return mpMainMenu;
}

//--------------------------------------------------------------------
