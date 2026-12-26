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

#include "ModelEditor.h"

#include "../common/DirectoryHandler.h"

#include "../common/EditorActionHandler.h"

#include "../common/EditorEditModeFactory.h"
#include "../common/EditorEditModeDummy.h"
#include "../common/EditorEditModeStaticObjects.h"
#include "../common/EditorEditModeSelect.h"
#include "../common/EditorEditModeBodies.h"
#include "../common/EditorEditModeJoints.h"
#include "../common/EditorEditModeLights.h"
#include "../common/EditorEditModeBillboards.h"
#include "../common/EditorEditModeParticleSystems.h"
#include "../common/EditorEditModeSounds.h"

#include "../common/EditorWindowFactory.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EditorWindowSelect.h"
#include "../common/EditorWindowEntitySearch.h"
#include "../common/EditorWindowTextureBrowser.h"
#include "../common/EditorWindowEditModeSidebar.h"
#include "../common/EditorGrid.h"
#include "../common/EditorSelection.h"
#include "../common/EditorVar.h"

#include "../common/EntityWrapper.h"

#include <algorithm>

#include "../common/EditorWindowMaterialEditor.h"

#include "ModelEditorEditModeToolbox.h"
#include "ModelEditorLowerToolbar.h"
#include "ModelEditorWindowMultiJoint.h"
#include "ModelEditorWindowUserSettings.h"
#include "ModelEditorWindowOutline.h"
#include "ModelEditorWindowPhysicsTest.h"
#include "ModelEditorWindowAnimations.h"
#include "ModelEditorWindowModelDoctor.h"

#include "ModelEditorWorld.h"
#include "ModelEditorActions.h"



//--------------------------------------------------------------------

//--------------------------------------------------------------------
// Modern Vanilla Asset Overwrite Warning Modal
//--------------------------------------------------------------------

class cModelEditorWindowVanillaWarning : public iEditorWindowPopUp
{
public:
	cModelEditorWindowVanillaWarning(cModelEditor* apEditor)
		: iEditorWindowPopUp(apEditor, "Vanilla Asset Warning", true, true, false, cVector2f(560, 272))
		, mpModelEditor(apEditor)
		, mpBannerCard(NULL)
		, mpBannerAccent(NULL)
		, mpLblBannerTitle(NULL)
		, mpLblBannerSub(NULL)
		, mpPathCard(NULL)
		, mpLblPathHeader(NULL)
		, mpLblPathValue(NULL)
		, mpLblBody(NULL)
		, mpFooterDivider(NULL)
		, mpBtnCancel(NULL)
		, mpBtnOverwrite(NULL)
		, mpBtnSaveCopy(NULL)
	{}

