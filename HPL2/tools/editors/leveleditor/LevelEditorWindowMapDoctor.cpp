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

#include "LevelEditorWindowMapDoctor.h"
#include "LevelEditor.h"

#include "../common/EditorBaseClasses.h"
#include "../common/EditorWorld.h"
#include "../common/EditorSelection.h"
#include "../common/EditorEditModeSelect.h"
#include "../common/EditorAction.h"
#include "../common/EditorVar.h"
#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperStaticObject.h"
#include "../common/EntityWrapperEntity.h"
#include "../common/EntityWrapperArea.h"
#include "../common/EntityWrapperLight.h"
#include "../common/EntityWrapperLightBox.h"
#include "../common/EntityWrapperCompoundObject.h"
#include "../common/EntityWrapperSound.h"
#include "../common/EntityWrapperParticleSystem.h"

#include <map>
#include <set>
#include <cstdio>

//--------------------------------------------------------------------

static bool IsWordChar(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

static bool ScriptContainsIdentifier(const tString& asScript, const tString& asIdent)
{
	if(asIdent.empty()) return true;
	size_t lPos = 0;
	while((lPos = asScript.find(asIdent, lPos)) != tString::npos)
	{
		bool bLeftOk = (lPos == 0) || !IsWordChar(asScript[lPos - 1]);
		size_t lEnd = lPos + asIdent.size();
		bool bRightOk = (lEnd >= asScript.size()) || !IsWordChar(asScript[lEnd]);
		if(bLeftOk && bRightOk)
			return true;
		lPos = lEnd;
	}
	return false;
}

static tString GetUserVarStr(iEntityWrapperUserDefinedEntity* apUDE, const wchar_t* apVarName)
{
	if(apUDE == NULL || apVarName == NULL) return "";
	cEditorVarInstance* pVar = apUDE->GetVar(apVarName);
	if(pVar == NULL) return "";
	return cString::To8Char(pVar->GetValue());
}

//--------------------------------------------------------------------

cLevelEditorWindowMapDoctor::cLevelEditorWindowMapDoctor(iEditorBase* apEditor)
	: iEditorWindowPopUp(apEditor, "Map Doctor", false, false, false, cVector2f(700.0f, 470.0f))
{
	mpLblSummary = NULL;
	mpCmbFilter = NULL;
	mpBtnRescan = NULL;
	mpLstIssues = NULL;
	mpDetailFrame = NULL;
	mpLblDetailTitle = NULL;
	mpLblDetailBody = NULL;
	mpBtnFocus = NULL;
	mpBtnFixDuplicates = NULL;
	mpBtnClose = NULL;
	mlErrorCount = 0;
	mlWarnCount = 0;
	mlInfoCount = 0;
	mlDuplicateCount = 0;
}

cLevelEditorWindowMapDoctor::~cLevelEditorWindowMapDoctor()
{
}

//--------------------------------------------------------------------

void cLevelEditorWindowMapDoctor::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Map Doctor - Map Health & Bug Checker"));

	const float fPad = 14.0f;
	const float fW = mvSize.x - fPad * 2.0f;
	float fY = 32.0f;

	// Top summary & filter bar
	mpLblSummary = mpSet->CreateWidgetLabel(cVector3f(fPad, fY + 4.0f, 0.2f), cVector2f(fW - 252.0f, 18.0f), _W("Ready to scan..."), mpWindow);
	mpLblSummary->SetDefaultFontSize(cVector2f(12.5f));

	mpCmbFilter = mpSet->CreateWidgetComboBox(cVector3f(fPad + fW - 246.0f, fY, 0.2f), cVector2f(136.0f, 24.0f), _W(""), mpWindow);
	mpCmbFilter->AddItem(_W("All Issues"));
	mpCmbFilter->AddItem(_W("Errors Only"));
	mpCmbFilter->AddItem(_W("Warnings Only"));
	mpCmbFilter->AddItem(_W("Info Only"));
	mpCmbFilter->SetSelectedItem(0, false, false);
	mpCmbFilter->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(Filter_Changed));

	mpBtnRescan = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 102.0f, fY, 0.2f), cVector2f(102.0f, 24.0f), _W("Re-Scan Map"), mpWindow);
	mpBtnRescan->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnRescan_Pressed));
	fY += 32.0f;

	// Multi-column issue list
	float fListH = mvSize.y - fY - 122.0f;
	mpLstIssues = mpSet->CreateWidgetMultiPropertyListBox(cVector3f(fPad, fY, 0.2f), cVector2f(fW, fListH), mpWindow);
	mpLstIssues->SetBackgroundZ(0.001f);
	mpLstIssues->SetDefaultFontSize(cVector2f(11.5f));
	mpLstIssues->AddColumn("Severity", 0, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(0, 74.0f);
	mpLstIssues->AddColumn("Category", 1, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(1, 96.0f);
	mpLstIssues->AddColumn("Object", 2, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(2, 160.0f);
	mpLstIssues->AddColumn("Issue", 3, eFontAlign_Left);
	mpLstIssues->SetColumnWidth(3, fW - 74.0f - 96.0f - 160.0f - 18.0f);
	mpLstIssues->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(List_SelectionChange));
	mpLstIssues->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(List_DoubleClick));
	fY += fListH + 8.0f;

	// Selected issue detail box
	mpDetailFrame = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 66.0f), true, mpWindow);
	mpDetailFrame->SetDrawBackground(true);
	if(mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
		mpDetailFrame->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);

	mpLblDetailTitle = mpSet->CreateWidgetLabel(cVector3f(10.0f, 6.0f, 0.2f), cVector2f(fW - 20.0f, 17.0f), _W("Select an issue to inspect details"), mpDetailFrame);
	mpLblDetailTitle->SetDefaultFontSize(cVector2f(12.0f));

	mpLblDetailBody = mpSet->CreateWidgetLabel(cVector3f(10.0f, 25.0f, 0.2f), cVector2f(fW - 20.0f, 38.0f), _W("Double-click any row to select the object and focus the camera on it."), mpDetailFrame);
	mpLblDetailBody->SetDefaultFontSize(cVector2f(11.0f));
	mpLblDetailBody->SetWordWrap(true);
	fY += 74.0f;

	// Footer buttons
	mpBtnFocus = mpSet->CreateWidgetButton(cVector3f(fPad, fY, 0.2f), cVector2f(150.0f, 26.0f), _W("Focus & Select Object"), mpWindow);
	mpBtnFocus->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFocus_Pressed));

	mpBtnFixDuplicates = mpSet->CreateWidgetButton(cVector3f(fPad + 158.0f, fY, 0.2f), cVector2f(168.0f, 26.0f), _W("Auto-Fix Duplicate Names"), mpWindow);
	mpBtnFixDuplicates->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFixDuplicates_Pressed));

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 92.0f, fY, 0.2f), cVector2f(92.0f, 26.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClose_Pressed));
}

