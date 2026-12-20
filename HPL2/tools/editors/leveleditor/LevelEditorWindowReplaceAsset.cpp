/*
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

#include "LevelEditorWindowReplaceAsset.h"

#include "../common/EditorBaseClasses.h"
#include "../common/EditorWorld.h"
#include "../common/EditorSelection.h"
#include "../common/EditorAction.h"
#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperStaticObject.h"
#include "../common/EntityWrapperEntity.h"

#include <map>
#include <cstdio>

//--------------------------------------------------------------------
// CONSTRUCTORS
//--------------------------------------------------------------------

cLevelEditorWindowReplaceAsset::cLevelEditorWindowReplaceAsset(iEditorBase* apEditor)
	: iEditorWindowPopUp(apEditor, "Find & Replace Asset", true, true, true, cVector2f(510, 292))
{
	mpCBAssetType = NULL;
	mpCBFindAsset = NULL;
	mpBtnPickSelected = NULL;
	mpTBReplaceWith = NULL;
	mpBtnBrowseReplace = NULL;
	mpCBScope = NULL;
	mpLblMatchInfo = NULL;
	mpLblStatus = NULL;
	mpBtnReplace = NULL;
	mpBtnClose = NULL;
	mbSyncingUI = false;
}

cLevelEditorWindowReplaceAsset::~cLevelEditorWindowReplaceAsset()
{
}

//--------------------------------------------------------------------
// PROTECTED METHODS
//--------------------------------------------------------------------

void cLevelEditorWindowReplaceAsset::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Find & Replace Asset"));

	const float fPad = 14.0f;
	const float fW = mvSize.x - fPad * 2.0f;
	float fY = 34.0f;

	// Row 1: Asset Type + Scope
	cWidgetLabel* pLblType = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.1f), cVector2f(190.0f, 15.0f), _W("Asset Type:"), mpWindow);
	pLblType->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	cWidgetLabel* pLblScope = mpSet->CreateWidgetLabel(cVector3f(fPad + 230.0f, fY, 0.1f), cVector2f(220.0f, 15.0f), _W("Replace Scope:"), mpWindow);
	pLblScope->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fY += 17.0f;

	mpCBAssetType = mpSet->CreateWidgetComboBox(cVector3f(fPad, fY, 0.1f), cVector2f(216.0f, 24.0f), _W(""), mpWindow);
	mpCBAssetType->AddItem(_W("Static Object (.dae)"));
	mpCBAssetType->AddItem(_W("Entity (.ent)"));
	mpCBAssetType->SetSelectedItem(0, false, false);
	mpCBAssetType->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Type_SelectionChange));

	mpCBScope = mpSet->CreateWidgetComboBox(cVector3f(fPad + 230.0f, fY, 0.1f), cVector2f(fW - 230.0f, 24.0f), _W(""), mpWindow);
	mpCBScope->AddItem(_W("Entire Map"));
	mpCBScope->AddItem(_W("Selected Objects Only"));
	bool bHasMultiSel = (mpEditor && mpEditor->GetSelection() && mpEditor->GetSelection()->GetNumEntities() > 1);
	mpCBScope->SetSelectedItem(bHasMultiSel ? 1 : 0, false, false);
	mpCBScope->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Scope_SelectionChange));
	fY += 34.0f;

	// Row 2: Find Asset in Map
	cWidgetLabel* pLblFind = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.1f), cVector2f(fW, 15.0f), _W("Find Asset in Map:"), mpWindow);
	pLblFind->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fY += 17.0f;

	mpCBFindAsset = mpSet->CreateWidgetComboBox(cVector3f(fPad, fY, 0.1f), cVector2f(fW - 114.0f, 24.0f), _W(""), mpWindow);
	mpCBFindAsset->SetCanEdit(false);
	mpCBFindAsset->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(FindCombo_SelectionChange));

	mpBtnPickSelected = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 108.0f, fY, 0.1f), cVector2f(108.0f, 24.0f), _W("From Selection"), mpWindow);
	mpBtnPickSelected->SetToolTip(_W("Auto-fill from the currently selected Static Object or Entity"));
	mpBtnPickSelected->SetToolTipEnabled(true);
	mpBtnPickSelected->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPickSelected_Pressed));
	fY += 34.0f;

	// Row 3: Replace With
	cWidgetLabel* pLblRep = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.1f), cVector2f(fW, 15.0f), _W("Replace With (.dae / .ent):"), mpWindow);
	pLblRep->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fY += 17.0f;

	mpTBReplaceWith = mpSet->CreateWidgetTextBox(cVector3f(fPad, fY, 0.1f), cVector2f(fW - 96.0f, 24.0f), _W(""), mpWindow);
	mpTBReplaceWith->SetCanEdit(false);

	mpBtnBrowseReplace = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 90.0f, fY, 0.1f), cVector2f(90.0f, 24.0f), _W("Browse..."), mpWindow);
	mpBtnBrowseReplace->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnBrowseReplace_Pressed));
	fY += 34.0f;

	// Row 4: Live Match Count & Notes
	mpLblMatchInfo = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.1f), cVector2f(fW, 28.0f), _W(""), mpWindow);
	mpLblMatchInfo->SetWordWrap(true);
	mpLblMatchInfo->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	fY += 34.0f;

	// Row 5: Status & Action Buttons
	float fBotY = mvSize.y - 38.0f;
	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(fPad, fBotY + 5.0f, 0.1f), cVector2f(fW - 210.0f, 18.0f),
		_W("Preserves Position, Rotation, Scale & Properties"), mpWindow);
	mpLblStatus->SetDefaultFontSize(cVector2f(10.5f, 10.5f));

	mpBtnReplace = mpSet->CreateWidgetButton(cVector3f(mvSize.x - fPad - 196.0f, fBotY, 0.1f), cVector2f(112.0f, 26.0f), _W("Replace All"), mpWindow);
	mpBtnReplace->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnReplace_Pressed));

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(mvSize.x - fPad - 78.0f, fBotY, 0.1f), cVector2f(78.0f, 26.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClose_Pressed));
}

//--------------------------------------------------------------------

void cLevelEditorWindowReplaceAsset::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(abX)
	{
		AutoFillFromSelection();
		PopulateMapAssets();
		AutoFillFromSelection();
		UpdateMatchCount();
	}
}

//--------------------------------------------------------------------

tString cLevelEditorWindowReplaceAsset::NormalizeAssetKey(const tString& asPath) const
{
	tString sNorm = cString::ReplaceCharTo(asPath, "\\", "/");
	return cString::ToLowerCase(cString::GetFileName(sNorm));
}

//--------------------------------------------------------------------

void cLevelEditorWindowReplaceAsset::PopulateMapAssets()
{
	if(mpCBFindAsset == NULL || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return;

	mbSyncingUI = true;
	int lPrevSel = mpCBFindAsset->GetSelectedItem();
	tString sPrevKey = (lPrevSel >= 0 && lPrevSel < (int)mvMapAssetKeys.size()) ? mvMapAssetKeys[lPrevSel] : "";

	mpCBFindAsset->ClearItems();
	mvMapAssetKeys.clear();

	bool bEntityMode = (mpCBAssetType && mpCBAssetType->GetSelectedItem() == 1);
	int lTargetType = bEntityMode ? eEditorEntityType_Entity : eEditorEntityType_StaticObject;
	int lPropID = bEntityMode ? (int)eEntityStr_Filename : (int)eStaticObjectStr_Filename;

	// Count unique filenames across the map
	std::map<tString, int> mapCounts;
	std::map<tString, tString> mapDisplay;

	tEntityWrapperMap& mapAll = mpEditor->GetEditorWorld()->GetEntities();
	for(tEntityWrapperMapIt it = mapAll.begin(); it != mapAll.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || pEnt->GetTypeID() != lTargetType) continue;

		tString sFile;
		if(!pEnt->GetProperty(lPropID, sFile) || sFile.empty()) continue;

		tString sKey = NormalizeAssetKey(sFile);
		mapCounts[sKey]++;
		if(mapDisplay.find(sKey) == mapDisplay.end())
			mapDisplay[sKey] = cString::GetFileName(cString::ReplaceCharTo(sFile, "\\", "/"));
	}

	int lRestoreIdx = 0;
	for(std::map<tString, int>::iterator it = mapCounts.begin(); it != mapCounts.end(); ++it)
	{
		char szItem[256];
		snprintf(szItem, sizeof(szItem), "%s  (%d in map)", mapDisplay[it->first].c_str(), it->second);
		mpCBFindAsset->AddItem(cString::To16Char(szItem));
		if(it->first == sPrevKey)
			lRestoreIdx = (int)mvMapAssetKeys.size();
		mvMapAssetKeys.push_back(it->first);
	}

	if(!mvMapAssetKeys.empty())
		mpCBFindAsset->SetSelectedItem(lRestoreIdx, false, false);

	mbSyncingUI = false;
}

//--------------------------------------------------------------------

void cLevelEditorWindowReplaceAsset::AutoFillFromSelection()
{
	if(mpEditor == NULL || mpEditor->GetSelection() == NULL) return;
	tEntityWrapperList& lstSel = mpEditor->GetSelection()->GetEntities();
	if(lstSel.empty()) return;

	// Find first StaticObject or Entity in selection
	iEntityWrapper* pPicked = NULL;
	for(tEntityWrapperListIt it = lstSel.begin(); it != lstSel.end(); ++it)
	{
		if(*it && ((*it)->GetTypeID() == eEditorEntityType_StaticObject || (*it)->GetTypeID() == eEditorEntityType_Entity))
		{
			pPicked = *it;
			break;
		}
	}
	if(pPicked == NULL) return;

	bool bIsEntity = (pPicked->GetTypeID() == eEditorEntityType_Entity);
	if(mpCBAssetType && mpCBAssetType->GetSelectedItem() != (bIsEntity ? 1 : 0))
	{
		mbSyncingUI = true;
		mpCBAssetType->SetSelectedItem(bIsEntity ? 1 : 0, false, false);
		mbSyncingUI = false;
		msReplaceFullPath.clear();
		if(mpTBReplaceWith) mpTBReplaceWith->SetText(_W(""));
		PopulateMapAssets();
	}

	tString sFile;
	pPicked->GetProperty(bIsEntity ? (int)eEntityStr_Filename : (int)eStaticObjectStr_Filename, sFile);
	tString sKey = NormalizeAssetKey(sFile);

	for(size_t i = 0; i < mvMapAssetKeys.size(); ++i)
	{
		if(mvMapAssetKeys[i] == sKey)
		{
			mbSyncingUI = true;
			mpCBFindAsset->SetSelectedItem((int)i, false, false);
			mbSyncingUI = false;
			break;
		}
	}
}

//--------------------------------------------------------------------

int cLevelEditorWindowReplaceAsset::CollectMatches(tEntityWrapperList& alstOut)
{
	alstOut.clear();
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL || mpCBFindAsset == NULL) return 0;

	int lSelIdx = mpCBFindAsset->GetSelectedItem();
	if(lSelIdx < 0 || lSelIdx >= (int)mvMapAssetKeys.size()) return 0;
	const tString& sFindKey = mvMapAssetKeys[lSelIdx];

	bool bEntityMode = (mpCBAssetType && mpCBAssetType->GetSelectedItem() == 1);
	int lTargetType = bEntityMode ? eEditorEntityType_Entity : eEditorEntityType_StaticObject;
	int lPropID = bEntityMode ? (int)eEntityStr_Filename : (int)eStaticObjectStr_Filename;
	bool bSelectedOnly = (mpCBScope && mpCBScope->GetSelectedItem() == 1);

	if(bSelectedOnly && mpEditor->GetSelection())
	{
		tEntityWrapperList& lstSel = mpEditor->GetSelection()->GetEntities();
		for(tEntityWrapperListIt it = lstSel.begin(); it != lstSel.end(); ++it)
		{
			iEntityWrapper* pEnt = *it;
			if(pEnt == NULL || pEnt->GetTypeID() != lTargetType) continue;
			tString sFile;
			if(pEnt->GetProperty(lPropID, sFile) && NormalizeAssetKey(sFile) == sFindKey)
				alstOut.push_back(pEnt);
		}
	}
	else
	{
		tEntityWrapperMap& mapAll = mpEditor->GetEditorWorld()->GetEntities();
		for(tEntityWrapperMapIt it = mapAll.begin(); it != mapAll.end(); ++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt == NULL || pEnt->GetTypeID() != lTargetType) continue;
			tString sFile;
			if(pEnt->GetProperty(lPropID, sFile) && NormalizeAssetKey(sFile) == sFindKey)
				alstOut.push_back(pEnt);
		}
	}

	return (int)alstOut.size();
}

//--------------------------------------------------------------------

void cLevelEditorWindowReplaceAsset::UpdateMatchCount()
{
	tEntityWrapperList lstMatches;
	int lCount = CollectMatches(lstMatches);
	bool bEntityMode = (mpCBAssetType && mpCBAssetType->GetSelectedItem() == 1);
	bool bHasTarget = !msReplaceFullPath.empty() && cPlatform::FileExists(msReplaceFullPath);

	if(mpLblMatchInfo)
	{
		if(mvMapAssetKeys.empty())
		{
			mpLblMatchInfo->SetText(bEntityMode
				? _W("No Entities (.ent) found in the current map.")
				: _W("No Static Objects (.dae) found in the current map."));
		}
		else
		{
			char szBuf[256];
			snprintf(szBuf, sizeof(szBuf), "Matches: %d %s will be swapped (1 undoable action).",
				lCount, bEntityMode ? (lCount == 1 ? "entity" : "entities") : (lCount == 1 ? "static object" : "static objects"));
			mpLblMatchInfo->SetText(cString::To16Char(szBuf));
		}
	}

	if(mpBtnReplace)
		mpBtnReplace->SetEnabled(lCount > 0 && bHasTarget);
}

//--------------------------------------------------------------------
// CALLBACKS
//--------------------------------------------------------------------

bool cLevelEditorWindowReplaceAsset::Type_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	msReplaceFullPath.clear();
	if(mpTBReplaceWith) mpTBReplaceWith->SetText(_W(""));
	PopulateMapAssets();
	UpdateMatchCount();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, Type_SelectionChange);

bool cLevelEditorWindowReplaceAsset::FindCombo_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	UpdateMatchCount();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, FindCombo_SelectionChange);

bool cLevelEditorWindowReplaceAsset::Scope_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	UpdateMatchCount();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, Scope_SelectionChange);

bool cLevelEditorWindowReplaceAsset::BtnPickSelected_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	AutoFillFromSelection();
	UpdateMatchCount();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, BtnPickSelected_Pressed);

bool cLevelEditorWindowReplaceAsset::BtnBrowseReplace_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL) return true;
	bool bEntityMode = (mpCBAssetType && mpCBAssetType->GetSelectedItem() == 1);
	tWString sStartDir = mpEditor->GetMainLookUpDir(bEntityMode ? eDir_Entities : eDir_StaticObjects);
	tWString sCatName = bEntityMode ? _W("Entities") : _W("Static Objects");
	tWStringList lstFilters;
	lstFilters.push_back(bEntityMode ? _W("*.ent") : _W("*.dae"));

	mvPickedFiles.clear();
	mpEditor->ShowLoadFilePicker(mvPickedFiles, sStartDir, this, kGuiCallback(BrowseReplace_Callback), sCatName, lstFilters);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, BtnBrowseReplace_Pressed);

bool cLevelEditorWindowReplaceAsset::BrowseReplace_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvPickedFiles.empty())
	{
		msReplaceFullPath = mvPickedFiles[0];
		if(mpTBReplaceWith)
		{
			tWString sRel = mpEditor ? mpEditor->GetPathRelToWD(msReplaceFullPath) : cString::GetFileNameW(msReplaceFullPath);
			mpTBReplaceWith->SetText(sRel.empty() ? cString::GetFileNameW(msReplaceFullPath) : sRel);
		}
		UpdateMatchCount();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, BrowseReplace_Callback);

bool cLevelEditorWindowReplaceAsset::BtnReplace_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || msReplaceFullPath.empty() || !cPlatform::FileExists(msReplaceFullPath))
		return true;

	tEntityWrapperList lstMatches;
	int lCount = CollectMatches(lstMatches);
	if(lCount <= 0) return true;

	bool bEntityMode = (mpCBAssetType && mpCBAssetType->GetSelectedItem() == 1);
	int lPropID = bEntityMode ? (int)eEntityStr_Filename : (int)eStaticObjectStr_Filename;
	tString sFullPath8 = cString::To8Char(msReplaceFullPath);

	// Make sure resource directory is registered so HPL2 finds the replacement asset immediately
	tWString sDir = cString::GetFilePathW(msReplaceFullPath);
	if(!sDir.empty() && cPlatform::FolderExists(sDir))
		mpEditor->GetEngine()->GetResources()->AddResourceDir(cString::AddSlashAtEndW(sDir), false);

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Find & Replace Asset"));
	for(tEntityWrapperListIt it = lstMatches.begin(); it != lstMatches.end(); ++it)
	{
		iEditorAction* pAct = (*it)->CreateSetPropertyActionString(lPropID, sFullPath8);
		if(pAct) pComp->AddAction(pAct);
	}

	if(!pComp->IsEmpty())
	{
		mpEditor->AddAction(pComp);
		char szDone[128];
		snprintf(szDone, sizeof(szDone), "Replaced %d object%s! (Ctrl+Z to undo)", lCount, lCount == 1 ? "" : "s");
		if(mpLblStatus) mpLblStatus->SetText(cString::To16Char(szDone));
		PopulateMapAssets();
		UpdateMatchCount();
	}
	else
	{
		hplDelete(pComp);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, BtnReplace_Pressed);

bool cLevelEditorWindowReplaceAsset::BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetActive(false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowReplaceAsset, BtnClose_Pressed);

//--------------------------------------------------------------------