	void ShowForPath(const tWString& asRelPath)
	{
		msTargetRelPath = asRelPath;
		SetActive(true);
	}

protected:
	void OnInitLayout()
	{
		iEditorWindowPopUp::OnInitLayout();
		mpWindow->SetText(_W("Overwrite Vanilla Amnesia Model?"));

		const float fW = mpWindow->GetSize().x;
		const float fH = mpWindow->GetSize().y;
		const float fPad = 16.0f;
		const float fInnerW = fW - fPad * 2.0f;

		// Top warning banner with bold amber/crimson accent strip
		float fY = 30.0f;
		mpBannerCard = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, 52.0f), true, mpWindow);
		mpBannerCard->SetDrawBackground(true);

		mpBannerAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(5.0f, 52.0f), false, mpBannerCard);
		mpBannerAccent->SetDrawBackground(true);

		mpLblBannerTitle = mpSet->CreateWidgetLabel(cVector3f(16.0f, 7.0f, 0.2f), cVector2f(fInnerW - 28.0f, 18.0f),
			_W("CAUTION: Original Vanilla Game Asset"), mpBannerCard);
		mpLblBannerTitle->SetDefaultFontSize(cVector2f(13.0f));

		mpLblBannerSub = mpSet->CreateWidgetLabel(cVector3f(16.0f, 27.0f, 0.2f), cVector2f(fInnerW - 28.0f, 18.0f),
			_W("Saving here will permanently replace a base Amnesia file on disk."), mpBannerCard);
		mpLblBannerSub->SetDefaultFontSize(cVector2f(11.0f));
		fY += 62.0f;

		// Highlighted file path well
		mpPathCard = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, 46.0f), true, mpWindow);
		mpPathCard->SetDrawBackground(true);

		mpLblPathHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 6.0f, 0.2f), cVector2f(fInnerW - 24.0f, 14.0f),
			_W("TARGET FILE"), mpPathCard);
		mpLblPathHeader->SetDefaultFontSize(cVector2f(10.0f));

		mpLblPathValue = mpSet->CreateWidgetLabel(cVector3f(12.0f, 22.0f, 0.2f), cVector2f(fInnerW - 24.0f, 18.0f),
			_W(""), mpPathCard);
		mpLblPathValue->SetDefaultFontSize(cVector2f(12.0f));
		fY += 56.0f;

		// Plain explanation body
		mpLblBody = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, 44.0f),
			_W("Modifying vanilla assets can break the base game or cause conflicts in other custom stories. Choose 'Save As Copy...' to save safely into your own folder."), mpWindow);
		mpLblBody->SetDefaultFontSize(cVector2f(11.5f));
		mpLblBody->SetWordWrap(true);

		// Footer divider & 3 generously sized buttons
		float fFooterY = fH - 50.0f;
		mpFooterDivider = mpSet->CreateWidgetFrame(cVector3f(fPad, fFooterY, 0.1f), cVector2f(fInnerW, 1.0f), false, mpWindow);
		mpFooterDivider->SetDrawBackground(true);

		float fBtnY = fFooterY + 11.0f;
		mpBtnCancel = mpSet->CreateWidgetButton(cVector3f(fPad, fBtnY, 0.2f), cVector2f(96.0f, 28.0f), _W("Cancel"), mpWindow);
		mpBtnCancel->SetDefaultFontSize(cVector2f(12.0f));
		mpBtnCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Btn_OnPressed));

		mpBtnOverwrite = mpSet->CreateWidgetButton(cVector3f(fW - fPad - 160.0f - 10.0f - 154.0f, fBtnY, 0.2f), cVector2f(154.0f, 28.0f), _W("Overwrite Anyway"), mpWindow);
		mpBtnOverwrite->SetDefaultFontSize(cVector2f(12.0f));
		mpBtnOverwrite->SetToolTip(_W("Replace the original vanilla game file on disk"));
		mpBtnOverwrite->SetToolTipEnabled(true);
		mpBtnOverwrite->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Btn_OnPressed));

		mpBtnSaveCopy = mpSet->CreateWidgetButton(cVector3f(fW - fPad - 160.0f, fBtnY, 0.2f), cVector2f(160.0f, 28.0f), _W("Save As Copy..."), mpWindow);
		mpBtnSaveCopy->SetDefaultFontSize(cVector2f(12.0f));
		mpBtnSaveCopy->SetToolTip(_W("Recommended: save a copy safely in your own mod/custom story folder"));
		mpBtnSaveCopy->SetToolTipEnabled(true);
		mpBtnSaveCopy->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Btn_OnPressed));

		ApplyThemeColors();
	}

	void OnSetActive(bool abX)
	{
		iEditorWindowPopUp::OnSetActive(abX);
		if(abX)
		{
			ApplyThemeColors();
			if(mpLblPathValue)
				mpLblPathValue->SetText(msTargetRelPath);
		}
	}

	void ApplyThemeColors()
	{
		if(mpSet == NULL || mpSet->GetSkin() == NULL || mpSet->GetSkin()->IsModernDarkTheme() == false)
			return;
		const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();

		const cColor colWarnAccent(0.96f, 0.42f, 0.22f, 1.0f);
		const cColor colWarnTitle (1.00f, 0.72f, 0.34f, 1.0f);

		if(mpBannerCard)     mpBannerCard->SetBackGroundColor(tc.mCardSurface);
		if(mpBannerAccent)   mpBannerAccent->SetBackGroundColor(colWarnAccent);
		if(mpLblBannerTitle) mpLblBannerTitle->SetDefaultFontColor(colWarnTitle);
		if(mpLblBannerSub)   mpLblBannerSub->SetDefaultFontColor(tc.mTextPrimary);
		if(mpPathCard)       mpPathCard->SetBackGroundColor(tc.mInputWell);
		if(mpLblPathHeader)  mpLblPathHeader->SetDefaultFontColor(tc.mTextMuted);
		if(mpLblPathValue)   mpLblPathValue->SetDefaultFontColor(tc.mAccentBright);
		if(mpLblBody)        mpLblBody->SetDefaultFontColor(tc.mTextPrimary);
		if(mpFooterDivider)  mpFooterDivider->SetBackGroundColor(tc.mBorderStrong);
	}

	bool Btn_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Btn_OnPressed);

	cModelEditor* mpModelEditor;
	tWString msTargetRelPath;

	cWidgetFrame* mpBannerCard;
	cWidgetFrame* mpBannerAccent;
	cWidgetLabel* mpLblBannerTitle;
	cWidgetLabel* mpLblBannerSub;
	cWidgetFrame* mpPathCard;
	cWidgetLabel* mpLblPathHeader;
	cWidgetLabel* mpLblPathValue;
	cWidgetLabel* mpLblBody;
	cWidgetFrame* mpFooterDivider;
	cWidgetButton* mpBtnCancel;
	cWidgetButton* mpBtnOverwrite;
	cWidgetButton* mpBtnSaveCopy;
};