void cLevelEditorWindowMapDoctor::Reset()
{
	mvAllIssues.clear();
	mvFilteredIndices.clear();
	mlErrorCount = 0;
	mlWarnCount = 0;
	mlInfoCount = 0;
	mlDuplicateCount = 0;
	if(mpLstIssues) mpLstIssues->ClearItems();
	if(IsActive())
		SetActive(false);
}

void cLevelEditorWindowMapDoctor::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(abX)
	{
		if(mpDetailFrame && mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
			mpDetailFrame->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);
		RunScan();
	}
}

//--------------------------------------------------------------------

tWString cLevelEditorWindowMapDoctor::FindCompanionLangFile(const tWString& asMapPath) const
{
	if(asMapPath.empty()) return _W("");
	tWString sDir = cString::GetFilePathW(asMapPath);
	for(int i = 0; i < 4 && !sDir.empty(); ++i)
	{
		tWString sCand = cString::SetFilePathW(_W("extra_english.lang"), sDir);
		if(cPlatform::FileExists(sCand))
			return sCand;
		// Walk up one directory
		tWString sTrim = sDir;
		while(!sTrim.empty() && (sTrim[sTrim.size()-1] == _W('/') || sTrim[sTrim.size()-1] == _W('\\')))
			sTrim = sTrim.substr(0, sTrim.size() - 1);
		size_t lSlash = sTrim.find_last_of(_W("/\\"));
		if(lSlash == tWString::npos || lSlash == 0) break;
		sDir = sTrim.substr(0, lSlash + 1);
	}
	return _W("");
}

