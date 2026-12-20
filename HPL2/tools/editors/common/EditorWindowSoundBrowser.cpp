/*
 * Copyright © 2009-2020 Frictional Games
 * Copyright © 2026 HPL2_Toolhub Contributors
 *
 * This file is part of HPL2_Toolhub (derived from Amnesia: The Dark Descent).
 *
 * HPL2_Toolhub is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * HPL2_Toolhub is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with HPL2_Toolhub.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "EditorWindowSoundBrowser.h"
#include "EditorAssetPacks.h"
#include "EditorWorld.h"

#include <algorithm>
#include <cstdio>

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::sbAutoPlay = true;
float cEditorWindowSoundBrowser::sfPreviewVolume = 0.65f;

namespace
{
	static bool IsAbsoluteFolderPath(const tWString& asP)
	{
		if(asP.empty()) return false;
		if(asP.find(_W("..")) != tWString::npos) return false;
#ifdef WIN32
		return (asP.size() >= 2 && asP[1] == _W(':'));
#else
		return (asP[0] == _W('/'));
#endif
	}

	static tWString ResolveInitialSoundDir(iEditorBase* apEditor, const tWString& asStartDir, const tWString& asFilename)
	{
		tWString sDefaultSounds = apEditor ? cString::AddSlashAtEndW(apEditor->GetMainLookUpDir(eDir_Sounds)) : _W("");
		tWString sWD = apEditor ? cString::AddSlashAtEndW(apEditor->GetWorkingDir()) : _W("");

		auto TryFolder = [&](const tWString& asCand) -> tWString
		{
			if(asCand.empty()) return _W("");
			tWString sNorm = cString::ReplaceCharToW(asCand, _W("\\"), _W("/"));
			if(IsAbsoluteFolderPath(sNorm))
			{
				if(cPlatform::FolderExists(sNorm))
					return cString::AddSlashAtEndW(sNorm);
				tWString sPar = cString::GetFilePathW(sNorm);
				if(IsAbsoluteFolderPath(sPar) && cPlatform::FolderExists(sPar))
					return cString::AddSlashAtEndW(sPar);
			}
			else if(!sWD.empty() && sNorm.find(_W("..")) == tWString::npos)
			{
				tWString sJoined = sWD + sNorm;
				if(cPlatform::FolderExists(sJoined))
					return cString::AddSlashAtEndW(sJoined);
				tWString sPar = cString::GetFilePathW(sJoined);
				if(IsAbsoluteFolderPath(sPar) && cPlatform::FolderExists(sPar))
					return cString::AddSlashAtEndW(sPar);
			}
			return _W("");
		};

		if(!asFilename.empty())
		{
			tWString sGot = TryFolder(asFilename);
			if(!sGot.empty()) return sGot;
			if(apEditor && apEditor->GetEngine())
			{
				tWString sFound = apEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::To8Char(asFilename));
				sGot = TryFolder(sFound);
				if(!sGot.empty()) return sGot;
			}
		}

		tWString sGot = TryFolder(asStartDir);
		if(!sGot.empty()) return sGot;

		if(!sDefaultSounds.empty() && cPlatform::FolderExists(sDefaultSounds))
			return sDefaultSounds;

		return sWD;
	}
}

//----------------------------------------------------------------------------------------
// CONSTRUCTORS
//----------------------------------------------------------------------------------------

cEditorWindowSoundBrowser::cEditorWindowSoundBrowser(iEditorBase* apEditor,
													 const tWString& asStartDir,
													 tWString& asFilename,
													 void* apCallbackObject, tGuiCallbackFunc apCallback)
	: iEditorWindowPopUp(apEditor, "Sound Browser", true, true, true, cVector2f(700, 492)),
	  iFileBrowser(ResolveInitialSoundDir(apEditor, asStartDir, asFilename)),
	  msFilename(asFilename)
{
	mpEditor = apEditor;

	mpCallbackObject = apCallbackObject;
	mpCallback = apCallback;
	mpTestSound = NULL;
	mpSoundEntity = NULL;

	mpBUp = NULL;
	mpCBCurrentDirectory = NULL;
	mpTBSearch = NULL;
	mpLBPlaces = NULL;
	mbSyncingPlaces = false;
	mbSyncingDirCombo = false;
	mpLBFiles = NULL;
	mpLblSoundInfo = NULL;
	mpChkAutoPlay = NULL;
	mpTBCurrentFileName = NULL;
	mpBPlayStop = NULL;
	mpBtnDesignSnt = NULL;
	mvButtons[0] = mvButtons[1] = NULL;
	mpVolFaderFrame = NULL;
	mpLblVolPct = NULL;
	mpWhiteGfx = NULL;
	mbDraggingVol = false;
	mvGfxTypes[0] = mvGfxTypes[1] = NULL;
	mvGfxButtons[0] = mvGfxButtons[1] = NULL;
	mbSpaceWasDown = false;

	AddCategory(_W("Sounds"), _W("*.snt"));
}

//----------------------------------------------------------------------------------------

cEditorWindowSoundBrowser::~cEditorWindowSoundBrowser()
{
	StopAndDestroyPreview();

	if(mpSet && mpSet->GetGui())
	{
		if(mpWhiteGfx)
		{
			mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
			mpWhiteGfx = NULL;
		}
		for(int i = 0; i < 2; ++i)
		{
			if(mvGfxButtons[i])
			{
				mpSet->GetGui()->DestroyGfx(mvGfxButtons[i]);
				mvGfxButtons[i] = NULL;
			}
		}
	}
}

//----------------------------------------------------------------------------------------
// PROTECTED METHODS
//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::StopAndDestroyPreview()
{
	if(mpSoundEntity)
	{
		mpSoundEntity->Stop(false);
		if(mpEditor && mpEditor->GetEditorWorld() && mpEditor->GetEditorWorld()->GetWorld())
			mpEditor->GetEditorWorld()->GetWorld()->DestroySoundEntity(mpSoundEntity);
		mpSoundEntity = NULL;
	}
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Sound Browser"));
	mpWindow->AddCallback(eGuiMessage_OnUpdate, this, kGuiCallback(Window_OnUpdate));

	const float fPad = 12.0f;
	const float fWinW = mvSize.x;
	const float fWinH = mvSize.y;
	const float fPlacesW = 152.0f;
	const float fTopY = 30.0f;

	// ---- Top Navigation Bar: Up button + Directory Combo + Live Search ----
	mpBUp = mpSet->CreateWidgetButton(cVector3f(fPad, fTopY, 0.1f), cVector2f(28, 24), _W(""), mpWindow);
	mpBUp->SetImage(mpSkin->GetGfx(eGuiSkinGfx_FilePickerUpButton), false);
	mpBUp->SetToolTip(_W("Go to parent folder"));
	mpBUp->SetToolTipEnabled(true);
	mpBUp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(UpButton_OnPressed));

	float fDirX = fPad + 34.0f;
	float fSearchW = 210.0f;
	float fDirW = fWinW - fDirX - fSearchW - fPad - 10.0f;
	mpCBCurrentDirectory = mpSet->CreateWidgetComboBox(cVector3f(fDirX, fTopY, 0.1f), cVector2f(fDirW, 24), _W(""), mpWindow);
	mpCBCurrentDirectory->SetCanEdit(false);
	mpCBCurrentDirectory->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(CurrentDirectory_OnSelectionChange));

	float fSearchX = fWinW - fPad - fSearchW;
	mpTBSearch = mpSet->CreateWidgetTextBox(cVector3f(fSearchX, fTopY, 0.1f), cVector2f(fSearchW, 24), _W(""), mpWindow);
	mpTBSearch->SetCallbackOnLostFocus(false);
	mpTBSearch->SetToolTip(_W("Filter sounds & folders by name"));
	mpTBSearch->SetToolTipEnabled(true);
	mpTBSearch->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Search_OnTextChange));

	// ---- Middle Content: Places Sidebar (Left) + Sound List (Right) ----
	float fListY = fTopY + 32.0f;
	float fListH = fWinH - fListY - 82.0f;

	cWidgetLabel* pLblPlaces = mpSet->CreateWidgetLabel(cVector3f(fPad, fListY - 1.0f, 0.1f), cVector2f(fPlacesW, 15.0f), _W("CATEGORIES"), mpWindow);
	pLblPlaces->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

	mpLBPlaces = mpSet->CreateWidgetListBox(cVector3f(fPad, fListY + 16.0f, 1.0f), cVector2f(fPlacesW, fListH - 46.0f), mpWindow);
	mpLBPlaces->SetBackgroundZ(0.001f);
	mpLBPlaces->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Places_OnSelectionChange));

	mpBtnDesignSnt = mpSet->CreateWidgetButton(cVector3f(fPad, fListY + fListH - 25.0f, 0.2f), cVector2f(fPlacesW, 25.0f), _W("+ New / Edit .snt"), mpWindow);
	mpBtnDesignSnt->SetToolTip(_W("Open the Visual .snt Sound Designer to create a new .snt or edit the selected one"));
	mpBtnDesignSnt->SetToolTipEnabled(true);
	mpBtnDesignSnt->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(DesignSnt_OnClick));

	float fFilesX = fPad + fPlacesW + 10.0f;
	float fFilesW = fWinW - fFilesX - fPad;
	mpLBFiles = mpSet->CreateWidgetMultiPropertyListBox(cVector3f(fFilesX, fListY, 1.0f), cVector2f(fFilesW, fListH), mpWindow);
	mpLBFiles->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(FileList_OnClick));
	mpLBFiles->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(FileList_OnDblClick));
	mpLBFiles->SetBackgroundZ(0.001f);
	mpLBFiles->AddColumn("", 0);
	mpLBFiles->SetColumnWidth(0, 24);
	mpLBFiles->AddColumn("Name", 1);
	mpLBFiles->SetColumnWidth(1, fFilesW - 196.0f);
	mpLBFiles->AddColumn("Size", 2);
	mpLBFiles->SetColumnWidth(2, 68);
	mpLBFiles->AddColumn("Modified", 3);
	mpLBFiles->SetColumnWidth(3, 98);

	// ---- Sound Metadata Strip ----
	float fInfoY = fListY + fListH + 8.0f;
	mpLblSoundInfo = mpSet->CreateWidgetLabel(cVector3f(fPad, fInfoY, 0.1f), cVector2f(fWinW - fPad * 2.0f - 104.0f, 18.0f),
		_W("Select a .snt sound to inspect properties & audition (Space to Play/Stop)"), mpWindow);
	mpLblSoundInfo->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	mpChkAutoPlay = mpSet->CreateWidgetCheckBox(cVector3f(fWinW - fPad - 96.0f, fInfoY - 1.0f, 0.1f), cVector2f(96.0f, 18.0f), _W("Auto-Play"), mpWindow);
	mpChkAutoPlay->SetChecked(sbAutoPlay, false);
	mpChkAutoPlay->SetToolTip(_W("Automatically audition sounds when clicked in the list"));
	mpChkAutoPlay->SetToolTipEnabled(true);
	mpChkAutoPlay->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AutoPlay_OnCheckChange));

	// ---- Bottom Bar: Play/Stop + Preview Volume Fader + File Name + Load / Cancel ----
	float fBotY = fWinH - 38.0f;

	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1, 1, 1), eGuiMaterial_Alpha);

	mpBPlayStop = mpSet->CreateWidgetButton(cVector3f(fPad, fBotY, 0.1f), cVector2f(32, 26), _W(""), mpWindow);
	mpBPlayStop->SetToolTip(_W("Play / Stop sound preview (Space)"));
	mpBPlayStop->SetToolTipEnabled(true);
	mpBPlayStop->SetEnabled(false);
	mpBPlayStop->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PlayStop_OnClick));

	float fFaderX = fPad + 38.0f;
	float fFaderW = 94.0f;
	mpVolFaderFrame = mpSet->CreateWidgetFrame(cVector3f(fFaderX, fBotY + 3.0f, 0.2f), cVector2f(fFaderW, 20.0f), false, mpWindow);
	mpVolFaderFrame->SetDrawBackground(false);
	mpVolFaderFrame->SetToolTip(_W("Preview Audition Volume (drag left/right to adjust live loudness)"));
	mpVolFaderFrame->SetToolTipEnabled(true);
	mpVolFaderFrame->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(VolFader_OnDraw));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(VolFader_MouseDown));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(VolFader_MouseMove));
	mpVolFaderFrame->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(VolFader_MouseUp));

	char szVol[16];
	snprintf(szVol, sizeof(szVol), "%d%%", (int)(sfPreviewVolume * 100.0f + 0.5f));
	mpLblVolPct = mpSet->CreateWidgetLabel(cVector3f(fFaderX + fFaderW + 4.0f, fBotY + 6.0f, 0.1f), cVector2f(34.0f, 16.0f), cString::To16Char(szVol), mpWindow);
	mpLblVolPct->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

	float fCancelX = fWinW - fPad - 78.0f;
	float fLoadX   = fCancelX - 84.0f;
	float fNameX   = fFaderX + fFaderW + 40.0f;
	float fNameW   = fLoadX - fNameX - 10.0f;

	mpTBCurrentFileName = mpSet->CreateWidgetTextBox(cVector3f(fNameX, fBotY, 0.1f), cVector2f(fNameW, 26), _W(""), mpWindow);
	mpTBCurrentFileName->SetForceCallBackOnEnter(true);
	mpTBCurrentFileName->SetCallbackOnLostFocus(false);
	mpTBCurrentFileName->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Button_OnPressed));

	mvButtons[0] = mpSet->CreateWidgetButton(cVector3f(fLoadX, fBotY, 0.1f), cVector2f(78, 26), _W("Load"), mpWindow);
	mvButtons[0]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mvButtons[1] = mpSet->CreateWidgetButton(cVector3f(fCancelX, fBotY, 0.1f), cVector2f(78, 26), _W("Cancel"), mpWindow);
	mvButtons[1]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mvGfxTypes[0] = mpSkin->GetGfx(eGuiSkinGfx_FilePickerIconFolder);
	mvGfxTypes[1] = mpSkin->GetGfx(eGuiSkinGfx_FilePickerIconSounds);

	tString vIconNames[] = { "gui_icon_play.tga", "gui_icon_stop.tga" };
	for(int i = 0; i < 2; ++i)
		mvGfxButtons[i] = mpEditor->LoadIconGfx(vIconNames[i], cVector2f(16, 16));

	// Pass abDestroyImage=false since cEditorWindowSoundBrowser owns & frees mvGfxButtons[0..1] in its destructor
	mpBPlayStop->SetImage(mvGfxButtons[0], false);

	PopulatePlacesList();
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::PopulatePlacesList()
{
	if(mpLBPlaces == NULL || mpEditor == NULL) return;
	mbSyncingPlaces = true;
	mpLBPlaces->ClearItems();
	mvPlacePaths.clear();

	auto AddPlace = [&](const tWString& asLabel, const tWString& asPath)
	{
		if(asPath.empty() || !cPlatform::FolderExists(asPath)) return;
		mpLBPlaces->AddItem(asLabel);
		mvPlacePaths.push_back(cString::AddSlashAtEndW(asPath));
	};

	tWString sSoundsRoot = cString::AddSlashAtEndW(mpEditor->GetMainLookUpDir(eDir_Sounds));
	AddPlace(_W("All Sounds"), sSoundsRoot);

	tWString sCustomStories = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + _W("custom_stories/");
	AddPlace(_W("Custom Stories"), sCustomStories);

	// Auto-populate top-level sound categories (ambient, doors, enemy, react, scare, etc.)
	if(cPlatform::FolderExists(sSoundsRoot))
	{
		tWStringList lstCats;
		cPlatform::FindFoldersInDir(lstCats, sSoundsRoot, false, false);
		std::vector<tWString> vSorted(lstCats.begin(), lstCats.end());
		std::sort(vSorted.begin(), vSorted.end());
		for(size_t i = 0; i < vSorted.size(); ++i)
		{
			if(vSorted[i].empty() || vSorted[i][0] == _W('.')) continue;
			tWString sPretty = vSorted[i];
			if(sPretty[0] >= _W('a') && sPretty[0] <= _W('z'))
				sPretty[0] = (wchar_t)(sPretty[0] - _W('a') + _W('A'));
			AddPlace(_W("  ") + sPretty, sSoundsRoot + vSorted[i]);
		}
	}

	// External Asset Packs (AMFP / Custom Pack) sound folders!
	std::vector<sAssetPackDirEntry> vPackSounds;
	cEditorAssetPacks::Get().GetPackSubDirs(eDir_Sounds, vPackSounds);
	for(size_t p = 0; p < vPackSounds.size(); ++p)
	{
		const sAssetPackDirEntry& pack = vPackSounds[p];
		AddPlace(pack.msTag + _W("All Sounds"), pack.msDir);

		tWStringList lstPackCats;
		cPlatform::FindFoldersInDir(lstPackCats, pack.msDir, false, false);
		std::vector<tWString> vSorted(lstPackCats.begin(), lstPackCats.end());
		std::sort(vSorted.begin(), vSorted.end());
		for(size_t i = 0; i < vSorted.size(); ++i)
		{
			if(vSorted[i].empty() || vSorted[i][0] == _W('.')) continue;
			tWString sPretty = vSorted[i];
			if(sPretty[0] >= _W('a') && sPretty[0] <= _W('z'))
				sPretty[0] = (wchar_t)(sPretty[0] - _W('a') + _W('A'));
			AddPlace(_W("  ") + pack.msTag + sPretty, pack.msDir + vSorted[i]);
		}
	}

	mbSyncingPlaces = false;
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::OnNavigate()
{
	StopAndDestroyPreview();
	if(mpBPlayStop)
	{
		mpBPlayStop->SetImage(mvGfxButtons[0], false);
		mpBPlayStop->SetEnabled(false);
	}
	UpdateCurrentDirectory();
	if(mpTBCurrentFileName)
		mpTBCurrentFileName->SetText(_W(""));
	if(mpTBSearch && !mpTBSearch->GetText().empty())
		mpTBSearch->SetText(_W(""));
	UpdateSoundInfoLabel();
	PopulateFileList();
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);

	if(abX)
	{
		InitBrowser();
	}
	else
	{
		StopAndDestroyPreview();
	}
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::UpdateCurrentDirectory()
{
	if(mpCBCurrentDirectory == NULL) return;

	mbSyncingDirCombo = true;
	mpCBCurrentDirectory->ClearItems();
	mpCBCurrentDirectory->AddItem(_W("<System Root>"));
	for(int i = 0; i < (int)mvCurrentDirFullPath.size(); ++i)
		mpCBCurrentDirectory->AddItem(mvCurrentDirFullPath[i]);
	mpCBCurrentDirectory->SetSelectedItem(mpCBCurrentDirectory->GetItemNum() - 1, false, false);
	mbSyncingDirCombo = false;

	tWString sFull = GetCurrentFullPath();
	if(!sFull.empty())
		mpEditor->GetEngine()->GetResources()->AddResourceDir(sFull, false, "*.snt");

	// Sync highlight in left Places sidebar
	if(mpLBPlaces)
	{
		mbSyncingPlaces = true;
		tWString sNormCur = cString::ToLowerCaseW(cString::ReplaceCharToW(sFull, _W("\\"), _W("/")));
		int lMatch = -1;
		for(int i = 0; i < (int)mvPlacePaths.size(); ++i)
		{
			tWString sNormP = cString::ToLowerCaseW(cString::ReplaceCharToW(mvPlacePaths[i], _W("\\"), _W("/")));
			if(sNormP == sNormCur) { lMatch = i; break; }
		}
		mpLBPlaces->SetSelectedItem(lMatch, false, false);
		mbSyncingPlaces = false;
	}
}

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::UpdateSoundInfoLabel()
{
	if(mpLblSoundInfo == NULL) return;
	if(mpSoundEntity == NULL || mpSoundEntity->GetData() == NULL)
	{
		mpLblSoundInfo->SetText(_W("Select a .snt sound to inspect properties & audition (Space to Play/Stop)"));
		return;
	}

	cSoundEntityData* pData = mpSoundEntity->GetData();
	char szBuf[256];
	snprintf(szBuf, sizeof(szBuf),
		"Vol: %.2f  |  Dist: %.1fm - %.1fm  |  Loop: %s  |  Stream: %s  |  Fade: %s",
		pData->GetVolume(),
		pData->GetMinDistance(),
		pData->GetMaxDistance(),
		pData->GetLoop() ? "Yes" : "No",
		pData->GetStream() ? "Yes" : "No",
		pData->GetUse3D() ? "3D" : "2D");
	mpLblSoundInfo->SetText(cString::To16Char(szBuf));
}

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::Window_OnUpdate(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSoundEntity && mpBPlayStop)
	{
		if(mpSoundEntity->IsStopped())
			mpBPlayStop->SetImage(mvGfxButtons[0], false);
		else
			mpBPlayStop->SetImage(mvGfxButtons[1], false);
	}

	// Spacebar = instant Play/Stop audition when not typing in Search or Filename box
	if(mpEditor && mpEditor->GetEngine() && mpSet)
	{
		iWidget* pFoc = mpSet->GetFocusedWidget();
		bool bTyping = (pFoc != NULL && pFoc->GetType() == eWidgetType_TextBox);
		bool bSpace = mpEditor->GetEngine()->GetInput()->GetKeyboard()->KeyIsDown(eKey_Space);
		if(bSpace && !mbSpaceWasDown && !bTyping && mpSoundEntity)
		{
			PlayStop_OnClick(mpBPlayStop, cGuiMessageData());
		}
		mbSpaceWasDown = bSpace;
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, Window_OnUpdate);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::CurrentDirectory_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingDirCombo || mpCBCurrentDirectory == NULL) return true;

	int lNumItems = mpCBCurrentDirectory->GetItemNum();
	int lSelection = mpCBCurrentDirectory->GetSelectedItem();
	if(lSelection < 0 || lSelection >= lNumItems - 1)
		return true;

	if(lSelection == 0)
	{
		mvCurrentDirFullPath.clear();
		NavigateTo(_W("<System Root>"));
	}
	else
	{
		tWString sDir = mpCBCurrentDirectory->GetItemText(lSelection);
		// Keep entries 0 .. lSelection-2, then NavigateTo pushes sDir as entry lSelection-1
		while((int)mvCurrentDirFullPath.size() > lSelection - 1)
			mvCurrentDirFullPath.pop_back();
		NavigateTo(sDir);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, CurrentDirectory_OnSelectionChange);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::UpButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(!mvCurrentDirFullPath.empty())
	{
		mvCurrentDirFullPath.pop_back();
		OnNavigate();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, UpButton_OnPressed);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::Places_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingPlaces || mpLBPlaces == NULL) return true;
	int lSel = mpLBPlaces->GetSelectedItem();
	if(lSel < 0 || lSel >= (int)mvPlacePaths.size()) return true;

	SetPathFromString(mvPlacePaths[lSel]);
	OnNavigate();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, Places_OnSelectionChange);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateFileList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, Search_OnTextChange);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::AutoPlay_OnCheckChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpChkAutoPlay)
		sbAutoPlay = mpChkAutoPlay->IsChecked();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, AutoPlay_OnCheckChange);

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::PopulateFileList()
{
	if(mpLBFiles == NULL) return;
	mpLBFiles->ClearItems();

	tWString sCurrentFullPath = GetCurrentFullPath();
	if(sCurrentFullPath == _W(""))
	{
		for(int i = 0; i < (int)mvSystemRootFolders.size(); ++i)
		{
			cWidgetItem* pItem = mpLBFiles->AddItem();
			pItem->AddProperty(mvGfxTypes[0]);
			pItem->AddProperty(mvSystemRootFolders[i]);
			pItem->AddProperty(_W(""));
			pItem->AddProperty(_W(""));
		}
		return;
	}

	tWString sFilter = mpTBSearch ? cString::ToLowerCaseW(mpTBSearch->GetText()) : _W("");

	tWStringList lstFilesAndFolders;
	GetFilesAndFoldersInCurrentPath(0, lstFilesAndFolders);
	tWStringListIt it = lstFilesAndFolders.begin();

	int lSelectedItem = -1;
	int lRowIdx = 0;
	for(; it != lstFilesAndFolders.end(); ++it)
	{
		tWString sFilename = *it;
		if(!sFilter.empty())
		{
			tWString sLow = cString::ToLowerCaseW(sFilename);
			if(sLow.find(sFilter) == tWString::npos)
				continue;
		}

		tWString sFilenameFullPath = sCurrentFullPath + sFilename;
		cWidgetItem* pItem = mpLBFiles->AddItem();
		if(!msFilename.empty() && sFilenameFullPath == msFilename)
			lSelectedItem = lRowIdx;

		eFileBrowserFileType type = GetFileTypeByName(sFilename);
		cGuiGfxElement* pGfx = NULL;
		tWString sFileDate = cString::To16Char(cPlatform::FileModifiedDate(sFilenameFullPath).ToString());
		tWString sFileSize;
		if(type == eFileBrowserFileType_Folder)
		{
			pGfx = mvGfxTypes[0];
		}
		else
		{
			pGfx = mvGfxTypes[1];
			sFileSize = GetHumanReadableSize(cPlatform::GetFileSize(sFilenameFullPath));
		}

		pItem->AddProperty(pGfx);
		pItem->AddProperty(sFilename);
		pItem->AddProperty(sFileSize);
		pItem->AddProperty(sFileDate);
		++lRowIdx;
	}
	if(lSelectedItem != -1)
		mpLBFiles->SetSelectedItem(lSelectedItem, true, true);
}

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::FileList_OnClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	cWorld* pWorld = (mpEditor && mpEditor->GetEditorWorld()) ? mpEditor->GetEditorWorld()->GetWorld() : NULL;
	if(pWorld == NULL || mpLBFiles == NULL) return true;

	int lSelection = mpLBFiles->GetSelectedItem();
	tWString sPath = _W("");
	if(lSelection >= 0)
	{
		cWidgetItem* pItem = mpLBFiles->GetItem(lSelection);
		if(pItem && pItem->GetProperty(1))
			sPath = pItem->GetProperty(1)->GetText();
	}

	StopAndDestroyPreview();

	if(!sPath.empty())
	{
		tWString sFullCand = GetCurrentFullPath() + sPath;
		if(cPlatform::FolderExists(sFullCand) == false && cPlatform::FileExists(sFullCand))
		{
			mpSoundEntity = pWorld->CreateSoundEntity("", cString::To8Char(sPath), false);
			if(mpSoundEntity)
			{
				mpSoundEntity->SetForcePlayAsGUISound(true);
				float fDefVol = mpSoundEntity->GetData() ? mpSoundEntity->GetData()->GetVolume() : 1.0f;
				mpSoundEntity->SetVolume(cMath::Clamp(fDefVol, 0.05f, 1.0f));
				if(sbAutoPlay)
				{
					mpSoundEntity->Play(false);
					ApplyLivePreviewVolume();
				}
				else
					mpSoundEntity->Stop(false);
			}
			else
			{
				sPath = _W("");
			}
		}
		else
		{
			sPath = _W("");
		}

		if(mpTBCurrentFileName)
			mpTBCurrentFileName->SetText(sPath);
	}

	if(mpBPlayStop)
	{
		mpBPlayStop->SetEnabled(mpSoundEntity != NULL);
		if(mpSoundEntity == NULL)
			mpBPlayStop->SetImage(mvGfxButtons[0], false);
	}
	UpdateSoundInfoLabel();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, FileList_OnClick);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::FileList_OnDblClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpLBFiles == NULL) return true;
	int lSel = mpLBFiles->GetSelectedItem();
	if(lSel < 0) return true;
	cWidgetItem* pItem = mpLBFiles->GetItem(lSel);
	if(pItem == NULL || pItem->GetProperty(1) == NULL) return true;

	tWString sPath = pItem->GetProperty(1)->GetText();
	if(NavigateTo(sPath) == false)
	{
		Button_OnPressed(mvButtons[0], cGuiMessageData());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, FileList_OnDblClick);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::PlayStop_OnClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSoundEntity == NULL)
		return true;

	if(mpSoundEntity->IsStopped())
	{
		mpSoundEntity->Play(false);
		ApplyLivePreviewVolume();
	}
	else
	{
		mpSoundEntity->Stop(false);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, PlayStop_OnClick);

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::ApplyLivePreviewVolume()
{
	if(mpSoundEntity == NULL) return;
	for(int i = 0; i < 3; ++i)
	{
		if(cSoundEntry* pEntry = mpSoundEntity->GetSoundEntry((eSoundEntityType)i, true))
			pEntry->SetVolumeMul(sfPreviewVolume);
	}
}

void cEditorWindowSoundBrowser::UpdateVolumeFromMouse(float afGlobalX)
{
	if(mpVolFaderFrame == NULL) return;
	cVector3f vPos = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vSz = mpVolFaderFrame->GetSize();
	float fPad = 5.0f;
	float fTrackW = cMath::Max(1.0f, vSz.x - fPad * 2.0f);
	sfPreviewVolume = cMath::Clamp((afGlobalX - (vPos.x + fPad)) / fTrackW, 0.0f, 1.0f);

	if(mpLblVolPct)
	{
		char szVol[16];
		snprintf(szVol, sizeof(szVol), "%d%%", (int)(sfPreviewVolume * 100.0f + 0.5f));
		mpLblVolPct->SetText(cString::To16Char(szVol));
	}
	ApplyLivePreviewVolume();
}

bool cEditorWindowSoundBrowser::VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpVolFaderFrame == NULL || mpWhiteGfx == NULL) return true;
	cVector3f vP = mpVolFaderFrame->GetGlobalPosition();
	cVector2f vS = mpVolFaderFrame->GetSize();
	float fZ = vP.z + 0.2f;

	float fPad = 5.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = vS.x - fPad * 2.0f;
	float fTrackH = 6.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	// Track groove + subtle border
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ), cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), cColor(0.28f, 0.32f, 0.40f, 0.9f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.05f), cVector2f(fTrackW, fTrackH), cColor(0.10f, 0.12f, 0.16f, 1.0f));

	// Color-coded volume fill (Emerald -> Amber -> Crimson)
	float fFillW = fTrackW * sfPreviewVolume;
	cColor colFill = (sfPreviewVolume < 0.68f) ? cColor(0.16f, 0.78f, 0.52f, 1.0f)
				   : (sfPreviewVolume < 0.88f) ? cColor(0.96f, 0.68f, 0.16f, 1.0f)
											   : cColor(0.92f, 0.30f, 0.34f, 1.0f);
	if(fFillW > 0.5f)
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.10f), cVector2f(fFillW, fTrackH), colFill);

	// Draggable mixer thumb handle
	float fThumbX = fTrackX + fFillW - 4.0f;
	float fThumbY = vP.y + 2.0f;
	float fThumbH = vS.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX - 1.0f, fThumbY - 1.0f, fZ + 0.15f), cVector2f(10.0f, fThumbH + 2.0f), cColor(0.06f, 0.08f, 0.12f, 0.95f));
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX, fThumbY, fZ + 0.20f), cVector2f(8.0f, fThumbH),
		mbDraggingVol ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.86f, 0.90f, 0.96f, 1.0f));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, VolFader_OnDraw);

bool cEditorWindowSoundBrowser::VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	mbDraggingVol = true;
	UpdateVolumeFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, VolFader_MouseDown);

bool cEditorWindowSoundBrowser::VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbDraggingVol)
		UpdateVolumeFromMouse(aData.mvPos.x);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, VolFader_MouseMove);

bool cEditorWindowSoundBrowser::VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbDraggingVol = false;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, VolFader_MouseUp);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::DesignSnt_OnClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	StopAndDestroyPreview();
	tWString sInitial = _W("");
	if(mpTBCurrentFileName && !mpTBCurrentFileName->GetText().empty())
	{
		tWString sCandidate = GetCurrentFullPath() + mpTBCurrentFileName->GetText();
		if(cPlatform::FileExists(sCandidate) && cString::ToLowerCaseW(cString::GetFileExtW(sCandidate)) == _W("snt"))
			sInitial = sCandidate;
	}
	if(mpEditor)
		mpEditor->ShowSoundDesigner(sInitial, this, kGuiCallback(Designer_OnSaved));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, DesignSnt_OnClick);

bool cEditorWindowSoundBrowser::Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateFileList();
	UpdateSoundInfoLabel();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, Designer_OnSaved);

//----------------------------------------------------------------------------------------

bool cEditorWindowSoundBrowser::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mvButtons[0] || apWidget == mpTBCurrentFileName)
	{
		tWString sFilenameFullPath = GetCurrentFullPath() + (mpTBCurrentFileName ? mpTBCurrentFileName->GetText() : _W(""));
		bool bFileExists = cPlatform::FileExists(sFilenameFullPath);

		if(bFileExists)
			msFilename = sFilenameFullPath;

		Close(bFileExists);
	}
	else if(apWidget == mvButtons[1])
	{
		Close(false);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowSoundBrowser, Button_OnPressed);

//----------------------------------------------------------------------------------------

void cEditorWindowSoundBrowser::Close(bool abReturnFile)
{
	StopAndDestroyPreview();
	int lIntMessageData = (int)(abReturnFile);
	if(mpCallback && mpCallbackObject)
		mpCallback(mpCallbackObject, NULL, cGuiMessageData(lIntMessageData));

	SetActive(false);
}

//----------------------------------------------------------------------------------------