bool cModelEditorWindowVanillaWarning::Btn_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lChoice = 2;
	if(apWidget == mpBtnSaveCopy)       lChoice = 0;
	else if(apWidget == mpBtnOverwrite) lChoice = 1;

	SetActive(false);
	if(mpModelEditor)
		mpModelEditor->HandleVanillaOverwriteChoice(lChoice);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowVanillaWarning, Btn_OnPressed);

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

cModelEditor::cModelEditor() : iEditorBase(_W("Models"), _W("*.ent"))
{
	mpTestWindow = NULL;
	mpWindowUserSettings = NULL;
	mpWindowAnimations = NULL;
	mpWindowModelDoctor = NULL;
	mpWindowVanillaWarning = NULL;
	mlLastTestAnimation = 0;
	mbPendingQuitAfterVanillaOverwrite = false;
	mbPendingVanillaWarning = false;
}

cModelEditor::~cModelEditor()
{
	OnSaveConfig();
}

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

void cModelEditor::AppSpecificReset()
{
	msImportedMeshFilename = _W("");

	///////////////////////////////////////
	// Viewport Config
	for(int i=0;i<4;++i)
	{
		mvViewports[i]->SetPreset( (eEditorWindowViewportPreset)i ) ;
		mvViewports[i]->GetVCamera()->LockToGrid(false);
	}
	SetFocusedViewport(mvViewports[0]);
}

//--------------------------------------------------------------------

void cModelEditor::SetUpClassDefinitions(cEditorUserClassDefinitionManager* apManager)
{
	apManager->RegisterDefFilename(eUserClassDefinition_Entity, "EntityTypes.cfg", eEditorVarCategory_Type);
}

//--------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
///////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------

bool cModelEditor::MainMenu_ItemClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	// TODO: duh this really needs to be done some other way!!
	if(mpCurrentEditMode==GetEditMode("Select"))
	{
		cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*)mpCurrentEditMode;
		bool bCanDelete = true;
		bool bCanClone = true;
		tEntityWrapperList& lstEntities = mpSelection->GetEntities();
		tEntityWrapperListIt it = lstEntities.begin();
		for(;it!=lstEntities.end();++it)
		{
			iEntityWrapper* pEnt = *it;
			bCanDelete = bCanDelete && pEnt->IsDeletable();
			bCanClone = bCanClone && pEnt->IsCloneable();
		}

		tIntList& lstEntityIDs = mpSelection->GetEntityIDs();
		if(bCanDelete && apWidget==mpMainMenuDelete)
			AddAction(pEditMode->CreateDeleteEntitiesAction(lstEntityIDs));
		else if(bCanClone && apWidget==mpMainMenuClone)
			AddAction(pEditMode->CreateCloneEntitiesAction(lstEntityIDs));
	}

	///////////////////////////////////////////////
	// Menu Item "File.New"
	if(apWidget==mpMainMenuNew)
	{
		Command_New();
	}
	///////////////////////////////////////////////
	// Menu Item "File.Save"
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
	/////////////////////////////////////////////////////////////////
	// Menu Item "File.Import Mesh"
	else if(apWidget==mpMainMenuImport)
	{
		tWStringList vFilters = tWStringList(1,_W("*.dae"));
		vFilters.push_back(_W("*.fbx"));
		ShowLoadFilePicker(mvLoadFilenames, msLastMeshPath,this, kGuiCallback(MeshImport_Callback), _W("Meshes"), vFilters);
	}
	/////////////////////////////////////////////////////////////////
	// Menu Item "File.Multi-Joint Export"
	else if(apWidget==mpMainMenuMultiJoint)
	{
		OpenMultiJointWindow();
	}
	/////////////////////////////////////////////////////////////////
	// Menu Item "Edit.Search Entity"
	else if(apWidget==mpMainMenuSearch)
	{
		cEditorWindowEntitySearch* pWin = cEditorWindowFactory::CreateSearchWindow(this,(cEditorEditModeSelect*)GetEditMode("Select"));
		pWin->SetActive(true);
	}
	/////////////////////////////////////////////////////////////////
	// Menu Item "View.Outline"
	else if(apWidget==mpMainMenuOutline)
	{
		cModelEditorWindowOutline* pWin = hplNew(cModelEditorWindowOutline,(this));
		pWin->Init();
		AddWindow(pWin);
		pWin->SetActive(true);
	}
	
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, MainMenu_ItemClick);

