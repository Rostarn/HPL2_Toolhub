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

#include "gui/GuiPopUpFilePicker.h"

#include "gui/GuiTypes.h"

#include "system/LowLevelSystem.h"
#include "system/Platform.h"
#include "system/String.h"

#include "math/Math.h"

#include "resources/Resources.h"

#include "graphics/FontData.h"

#include "gui/Gui.h"
#include "gui/GuiSkin.h"
#include "gui/GuiSet.h"

#include "gui/WidgetTextBox.h"
#include "gui/WidgetMultiPropertyListBox.h"
#include "gui/WidgetListBox.h"
#include "gui/WidgetWindow.h"
#include "gui/WidgetButton.h"
#include "gui/WidgetComboBox.h"
#include "gui/WidgetLabel.h"
#include "gui/WidgetFrame.h"

#ifndef WIN32
#include <cstdlib>
#endif

namespace hpl {

	namespace
	{
		static cVector2f ComputePickerSize(cGuiSet* apSet)
		{
			cVector2f vVirt = apSet ? apSet->GetVirtualSize() : cVector2f(1280, 720);
			float fW = cMath::Clamp(vVirt.x - 32.0f, 520.0f, 760.0f);
			float fH = cMath::Clamp(vVirt.y - 44.0f, 400.0f, 540.0f);
			return cVector2f(fW, fH);
		}
	}