void cLevelEditorWindowMapDoctor::RunScan()
{
	mvAllIssues.clear();
	mlErrorCount = 0;
	mlWarnCount = 0;
	mlInfoCount = 0;
	mlDuplicateCount = 0;

	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL)
	{
		PopulateTable();
		return;
	}

	auto AddIssue = [this](eMapDoctorSeverity aSev, const tString& asCat, const tString& asObj, int alEntID,
						   const tString& asSummary, const tString& asSuggestion)
	{
		cMapDoctorIssue iss;
		iss.mSeverity = aSev;
		iss.msCategory = asCat;
		iss.msObjectName = asObj;
		iss.mlEntityID = alEntID;
		iss.msSummary = asSummary;
		iss.msSuggestion = asSuggestion;
		mvAllIssues.push_back(iss);
		if(aSev == eMapDocSev_Error) ++mlErrorCount;
		else if(aSev == eMapDocSev_Warning) ++mlWarnCount;
		else ++mlInfoCount;
	};

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	cFileSearcher* pSearcher = mpEditor->GetEngine() ? mpEditor->GetEngine()->GetResources()->GetFileSearcher() : NULL;
	const tWString& sMapPath = mpEditor->GetSaveFilename();
	tWString sWorkDir = cString::AddSlashAtEndW(cString::ReplaceCharToW(mpEditor->GetWorkingDir(), _W("\\"), _W("/")));

	auto AssetExistsSingle = [pSearcher, &sWorkDir](const tString& asFile) -> bool
	{
		if(asFile.empty()) return false;
		tString sNorm = cString::ReplaceCharTo(asFile, "\\", "/");
		tWString sW = cString::To16Char(sNorm);
		if(cPlatform::FileExists(sW)) return true;
		if(!sWorkDir.empty() && cPlatform::FileExists(sWorkDir + sW)) return true;
		if(pSearcher)
		{
			if(!pSearcher->GetFilePath(sNorm).empty()) return true;
			tString sBase = cString::GetFileName(sNorm);
			if(!sBase.empty() && !pSearcher->GetFilePath(sBase).empty()) return true;
		}
		return false;
	};

	auto AssetExists = [&AssetExistsSingle](const tString& asFile) -> bool
	{
		if(AssetExistsSingle(asFile)) return true;
		// HPL2 MeshManager falls back from .dae to precompiled .msh (used by AMFP!)
		if(cString::ToLowerCase(cString::GetFileExt(asFile)) == "dae")
		{
			if(AssetExistsSingle(cString::SetFileExt(asFile, "msh")))
				return true;
		}
		return false;
	};

	// Optional companion .hps script text for callback validation
	bool bHasScript = false;
	tString sScriptText;
	if(!sMapPath.empty())
	{
		tWString sHps = cString::SetFileExtW(sMapPath, _W("hps"));
		if(cPlatform::FileExists(sHps))
		{
			unsigned int lSize = 0;
			FILE* pF = cPlatform::OpenFile(sHps, _W("rb"));
			if(pF)
			{
				fseek(pF, 0, SEEK_END);
				lSize = (unsigned int)ftell(pF);
				fseek(pF, 0, SEEK_SET);
				if(lSize > 0 && lSize < 4 * 1024 * 1024)
				{
					sScriptText.resize(lSize);
					size_t lRead = fread(&sScriptText[0], 1, lSize, pF);
					sScriptText.resize(lRead);
					bHasScript = (lRead > 0);
				}
				fclose(pF);
			}
		}
	}

	// Optional companion extra_english.lang XML for Lang entry validation
	bool bHasLang = false;
	std::map<tString, std::set<tString> > mapLangEntries;
	tWString sLangPath = FindCompanionLangFile(sMapPath);
	if(!sLangPath.empty() && mpEditor->GetEngine())
	{
		iXmlDocument* pLangDoc = mpEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
		if(pLangDoc && pLangDoc->CreateFromFile(sLangPath))
		{
			bHasLang = true;
			cXmlNodeListIterator catIt = pLangDoc->GetChildIterator();
			while(catIt.HasNext())
			{
				cXmlElement* pCat = catIt.Next()->ToElement();
				if(pCat == NULL || pCat->GetValue() != "CATEGORY") continue;
				tString sCatName = pCat->GetAttributeString("Name", "");
				cXmlNodeListIterator entIt = pCat->GetChildIterator();
				while(entIt.HasNext())
				{
					cXmlElement* pEntry = entIt.Next()->ToElement();
					if(pEntry == NULL || pEntry->GetValue() != "Entry") continue;
					mapLangEntries[sCatName].insert(pEntry->GetAttributeString("Name", ""));
				}
			}
		}
		if(pLangDoc) hplDelete(pLangDoc);
	}

	auto LangHasEntry = [&mapLangEntries](const tString& asCat, const tString& asEntry) -> bool
	{
		std::map<tString, std::set<tString> >::const_iterator it = mapLangEntries.find(asCat);
		if(it == mapLangEntries.end()) return false;
		return it->second.find(asEntry) != it->second.end();
	};

	// Pass 1: Gather global map counts & name map
	int lPlayerStartCount = 0;
	int lPathNodeCount = 0;
	int lShadowLightCount = 0;
	std::map<tString, std::vector<iEntityWrapper*> > mapByName;
	std::vector<iEntityWrapper*> vEnemies;
	std::set<tString> setLampConnectedLights;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;

		tString sName = pEnt->GetName();
		if(!sName.empty())
			mapByName[sName].push_back(pEnt);

		int lType = pEnt->GetTypeID();
		if(lType == eEditorEntityType_Area)
		{
			cEntityWrapperArea* pArea = static_cast<cEntityWrapperArea*>(pEnt);
			tString sAreaType = pArea->GetAreaType();
			if(sAreaType == "PlayerStart") ++lPlayerStartCount;
			else if(sAreaType == "PathNode") ++lPathNodeCount;
		}
		else if(lType == eEditorEntityType_Light)
		{
			iEntityWrapperLight* pLight = static_cast<iEntityWrapperLight*>(pEnt);
			if(pLight->GetCastShadows()) ++lShadowLightCount;
		}
		else if(lType == eEditorEntityType_Entity)
		{
			cEntityWrapperEntity* pWrap = static_cast<cEntityWrapperEntity*>(pEnt);
			cEntityWrapperTypeEntity* pEntType = static_cast<cEntityWrapperTypeEntity*>(pWrap->GetType());
			tString sUserType = pEntType ? cString::ToLowerCase(pEntType->GetUserTypeName()) : "";
			tString sFile;
			pWrap->GetProperty(eEntityStr_Filename, sFile);
			if(sUserType.find("enemy") != tString::npos || cString::ToLowerCase(sFile).find("enemy") != tString::npos)
				vEnemies.push_back(pEnt);

			tString sConnLight = GetUserVarStr(pWrap, _W("ConnectedLight"));
			if(!sConnLight.empty())
				setLampConnectedLights.insert(sConnLight);
		}
	}

	// Check 1: PlayerStartArea
	if(lPlayerStartCount == 0)
	{
		AddIssue(eMapDocSev_Error, "Spawn", "<Map>", -1,
			"No PlayerStart area found in this map",
			"Switch to the Areas tool, select 'PlayerStart', and place a spawn area where the player should begin.");
	}

	// Check 2: Duplicate names
	for(std::map<tString, std::vector<iEntityWrapper*> >::iterator it = mapByName.begin(); it != mapByName.end(); ++it)
	{
		if(it->second.size() > 1)
		{
			mlDuplicateCount += (int)it->second.size() - 1;
			char szBuf[256];
			snprintf(szBuf, sizeof(szBuf), "Duplicate object name shared by %d objects", (int)it->second.size());
			AddIssue(eMapDocSev_Error, "Naming", it->first, it->second[0]->GetID(),
				szBuf,
				"Amnesia scripts look up objects by unique name. Click 'Auto-Fix Duplicate Names' below to safely rename duplicates.");
		}
	}

	// Check 3: Shadow light budget
	if(lShadowLightCount > 14)
	{
		char szBuf[192];
		snprintf(szBuf, sizeof(szBuf), "Map has %d shadow-casting lights (recommended <= 14)", lShadowLightCount);
		AddIssue(eMapDocSev_Warning, "Lighting", "<Map>", -1,
			szBuf,
			"Too many real-time shadow lights can severely lower frame rates in HPL2. Disable CastShadows on small ambient/fill lights.");
	}

	// Check 4: Enemies without any PathNodes
	if(!vEnemies.empty() && lPathNodeCount == 0)
	{
		for(size_t i = 0; i < vEnemies.size(); ++i)
		{
			AddIssue(eMapDocSev_Warning, "Gameplay", vEnemies[i]->GetName(), vEnemies[i]->GetID(),
				"Enemy placed in map with zero PathNode areas",
				"Enemies need PathNodes to patrol and navigate around walls. Open Edit -> Patrol Path Designer to place waypoints quickly!");
		}
	}

	// Pass 2: Per-entity inspections
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL) continue;

		int lType = pEnt->GetTypeID();
		int lID = pEnt->GetID();
		tString sName = pEnt->GetName().empty() ? ("#ID_" + cString::ToString(lID)) : pEnt->GetName();

		// Static object file check
		if(lType == eEditorEntityType_StaticObject)
		{
			tString sFile;
			pEnt->GetProperty(eStaticObjectStr_Filename, sFile);
			if(sFile.empty() || !AssetExists(sFile))
			{
				AddIssue(eMapDocSev_Error, "Assets", sName, lID,
					"Missing static object mesh: " + (sFile.empty() ? "(empty)" : sFile),
					"Use Edit -> Find & Replace Asset to point this object to a valid .dae mesh, or mount the required Asset Pack in Settings.");
			}
		}
		// Entity file, gameplay, script & lang checks
		else if(lType == eEditorEntityType_Entity)
		{
			cEntityWrapperEntity* pWrap = static_cast<cEntityWrapperEntity*>(pEnt);
			tString sFile;
			pWrap->GetProperty(eEntityStr_Filename, sFile);
			if(sFile.empty() || !AssetExists(sFile))
			{
				AddIssue(eMapDocSev_Error, "Assets", sName, lID,
					"Missing entity file: " + (sFile.empty() ? "(empty)" : sFile),
					"Check that this .ent exists in your TDD or mounted Asset Pack folders, or swap it via Find & Replace Asset.");
			}

			// LevelDoor checks
			cEntityWrapperTypeEntity* pEntType = static_cast<cEntityWrapperTypeEntity*>(pWrap->GetType());
			tString sSubType = pEntType ? pEntType->GetUserSubTypeName() : "";
			if(sSubType == "LevelDoor")
			{
				tString sDestMap = GetUserVarStr(pWrap, _W("MapFile"));
				tString sStartPos = GetUserVarStr(pWrap, _W("StartPos"));
				if(sDestMap.empty())
				{
					AddIssue(eMapDocSev_Warning, "Gameplay", sName, lID,
						"LevelDoor has no destination MapFile set",
						"Select the LevelDoor and fill in its Entity tab -> MapFile (e.g. next_map.map) so players can transition maps.");
				}
				if(sStartPos.empty())
				{
					AddIssue(eMapDocSev_Warning, "Gameplay", sName, lID,
						"LevelDoor has no StartPos area name set",
						"Set StartPos to the exact PlayerStart area name in the target map.");
				}
			}

			// Lang checks
			if(bHasLang)
			{
				tString sNote = GetUserVarStr(pWrap, _W("NoteText"));
				if(!sNote.empty() && !LangHasEntry("Journal", "Note_" + sNote + "_Text") && !LangHasEntry("Journal", "Note_" + sNote + "_Name"))
				{
					AddIssue(eMapDocSev_Warning, "Lang", sName, lID,
						"NoteText '" + sNote + "' missing in extra_english.lang (Journal)",
						"Open the Lang Editor tab to create Note_" + sNote + "_Name and Note_" + sNote + "_Text under Journal.");
				}
				tString sDiary = GetUserVarStr(pWrap, _W("DiaryText"));
				if(!sDiary.empty() && !LangHasEntry("Journal", "Diary_" + sDiary + "_Text1") && !LangHasEntry("Journal", "Diary_" + sDiary + "_Name1"))
				{
					AddIssue(eMapDocSev_Warning, "Lang", sName, lID,
						"DiaryText '" + sDiary + "' missing in extra_english.lang (Journal)",
						"Open the Lang Editor tab to add Diary_" + sDiary + "_Name1 and Diary_" + sDiary + "_Text1 under Journal.");
				}
				tString sSubItem = GetUserVarStr(pWrap, _W("CustomSubItemTypeName"));
				if(!sSubItem.empty() && !LangHasEntry("Inventory", "ItemName_" + sSubItem))
				{
					AddIssue(eMapDocSev_Warning, "Lang", sName, lID,
						"Item '" + sSubItem + "' missing ItemName_" + sSubItem + " in extra_english.lang",
						"Add ItemName_" + sSubItem + " and ItemDesc_" + sSubItem + " in the Inventory category of extra_english.lang.");
				}
			}

			// Script callback checks
			if(bHasScript)
			{
				static const wchar_t* kCbVars[3] = { _W("CallbackFunc"), _W("PlayerInteractCallback"), _W("PlayerLookAtCallback") };
				for(int c = 0; c < 3; ++c)
				{
					tString sCb = GetUserVarStr(pWrap, kCbVars[c]);
					if(!sCb.empty() && !ScriptContainsIdentifier(sScriptText, sCb))
					{
						AddIssue(eMapDocSev_Warning, "Script", sName, lID,
							"Callback '" + sCb + "' not found in companion .hps script",
							"Define 'void " + sCb + "(...)' in your .hps script or check for a typo in the entity's callback property.");
					}
				}
			}
		}
		// Area lang & script checks
		else if(lType == eEditorEntityType_Area)
		{
			cEntityWrapperArea* pArea = static_cast<cEntityWrapperArea*>(pEnt);
			if(bHasLang)
			{
				tString sCat = GetUserVarStr(pArea, _W("TextCat"));
				tString sEntry = GetUserVarStr(pArea, _W("TextEntry"));
				if(!sCat.empty() && !sEntry.empty() && !LangHasEntry(sCat, sEntry))
				{
					AddIssue(eMapDocSev_Warning, "Lang", sName, lID,
						"Sign/Examine entry '" + sCat + ":" + sEntry + "' missing in extra_english.lang",
						"Create entry '" + sEntry + "' inside category '" + sCat + "' in the Lang Editor tab.");
				}
			}
			if(bHasScript)
			{
				static const wchar_t* kCbVars[3] = { _W("CallbackFunc"), _W("PlayerInteractCallback"), _W("PlayerLookAtCallback") };
				for(int c = 0; c < 3; ++c)
				{
					tString sCb = GetUserVarStr(pArea, kCbVars[c]);
					if(!sCb.empty() && !ScriptContainsIdentifier(sScriptText, sCb))
					{
						AddIssue(eMapDocSev_Warning, "Script", sName, lID,
							"Area callback '" + sCb + "' not found in companion .hps script",
							"Define 'void " + sCb + "(...)' in your .hps script or fix the callback name on this area.");
					}
				}
			}
		}
		// Sound file check
		else if(lType == eEditorEntityType_Sound)
		{
			cEntityWrapperSound* pSnd = static_cast<cEntityWrapperSound*>(pEnt);
			const tString& sFile = pSnd->GetSoundEntityFile();
			if(sFile.empty())
			{
				AddIssue(eMapDocSev_Warning, "Assets", sName, lID,
					"Sound object has no .snt sound file assigned",
					"Select this Sound object and pick a .snt file, or delete it if unused.");
			}
			else if(!AssetExists(sFile))
			{
				AddIssue(eMapDocSev_Error, "Assets", sName, lID,
					"Missing sound file: " + sFile,
					"Re-link the Sound Entity File to an existing .snt file.");
			}
		}
		// Particle System file check
		else if(lType == eEditorEntityType_ParticleSystem)
		{
			tString sFile;
			pEnt->GetProperty(eParticleSystemStr_File, sFile);
			if(sFile.empty())
			{
				AddIssue(eMapDocSev_Warning, "Assets", sName, lID,
					"Particle System has no .ps file assigned",
					"Assign a .ps particle file or remove the empty Particle System.");
			}
			else if(!AssetExists(sFile))
			{
				AddIssue(eMapDocSev_Error, "Assets", sName, lID,
					"Missing particle file: " + sFile,
					"Point this Particle System to a valid .ps file.");
			}
		}
		// Light checks
		else if(lType == eEditorEntityType_Light)
		{
			iEntityWrapperLight* pLight = static_cast<iEntityWrapperLight*>(pEnt);
			cColor col = pLight->GetDiffuseColor();
			if(pLight->GetLightType() == eEditorEntityLightType_Box)
			{
				cVector3f vSz = static_cast<cEntityWrapperLightBox*>(pLight)->GetSize();
				if((vSz.x <= 0.05f && vSz.y <= 0.05f && vSz.z <= 0.05f) || (col.r + col.g + col.b) <= 0.005f)
				{
					AddIssue(eMapDocSev_Warning, "Lighting", sName, lID,
						"BoxLight has zero size or pitch-black diffuse color",
						"Increase BoxLight size / brightness, or remove this invisible light.");
				}
			}
			else
			{
				float fRad = pLight->GetRadius();
				if(pLight->GetCastShadows() && fRad > 14.0f)
				{
					char szBuf[160];
					snprintf(szBuf, sizeof(szBuf), "Shadow-casting light has large radius (%.1fm)", fRad);
					AddIssue(eMapDocSev_Warning, "Lighting", sName, lID,
						szBuf,
						"Large shadow-casting lights hurt performance and shadow crispness. Reduce radius or turn off CastShadows.");
				}
				bool bLampDriven = (setLampConnectedLights.count(pEnt->GetName()) > 0);
				if(fRad <= 0.05f || (!bLampDriven && (col.r + col.g + col.b) <= 0.005f))
				{
					AddIssue(eMapDocSev_Warning, "Lighting", sName, lID,
						"Light has zero radius or pitch-black diffuse color",
						"Increase radius / brightness, or remove this invisible light to save draw calls.");
				}
			}
		}
	}

	if(mlErrorCount == 0 && mlWarnCount == 0)
	{
		tString sMsg = "All checks passed! Map is healthy";
		if(bHasScript) sMsg += " (.hps verified)";
		if(bHasLang)   sMsg += " (.lang verified)";
		AddIssue(eMapDocSev_Info, "Health", "<Map>", -1,
			sMsg,
			"Great job! No missing assets, duplicate names, broken callbacks, or missing PlayerStart areas were found.");
	}
	else if(!bHasScript && !sMapPath.empty())
	{
		AddIssue(eMapDocSev_Info, "Script", "<Map>", -1,
			"No companion .hps file found next to map (callback check skipped)",
			"Create a matching .hps file in the Script Editor tab to enable callback verification.");
	}

	PopulateTable();
}