//--------------------------------------------------------------------

bool cModelEditor::Sidebar_UserSettings(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenUserSettingsWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, Sidebar_UserSettings);

//--------------------------------------------------------------------

bool cModelEditor::Sidebar_Animations(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenAnimationsWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, Sidebar_Animations);

//--------------------------------------------------------------------

bool cModelEditor::Sidebar_ModelDoctor(iWidget* apWidget, const cGuiMessageData& aData)
{
	OpenModelDoctorWindow();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, Sidebar_ModelDoctor);

//--------------------------------------------------------------------

bool cModelEditor::IsVanillaAssetPath(const tWString& asFilename, tWString* apOutRelPath)
{
	if(asFilename.empty() || cPlatform::FileExists(asFilename) == false)
		return false;

	tString sNorm = cString::ToLowerCase(cString::ReplaceCharTo(cString::To8Char(asFilename), "\\", "/"));
	tString sWorkDir = cString::ToLowerCase(cString::ReplaceCharTo(cString::To8Char(GetWorkingDir()), "\\", "/"));
	while(!sWorkDir.empty() && sWorkDir[sWorkDir.size() - 1] == '/')
		sWorkDir.erase(sWorkDir.size() - 1);

	if(sWorkDir.empty())
		return false;

	// Must live inside the Amnesia base working directory
	tString sPrefix = sWorkDir + "/";
	if(sNorm.compare(0, sPrefix.size(), sPrefix) != 0)
		return false;

	tString sRel = sNorm.substr(sPrefix.size());

	// Exclude custom stories & external asset packs
	if(sRel.find("custom_stories/") != tString::npos)
		return false;
	if(sRel.find("toolhub_packs/") != tString::npos || sRel.find("amfp_") != tString::npos)
		return false;

	bool bInVanillaDir =
		(sRel.compare(0, 9, "entities/") == 0) ||
		(sRel.compare(0, 15, "static_objects/") == 0) ||
		(sRel.compare(0, 7, "models/") == 0);

	if(!bInVanillaDir)
		return false;

	if(apOutRelPath)
	{
		tString sOrig = cString::ReplaceCharTo(cString::To8Char(asFilename), "\\", "/");
		*apOutRelPath = cString::To16Char(sOrig.substr(sPrefix.size()));
	}
	return true;
}

//--------------------------------------------------------------------

bool cModelEditor::ConfirmSaveFilename(const tWString& asFilename, bool abQuitAfter)
{
	tWString sRelPath;
	if(IsVanillaAssetPath(asFilename, &sRelPath) == false)
		return true;

	mbPendingQuitAfterVanillaOverwrite = abQuitAfter;
	msPendingVanillaSavePath = asFilename;
	msPendingVanillaRelPath = sRelPath;

	if(mpWindowVanillaWarning)
	{
		// Defer opening until the next Update tick so any closing file picker fully finishes teardown first
		mbPendingVanillaWarning = true;
		return false;
	}

	tWString sMsg =
		_W("You are about to overwrite an original vanilla Amnesia asset:\n\n") +
		sRelPath +
		_W("\n\nChoose 'Save As Copy...' or 'Overwrite Anyway'.");

	ShowMessageBox(_W("WARNING: Overwriting Vanilla Game Model!"),
				   sMsg,
				   _W("Save As Copy..."), _W("Overwrite Anyway"),
				   this, kGuiCallback(VanillaOverwrite_Callback));
	return false;
}

//--------------------------------------------------------------------

void cModelEditor::HandleVanillaOverwriteChoice(int alChoice)
{
	bool bQuit = mbPendingQuitAfterVanillaOverwrite;
	tWString sTarget = msPendingVanillaSavePath;
	mbPendingQuitAfterVanillaOverwrite = false;
	msPendingVanillaSavePath.clear();
	msPendingVanillaRelPath.clear();

	if(alChoice == 0)
	{
		// Safe option: Save As Copy...
		if(bQuit)
			ShowSaveFilePicker(this, kGuiCallback(SaveFileAndQuitCallback));
		else
			Command_SaveAs();
	}
	else if(alChoice == 1)
	{
		// Explicit user confirmation: Overwrite Anyway
		if(!sTarget.empty())
			msSaveFilename = sTarget;
		Save();
		if(bQuit)
			iEditorBase::QuitCallback(NULL, cGuiMessageData(0));
	}
}