	/////////////////////////////////////////////////////////////////////////////////
	// CONSTRUCTORS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	cGuiPopUpFilePicker::cGuiPopUpFilePicker(cGuiSet* apSet, cGuiSkin* apSkin,
											 eFilePickerType aType, 
											 const tWString &asStartPath, bool abShowHiddenFiles,
											 void *apCallbackObject, tGuiCallbackFunc apCallback, 
											 const tWString& asStartFilename)
		: iGuiPopUp(apSet, true, ComputePickerSize(apSet)),
		  iFileBrowser(asStartPath, abShowHiddenFiles)
	{
		mpSkin = apSkin;

		mPickerType = aType;

		mpCallbackObject = apCallbackObject;
		mpCallback = apCallback;
		mbCallbackInvoked = false;
		mbUpdatingPlaces = false;
		mbFolderSelectMode = false;

		msStartFilename = cString::GetFileNameW(asStartFilename);
		if(msStartFilename.empty())
			msStartFilename = cString::GetFileNameW(asStartPath);

		if(msStartFilename == asStartPath)
			msStartFilename.clear();

		mpSaveFileDest = NULL;
		mpLoadFileListDest = NULL;
		for(int i=0; i<3; ++i) mvButtons[i] = NULL;
		mpCurrentDirectory = NULL;
		mpPathInput = NULL;
		mpBtnGo = NULL;
		mpPlacesList = NULL;
		mpSearchInput = NULL;
		mpBtnClearSearch = NULL;
		mpLblFileName = NULL;
		mpCurrentFileName = NULL;
		mpFileList = NULL;
		mpFilterList = NULL;
		mpStatusLabel = NULL;
		mpGfxUpButton = NULL;
		for(int i=0; i<6; ++i) mvGfxFileTypeIcons[i] = NULL;
	}

    //-------------------------------------------------------------------------------

	cGuiPopUpFilePicker::~cGuiPopUpFilePicker()
	{
		// All child widgets are owned by mpWindow and destroyed cleanly in ~iGuiPopUp()
	}

	//-------------------------------------------------------------------------------

	/////////////////////////////////////////////////////////////////////////////////
	// PUBLIC METHODS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	void cGuiPopUpFilePicker::SetSaveFileDest( tWString &asFileName )
	{
		mpSaveFileDest = &asFileName;

		if(mpCurrentFileName)
			mpCurrentFileName->SetText(cString::GetFileNameW(asFileName));
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpFilePicker::SetLoadFileListDest( tWStringVec &asFileList )
	{
		mpLoadFileListDest = &asFileList;
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpFilePicker::SetFolderSelectMode(bool abX, const tWString& asTitle)
	{
		mbFolderSelectMode = abX;
		if(!abX) return;

		if(mpWindow && !asTitle.empty())
			mpWindow->SetText(asTitle);
		if(mpLblFileName)
			mpLblFileName->SetText(_W("Folder:"));
		if(mvButtons[1])
			mvButtons[1]->SetText(_W("Select Folder"));
		if(mpCurrentFileName)
		{
			mpCurrentFileName->SetText(_W(""));
			mpCurrentFileName->SetToolTip(_W("Select a folder below or navigate inside it, then click Select Folder"));
		}
		SetStatusMessage(_W("Navigate into or highlight a folder, then click Select Folder."), false);
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::AddCustomPlace(const tWString& asLabel, const tWString& asTargetPath)
	{
		if(mpPlacesList == NULL || asLabel.empty() || asTargetPath.empty()) return;
		if(!cPlatform::FolderExists(asTargetPath)) return;

		mbUpdatingPlaces = true;
		mpPlacesList->AddItem(asLabel);
		mvPlaceTargets.push_back(asTargetPath);
		mbUpdatingPlaces = false;
	}

	//-------------------------------------------------------------------------------

	/////////////////////////////////////////////////////////////////////////////////
	// PROTECTED METHODS
	/////////////////////////////////////////////////////////////////////////////////

	//-------------------------------------------------------------------------------

	void cGuiPopUpFilePicker::OnCloseSpecific()
	{
		if(!mbCallbackInvoked)
		{
			mbCallbackInvoked = true;
			int lIntMessageData = 0;
			RunCallback(mpCallbackObject, mpCallback, NULL, cGuiMessageData(lIntMessageData), true);
		}
	}

	//-------------------------------------------------------------------------------

	tWString cGuiPopUpFilePicker::CleanUserPathInput(const tWString& asRaw) const
	{
		tWString s = asRaw;

		// Trim leading whitespace & line breaks
		size_t lStart = 0;
		while(lStart < s.size() && (s[lStart] == _W(' ') || s[lStart] == _W('\t') || s[lStart] == _W('\r') || s[lStart] == _W('\n')))
			++lStart;

		size_t lEnd = s.size();
		while(lEnd > lStart && (s[lEnd - 1] == _W(' ') || s[lEnd - 1] == _W('\t') || s[lEnd - 1] == _W('\r') || s[lEnd - 1] == _W('\n')))
			--lEnd;

		s = s.substr(lStart, lEnd - lStart);

		// Strip surrounding matching quotes (e.g. from Windows "Copy as path")
		if(s.size() >= 2 && ((s[0] == _W('"') && s[s.size()-1] == _W('"')) || (s[0] == _W('\'') && s[s.size()-1] == _W('\''))))
			s = s.substr(1, s.size() - 2);

		s = cString::ReplaceCharToW(s, _W("\\"), _W("/"));

#ifndef WIN32
		if(!s.empty() && s[0] == _W('~') && (s.size() == 1 || s[1] == _W('/')))
		{
			const char* pHome = getenv("HOME");
			if(pHome && pHome[0])
				s = cString::To16Char(pHome) + s.substr(1);
		}
#endif
		return s;
	}

	//-------------------------------------------------------------------------------

	void cGuiPopUpFilePicker::SetStatusMessage(const tWString& asMsg, bool abIsError)
	{
		if(mpStatusLabel == NULL) return;
		mpStatusLabel->SetText(asMsg);
		if(mpSkin && mpSkin->IsModernDarkTheme())
		{
			const cGuiSkinThemeColors& tc = mpSkin->GetThemeColors();
			if(abIsError)
				mpStatusLabel->SetDefaultFontColor(tc.mbLightMode ? cColor(0.76f, 0.16f, 0.16f, 1.0f) : cColor(0.95f, 0.42f, 0.42f, 1.0f));
			else
				mpStatusLabel->SetDefaultFontColor(tc.mTextMuted);
		}
		else
		{
			mpStatusLabel->SetDefaultFontColor(abIsError ? cColor(0.9f, 0.25f, 0.25f, 1.0f) : cColor(0.2f, 0.2f, 0.2f, 1.0f));
		}
	}

	//-------------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::TryNavigatePathInput(const tWString& asRawInput, bool abAllowAutoTriggerFile)
	{
		tWString sClean = CleanUserPathInput(asRawInput);
		if(sClean.empty()) return false;

		// 1. Direct special tokens
		if(sClean == _W("<System Root>") || sClean == _W("<Personal Folder>") || sClean == _W("<Game Folder>"))
		{
			return NavigateTo(sClean);
		}

		// 2. Existing absolute or relative folder
		tWString sCurFull = GetCurrentFullPath();
		if(cPlatform::FolderExists(sClean))
		{
			SetPathFromString(sClean);
			OnNavigate();
			return true;
		}
		if(!sCurFull.empty() && cPlatform::FolderExists(sCurFull + sClean))
		{
			return NavigateTo(sClean);
		}

		// 3. Could be a full or relative path pointing to a file (existing or to-be-saved)
		tWString sDir = cString::GetFilePathW(sClean);
		tWString sFile = cString::GetFileNameW(sClean);
		if(!sDir.empty())
		{
			tWString sResolvedDir;
			if(cPlatform::FolderExists(sDir))
				sResolvedDir = sDir;
			else if(!sCurFull.empty() && cPlatform::FolderExists(sCurFull + sDir))
				sResolvedDir = sCurFull + sDir;

			if(!sResolvedDir.empty())
			{
				SetPathFromString(sResolvedDir);
				OnNavigate();
				if(!sFile.empty() && mpCurrentFileName)
				{
					mpCurrentFileName->SetText(sFile);
					mpSet->SetFocusedWidget(mpCurrentFileName);
					mpCurrentFileName->SetSelectedText();

					if(abAllowAutoTriggerFile)
					{
						tWString sFullFile = GetCurrentFullPath() + sFile;
						if(mPickerType == eFilePickerType_Load && cPlatform::FileExists(sFullFile))
						{
							BuildLoadFileList();
							ClosePopUp(true);
							return true;
						}
						else if(mPickerType == eFilePickerType_Save)
						{
							// Re-enter standard save confirmation flow with the new folder + filename
							Button_Pressed(mvButtons[1], cGuiMessageData());
							return true;
						}
					}
					else
					{
						SetStatusMessage(_W("Navigated to folder. Press Enter or click Open/Save to confirm."), false);
					}
				}
				return true;
			}
		}

		SetStatusMessage(_W("Path not found: ") + sClean, true);
		return false;
	}

	//-------------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
	{
		/////////////////////////////
		// Go Up one folder button
		if(apWidget == mvButtons[0])
		{
			NavigateUp();
		}
		/////////////////////////////
		// Go to typed/pasted path button
		else if(apWidget == mpBtnGo)
		{
			if(mpPathInput)
				TryNavigatePathInput(mpPathInput->GetText(), false);
		}
		/////////////////////////////
		// Clear search filter button
		else if(apWidget == mpBtnClearSearch)
		{
			if(mpSearchInput)
			{
				mpSearchInput->SetText(_W(""));
				PopulateFileList();
			}
		}
		/////////////////////////////
		// Save/Load button or Enter in filename field
		else if(apWidget == mvButtons[1] ||
				apWidget == mpCurrentFileName)
		{
			tWString sRawName = mpCurrentFileName ? mpCurrentFileName->GetText() : _W("");
			tWString sCleanName = CleanUserPathInput(sRawName);

			if(mbFolderSelectMode)
			{
				tWString sCurFull = GetCurrentFullPath();
				tWString sChosenDir;
				if(sCleanName.empty())
				{
					sChosenDir = sCurFull;
				}
				else if(cPlatform::FolderExists(sCleanName))
				{
					sChosenDir = sCleanName;
				}
				else if(!sCurFull.empty() && cPlatform::FolderExists(sCurFull + sCleanName))
				{
					sChosenDir = sCurFull + sCleanName;
				}
				else if(!sCurFull.empty() && cPlatform::FileExists(sCurFull + sCleanName))
				{
					sChosenDir = sCurFull;
				}
				else
				{
					SetStatusMessage(_W("Folder does not exist: ") + sCleanName, true);
					return true;
				}

				if(sChosenDir.empty())
				{
					SetStatusMessage(_W("Please open a drive or folder first."), true);
					return true;
				}

				sChosenDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(sChosenDir, _W("\\"), _W("/")));
				if(mpLoadFileListDest)
				{
					mpLoadFileListDest->clear();
					mpLoadFileListDest->push_back(sChosenDir);
				}
				if(mpSaveFileDest)
					*mpSaveFileDest = sChosenDir;
				ClosePopUp(true);
				return true;
			}

			if(sCleanName.empty())
			{
				SetStatusMessage(_W("File name must not be empty."), true);
				return true;
			}

			// If user typed or pasted a full/relative path (with slashes or drive prefix) or a subfolder name:
			bool bHasPathSep = (sCleanName.find(_W('/')) != tWString::npos) ||
							   (sCleanName.size() >= 2 && sCleanName[1] == _W(':'));
			if(bHasPathSep || cPlatform::FolderExists(GetCurrentFullPath() + sCleanName))
			{
				if(TryNavigatePathInput(sRawName, true))
				{
					// If we navigated into a folder (and filename wasn't replaced with a file leaf), clear filename box
					if(mpCurrentFileName && mpCurrentFileName->GetText() == sRawName)
						mpCurrentFileName->SetText(_W(""));
					return true;
				}
				return true;
			}

			// Sync cleaned filename back to textbox
			if(mpCurrentFileName && sCleanName != sRawName)
				mpCurrentFileName->SetText(sCleanName);

			tWString sFilenameFullPath = GetCurrentFullPath() + sCleanName;
			bool bFileExists = cPlatform::FileExists(sFilenameFullPath);

			switch(mPickerType)
			{
			case eFilePickerType_Save:
				if(!mvCategories.empty() && !mvCategories[0]->mvFilters.empty())
				{
					tWString sFirstFilter = mvCategories[0]->mvFilters[0];
					if(sFirstFilter.size() > 2 && sFirstFilter != _W("*.*"))
					{
						tWString sTargetExt = cString::ToLowerCaseW(cString::SubW(sFirstFilter, 2));
						tWString sCurExt = cString::ToLowerCaseW(cString::GetFileExtW(sFilenameFullPath));
						if(sCurExt != sTargetExt)
						{
							tWString sExt = cString::SubW(sFirstFilter, 1);
							mpCurrentFileName->SetText(sCleanName + sExt);
							sFilenameFullPath += sExt;

							bFileExists = bFileExists || cPlatform::FileExists(sFilenameFullPath);
						}
					}
				}
				
				if(bFileExists)
				{
					mpSet->CreatePopUpMessageBox(	_W("Warning"), 
													_W("File already exists. Overwrite?"),
													_W("Yes"), _W("No"), 
													this, kGuiCallback(MessageBoxReturnCallback));
				}
				else
				{
					BuildSaveFileName();
					ClosePopUp(true);
				}

				break;
			case eFilePickerType_Load:
				if(bFileExists==false)
				{
					SetStatusMessage(_W("File does not exist: ") + sCleanName, true);
				}
				else
				{
					BuildLoadFileList();
					ClosePopUp(true);
				}
				break;
			default:
				break;
			}
		}
		/////////////////////////////
		// Cancel button
		else if(apWidget == mvButtons[2])
		{
			ClosePopUp(false);
		}
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, Button_Pressed);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::MessageBoxReturnCallback( iWidget* apWidget, const cGuiMessageData& aData)
	{
		/////////////////////////
		// If button pressed is 0 (Yes)
		if(aData.mlVal == 0)
		{
			switch(mPickerType)
			{
			case eFilePickerType_Load:
				break;
			case eFilePickerType_Save:
				BuildSaveFileName();
				ClosePopUp(true);
				break;
			}
		}
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, MessageBoxReturnCallback);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::Directory_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
	{
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, Directory_OnSelectionChange);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::PathInput_OnEnter(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(mpPathInput)
			TryNavigatePathInput(mpPathInput->GetText(), false);
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, PathInput_OnEnter);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::Places_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
	{
		if(mbUpdatingPlaces || mpPlacesList == NULL) return true;
		int lSel = mpPlacesList->GetSelectedItem();
		if(lSel < 0 || lSel >= (int)mvPlaceTargets.size()) return true;

		const tWString& sTarget = mvPlaceTargets[lSel];
		if(sTarget == _W("<System Root>") || sTarget == _W("<Personal Folder>") || sTarget == _W("<Game Folder>"))
		{
			NavigateTo(sTarget);
		}
		else if(cPlatform::FolderExists(sTarget))
		{
			SetPathFromString(sTarget);
			OnNavigate();
		}
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, Places_OnSelectionChange);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::SearchInput_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
	{
		PopulateFileList();
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, SearchInput_OnChange);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::FileList_OnSelectionDblClick(iWidget* apWidget, const cGuiMessageData& aData)
	{
		/////////////////////////////////////
		// Get path item which got the double click
		int lSelected = mpFileList->GetSelectedItem();
		if(lSelected < 0) return true;
		cWidgetItem* pItem = mpFileList->GetItem(lSelected);
		if(pItem == NULL || pItem->GetProperty(1) == NULL) return true;
		tWString sPath = pItem->GetProperty(1)->GetText();

		// Try to navigate to path (if folder)
		if(NavigateTo(sPath)==false)
		{
			// Simulate Load/Save Button press
			Button_Pressed(mvButtons[1], cGuiMessageData());
		}

		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, FileList_OnSelectionDblClick);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::FileList_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
	{
		// If at Windows system root (drive list), do nothing
		tWString sCurPath = GetCurrentFullPath();
		if(sCurPath.empty()) return true;

		int lSelection = mpFileList->GetSelectedItem();
		tWString sPath = _W("");

		if(lSelection != -1) 
		{
			cWidgetItem* pItem = (cWidgetItem*)mpFileList->GetItem(lSelection);
			if(pItem && pItem->GetProperty(1))
				sPath = pItem->GetProperty(1)->GetText();
		}

		if(mbFolderSelectMode)
		{
			if(sPath != _W("") && cPlatform::FolderExists(sCurPath + sPath))
			{
				mpCurrentFileName->SetText(sPath);
				SetStatusMessage(sCurPath + sPath + _W("/"), false);
			}
			else
			{
				mpCurrentFileName->SetText(_W(""));
				SetStatusMessage(sCurPath, false);
			}
			return true;
		}

		if(sPath != _W("") && cPlatform::FolderExists(sCurPath + sPath) == false)
		{
			mpCurrentFileName->SetText( sPath );
			SetStatusMessage(sCurPath + sPath, false);
		}

		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, FileList_OnSelectionChange);

	//-------------------------------------------------------------------------

	bool cGuiPopUpFilePicker::FilterList_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
	{
		PopulateFileList();
		return true;
	}
	kGuiCallbackDeclaredFuncEnd(cGuiPopUpFilePicker, FilterList_OnSelectionChange);

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::BuildSaveFileName()
	{
		if(mpSaveFileDest)
			*mpSaveFileDest = GetCurrentFullPath() + mpCurrentFileName->GetText();
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::BuildLoadFileList()
	{
		if(mpLoadFileListDest == NULL) return;
		mpLoadFileListDest->clear();

		mpLoadFileListDest->push_back(GetCurrentFullPath() + mpCurrentFileName->GetText());
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::OnAddFilter()
	{
		mpFilterList->ClearItems();
		
		for(int i=0;i<(int)mvCategories.size();++i)
		{
			cFileBrowserCategory* pCat = mvCategories[i];

			tWString sFilterText = pCat->msName + _W(" (");

			for(int j=0;j <(int)pCat->mvFilters.size();++j)
			{
				if(j!=0) sFilterText += _W(", ");

				sFilterText += pCat->mvFilters[j];
			}

			sFilterText += _W(")");

			mpFilterList->AddItem(sFilterText);
		}

		mpFilterList->SetSelectedItem(0);
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::PopulatePlacesList()
	{
		if(mpPlacesList == NULL) return;
		mbUpdatingPlaces = true;
		mpPlacesList->ClearItems();
		mvPlaceTargets.clear();

		auto AddPlace = [&](const tWString& asLabel, const tWString& asTarget)
		{
			mpPlacesList->AddItem(asLabel);
			mvPlaceTargets.push_back(asTarget);
		};

		tWString sGameBase = iFileBrowser::msGameDir;
		if(sGameBase.empty())
			sGameBase = cPlatform::GetWorkingDir();
		sGameBase = cString::ReplaceCharToW(sGameBase, _W("\\"), _W("/"));
		if(!sGameBase.empty() && sGameBase[sGameBase.size()-1] != _W('/'))
			sGameBase += _W("/");

		if(cPlatform::FolderExists(sGameBase))
		{
			AddPlace(_W("Game Folder"), sGameBase);

			struct { const wchar_t* pLabel; const wchar_t* pSub; } kSubPlaces[] = {
				{ L"Custom Stories", L"custom_stories" },
				{ L"Maps",           L"maps" },
				{ L"Entities",       L"entities" },
				{ L"Static Objects", L"static_objects" },
				{ L"Textures",       L"textures" },
				{ L"Particles",      L"particles" },
			};
			for(int i = 0; i < 6; ++i)
			{
				tWString sSubPath = sGameBase + tWString(kSubPlaces[i].pSub);
				if(cPlatform::FolderExists(sSubPath))
					AddPlace(tWString(kSubPlaces[i].pLabel), sSubPath);
			}
		}

		if(!iFileBrowser::msPersonalDir.empty())
			AddPlace(_W("Personal Folder"), _W("<Personal Folder>"));

#ifndef WIN32
		const char* pHome = getenv("HOME");
		if(pHome && pHome[0])
		{
			tWString sHome = cString::To16Char(pHome);
			if(cPlatform::FolderExists(sHome))
				AddPlace(_W("Home"), sHome);
		}
#endif

		AddPlace(_W("System Root"), _W("<System Root>"));

#ifdef WIN32
		unsigned long lDrives = cPlatform::GetSystemAvailableDrives();
		wchar_t cDrive = L'A';
		while(lDrives)
		{
			if(lDrives & 1)
			{
				tWString sLabel;
				sLabel += cDrive;
				sLabel += _W(":\\");
				tWString sTarget;
				sTarget += cDrive;
				sTarget += _W(":/");
				AddPlace(_W("Drive ") + sLabel, sTarget);
			}
			++cDrive;
			lDrives >>= 1;
		}
#endif

		mbUpdatingPlaces = false;
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::OnNavigate()
	{
		tWString sCurFull = GetCurrentFullPath();

		if(mpPathInput)
			mpPathInput->SetText(sCurFull.empty() ? _W("<System Root>") : sCurFull);

		// Clear search query when switching folders so new directory is never hidden
		if(mpSearchInput && !mpSearchInput->GetText().empty())
			mpSearchInput->SetText(_W(""));

		if(mbFolderSelectMode && mpCurrentFileName)
			mpCurrentFileName->SetText(_W(""));

		// Sync active highlight in Places sidebar
		if(mpPlacesList)
		{
			mbUpdatingPlaces = true;
			tWString sNormCur = cString::ToLowerCaseW(cString::ReplaceCharToW(sCurFull, _W("\\"), _W("/")));
			while(sNormCur.size() > 1 && sNormCur[sNormCur.size()-1] == _W('/'))
				sNormCur.erase(sNormCur.size()-1);

			int lMatch = -1;
			for(int i = 0; i < (int)mvPlaceTargets.size(); ++i)
			{
				tWString sT = mvPlaceTargets[i];
				if(sT == _W("<System Root>"))
				{
					if(sCurFull.empty() || sNormCur == _W("/")) { lMatch = i; break; }
					continue;
				}
				if(sT == _W("<Personal Folder>"))
					sT = iFileBrowser::msPersonalDir;
				tWString sNormT = cString::ToLowerCaseW(cString::ReplaceCharToW(sT, _W("\\"), _W("/")));
				while(sNormT.size() > 1 && sNormT[sNormT.size()-1] == _W('/'))
					sNormT.erase(sNormT.size()-1);
				if(!sNormT.empty() && sNormT == sNormCur)
				{
					lMatch = i;
					break;
				}
			}
			mpPlacesList->SetSelectedItem(lMatch, false, false);
			mbUpdatingPlaces = false;
		}

		PopulateFileList();
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::PopulateFileList()
	{
		int lSelectedCategoryIndex = mpFilterList->GetSelectedItem();
		if(lSelectedCategoryIndex < 0) return;

		mpFileList->ClearItems();

		tWString sCurrentFullPath = GetCurrentFullPath();
		if(sCurrentFullPath == _W(""))
		{
			for(int i=0; i<(int)mvSystemRootFolders.size(); ++i)
			{
				cWidgetItem* pItem = mpFileList->AddItem();
				pItem->AddProperty(mvGfxFileTypeIcons[eFileBrowserFileType_Folder]);
				pItem->AddProperty(mvSystemRootFolders[i]);
				pItem->AddProperty(_W(""));
				pItem->AddProperty(_W(""));
			}
			SetStatusMessage(_W("Select a drive or type/paste any path above."), false);
			return;
		}

		tWString sSearch = mpSearchInput ? cString::ToLowerCaseW(mpSearchInput->GetText()) : _W("");

		tWStringList lstFilesAndFolders;
		GetFilesAndFoldersInCurrentPath(lSelectedCategoryIndex, lstFilesAndFolders);

		int lFolderCount = 0;
		int lFileCount = 0;

		for(tWStringListIt it = lstFilesAndFolders.begin(); it != lstFilesAndFolders.end(); ++it)
		{
			const tWString& sFilename = *it;

			if(!sSearch.empty())
			{
				tWString sLower = cString::ToLowerCaseW(sFilename);
				if(sLower.find(sSearch) == tWString::npos)
					continue;
			}

			eFileBrowserFileType eType = GetFileTypeByName(sFilename);
			bool bIsFolder = (eType == eFileBrowserFileType_Folder);
			if(bIsFolder) ++lFolderCount;
			else ++lFileCount;

			cWidgetItem* pItem = mpFileList->AddItem();
			cGuiGfxElement* pGfx = mvGfxFileTypeIcons[eType];
			tWString sFileDate = cString::To16Char(cPlatform::FileModifiedDate(sCurrentFullPath + sFilename).ToString());
			tWString sFileSize = bIsFolder ? _W("<DIR>") : GetHumanReadableSize(cPlatform::GetFileSize(sCurrentFullPath + sFilename));

			pItem->AddProperty(pGfx);
			pItem->AddProperty(sFilename);
			pItem->AddProperty(sFileSize);
			pItem->AddProperty(sFileDate);
		}

		tWString sStatus = cString::ToStringW(lFolderCount) + (lFolderCount == 1 ? _W(" folder, ") : _W(" folders, ")) +
						   cString::ToStringW(lFileCount) + (lFileCount == 1 ? _W(" file") : _W(" files"));
		if(!sSearch.empty())
			sStatus += _W("  (filtered)");
		SetStatusMessage(sStatus, false);
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::Init()
	{
		tWString sCaption;
		tWString sPrimaryBtn;

		switch(mPickerType)
		{
		case eFilePickerType_Load:
			sCaption = _W("Open File");
			sPrimaryBtn = _W("Open");
			break;
		case eFilePickerType_Save:
			sCaption = _W("Save File");
			sPrimaryBtn = _W("Save");
			break;
		default:
			sCaption = _W("Select File");
			sPrimaryBtn = _W("OK");
			break;
		}

		////////////////////////////////
		// Set up graphics
		mpGfxUpButton = mpSkin->GetGfx(eGuiSkinGfx_FilePickerUpButton);
		for(int i=0; i<6; ++i)
			mvGfxFileTypeIcons[i] = mpSkin->GetGfx((eGuiSkinGfx)(i + eGuiSkinGfx_FilePickerUpButton + 1));

		bool bModern = (mpSkin && mpSkin->IsModernDarkTheme());
		cGuiSkinThemeColors tc;
		if(bModern) tc = mpSkin->GetThemeColors();

		const cVector2f vWinSize = mpWindow->GetSize();
		const float fW = vWinSize.x;
		const float fH = vWinSize.y;
		const float fPad = 14.0f;

		mpWindow->SetText(sCaption);

		////////////////////////////////
		// Row 0: Navigation / Editable Path Bar (y = 34)
		const float fNavY = 34.0f;
		const float fNavH = 26.0f;

		// Buttons array: [0] Up, [1] Open/Save, [2] Cancel
		for(int i=0; i<3; ++i)
		{
			mvButtons[i] = mpSet->CreateWidgetButton(0, 0, _W(""), mpWindow);
			mvButtons[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));
		}

		if(mpGfxUpButton) mvButtons[0]->SetImage(mpGfxUpButton, false);
		else mvButtons[0]->SetText(_W("Up"));
		mvButtons[0]->SetPosition(cVector3f(fPad, fNavY, 0.2f));
		mvButtons[0]->SetSize(cVector2f(30.0f, fNavH));
		mvButtons[0]->SetToolTip(_W("Go up one folder"));
		mvButtons[0]->SetToolTipEnabled(true);

		const float fGoW = 46.0f;
		const float fPathX = fPad + 36.0f;
		const float fPathW = fW - fPathX - fPad - fGoW - 6.0f;

		mpPathInput = mpSet->CreateWidgetTextBox(
			cVector3f(fPathX, fNavY, 0.2f),
			cVector2f(fPathW, fNavH),
			_W(""),
			mpWindow);
		mpPathInput->SetForceCallBackOnEnter(true);
		mpPathInput->SetCallbackOnLostFocus(false);
		mpPathInput->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(PathInput_OnEnter));
		mpPathInput->SetToolTip(_W("Type or paste (Ctrl+V) a folder or file path and press Enter"));
		mpPathInput->SetToolTipEnabled(true);

		mpBtnGo = mpSet->CreateWidgetButton(
			cVector3f(fPathX + fPathW + 6.0f, fNavY, 0.2f),
			cVector2f(fGoW, fNavH),
			_W("Go"),
			mpWindow);
		mpBtnGo->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));
		mpBtnGo->SetToolTip(_W("Navigate to the typed/pasted path"));
		mpBtnGo->SetToolTipEnabled(true);

		////////////////////////////////
		// Main Split Area: Left Places Sidebar + Right Search & File List
		const float fBodyY = fNavY + fNavH + 10.0f;
		const float fFooterH = 104.0f;
		const float fBodyH = cMath::Max(160.0f, fH - fBodyY - fFooterH - 8.0f);

		const float fSideW = 148.0f;
		const float fRightX = fPad + fSideW + 10.0f;
		const float fRightW = fW - fRightX - fPad;

		// Left Sidebar: PLACES header + ListBox
		cWidgetLabel* pLblPlaces = mpSet->CreateWidgetLabel(
			cVector3f(fPad + 2.0f, fBodyY + 3.0f, 0.2f),
			cVector2f(fSideW - 4.0f, 18.0f),
			_W("PLACES"),
			mpWindow);
		pLblPlaces->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
		if(bModern) pLblPlaces->SetDefaultFontColor(tc.mAccentBright);

		mpPlacesList = mpSet->CreateWidgetListBox(
			cVector3f(fPad, fBodyY + 24.0f, 1.0f),
			cVector2f(fSideW, fBodyH - 24.0f),
			mpWindow);
		mpPlacesList->SetBackgroundZ(-0.1f);
		mpPlacesList->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Places_OnSelectionChange));
		PopulatePlacesList();

		// Right Pane Top: Live Search Filter bar
		const float fSearchH = 24.0f;
		const float fClearW = 52.0f;
		cWidgetLabel* pLblSearch = mpSet->CreateWidgetLabel(
			cVector3f(fRightX, fBodyY + 4.0f, 0.2f),
			cVector2f(48.0f, 18.0f),
			_W("Filter:"),
			mpWindow);
		if(bModern) pLblSearch->SetDefaultFontColor(tc.mTextMuted);

		const float fSearchX = fRightX + 48.0f;
		const float fSearchW = fRightW - 48.0f - fClearW - 6.0f;
		mpSearchInput = mpSet->CreateWidgetTextBox(
			cVector3f(fSearchX, fBodyY, 0.2f),
			cVector2f(fSearchW, fSearchH),
			_W(""),
			mpWindow);
		mpSearchInput->SetCallbackOnLostFocus(false);
		mpSearchInput->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(SearchInput_OnChange));
		mpSearchInput->SetToolTip(_W("Type to filter files and folders in the current directory"));
		mpSearchInput->SetToolTipEnabled(true);

		mpBtnClearSearch = mpSet->CreateWidgetButton(
			cVector3f(fSearchX + fSearchW + 6.0f, fBodyY, 0.2f),
			cVector2f(fClearW, fSearchH),
			_W("Clear"),
			mpWindow);
		mpBtnClearSearch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));

		// Right Pane Main: File ListBox
		const float fListY = fBodyY + fSearchH + 6.0f;
		const float fListH = fBodyH - fSearchH - 6.0f;
		mpFileList = mpSet->CreateWidgetMultiPropertyListBox(
			cVector3f(fRightX, fListY, 1.0f),
			cVector2f(fRightW, fListH),
			mpWindow);
		mpFileList->SetBackgroundZ(-0.1f);

		const float fColIcon = 24.0f;
		const float fColSize = 74.0f;
		const float fColDate = 132.0f;
		const float fColName = cMath::Max(140.0f, fRightW - fColIcon - fColSize - fColDate - 24.0f);

		mpFileList->AddColumn("", 0);
		mpFileList->SetColumnWidth(0, fColIcon);
		mpFileList->AddColumn("Name", 1);
		mpFileList->SetColumnWidth(1, fColName);
		mpFileList->AddColumn("Size", 2, eFontAlign_Right);
		mpFileList->SetColumnWidth(2, fColSize);
		mpFileList->AddColumn("Date modified", 3);
		mpFileList->SetColumnWidth(3, fColDate);

		mpFileList->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(FileList_OnSelectionChange));
		mpFileList->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(FileList_OnSelectionDblClick));

		////////////////////////////////
		// Footer Divider + File Name / Filter / Action Buttons
		const float fFooterY = fH - fFooterH;

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(
			cVector3f(fPad, fFooterY, 0.2f),
			cVector2f(fW - fPad * 2.0f, 1.0f),
			false,
			mpWindow);
		pDiv->SetDrawBackground(true);
		pDiv->SetBackGroundColor(bModern ? tc.mBorderSubtle : cColor(0.55f, 0.55f, 0.55f, 1.0f));

		const float fLblW = 74.0f;
		const float fActBtnW = 104.0f;
		const float fInputX = fPad + fLblW + 4.0f;
		const float fInputW = fW - fInputX - fPad - fActBtnW - 10.0f;
		const float fActBtnX = fW - fPad - fActBtnW;

		// Row 1: File name + Primary Action Button (Open / Save)
		const float fRow1Y = fFooterY + 10.0f;
		mpLblFileName = mpSet->CreateWidgetLabel(
			cVector3f(fPad, fRow1Y + 4.0f, 0.3f),
			cVector2f(fLblW, 18.0f),
			_W("File name:"),
			mpWindow);
		if(bModern) mpLblFileName->SetDefaultFontColor(tc.mTextPrimary);

		mpCurrentFileName = mpSet->CreateWidgetTextBox(
			cVector3f(fInputX, fRow1Y, 0.5f),
			cVector2f(fInputW, 26.0f),
			msStartFilename,
			mpWindow);
		mpCurrentFileName->SetForceCallBackOnEnter(true);
		mpCurrentFileName->SetCallbackOnLostFocus(false);
		mpCurrentFileName->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(Button_Pressed));
		mpCurrentFileName->SetToolTip(_W("Type a filename or paste (Ctrl+V) a full file/folder path"));
		mpCurrentFileName->SetToolTipEnabled(true);

		mvButtons[1]->SetText(sPrimaryBtn);
		mvButtons[1]->SetPosition(cVector3f(fActBtnX, fRow1Y, 0.5f));
		mvButtons[1]->SetSize(cVector2f(fActBtnW, 26.0f));

		// Row 2: File type filter + Cancel Button
		const float fRow2Y = fRow1Y + 34.0f;
		cWidgetLabel* pLblType = mpSet->CreateWidgetLabel(
			cVector3f(fPad, fRow2Y + 4.0f, 0.3f),
			cVector2f(fLblW, 18.0f),
			_W("File type:"),
			mpWindow);
		if(bModern) pLblType->SetDefaultFontColor(tc.mTextMuted);

		mpFilterList = mpSet->CreateWidgetComboBox(
			cVector3f(fInputX, fRow2Y, 0.5f),
			cVector2f(fInputW, 24.0f),
			_W(""),
			mpWindow);
		mpFilterList->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(FilterList_OnSelectionChange));

		mvButtons[2]->SetText(_W("Cancel"));
		mvButtons[2]->SetPosition(cVector3f(fActBtnX, fRow2Y, 0.5f));
		mvButtons[2]->SetSize(cVector2f(fActBtnW, 26.0f));

		// Row 3: Status bar
		mpStatusLabel = mpSet->CreateWidgetLabel(
			cVector3f(fPad, fH - 24.0f, 0.3f),
			cVector2f(fW - fPad * 2.0f, 18.0f),
			_W(""),
			mpWindow);
		mpStatusLabel->SetDefaultFontSize(cVector2f(11.5f, 11.5f));

		// Focus filename textbox so user can immediately type or Ctrl+V paste
		mpSet->SetFocusedWidget(mpCurrentFileName);
		mpCurrentFileName->SetSelectedText();

		InitBrowser();
	}

	//-------------------------------------------------------------------------

	void cGuiPopUpFilePicker::ClosePopUp(bool abPickedFile)
	{
		if(abPickedFile)
			mpSet->GetResources()->AddResourceDir(GetCurrentFullPath(), false);

		if(!mbCallbackInvoked)
		{
			mbCallbackInvoked = true;
			int lIntMessageData = (int)abPickedFile;
			RunCallback(mpCallbackObject, mpCallback, NULL, cGuiMessageData(lIntMessageData), true);
		}

		SelfDestruct();
	}
	//-------------------------------------------------------------------------

};