void cLevelEditorWindowMapDoctor::PopulateTable()
{
	if(mpLstIssues == NULL) return;
	mpLstIssues->ClearItems();
	mvFilteredIndices.clear();

	int lFilter = mpCmbFilter ? mpCmbFilter->GetSelectedItem() : 0;

	for(size_t i = 0; i < mvAllIssues.size(); ++i)
	{
		const cMapDoctorIssue& iss = mvAllIssues[i];
		if(lFilter == 1 && iss.mSeverity != eMapDocSev_Error) continue;
		if(lFilter == 2 && iss.mSeverity != eMapDocSev_Warning) continue;
		if(lFilter == 3 && iss.mSeverity != eMapDocSev_Info) continue;

		tWString sSev = (iss.mSeverity == eMapDocSev_Error) ? _W("ERROR")
			: (iss.mSeverity == eMapDocSev_Warning ? _W("WARN") : _W("INFO"));

		cWidgetItem* pItem = mpLstIssues->AddItem();
		pItem->AddProperty(sSev);
		pItem->AddProperty(cString::To16Char(iss.msCategory));
		pItem->AddProperty(cString::To16Char(iss.msObjectName));
		pItem->AddProperty(cString::To16Char(iss.msSummary));
		mvFilteredIndices.push_back((int)i);
	}

	if(mpLblSummary)
	{
		char szSum[160];
		snprintf(szSum, sizeof(szSum), "Scan Complete:  %d Errors  |  %d Warnings  |  %d Info",
			mlErrorCount, mlWarnCount, mlInfoCount);
		mpLblSummary->SetText(cString::To16Char(szSum));
		if(mlErrorCount > 0)
			mpLblSummary->SetDefaultFontColor(cColor(0.95f, 0.34f, 0.34f, 1.0f));
		else if(mlWarnCount > 0)
			mpLblSummary->SetDefaultFontColor(cColor(0.95f, 0.72f, 0.22f, 1.0f));
		else
			mpLblSummary->SetDefaultFontColor(cColor(0.26f, 0.80f, 0.46f, 1.0f));
	}

	if(mpBtnFixDuplicates)
		mpBtnFixDuplicates->SetEnabled(mlDuplicateCount > 0);

	if(!mvFilteredIndices.empty())
		mpLstIssues->SetSelectedItem(0, false, false);

	UpdateDetailPanel();
}