//--------------------------------------------------------------------

bool cModelEditor::VanillaOverwrite_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	HandleVanillaOverwriteChoice(aData.mlVal);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, VanillaOverwrite_Callback);

//--------------------------------------------------------------------

bool cModelEditor::MainMenu_UndoRedo(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget==mpMainMenuUndo)
		mpActionHandler->Undo();
	else if(apWidget==mpMainMenuRedo)
		mpActionHandler->Redo();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, MainMenu_UndoRedo);

//--------------------------------------------------------------------

bool cModelEditor::OnChangeFlags(int alFlags)
{
	bool bMustUpdateLayout = iEditorBase::OnChangeFlags(alFlags);
	if(alFlags&eModelEditorFlag_TestWindowActive)
	{
		bool bActive = GetFlags(eModelEditorFlag_TestWindowActive);

		if(bActive)
		{
			mpTestWindow = hplNew(cModelEditorWindowPhysicsTest,(this, GetViewportsFrameBuffer()));
			mpTestWindow->Init();
			AddWindow(mpTestWindow);
			mpTestWindow->SetPosition(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos));
			mpTestWindow->SetSize(GetLayoutVec2f(eLayoutVec2_ViewportAreaSize));
			mpTestWindow->SetActive(true);			
		}
		else
		{
			if(mpTestWindow)
			{
				mpTestWindow->SetActive(false);
				cEditorWindowFactory::DestroyEditorWindow(mpTestWindow);
				mpTestWindow = NULL;
			}
		}
	}

	return bMustUpdateLayout;
}

//--------------------------------------------------------------------

void cModelEditor::UpdateEditMenu()
{
	mpMainMenuUndo->SetEnabled( !mpActionHandler->IsDoneActionsListEmpty());
	mpMainMenuRedo->SetEnabled( !mpActionHandler->IsUndoneActionsListEmpty());

	bool bHasSelectedObjects = (mpSelection->IsEmpty()==false);

	mpMainMenuDelete->SetEnabled(bHasSelectedObjects && mpSelection->IsDeletable());
	mpMainMenuClone->SetEnabled(bHasSelectedObjects && mpSelection->IsCloneable());

	/*mpMainMenuUndo->SetEnabled( !mpActionHandler->IsDoneActionsListEmpty());
	mpMainMenuRedo->SetEnabled( !mpActionHandler->IsUndoneActionsListEmpty());

	bool bHasSelectedObjects = (mpCurrentEditMode==mvEditModes[eModelEditorEditMode_Select] && 
							   mpSelection->IsEmpty()==false);

	mpMainMenuDelete->SetEnabled(bHasSelectedObjects);
	mpMainMenuClone->SetEnabled(bHasSelectedObjects);*/
}

//--------------------------------------------------------------------

void cModelEditor::OnInit()
{
	mpEngine->GetPhysics()->LoadSurfaceData("materials.cfg");

	/*
	tStringList lstTypes,lstSubTypes;
	cEntityCustomVarHelper::GetTypes(GetCustomVarDefinition(eCustomVarDefinition_Entity), lstTypes);
	msDefaultTypeName = lstTypes.front();
	cEntityCustomVarHelper::GetSubTypesByTypeName(GetCustomVarDefinition(eCustomVarDefinition_Entity), msDefaultTypeName, lstSubTypes, msDefaultSubTypeName);
	*/
	
	AddEditMode(hplNew(cEditorEditModeSelect,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeLights,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeBillboards,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeParticleSystems,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeSounds,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeBodies,(this, mpEditorWorld)));
	AddEditMode(hplNew(cEditorEditModeJoints,(this, mpEditorWorld)));

	cEditorEditModeSelect* pEditMode = (cEditorEditModeSelect*)GetEditMode("Select");
	pEditMode->AddEntityFilter(eEditorEntityType_SubMesh);
	pEditMode->AddEntityFilter(eEditorEntityType_Bone);

	cEditorGrid::SetSnapToGrid(false);
}

//--------------------------------------------------------------------