void cLevelEditorWindowMapDoctor::UpdateDetailPanel()
{
	int lSel = mpLstIssues ? mpLstIssues->GetSelectedItem() : -1;
	bool bHas = (lSel >= 0 && lSel < (int)mvFilteredIndices.size());
	if(!bHas)
	{
		if(mpLblDetailTitle) mpLblDetailTitle->SetText(_W("No matching issues in current filter"));
		if(mpLblDetailBody)  mpLblDetailBody->SetText(_W("Click Re-Scan Map after making edits."));
		if(mpBtnFocus)       mpBtnFocus->SetEnabled(false);
		return;
	}

	const cMapDoctorIssue& iss = mvAllIssues[mvFilteredIndices[lSel]];
	if(mpLblDetailTitle)
	{
		tString sPrefix = (iss.mSeverity == eMapDocSev_Error) ? "[ERROR] "
			: (iss.mSeverity == eMapDocSev_Warning ? "[WARN] " : "[INFO] ");
		mpLblDetailTitle->SetText(cString::To16Char(sPrefix + iss.msObjectName + " - " + iss.msSummary));
	}
	if(mpLblDetailBody)
		mpLblDetailBody->SetText(cString::To16Char(iss.msSuggestion));
	if(mpBtnFocus)
		mpBtnFocus->SetEnabled(iss.mlEntityID >= 0);
}