void cModelEditor::OnInitLayout()
{
	///////////////////////////////////
	// EditMode Tool box + Entity Sidebar Tools
	mpEditModeSidebar->SetPosition(cVector3f(0, mfTopOffset + mpMainMenu->GetSize().y + 2, 1));
	mpEditModeSidebar->AddSectionSeparator(_W("ENTITY"));
	mpEditModeSidebar->AddToolButton(_W("Variables"), "editmode_variables.tga",
									 _W("User Defined Variables - Configure Entity Type, SubType & gameplay properties"),
									 this, kGuiCallback(Sidebar_UserSettings));
	mpEditModeSidebar->AddToolButton(_W("Animations"), "editmode_animations.tga",
									 _W("Animations - Manage skeletal .dae_anim clips, speeds & sound/step events"),
									 this, kGuiCallback(Sidebar_Animations));
	mpEditModeSidebar->AddToolButton(_W("Model Doctor"), "editmode_doctor.tga",
									 _W("Model Doctor - Scan this entity for physics, joint, material & animation issues"),
									 this, kGuiCallback(Sidebar_ModelDoctor));

    ///////////////////////////////////
	// Lower Toolbar
	float fToolbarH = (mpSkin && mpSkin->IsModernDarkTheme()) ? 62.0f : 50.0f;
	mpLowerToolbar->SetPosition(cVector3f(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos).x, mvScreenSize.y - fToolbarH, 1));
	
	SetCurrentEditMode(GetEditMode("Select"));

	mpWindowUserSettings = hplNew(cModelEditorWindowUserSettings,(this));
	mpWindowUserSettings->Init();
	AddWindow(mpWindowUserSettings);
	mpWindowUserSettings->SetActive(false);

	mpWindowAnimations = hplNew(cModelEditorWindowAnimations,(this));
	mpWindowAnimations->Init();
	AddWindow(mpWindowAnimations);
	mpWindowAnimations->SetActive(false);

	mpWindowModelDoctor = hplNew(cModelEditorWindowModelDoctor,(this));
	mpWindowModelDoctor->Init();
	AddWindow(mpWindowModelDoctor);
	mpWindowModelDoctor->SetActive(false);

	mpWindowVanillaWarning = hplNew(cModelEditorWindowVanillaWarning,(this));
	mpWindowVanillaWarning->Init();
	AddWindow(mpWindowVanillaWarning);
	mpWindowVanillaWarning->SetActive(false);

	mpTestWindow = NULL;
}

//--------------------------------------------------------------------

void cModelEditor::OnSetUpDirectories()
{
	const tWString& sWorkingDir = GetWorkingDir();

	mpDirHandler->AddLookUpDir(eDir_Maps, sWorkingDir + mpMainConfig->GetStringW("Directories", "MapsDir", _W("maps")), true); 
}

//--------------------------------------------------------------------

void cModelEditor::OnUpdate(float afTimeStep)
{
	if(mbPendingVanillaWarning && mpWindowVanillaWarning)
	{
		mbPendingVanillaWarning = false;
		((cModelEditorWindowVanillaWarning*)mpWindowVanillaWarning)->ShowForPath(msPendingVanillaRelPath);
	}
}

//--------------------------------------------------------------------

void cModelEditor::OnPostUpdateLayout()
{
	tString sTitlebarFilename = "";

	tString sModified = mpEditorWorld->IsModified()?"(modified)":"";

	if(msSaveFilename ==_W(""))
	{
		sTitlebarFilename = "Unnamed Model " + sModified;
	}
	if(msSaveFilename !=_W(""))
	{
		int sLastSlashPos = cString::GetLastStringPosW(msSaveFilename,_W("/"));
		sTitlebarFilename = cString::To8Char(cString::SubW(msSaveFilename, sLastSlashPos+1)) + sModified;
	}

	SetWindowCaptionSafe(sTitlebarFilename + " - " + msCaption);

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

void cModelEditor::OnSetEditorActive(bool abX)
{
	if(mpTestWindow)
	{
		cModelEditorWindowPhysicsTest* pTestWin = (cModelEditorWindowPhysicsTest*)mpTestWindow;
		pTestWin->SetViewportActive(abX);
	}
}

void cModelEditor::OnResizeLayout()
{
	if(mpTestWindow)
	{
		cModelEditorWindowPhysicsTest* pTestWin = (cModelEditorWindowPhysicsTest*)mpTestWindow;
		pTestWin->SetFrameBuffer(GetViewportsFrameBuffer());
		pTestWin->SetPosition(GetLayoutVec3f(eLayoutVec3_ViewportAreaPos));
		pTestWin->SetSize(GetLayoutVec2f(eLayoutVec2_ViewportAreaSize));
		pTestWin->UpdateViewport();
	}
}

//--------------------------------------------------------------------

void cModelEditor::OnInitInput()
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

void cModelEditor::OnLoadConfig()
{
	//////////////////////////////////////////////////////////////
	// Set up loading stuff that is specific to this editor, 
	// and stuff like log filename (this is done pre engine creation)
	tWString sConfigFile = GetHomeDir() + _W("ModelEditor.cfg");

	mpLocalConfig = hplNew(cConfigFile, (sConfigFile));
	mpLocalConfig->Load();

	SetSettingValue("ScreenWidth", mpLocalConfig->GetString("Screen","Width","1024"));
	SetSettingValue("ScreenHeight", mpLocalConfig->GetString("Screen","Height","768"));
	SetSettingValue("FullScreen", mpLocalConfig->GetString("Screen","Fullscreen","false"));

	 // Set Input config
	SetSettingValue("TumbleFactor", mpLocalConfig->GetString("Input", "TumbleSpeed", "0.005"));
	SetSettingValue("TrackFactor", mpLocalConfig->GetString("Input", "TrackFactor", "0.005"));
	SetSettingValue("ZoomFactor", mpLocalConfig->GetString("Input", "ZoomFactor", "0.001"));
	SetSettingValue("MouseWheelZoom", mpLocalConfig->GetString("Input", "MouseWheelZoom", "0.1"));

	SetSettingValue("RotateSnap", mpLocalConfig->GetString("Options","RotateSnap", cString::ToString(kPi2f/3)));
	SetSettingValue("ScaleSnap",  mpLocalConfig->GetString("Options","ScaleSnap", "0.5"));
	mpActionHandler->SetMaxUndoSize(mpLocalConfig->GetInt("Options","UndoStackSize", 10));

	for(int i=0;i<10;++i)
	{
		tWString sRecent = mpLocalConfig->GetStringW("Misc", "RecentFile" + cString::ToString(i+1), _W(""));

		if(sRecent==_W(""))
			break;

		if(cPlatform::FileExists(sRecent))
			mlstRecentFiles.push_back(sRecent);
	}


	msCaption = "HPL Model Editor";
	if(mbToolhubManaged == false)
		SetLogFile(GetHomeDir() + _W("ModelEditor.log"));

	msLastLoadPath = mpLocalConfig->GetStringW("Directories", "LastUsedPath", GetMainLookUpDir(eDir_Maps));
	msLastMeshPath = mpLocalConfig->GetStringW("Directories", "LastUsedMeshPath", _W(""));
}

//--------------------------------------------------------------------

void cModelEditor::OnSaveConfig()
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

	int i=0;
	for(tWStringListIt it=mlstRecentFiles.begin(); it!=mlstRecentFiles.end();++it)
	{
		tWString sRecent = *it;

		if(sRecent==_W(""))
			break;
		
		if(cPlatform::FileExists(sRecent))
		{
			mpLocalConfig->SetString("Misc", "RecentFile" + cString::ToString(++i), (const tString&)cString::To8Char(sRecent));
		}
	}

	mpLocalConfig->SetString("Directories", "LastUsedPath", (const tString&)cString::To8Char(msLastLoadPath));
	mpLocalConfig->SetString("Directories", "LastUsedMeshPath", (const tString&)cString::To8Char(msLastMeshPath));

	mpLocalConfig->Save();
	hplDelete(mpLocalConfig);
}

//--------------------------------------------------------------------

bool cModelEditor::MeshImport_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	//SetEditorState(eEditorState_Initial);

	if(aData.mlVal==1)
	{
		tWString sFilenameFullPath = mvLoadFilenames.front();
		tString sFilename = cString::To8Char(sFilenameFullPath);
		
		msImportedMeshFilename = cString::To16Char(cString::Sub(sFilename, 0, cString::GetLastStringPos(sFilename, "."))) + _W(".ent");
		
		iEditorAction* pAction = hplNew( cModelEditorActionMeshLoad,( (cModelEditorWorld*)mpEditorWorld, sFilename));
		AddAction(pAction);

		msSaveFilename=msImportedMeshFilename;
		msLastMeshPath = cString::GetFilePathW(sFilenameFullPath);
		msLastSavePath = msLastMeshPath;
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditor, MeshImport_Callback);

//--------------------------------------------------------------------

void cModelEditor::AppSpecificLoad(iXmlDocument* apDoc)
{
	
}