void cLevelEditorWindowMapDoctor::FocusSelectedIssue()
{
	int lSel = mpLstIssues ? mpLstIssues->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvFilteredIndices.size()) return;

	const cMapDoctorIssue& iss = mvAllIssues[mvFilteredIndices[lSel]];
	if(iss.mlEntityID < 0 || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return;

	iEntityWrapper* pEnt = mpEditor->GetEditorWorld()->GetEntity(iss.mlEntityID);
	if(pEnt == NULL) return;

	// If inside a compound object, select the parent compound cleanly
	int lSelectID = iss.mlEntityID;
	if(pEnt->BelongsToCompoundObject() && pEnt->GetCompoundObject())
		lSelectID = pEnt->GetCompoundObject()->GetID();

	// Switch to Select mode, select the entity, and focus the viewport camera on it!
	iEditorEditMode* pSelMode = mpEditor->GetEditMode("Select");
	if(pSelMode)
	{
		mpEditor->SetCurrentEditMode(pSelMode);
		cEditorEditModeSelect* pSelect = static_cast<cEditorEditModeSelect*>(pSelMode);
		tIntList lstIDs;
		lstIDs.push_back(lSelectID);
		mpEditor->AddAction(pSelect->CreateSelectEntityAction(lstIDs, eSelectActionType_Select));
	}
	static_cast<cLevelEditor*>(mpEditor)->LookAtEntity(lSelectID);
	if(!pEnt->IsVisible() && mpLblDetailBody)
		mpLblDetailBody->SetText(_W("Note: This object is currently hidden (check its layer/group visibility). Camera focused on its position."));
}