void cModelEditor::AppSpecificSave(iXmlDocument* apDoc)
{
	apDoc->SetValue("Entity");
	
	////////////////////////////////////////
	// TODO: Save user settings data here
	/*
	cXmlElement* pXmlUserVars = apDoc->CreateChildElement("UserDefinedVariables");
	pXmlUserVars->SetAttributeString("EntityType", msCurrentTypeName);
	pXmlUserVars->SetAttributeString("EntitySubType", msCurrentSubTypeName);
	tCustomVarListIt it = mlstCurrentUserVars.begin();
	for(;it!=mlstCurrentUserVars.end();++it)
	{
		iCustomVar* pVar = *it;
		cXmlElement* pXmlVar = pXmlUserVars->CreateChildElement("");
		pVar->SaveValueToElement(pXmlVar);
	}
	*/
}

//--------------------------------------------------------------------

iEditorWorld* cModelEditor::CreateSpecificWorld()
{
	return hplNew(cModelEditorWorld,(this));
}

//--------------------------------------------------------------------

cWidgetMainMenu* cModelEditor::CreateMainMenu()
{
	cWidgetMainMenu* pMenu = mpSet->CreateWidgetMainMenu();
	/////////////////////////////////
	// Setup main menu
	cWidgetMenuItem* pItem = NULL;
	cWidgetMenuItem* pSubItem = NULL;
    
	// File menu
	pItem = pMenu->AddMenuItem(_W("File"));
	mpMainMenuNew = pItem->AddMenuItem(_W("New"));
	mpMainMenuNew->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	
	pItem->AddSeparator();
	
	mpMainMenuLoad = pItem->AddMenuItem(_W("Open"));
	mpMainMenuLoad->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	
	pItem->AddSeparator();
	
	mpMainMenuSave = pItem->AddMenuItem(_W("Save"));
	mpMainMenuSave->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	mpMainMenuSave->AddShortcut(eKeyModifier_Ctrl,eKey_S);
	
	mpMainMenuSaveAs = pItem->AddMenuItem(_W("Save as"));
	mpMainMenuSaveAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	
	pItem->AddSeparator();

	mpMainMenuImport = pItem->AddMenuItem(_W("Import Mesh"));
	mpMainMenuImport->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	mpMainMenuMultiJoint = pItem->AddMenuItem(_W("Multi-Joint Export..."));
	mpMainMenuMultiJoint->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	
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
	pItem = pMenu->AddMenuItem(_W("Edit"));
	mpMainMenuUndo =  pItem->AddMenuItem(_W("Undo"));
	mpMainMenuUndo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_UndoRedo));
	mpMainMenuUndo->AddShortcut(eKeyModifier_Ctrl,eKey_Z);
	mpMainMenuRedo = pItem->AddMenuItem(_W("Redo"));
	mpMainMenuRedo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_UndoRedo));
	mpMainMenuRedo->AddShortcut(eKeyModifier_Ctrl,eKey_Y);
	pItem->AddSeparator();
	mpMainMenuDelete = pItem->AddMenuItem(_W("Delete"));
	mpMainMenuDelete->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));
	mpMainMenuDelete->AddShortcut(eKeyModifier_None,eKey_BackSpace);
	mpMainMenuDelete->AddShortcut(eKeyModifier_None,eKey_Delete);
	mpMainMenuClone = pItem->AddMenuItem(_W("Clone"));
	mpMainMenuClone->AddCallback(eGuiMessage_ButtonPressed,this,kGuiCallback(MainMenu_ItemClick));
	mpMainMenuClone->AddShortcut(eKeyModifier_Ctrl,eKey_D);

	pItem = pMenu->AddMenuItem(_W("View"));
	mpMainMenuOutline = pItem->AddMenuItem(_W("Outline"));
	mpMainMenuOutline->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(MainMenu_ItemClick));

	return pMenu;
}

//--------------------------------------------------------------------

iEditorWindowLowerToolbar* cModelEditor::CreateSpecificLowerToolbar()
{
	return hplNew(cModelEditorLowerToolbar,(this));
}

//--------------------------------------------------------------------

void cModelEditor::OpenMultiJointWindow()
{
	cModelEditorWindowMultiJoint* pWin = hplNew(cModelEditorWindowMultiJoint, (this));
	pWin->Init();
	AddWindow(pWin);
	pWin->SetActive(true);
}

//--------------------------------------------------------------------

void cModelEditor::OpenUserSettingsWindow()
{
	if(mpWindowUserSettings)
		mpWindowUserSettings->SetActive(true);
}

//--------------------------------------------------------------------

void cModelEditor::OpenAnimationsWindow()
{
	if(mpWindowAnimations)
		mpWindowAnimations->SetActive(true);
}

//--------------------------------------------------------------------

void cModelEditor::OpenModelDoctorWindow()
{
	if(mpWindowModelDoctor)
		mpWindowModelDoctor->SetActive(true);
}

//--------------------------------------------------------------------