//--------------------------------------------------------------------

bool cLevelEditorWindowMapDoctor::Filter_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	PopulateTable();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, Filter_Changed);

bool cLevelEditorWindowMapDoctor::List_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateDetailPanel();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, List_SelectionChange);

bool cLevelEditorWindowMapDoctor::List_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	FocusSelectedIssue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, List_DoubleClick);

bool cLevelEditorWindowMapDoctor::BtnRescan_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RunScan();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, BtnRescan_Pressed);

bool cLevelEditorWindowMapDoctor::BtnFocus_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	FocusSelectedIssue();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, BtnFocus_Pressed);

bool cLevelEditorWindowMapDoctor::BtnFixDuplicates_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return true;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	tEntityWrapperMap& mapEnts = pWorld->GetEntities();

	std::set<tString> setUsedNames;
	std::map<tString, std::vector<iEntityWrapper*> > mapByName;
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		if(it->second && !it->second->GetName().empty())
		{
			setUsedNames.insert(it->second->GetName());
			mapByName[it->second->GetName()].push_back(it->second);
		}
	}

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Map Doctor: Fix Duplicate Names"));
	int lFixed = 0;
	for(std::map<tString, std::vector<iEntityWrapper*> >::iterator it = mapByName.begin(); it != mapByName.end(); ++it)
	{
		if(it->second.size() <= 1) continue;
		for(size_t i = 1; i < it->second.size(); ++i)
		{
			int lSuffix = 2;
			tString sNewName;
			do
			{
				sNewName = it->first + "_" + cString::ToString(lSuffix++);
			} while(setUsedNames.find(sNewName) != setUsedNames.end());

			setUsedNames.insert(sNewName);
			iEditorAction* pRename = it->second[i]->CreateSetPropertyActionString(eObjStr_Name, sNewName);
			if(pRename)
			{
				pCompound->AddAction(pRename);
				++lFixed;
			}
		}
	}

	if(lFixed > 0)
	{
		mpEditor->AddAction(pCompound);
		RunScan();
	}
	else
	{
		hplDelete(pCompound);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, BtnFixDuplicates_Pressed);

bool cLevelEditorWindowMapDoctor::BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetActive(false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowMapDoctor, BtnClose_Pressed);
