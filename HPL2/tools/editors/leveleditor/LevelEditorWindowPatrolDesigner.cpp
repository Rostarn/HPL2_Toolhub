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

#include "LevelEditorWindowPatrolDesigner.h"
#include "LevelEditor.h"

#include "../common/EditorBaseClasses.h"
#include "../common/EditorWorld.h"
#include "../common/EditorSelection.h"
#include "../common/EditorEditModeAreas.h"
#include "../common/EditorEditModeSelect.h"
#include "../common/EditorWindowViewport.h"
#include "../common/EditorActionEntity.h"
#include "../common/SurfacePicker.h"
#include "../common/EntityWrapper.h"
#include "../common/EntityWrapperEntity.h"
#include "../common/EntityWrapperArea.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

//--------------------------------------------------------------------

static tString SanitizeScriptIdent(const tString& asRaw)
{
	tString sOut;
	bool bModified = false;
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		char c = asRaw[i];
		if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')
			sOut.push_back(c);
		else
		{
			sOut.push_back('_');
			bModified = true;
		}
	}
	if(sOut.empty()) { sOut = "Enemy"; bModified = true; }
	if(sOut[0] >= '0' && sOut[0] <= '9') { sOut = "_" + sOut; bModified = true; }
	if(bModified)
	{
		// Deterministic short hash avoids collisions between e.g. "grunt-1" and "grunt_1"
		unsigned int uHash = 2166136261u;
		for(size_t i = 0; i < asRaw.size(); ++i)
		{
			uHash ^= (unsigned char)asRaw[i];
			uHash *= 16777619u;
		}
		char szHash[12];
		snprintf(szHash, sizeof(szHash), "_%04x", (unsigned int)(uHash & 0xFFFFu));
		sOut += szHash;
	}
	return sOut;
}

static tString EscapeAngelScriptString(const tString& asRaw)
{
	tString sOut;
	sOut.reserve(asRaw.size());
	for(size_t i = 0; i < asRaw.size(); ++i)
	{
		char c = asRaw[i];
		if(c == '\r' || c == '\n') continue;
		if(c == '\\' || c == '"') sOut.push_back('\\');
		sOut.push_back(c);
	}
	return sOut;
}

static bool IsEnemyEntity(iEntityWrapper* apEnt)
{
	if(apEnt == NULL || apEnt->GetTypeID() != eEditorEntityType_Entity) return false;
	cEntityWrapperEntity* pWrap = static_cast<cEntityWrapperEntity*>(apEnt);
	cEntityWrapperTypeEntity* pType = static_cast<cEntityWrapperTypeEntity*>(pWrap->GetType());
	tString sUserType = pType ? cString::ToLowerCase(pType->GetUserTypeName()) : "";
	if(sUserType.find("enemy") != tString::npos) return true;

	tString sFile;
	pWrap->GetProperty(eEntityStr_Filename, sFile);
	tString sLow = cString::ToLowerCase(sFile);
	if(sLow.find("enemy") != tString::npos || sLow.find("grunt") != tString::npos ||
	   sLow.find("brute") != tString::npos || sLow.find("suitor") != tString::npos ||
	   sLow.find("waterlurker") != tString::npos || sLow.find("manpig") != tString::npos)
		return true;

	return false;
}

//--------------------------------------------------------------------

cLevelEditorWindowPatrolDesigner::cLevelEditorWindowPatrolDesigner(iEditorBase* apEditor)
	: iEditorWindowPopUp(apEditor, "Patrol Path Designer", false, false, false, cVector2f(456.0f, 610.0f))
{
	mpCmbEnemy = NULL;
	mpChkShowAll = NULL;
	mpBtnUseSelected = NULL;
	mpBtnFocusEnemy = NULL;
	mpBtnPlaceMode = NULL;
	mpBtnAddSelectedNodes = NULL;
	mpBtnImportHps = NULL;
	mpLstWaypoints = NULL;
	mpWpCardFrame = NULL;
	mpTxtWaitTime = NULL;
	mpCmbAnim = NULL;
	mpBtnMoveUp = NULL;
	mpBtnMoveDown = NULL;
	mpBtnRemoveWp = NULL;
	mpBtnClearPath = NULL;
	mpChkLoop = NULL;
	mpChkAlwaysShow = NULL;
	mpCmbTrigger = NULL;
	mpBtnSyncScript = NULL;
	mpBtnClose = NULL;
	mpLblStatus = NULL;

	mbPlacingWaypoints = false;
	mbAlwaysShowOverlay = true;
	mbSyncingUI = false;
	mlInspectedWpIdx = -1;
	mbHasHoverPos = false;
	mvHoverPos = cVector3f(0.0f);
}

cLevelEditorWindowPatrolDesigner::~cLevelEditorWindowPatrolDesigner()
{
}

//--------------------------------------------------------------------

void cLevelEditorWindowPatrolDesigner::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Patrol Path Designer"));

	// Dock neatly toward the right so the 3D viewport stays wide open!
	if(mpSet)
	{
		cVector2f vScreen = mpSet->GetVirtualSize();
		float fX = cMath::Max(16.0f, vScreen.x - mvSize.x - 24.0f);
		float fY = cMath::Clamp((vScreen.y - mvSize.y) * 0.45f, 44.0f, cMath::Max(44.0f, vScreen.y - mvSize.y - 24.0f));
		mpWindow->SetPosition(cVector3f(fX, fY, mfZ));
	}

	const bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	const cColor colAccent = bModern ? mpSet->GetSkin()->GetThemeColors().mAccent : cColor(0.2f, 0.45f, 0.85f, 1.0f);
	const cColor colDiv    = bModern ? mpSet->GetSkin()->GetThemeColors().mBorderSubtle : cColor(0.6f, 0.6f, 0.6f, 1.0f);
	const cColor colCard   = bModern ? mpSet->GetSkin()->GetThemeColors().mInputWell : cColor(0.84f, 0.84f, 0.84f, 1.0f);
	const cColor colMuted  = bModern ? mpSet->GetSkin()->GetThemeColors().mTextMuted : cColor(0.35f, 0.35f, 0.35f, 1.0f);

	const float fPad = 16.0f;
	const float fW = mvSize.x - fPad * 2.0f;
	float fY = 32.0f;

	auto AddSectionHeader = [&](const tWString& asTitle)
	{
		cWidgetLabel* pHdr = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 16.0f), asTitle, mpWindow);
		pHdr->SetDefaultFontSize(cVector2f(11.5f));
		pHdr->SetDefaultFontColor(colAccent);
		fY += 18.0f;

		cWidgetFrame* pDiv = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 1.0f), false, mpWindow);
		pDiv->SetDrawBackground(true);
		pDiv->SetBackGroundColor(colDiv);
		fY += 10.0f;
	};

	// ================================================================
	// 1. TARGET ENEMY
	// ================================================================
	AddSectionHeader(_W("1. TARGET ENEMY"));

	float fCmbW = fW - 148.0f;
	mpCmbEnemy = mpSet->CreateWidgetComboBox(cVector3f(fPad, fY, 0.2f), cVector2f(fCmbW, 25.0f), _W(""), mpWindow);
	mpCmbEnemy->SetMaxShownItems(8);
	mpCmbEnemy->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(EnemyCombo_Changed));

	mpBtnUseSelected = mpSet->CreateWidgetButton(cVector3f(fPad + fCmbW + 8.0f, fY, 0.2f), cVector2f(78.0f, 25.0f), _W("Use Sel."), mpWindow);
	mpBtnUseSelected->SetToolTip(_W("Pick the currently selected enemy in the viewport"));
	mpBtnUseSelected->SetToolTipEnabled(true);
	mpBtnUseSelected->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnUseSelectedEnemy_Pressed));

	mpBtnFocusEnemy = mpSet->CreateWidgetButton(cVector3f(fPad + fCmbW + 92.0f, fY, 0.2f), cVector2f(56.0f, 25.0f), _W("Focus"), mpWindow);
	mpBtnFocusEnemy->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnFocusEnemy_Pressed));
	fY += 30.0f;

	mpChkShowAll = mpSet->CreateWidgetCheckBox(cVector3f(fPad, fY, 0.2f), cVector2f(220.0f, 18.0f), _W("Include non-enemy entities"), mpWindow);
	mpChkShowAll->SetDefaultFontSize(cVector2f(10.5f));
	mpChkShowAll->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(ShowAllEnts_Changed));
	fY += 28.0f;

	// ================================================================
	// 2. PATROL WAYPOINTS
	// ================================================================
	AddSectionHeader(_W("2. PATROL WAYPOINTS"));

	float fPlaceW = 192.0f;
	float fAddSelW = 122.0f;
	float fImpW = fW - fPlaceW - fAddSelW - 14.0f;

	mpBtnPlaceMode = mpSet->CreateWidgetButton(cVector3f(fPad, fY, 0.2f), cVector2f(fPlaceW, 27.0f), _W("Drop Waypoints in 3D"), mpWindow, true);
	mpBtnPlaceMode->SetToolTip(_W("Toggle ON, then left-click on floors in the 3D viewport to drop PathNodes (Right-click to stop)"));
	mpBtnPlaceMode->SetToolTipEnabled(true);
	mpBtnPlaceMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnPlaceMode_Pressed));

	mpBtnAddSelectedNodes = mpSet->CreateWidgetButton(cVector3f(fPad + fPlaceW + 7.0f, fY, 0.2f), cVector2f(fAddSelW, 27.0f), _W("+ Selected Nodes"), mpWindow);
	mpBtnAddSelectedNodes->SetToolTip(_W("Append currently selected PathNode areas in the map to this route"));
	mpBtnAddSelectedNodes->SetToolTipEnabled(true);
	mpBtnAddSelectedNodes->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnAddSelectedNodes_Pressed));

	mpBtnImportHps = mpSet->CreateWidgetButton(cVector3f(fPad + fPlaceW + fAddSelW + 14.0f, fY, 0.2f), cVector2f(fImpW, 27.0f), _W("Load .hps"), mpWindow);
	mpBtnImportHps->SetToolTip(_W("Import existing AddEnemyPatrolNode(...) waypoints from the map's .hps script"));
	mpBtnImportHps->SetToolTipEnabled(true);
	mpBtnImportHps->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnImportHps_Pressed));
	fY += 35.0f;

	// Multi-column Waypoint Table
	float fListH = 176.0f;
	mpLstWaypoints = mpSet->CreateWidgetMultiPropertyListBox(cVector3f(fPad, fY, 0.2f), cVector2f(fW, fListH), mpWindow);
	mpLstWaypoints->SetBackgroundZ(0.001f);
	mpLstWaypoints->SetDefaultFontSize(cVector2f(11.0f));
	mpLstWaypoints->AddColumn("#", 0, eFontAlign_Left);
	mpLstWaypoints->SetColumnWidth(0, 30.0f);
	mpLstWaypoints->AddColumn("PathNode", 1, eFontAlign_Left);
	mpLstWaypoints->SetColumnWidth(1, 186.0f);
	mpLstWaypoints->AddColumn("Wait", 2, eFontAlign_Left);
	mpLstWaypoints->SetColumnWidth(2, 66.0f);
	mpLstWaypoints->AddColumn("Animation", 3, eFontAlign_Left);
	mpLstWaypoints->SetColumnWidth(3, fW - 30.0f - 186.0f - 66.0f - 18.0f);
	mpLstWaypoints->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(WaypointList_SelectionChange));
	mpLstWaypoints->AddCallback(eGuiMessage_SelectionDoubleClick, this, kGuiCallback(WaypointList_DoubleClick));
	fY += fListH + 10.0f;

	// Selected Waypoint Inspector Card (extra height for taller knurled scrub wheel!)
	mpWpCardFrame = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 88.0f), true, mpWindow);
	mpWpCardFrame->SetDrawBackground(true);
	mpWpCardFrame->SetBackGroundColor(colCard);

	const float fCardPad = 10.0f;
	const float fCardInnerW = fW - fCardPad * 2.0f;

	cWidgetLabel* pLblWait = mpSet->CreateWidgetLabel(cVector3f(fCardPad, 14.0f, 0.2f), cVector2f(54.0f, 16.0f), _W("Wait (s):"), mpWpCardFrame);
	pLblWait->SetDefaultFontSize(cVector2f(11.0f));

	mpTxtWaitTime = mpSet->CreateWidgetTextBox(cVector3f(fCardPad + 56.0f, 8.0f, 0.2f), cVector2f(72.0f, 23.0f), _W("0.0"), mpWpCardFrame, eWidgetTextBoxInputType_Numeric);
	mpTxtWaitTime->SetNumericAdd(0.5f);
	mpTxtWaitTime->SetLowerBound(true, 0.0f);
	mpTxtWaitTime->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(WaitTime_Commit));
	mpTxtWaitTime->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(WaitTime_Commit));

	cWidgetLabel* pLblAnim = mpSet->CreateWidgetLabel(cVector3f(fCardPad + 140.0f, 14.0f, 0.2f), cVector2f(42.0f, 16.0f), _W("Anim:"), mpWpCardFrame);
	pLblAnim->SetDefaultFontSize(cVector2f(11.0f));

	mpCmbAnim = mpSet->CreateWidgetComboBox(cVector3f(fCardPad + 184.0f, 10.0f, 0.2f), cVector2f(fCardInnerW - 184.0f, 25.0f), _W(""), mpWpCardFrame);
	mpCmbAnim->SetCanEdit(true);
	mpCmbAnim->AddItem(_W("(Default)"));
	mpCmbAnim->AddItem(_W("Idle"));
	mpCmbAnim->AddItem(_W("IdleExtra1"));
	mpCmbAnim->AddItem(_W("IdleExtra2"));
	mpCmbAnim->AddItem(_W("Notice"));
	mpCmbAnim->SetSelectedItem(0, false, false);
	mpCmbAnim->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AnimCombo_Changed));
	mpCmbAnim->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(AnimCombo_Changed));
	mpCmbAnim->AddCallback(eGuiMessage_LostFocus, this, kGuiCallback(AnimCombo_Changed));

	// Reorder & remove buttons cleanly grouped below the Wait scrub wheel
	float fCardBtnY = 52.0f;
	mpBtnMoveUp = mpSet->CreateWidgetButton(cVector3f(fCardPad, fCardBtnY, 0.2f), cVector2f(76.0f, 25.0f), _W("Move Up"), mpWpCardFrame);
	mpBtnMoveUp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnMoveUp_Pressed));

	mpBtnMoveDown = mpSet->CreateWidgetButton(cVector3f(fCardPad + 82.0f, fCardBtnY, 0.2f), cVector2f(84.0f, 25.0f), _W("Move Down"), mpWpCardFrame);
	mpBtnMoveDown->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnMoveDown_Pressed));

	mpBtnRemoveWp = mpSet->CreateWidgetButton(cVector3f(fCardPad + 172.0f, fCardBtnY, 0.2f), cVector2f(76.0f, 25.0f), _W("Remove"), mpWpCardFrame);
	mpBtnRemoveWp->SetAccentColor(cColor(0.90f, 0.28f, 0.34f, 1.0f));
	mpBtnRemoveWp->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnRemoveWp_Pressed));

	mpBtnClearPath = mpSet->CreateWidgetButton(cVector3f(fCardPad + fCardInnerW - 86.0f, fCardBtnY, 0.2f), cVector2f(86.0f, 25.0f), _W("Clear All"), mpWpCardFrame);
	mpBtnClearPath->SetAccentColor(cColor(0.90f, 0.28f, 0.34f, 1.0f));
	mpBtnClearPath->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClearPath_Pressed));
	fY += 98.0f;

	// ================================================================
	// 3. SCRIPT EXPORT & DISPLAY
	// ================================================================
	AddSectionHeader(_W("3. SCRIPT EXPORT"));

	cWidgetLabel* pLblTrig = mpSet->CreateWidgetLabel(cVector3f(fPad, fY + 4.0f, 0.2f), cVector2f(58.0f, 16.0f), _W("Trigger:"), mpWindow);
	pLblTrig->SetDefaultFontSize(cVector2f(11.0f));

	mpCmbTrigger = mpSet->CreateWidgetComboBox(cVector3f(fPad + 62.0f, fY, 0.2f), cVector2f(fW - 62.0f, 24.0f), _W(""), mpWindow);
	mpCmbTrigger->AddItem(_W("Function Only (call from script / Visual Nodes)"));
	mpCmbTrigger->AddItem(_W("Auto-Start in OnStart()"));
	mpCmbTrigger->AddItem(_W("Auto-Start in OnEnter()"));
	mpCmbTrigger->SetSelectedItem(1, false, false);
	mpCmbTrigger->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(TriggerCombo_Changed));
	fY += 30.0f;

	mpChkLoop = mpSet->CreateWidgetCheckBox(cVector3f(fPad, fY, 0.2f), cVector2f(180.0f, 18.0f), _W("Loop patrol route"), mpWindow);
	mpChkLoop->SetChecked(true, false);
	mpChkLoop->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(LoopCheck_Changed));

	mpChkAlwaysShow = mpSet->CreateWidgetCheckBox(cVector3f(fPad + 196.0f, fY, 0.2f), cVector2f(fW - 196.0f, 18.0f), _W("Keep 3D arrows visible"), mpWindow);
	mpChkAlwaysShow->SetChecked(mbAlwaysShowOverlay, false);
	mpChkAlwaysShow->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(AlwaysShow_Changed));
	fY += 28.0f;

	// Footer divider + primary actions
	cWidgetFrame* pFootDiv = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 1.0f), false, mpWindow);
	pFootDiv->SetDrawBackground(true);
	pFootDiv->SetBackGroundColor(colDiv);
	fY += 10.0f;

	mpBtnSyncScript = mpSet->CreateWidgetButton(cVector3f(fPad, fY, 0.2f), cVector2f(fW - 94.0f, 28.0f), _W("Generate & Sync to Script (.hps)"), mpWindow);
	mpBtnSyncScript->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnSyncScript_Pressed));

	mpBtnClose = mpSet->CreateWidgetButton(cVector3f(fPad + fW - 86.0f, fY, 0.2f), cVector2f(86.0f, 28.0f), _W("Close"), mpWindow);
	mpBtnClose->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BtnClose_Pressed));
	fY += 32.0f;

	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(fPad, fY, 0.2f), cVector2f(fW, 16.0f), _W("Double-click a waypoint to focus camera  |  Right-click stops 3D drop"), mpWindow);
	mpLblStatus->SetDefaultFontSize(cVector2f(10.5f));
	mpLblStatus->SetDefaultFontColor(colMuted);
}

void cLevelEditorWindowPatrolDesigner::StopPlacingWaypoints()
{
	mbPlacingWaypoints = false;
	mbHasHoverPos = false;
	if(mpBtnPlaceMode) mpBtnPlaceMode->SetPressed(false, false);
	SetStatus(_W("Exited 3D waypoint drop mode"));
}

void cLevelEditorWindowPatrolDesigner::Reset()
{
	mbPlacingWaypoints = false;
	mbHasHoverPos = false;
	mlInspectedWpIdx = -1;
	mmapPlans.clear();
	mvEnemyNames.clear();
	if(mpBtnPlaceMode) mpBtnPlaceMode->SetPressed(false, false);
	if(mpCmbEnemy) mpCmbEnemy->ClearItems();
	if(mpLstWaypoints) mpLstWaypoints->ClearItems();
	if(IsActive())
		SetActive(false);
}

void cLevelEditorWindowPatrolDesigner::OnUpdate(float afTimeStep)
{
	if(IsPlacingWaypoints() && mpEditor && mpEditor->GetFocusedViewport())
	{
		mvHoverPos = PickFloorPosition(mpEditor->GetFocusedViewport());
		mbHasHoverPos = true;
	}
	else
	{
		mbHasHoverPos = false;
	}
}

void cLevelEditorWindowPatrolDesigner::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(abX)
	{
		if(mpWpCardFrame && mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
			mpWpCardFrame->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);
		RefreshEnemyList();
		// Auto-select currently selected enemy if user selected one before opening
		if(mpEditor && mpEditor->GetSelection() && mpEditor->GetSelection()->GetNumEntities() > 0)
		{
			iEntityWrapper* pSel = mpEditor->GetSelection()->GetEntities().front();
			if(pSel && (IsEnemyEntity(pSel) || (mpChkShowAll && mpChkShowAll->IsChecked())))
			{
				for(size_t i = 0; i < mvEnemyNames.size(); ++i)
				{
					if(mvEnemyNames[i] == pSel->GetName())
					{
						mpCmbEnemy->SetSelectedItem((int)i, false, false);
						break;
					}
				}
			}
		}
		tString sEnemy = GetSelectedEnemyName();
		if(!sEnemy.empty() && mmapPlans[sEnemy].mvWaypoints.empty())
			TryImportPatrolFromHps(sEnemy, false);
		RebuildWaypointTable();
	}
	else
	{
		mbPlacingWaypoints = false;
		if(mpBtnPlaceMode) mpBtnPlaceMode->SetPressed(false, false);
	}
}

//--------------------------------------------------------------------

void cLevelEditorWindowPatrolDesigner::RefreshEnemyList()
{
	if(mpCmbEnemy == NULL || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return;
	tString sPrev = GetSelectedEnemyName();

	mbSyncingUI = true;
	mpCmbEnemy->ClearItems();
	mvEnemyNames.clear();

	bool bShowAll = (mpChkShowAll && mpChkShowAll->IsChecked());
	tEntityWrapperMap& mapEnts = mpEditor->GetEditorWorld()->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Entity) continue;
		if(!bShowAll && !IsEnemyEntity(pEnt)) continue;
		if(pEnt->GetName().empty()) continue;

		mvEnemyNames.push_back(pEnt->GetName());
		mpCmbEnemy->AddItem(cString::To16Char(pEnt->GetName()));
	}

	int lSelIdx = 0;
	for(size_t i = 0; i < mvEnemyNames.size(); ++i)
	{
		if(mvEnemyNames[i] == sPrev) { lSelIdx = (int)i; break; }
	}
	if(!mvEnemyNames.empty())
		mpCmbEnemy->SetSelectedItem(lSelIdx, false, false);
	else
		mpCmbEnemy->SetText(_W("(No enemies found in map)"));

	mbSyncingUI = false;
}

tString cLevelEditorWindowPatrolDesigner::GetSelectedEnemyName() const
{
	if(mpCmbEnemy == NULL) return "";
	int lIdx = mpCmbEnemy->GetSelectedItem();
	if(lIdx < 0 || lIdx >= (int)mvEnemyNames.size()) return "";
	return mvEnemyNames[lIdx];
}

cEnemyPatrolPlan* cLevelEditorWindowPatrolDesigner::GetActivePlan()
{
	tString sEnemy = GetSelectedEnemyName();
	if(sEnemy.empty()) return NULL;
	return &mmapPlans[sEnemy];
}

const cEnemyPatrolPlan* cLevelEditorWindowPatrolDesigner::GetActivePlan() const
{
	tString sEnemy = GetSelectedEnemyName();
	if(sEnemy.empty()) return NULL;
	std::map<tString, cEnemyPatrolPlan>::const_iterator it = mmapPlans.find(sEnemy);
	if(it == mmapPlans.end()) return NULL;
	return &it->second;
}

iEntityWrapper* cLevelEditorWindowPatrolDesigner::FindEntityByName(const tString& asName) const
{
	if(asName.empty() || mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return NULL;
	tEntityWrapperMap& mapEnts = mpEditor->GetEditorWorld()->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		if(it->second && it->second->GetName() == asName)
			return it->second;
	}
	return NULL;
}

cVector3f cLevelEditorWindowPatrolDesigner::PickFloorPosition(cEditorWindowViewport* apViewport) const
{
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return cVector3f(0.0f);
	cSurfacePicker* pPicker = mpEditor->GetEditorWorld()->GetSurfacePicker();
	if(pPicker)
	{
		// Preserve shared cSurfacePicker affect mask so other edit modes (Entities, Decals, etc.) aren't disrupted!
		bool bPrevStatic = pPicker->IsAffected(eSurfaceType_StaticObject, false);
		bool bPrevPrim   = pPicker->IsAffected(eSurfaceType_Primitive, false);
		bool bPrevEnt    = pPicker->IsAffected(eSurfaceType_Entity, false);

		pPicker->SetAffectType(eSurfaceType_StaticObject, true, false);
		pPicker->SetAffectType(eSurfaceType_Primitive, true, false);
		pPicker->SetAffectType(eSurfaceType_Entity, false, false);
		pPicker->Update();
		bool bPicked = pPicker->HasPickedSurface();
		cVector3f vHit = bPicked ? pPicker->GetPositionInSurface() : cVector3f(0.0f);

		pPicker->SetAffectType(eSurfaceType_StaticObject, bPrevStatic, false);
		pPicker->SetAffectType(eSurfaceType_Primitive, bPrevPrim, false);
		pPicker->SetAffectType(eSurfaceType_Entity, bPrevEnt, false);

		if(bPicked)
		{
			if(apViewport && apViewport->GetGrid() && apViewport->GetGrid()->GetSnapToGrid())
			{
				float fSnap = apViewport->GetGrid()->GetSnapSeparation();
				if(fSnap > 0.001f)
				{
					vHit.x = floorf(vHit.x / fSnap + 0.5f) * fSnap;
					vHit.z = floorf(vHit.z / fSnap + 0.5f) * fSnap;
				}
			}
			return vHit;
		}
	}
	return mpEditor->GetPosOnGridFromMousePos();
}

tString cLevelEditorWindowPatrolDesigner::CreatePathNodeAt(const cVector3f& avPos)
{
	if(mpEditor == NULL || mpEditor->GetEditorWorld() == NULL) return "";
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	cEntityWrapperTypeArea* pPathNodeType = NULL;
	iEditorEditMode* pAreasMode = mpEditor->GetEditMode("Areas");
	if(pAreasMode)
	{
		cEditorEditModeAreas* pAreas = static_cast<cEditorEditModeAreas*>(pAreasMode);
		for(int i = 0; i < pAreas->GetTypeNum(); ++i)
		{
			cEntityWrapperTypeArea* pT = static_cast<cEntityWrapperTypeArea*>(pAreas->GetType(i));
			if(pT && pT->GetAreaType() == "PathNode")
			{
				pPathNodeType = pT;
				break;
			}
		}
	}
	if(pPathNodeType == NULL) return "";

	iEntityWrapperData* pData = pPathNodeType->CreateData();
	if(pData == NULL) return "";

	int lNewID = pWorld->GetFreeID();
	tString sName = pWorld->GenerateName("PathNodeArea");
	pData->SetID(lNewID);
	pData->SetName(sName);
	pData->SetVec3f(eObjVec3f_Position, avPos);
	pData->SetVec3f(eObjVec3f_Rotation, cVector3f(0.0f));
	cVector3f vDefScale = pPathNodeType->GetDefaultSize();
	if(vDefScale.x < 0.05f && vDefScale.y < 0.05f && vDefScale.z < 0.05f)
		vDefScale = cVector3f(0.5f, 0.5f, 0.5f);
	pData->SetVec3f(eObjVec3f_Scale, vDefScale);

	if(!pData->PostCreateSetUp())
	{
		hplDelete(pData);
		return "";
	}

	mpEditor->AddAction(hplNew(cEditorActionObjectCreate, (pWorld, pData)));
	return sName;
}

bool cLevelEditorWindowPatrolDesigner::HandleViewportMouseDown(cEditorWindowViewport* apViewport, int alButtons)
{
	if(!IsPlacingWaypoints()) return false;

	// Right-click exits waypoint drop mode cleanly
	if(alButtons & eGuiMouseButton_Right)
	{
		mbPlacingWaypoints = false;
		if(mpBtnPlaceMode) mpBtnPlaceMode->SetPressed(false, false);
		SetStatus(_W("Exited 3D waypoint drop mode"));
		return true;
	}

	if(!(alButtons & eGuiMouseButton_Left))
		return false;

	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan == NULL)
	{
		SetStatus(_W("Select an enemy first before placing waypoints!"), true);
		return true;
	}

	cVector3f vPos = PickFloorPosition(apViewport);
	tString sNodeName = CreatePathNodeAt(vPos);
	if(sNodeName.empty())
	{
		SetStatus(_W("Could not create PathNode area!"), true);
		return true;
	}

	// Prune any stale ghost entry with the same name (e.g. if a previous PathNode was undone via Ctrl+Z)
	for(int i = (int)pPlan->mvWaypoints.size() - 1; i >= 0; --i)
	{
		if(pPlan->mvWaypoints[i].msNodeName == sNodeName)
			pPlan->mvWaypoints.erase(pPlan->mvWaypoints.begin() + i);
	}

	cPatrolWaypoint wp;
	wp.msNodeName = sNodeName;
	wp.mfWaitTime = 0.0f;
	pPlan->mvWaypoints.push_back(wp);

	RebuildWaypointTable((int)pPlan->mvWaypoints.size() - 1);
	SetStatus(_W("Dropped waypoint #") + cString::ToStringW((int)pPlan->mvWaypoints.size()) + _W(": ") + cString::To16Char(sNodeName));
	return true;
}

//--------------------------------------------------------------------
// 3D Viewport Glowing Patrol Arrows
//--------------------------------------------------------------------

void cLevelEditorWindowPatrolDesigner::DrawArrowSegment(iLowLevelGraphics* apGfx, const cVector3f& avFrom, const cVector3f& avTo,
														const cColor& aCol, bool abDashed) const
{
	if(apGfx == NULL) return;
	cVector3f vDiff = avTo - avFrom;
	float fLen = vDiff.Length();
	if(fLen < 0.02f) return;

	cVector3f vDir = vDiff / fLen;
	cVector3f vSide = cMath::Vector3Cross(vDir, cVector3f(0.0f, 1.0f, 0.0f));
	if(vSide.Length() < 0.01f)
		vSide = cMath::Vector3Cross(vDir, cVector3f(1.0f, 0.0f, 0.0f));
	vSide.Normalize();

	if(abDashed)
	{
		const float fStep = 0.45f;
		for(float d = 0.0f; d < fLen; d += fStep * 2.0f)
		{
			float d2 = cMath::Min(fLen, d + fStep);
			apGfx->DrawLine(avFrom + vDir * d, avFrom + vDir * d2, aCol);
		}
	}
	else
	{
		// Draw slightly thickened glowing beam (main line + subtle parallel offset lines)
		apGfx->DrawLine(avFrom, avTo, aCol);
		cColor glowCol(aCol.r, aCol.g, aCol.b, aCol.a * 0.65f);
		apGfx->DrawLine(avFrom + cVector3f(0.0f, 0.02f, 0.0f), avTo + cVector3f(0.0f, 0.02f, 0.0f), glowCol);
		apGfx->DrawLine(avFrom + vSide * 0.02f, avTo + vSide * 0.02f, glowCol);
		apGfx->DrawLine(avFrom - vSide * 0.02f, avTo - vSide * 0.02f, glowCol);
	}

	// Draw directional arrowheads along the segment
	float fHeadLen = cMath::Clamp(fLen * 0.16f, 0.22f, 0.48f);
	float fHeadW   = fHeadLen * 0.55f;

	auto DrawHeadAt = [&](const cVector3f& avTip)
	{
		cVector3f vBase = avTip - vDir * fHeadLen;
		cVector3f vL = vBase + vSide * fHeadW;
		cVector3f vR = vBase - vSide * fHeadW;
		apGfx->DrawLine(avTip, vL, aCol);
		apGfx->DrawLine(avTip, vR, aCol);
		apGfx->DrawLine(vL, vR, aCol);
		// Slight vertical crest for 3D readability from any angle
		cVector3f vUp = vBase + cVector3f(0.0f, fHeadW * 0.55f, 0.0f);
		apGfx->DrawLine(avTip, vUp, aCol);
	};

	DrawHeadAt(avFrom + vDir * (fLen * 0.52f));
	if(fLen > 3.5f)
		DrawHeadAt(avFrom + vDir * (fLen * 0.84f));
}

void cLevelEditorWindowPatrolDesigner::DrawGroundRing(iLowLevelGraphics* apGfx, const cVector3f& avCenter, float afRadius, const cColor& aCol) const
{
	if(apGfx == NULL) return;
	const int lSegs = 20;
	for(int i = 0; i < lSegs; ++i)
	{
		float a0 = (float)i / (float)lSegs * k2Pif;
		float a1 = (float)(i + 1) / (float)lSegs * k2Pif;
		cVector3f p0(avCenter.x + cosf(a0) * afRadius, avCenter.y, avCenter.z + sinf(a0) * afRadius);
		cVector3f p1(avCenter.x + cosf(a1) * afRadius, avCenter.y, avCenter.z + sinf(a1) * afRadius);
		apGfx->DrawLine(p0, p1, aCol);
	}
}

void cLevelEditorWindowPatrolDesigner::DrawViewportOverlay(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{
	if(!ShouldDrawOverlay() || apFunctions == NULL || mpEditor == NULL) return;
	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
	if(pGfx == NULL) return;

	apFunctions->SetMatrix(NULL);
	apFunctions->SetTextureRange(NULL, 0);
	apFunctions->SetProgram(NULL);
	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);
	apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);

	const tString sActiveEnemy = GetSelectedEnemyName();
	const int lSelectedWp = (IsActive() && mpLstWaypoints) ? mpLstWaypoints->GetSelectedItem() : -1;
	const cVector3f vLift(0.0f, 0.35f, 0.0f);

	for(std::map<tString, cEnemyPatrolPlan>::const_iterator it = mmapPlans.begin(); it != mmapPlans.end(); ++it)
	{
		const tString& sEnemyName = it->first;
		const cEnemyPatrolPlan& plan = it->second;
		bool bIsActive = (sEnemyName == sActiveEnemy);

		if(plan.mvWaypoints.empty() && !(bIsActive && IsPlacingWaypoints()))
			continue;

		float fAlpha = bIsActive ? 1.0f : 0.42f;
		cColor colStart(0.18f, 0.92f, 0.52f, fAlpha);
		cColor colRoute(1.00f, 0.72f, 0.16f, fAlpha);
		cColor colEnemyLink(0.20f, 0.88f, 1.00f, fAlpha);
		cColor colEnd(1.00f, 0.36f, 0.24f, fAlpha);
		cColor colLoop(0.76f, 0.44f, 1.00f, fAlpha * 0.85f);
		cColor colSel(1.00f, 1.00f, 1.00f, 1.0f);

		iEntityWrapper* pEnemyEnt = FindEntityByName(sEnemyName);

		std::vector<cVector3f> vPts;
		std::vector<int> vWpIdx;
		for(size_t i = 0; i < plan.mvWaypoints.size(); ++i)
		{
			iEntityWrapper* pNode = FindEntityByName(plan.mvWaypoints[i].msNodeName);
			if(pNode)
			{
				vPts.push_back(pNode->GetPosition());
				vWpIdx.push_back((int)i);
			}
		}

		// Link Enemy -> First Waypoint
		if(pEnemyEnt && !vPts.empty())
		{
			cVector3f vEnemyPos = pEnemyEnt->GetPosition() + cVector3f(0.0f, 0.65f, 0.0f);
			DrawGroundRing(pGfx, pEnemyEnt->GetPosition() + cVector3f(0.0f, 0.06f, 0.0f), 0.55f, colEnemyLink);
			DrawArrowSegment(pGfx, vEnemyPos, vPts[0] + vLift, colEnemyLink, false);
		}

		// Waypoint nodes & sequential arrows
		for(size_t i = 0; i < vPts.size(); ++i)
		{
			bool bSelNode = bIsActive && (vWpIdx[i] == lSelectedWp);
			cColor colNode = (i == 0) ? colStart : ((i + 1 == vPts.size()) ? colEnd : colEnemyLink);
			if(bSelNode) colNode = colSel;

			cVector3f vP = vPts[i];
			DrawGroundRing(pGfx, vP + cVector3f(0.0f, 0.05f, 0.0f), bSelNode ? 0.52f : 0.36f, colNode);
			if(bSelNode)
				DrawGroundRing(pGfx, vP + cVector3f(0.0f, 0.10f, 0.0f), 0.68f, colRoute);

			// Vertical beacon pole + glowing orb
			float fPoleH = bSelNode ? 1.35f : 0.85f;
			pGfx->DrawLine(vP, vP + cVector3f(0.0f, fPoleH, 0.0f), colNode);
			pGfx->DrawSphere(vP + cVector3f(0.0f, fPoleH, 0.0f), bSelNode ? 0.14f : 0.09f, colNode);

			// Arrow to next waypoint
			if(i + 1 < vPts.size())
			{
				DrawArrowSegment(pGfx, vPts[i] + vLift, vPts[i + 1] + vLift, colRoute, false);
			}
		}

		// Loop return arrow (Last -> First)
		if(plan.mbLoop && vPts.size() >= 2)
		{
			DrawArrowSegment(pGfx, vPts.back() + vLift, vPts.front() + vLift, colLoop, true);
		}
	}

	// Live preview arrow & ground cursor while in Drop Waypoints mode (uses cached hover pos from OnUpdate!)
	if(IsPlacingWaypoints() && mbHasHoverPos && apViewport == mpEditor->GetFocusedViewport())
	{
		cColor colPreview(0.24f, 1.0f, 0.55f, 0.90f);
		DrawGroundRing(pGfx, mvHoverPos + cVector3f(0.0f, 0.05f, 0.0f), 0.42f, colPreview);
		pGfx->DrawLine(mvHoverPos, mvHoverPos + cVector3f(0.0f, 1.0f, 0.0f), colPreview);
		pGfx->DrawSphere(mvHoverPos + cVector3f(0.0f, 1.0f, 0.0f), 0.10f, colPreview);

		cVector3f vFromPos(0.0f);
		bool bHasFrom = false;
		const cEnemyPatrolPlan* pActPlan = GetActivePlan();
		if(pActPlan)
		{
			for(int k = (int)pActPlan->mvWaypoints.size() - 1; k >= 0; --k)
			{
				if(iEntityWrapper* pLastNode = FindEntityByName(pActPlan->mvWaypoints[k].msNodeName))
				{
					vFromPos = pLastNode->GetPosition() + vLift;
					bHasFrom = true;
					break;
				}
			}
		}
		if(!bHasFrom)
		{
			if(iEntityWrapper* pActEnemy = FindEntityByName(sActiveEnemy))
			{
				vFromPos = pActEnemy->GetPosition() + cVector3f(0.0f, 0.65f, 0.0f);
				bHasFrom = true;
			}
		}
		if(bHasFrom)
			DrawArrowSegment(pGfx, vFromPos, mvHoverPos + vLift, colPreview, true);
	}

	apFunctions->SetBlendMode(eMaterialBlendMode_None);
}

//--------------------------------------------------------------------
// Table, Inspector & .hps Import/Export
//--------------------------------------------------------------------

void cLevelEditorWindowPatrolDesigner::RebuildWaypointTable(int alSelectIdx)
{
	if(mpLstWaypoints == NULL) return;
	int lPrevSel = (alSelectIdx >= 0) ? alSelectIdx : mpLstWaypoints->GetSelectedItem();
	mpLstWaypoints->ClearItems();

	const cEnemyPatrolPlan* pPlan = GetActivePlan();
	mbSyncingUI = true;
	if(pPlan)
	{
		if(mpChkLoop) mpChkLoop->SetChecked(pPlan->mbLoop, false);
		if(mpCmbTrigger) mpCmbTrigger->SetSelectedItem(pPlan->mlTriggerMode, false, false);

		for(size_t i = 0; i < pPlan->mvWaypoints.size(); ++i)
		{
			const cPatrolWaypoint& wp = pPlan->mvWaypoints[i];
			char szWait[32];
			snprintf(szWait, sizeof(szWait), "%.1fs", wp.mfWaitTime);
			tString sAnim = wp.msAnimation.empty() ? "(Default)" : wp.msAnimation;
			tString sNodeLabel = wp.msNodeName;
			if(FindEntityByName(wp.msNodeName) == NULL)
				sNodeLabel += " [Missing]";

			cWidgetItem* pItem = mpLstWaypoints->AddItem();
			pItem->AddProperty(cString::ToStringW((int)i + 1));
			pItem->AddProperty(cString::To16Char(sNodeLabel));
			pItem->AddProperty(cString::To16Char(szWait));
			pItem->AddProperty(cString::To16Char(sAnim));
		}

		if(!pPlan->mvWaypoints.empty())
		{
			int lClamped = cMath::Clamp(lPrevSel, 0, (int)pPlan->mvWaypoints.size() - 1);
			mpLstWaypoints->SetSelectedItem(lClamped, false, false);
		}
	}
	mbSyncingUI = false;

	UpdateWaypointInspector();
}

void cLevelEditorWindowPatrolDesigner::UpdateWaypointInspector()
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	int lSel = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	bool bHasWp = (pPlan && lSel >= 0 && lSel < (int)pPlan->mvWaypoints.size());
	mlInspectedWpIdx = bHasWp ? lSel : -1;

	if(mpTxtWaitTime) mpTxtWaitTime->SetEnabled(bHasWp);
	if(mpCmbAnim)     mpCmbAnim->SetEnabled(bHasWp);
	if(mpBtnMoveUp)   mpBtnMoveUp->SetEnabled(bHasWp && lSel > 0);
	if(mpBtnMoveDown) mpBtnMoveDown->SetEnabled(bHasWp && pPlan && lSel + 1 < (int)pPlan->mvWaypoints.size());
	if(mpBtnRemoveWp) mpBtnRemoveWp->SetEnabled(bHasWp);
	if(mpBtnClearPath) mpBtnClearPath->SetEnabled(pPlan && !pPlan->mvWaypoints.empty());

	mbSyncingUI = true;
	if(bHasWp)
	{
		const cPatrolWaypoint& wp = pPlan->mvWaypoints[lSel];
		char szBuf[32];
		snprintf(szBuf, sizeof(szBuf), "%.2f", wp.mfWaitTime);
		if(mpTxtWaitTime) mpTxtWaitTime->SetText(cString::To16Char(szBuf));
		if(mpCmbAnim)
			mpCmbAnim->SetText(wp.msAnimation.empty() ? _W("(Default)") : cString::To16Char(wp.msAnimation));
	}
	else
	{
		if(mpTxtWaitTime) mpTxtWaitTime->SetText(_W("0.0"));
		if(mpCmbAnim) mpCmbAnim->SetText(_W("(Default)"));
	}
	mbSyncingUI = false;
}

void cLevelEditorWindowPatrolDesigner::TryImportPatrolFromHps(const tString& asEnemyName, bool abOverwrite)
{
	if(asEnemyName.empty() || mpEditor == NULL) return;

	tString sScript;
	if(mpEditor->GetToolhubHost())
		sScript = mpEditor->GetToolhubHost()->GetOpenScriptText();

	if(sScript.empty() && !mpEditor->GetSaveFilename().empty())
	{
		tWString sHps = cString::SetFileExtW(mpEditor->GetSaveFilename(), _W("hps"));
		if(cPlatform::FileExists(sHps))
		{
			FILE* pF = cPlatform::OpenFile(sHps, _W("rb"));
			if(pF)
			{
				fseek(pF, 0, SEEK_END);
				long lSz = ftell(pF);
				fseek(pF, 0, SEEK_SET);
				if(lSz > 0 && lSz < 4 * 1024 * 1024)
				{
					sScript.resize((size_t)lSz);
					size_t lRead = fread(&sScript[0], 1, (size_t)lSz, pF);
					sScript.resize(lRead);
				}
				fclose(pF);
			}
		}
	}
	if(sScript.empty()) return;

	std::vector<cPatrolWaypoint> vParsed;
	size_t lPos = 0;
	const tString sNeedle = "AddEnemyPatrolNode";
	while((lPos = sScript.find(sNeedle, lPos)) != tString::npos)
	{
		size_t lOpen = sScript.find('(', lPos + sNeedle.size());
		size_t lClose = (lOpen != tString::npos) ? sScript.find(')', lOpen + 1) : tString::npos;
		if(lOpen == tString::npos || lClose == tString::npos) break;
		lPos = lClose + 1;

		tString sArgs = sScript.substr(lOpen + 1, lClose - lOpen - 1);
		// Manual comma split so empty "" strings stay intact
		tStringVec vParts;
		size_t lStart = 0;
		bool bInQuote = false;
		for(size_t k = 0; k <= sArgs.size(); ++k)
		{
			if(k < sArgs.size() && sArgs[k] == '"') bInQuote = !bInQuote;
			if(k == sArgs.size() || (!bInQuote && sArgs[k] == ','))
			{
				tString sTok = sArgs.substr(lStart, k - lStart);
				// Trim whitespace & quotes
				size_t a = 0;
				while(a < sTok.size() && (sTok[a] == ' ' || sTok[a] == '\t' || sTok[a] == '\r' || sTok[a] == '\n')) ++a;
				size_t b = sTok.size();
				while(b > a && (sTok[b - 1] == ' ' || sTok[b - 1] == '\t' || sTok[b - 1] == '\r' || sTok[b - 1] == '\n')) --b;
				sTok = sTok.substr(a, b - a);
				if(sTok.size() >= 2 && sTok[0] == '"' && sTok[sTok.size() - 1] == '"')
					sTok = sTok.substr(1, sTok.size() - 2);
				vParts.push_back(sTok);
				lStart = k + 1;
			}
		}

		if(vParts.size() >= 3 && vParts[0] == asEnemyName && !vParts[1].empty())
		{
			cPatrolWaypoint wp;
			wp.msNodeName = vParts[1];
			wp.mfWaitTime = (float)atof(vParts[2].c_str());
			if(vParts.size() >= 4)
				wp.msAnimation = vParts[3];
			vParsed.push_back(wp);
		}
	}

	if(!vParsed.empty())
	{
		cEnemyPatrolPlan& plan = mmapPlans[asEnemyName];
		if(abOverwrite || plan.mvWaypoints.empty())
		{
			plan.mvWaypoints = vParsed;
			SetStatus(_W("Loaded ") + cString::ToStringW((int)vParsed.size()) + _W(" patrol waypoints from .hps"));
		}
	}
	else if(abOverwrite)
	{
		SetStatus(_W("No AddEnemyPatrolNode calls found for '") + cString::To16Char(asEnemyName) + _W("' in .hps"), true);
	}
}

tString cLevelEditorWindowPatrolDesigner::BuildGeneratedAngelScript(const tString& asEnemyName, const cEnemyPatrolPlan& aPlan, tString& asOutFuncName) const
{
	asOutFuncName = "Patrol_" + SanitizeScriptIdent(asEnemyName);
	tString sEscEnemy = EscapeAngelScriptString(asEnemyName);
	tString sCode;
	sCode += "void " + asOutFuncName + "()\n";
	sCode += "{\n";
	sCode += "\tClearEnemyPatrolNodes(\"" + sEscEnemy + "\");\n";
	for(size_t i = 0; i < aPlan.mvWaypoints.size(); ++i)
	{
		const cPatrolWaypoint& wp = aPlan.mvWaypoints[i];
		if(FindEntityByName(wp.msNodeName) == NULL) continue; // Skip deleted/undone ghost nodes
		char szWait[32];
		snprintf(szWait, sizeof(szWait), "%.2ff", wp.mfWaitTime);
		sCode += "\tAddEnemyPatrolNode(\"" + sEscEnemy + "\", \"" + EscapeAngelScriptString(wp.msNodeName) + "\", " +
			szWait + ", \"" + EscapeAngelScriptString(wp.msAnimation) + "\");\n";
	}
	sCode += "}\n";
	return sCode;
}

void cLevelEditorWindowPatrolDesigner::SetStatus(const tWString& asMsg, bool abIsError)
{
	if(mpLblStatus == NULL) return;
	mpLblStatus->SetText(asMsg);
	if(abIsError)
		mpLblStatus->SetDefaultFontColor(cColor(0.95f, 0.34f, 0.34f, 1.0f));
	else if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
		mpLblStatus->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mAccent);
	else
		mpLblStatus->SetDefaultFontColor(cColor(0.2f, 0.75f, 0.45f, 1.0f));
}

//--------------------------------------------------------------------
// Callbacks
//--------------------------------------------------------------------

bool cLevelEditorWindowPatrolDesigner::EnemyCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	tString sEnemy = GetSelectedEnemyName();
	if(!sEnemy.empty() && mmapPlans[sEnemy].mvWaypoints.empty())
		TryImportPatrolFromHps(sEnemy, false);
	RebuildWaypointTable();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, EnemyCombo_Changed);

bool cLevelEditorWindowPatrolDesigner::ShowAllEnts_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	RefreshEnemyList();
	RebuildWaypointTable();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, ShowAllEnts_Changed);

bool cLevelEditorWindowPatrolDesigner::BtnUseSelectedEnemy_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEditor == NULL || mpEditor->GetSelection() == NULL || mpEditor->GetSelection()->GetNumEntities() == 0)
	{
		SetStatus(_W("Select an enemy in the 3D viewport first"), true);
		return true;
	}
	iEntityWrapper* pSel = mpEditor->GetSelection()->GetEntities().front();
	if(pSel == NULL || pSel->GetTypeID() != eEditorEntityType_Entity)
	{
		SetStatus(_W("Selected object is not an Entity"), true);
		return true;
	}
	if(!IsEnemyEntity(pSel) && mpChkShowAll && !mpChkShowAll->IsChecked())
		mpChkShowAll->SetChecked(true, false);

	RefreshEnemyList();
	for(size_t i = 0; i < mvEnemyNames.size(); ++i)
	{
		if(mvEnemyNames[i] == pSel->GetName())
		{
			mpCmbEnemy->SetSelectedItem((int)i, false, false);
			if(mmapPlans[mvEnemyNames[i]].mvWaypoints.empty())
				TryImportPatrolFromHps(mvEnemyNames[i], false);
			RebuildWaypointTable();
			SetStatus(_W("Target enemy set to: ") + cString::To16Char(mvEnemyNames[i]));
			return true;
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnUseSelectedEnemy_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnFocusEnemy_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEntityWrapper* pEnt = FindEntityByName(GetSelectedEnemyName());
	if(pEnt && mpEditor)
		static_cast<cLevelEditor*>(mpEditor)->LookAtEntity(pEnt->GetID());
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnFocusEnemy_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnPlaceMode_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(GetSelectedEnemyName().empty())
	{
		mbPlacingWaypoints = false;
		if(mpBtnPlaceMode) mpBtnPlaceMode->SetPressed(false, false);
		SetStatus(_W("Place/select an enemy in the map first!"), true);
		return true;
	}
	mbPlacingWaypoints = mpBtnPlaceMode ? mpBtnPlaceMode->IsPressed() : false;
	if(mbPlacingWaypoints)
		SetStatus(_W("ACTIVE: Left-click floor in 3D viewport to place PathNodes (Right-click to stop)"));
	else
		SetStatus(_W("Exited 3D waypoint drop mode"));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnPlaceMode_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnAddSelectedNodes_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan == NULL || mpEditor == NULL || mpEditor->GetSelection() == NULL)
	{
		SetStatus(_W("Select a target enemy first"), true);
		return true;
	}

	int lAdded = 0;
	tEntityWrapperList& lstSel = mpEditor->GetSelection()->GetEntities();
	for(tEntityWrapperListIt it = lstSel.begin(); it != lstSel.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Area)
		{
			cEntityWrapperArea* pArea = static_cast<cEntityWrapperArea*>(pEnt);
			if(pArea->GetAreaType() == "PathNode" && !pArea->GetName().empty())
			{
				cPatrolWaypoint wp;
				wp.msNodeName = pArea->GetName();
				wp.mfWaitTime = 0.0f;
				pPlan->mvWaypoints.push_back(wp);
				++lAdded;
			}
		}
	}

	if(lAdded > 0)
	{
		RebuildWaypointTable((int)pPlan->mvWaypoints.size() - 1);
		SetStatus(_W("Added ") + cString::ToStringW(lAdded) + _W(" selected PathNode(s) to patrol"));
	}
	else
	{
		SetStatus(_W("Select one or more PathNode areas in the viewport first"), true);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnAddSelectedNodes_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnImportHps_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tString sEnemy = GetSelectedEnemyName();
	if(sEnemy.empty()) return true;
	TryImportPatrolFromHps(sEnemy, true);
	RebuildWaypointTable();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnImportHps_Pressed);

void cLevelEditorWindowPatrolDesigner::CommitPendingInspectorEdits(int alTargetIdx)
{
	if(mbSyncingUI || alTargetIdx < 0) return;
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan == NULL || alTargetIdx >= (int)pPlan->mvWaypoints.size()) return;

	bool bChanged = false;
	if(mpTxtWaitTime)
	{
		float fVal = cMath::Max(0.0f, mpTxtWaitTime->GetNumericValue());
		if(cMath::Abs(pPlan->mvWaypoints[alTargetIdx].mfWaitTime - fVal) > 0.0001f)
		{
			pPlan->mvWaypoints[alTargetIdx].mfWaitTime = fVal;
			bChanged = true;
		}
	}
	if(mpCmbAnim)
	{
		tString sAnim = cString::To8Char(mpCmbAnim->GetText());
		if(sAnim == "(Default)") sAnim = "";
		if(pPlan->mvWaypoints[alTargetIdx].msAnimation != sAnim)
		{
			pPlan->mvWaypoints[alTargetIdx].msAnimation = sAnim;
			bChanged = true;
		}
	}
	if(bChanged && mpLstWaypoints)
	{
		int lCurSel = mpLstWaypoints->GetSelectedItem();
		RebuildWaypointTable(lCurSel);
	}
}

bool cLevelEditorWindowPatrolDesigner::WaypointList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lPrevIdx = mlInspectedWpIdx;
	int lNewIdx = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	if(lPrevIdx >= 0 && lPrevIdx != lNewIdx)
		CommitPendingInspectorEdits(lPrevIdx);
	UpdateWaypointInspector();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, WaypointList_SelectionChange);

bool cLevelEditorWindowPatrolDesigner::WaypointList_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	int lSel = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	if(pPlan && lSel >= 0 && lSel < (int)pPlan->mvWaypoints.size())
	{
		iEntityWrapper* pNode = FindEntityByName(pPlan->mvWaypoints[lSel].msNodeName);
		if(pNode && mpEditor)
			static_cast<cLevelEditor*>(mpEditor)->LookAtEntity(pNode->GetID());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, WaypointList_DoubleClick);

bool cLevelEditorWindowPatrolDesigner::WaitTime_Commit(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	int lTarget = (mlInspectedWpIdx >= 0) ? mlInspectedWpIdx : (mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1);
	CommitPendingInspectorEdits(lTarget);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, WaitTime_Commit);

bool cLevelEditorWindowPatrolDesigner::AnimCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	int lTarget = (mlInspectedWpIdx >= 0) ? mlInspectedWpIdx : (mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1);
	CommitPendingInspectorEdits(lTarget);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, AnimCombo_Changed);

bool cLevelEditorWindowPatrolDesigner::BtnMoveUp_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	int lSel = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	if(pPlan && lSel > 0 && lSel < (int)pPlan->mvWaypoints.size())
	{
		cPatrolWaypoint tmp = pPlan->mvWaypoints[lSel - 1];
		pPlan->mvWaypoints[lSel - 1] = pPlan->mvWaypoints[lSel];
		pPlan->mvWaypoints[lSel] = tmp;
		RebuildWaypointTable(lSel - 1);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnMoveUp_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnMoveDown_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	int lSel = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	if(pPlan && lSel >= 0 && lSel + 1 < (int)pPlan->mvWaypoints.size())
	{
		cPatrolWaypoint tmp = pPlan->mvWaypoints[lSel + 1];
		pPlan->mvWaypoints[lSel + 1] = pPlan->mvWaypoints[lSel];
		pPlan->mvWaypoints[lSel] = tmp;
		RebuildWaypointTable(lSel + 1);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnMoveDown_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnRemoveWp_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	int lSel = mpLstWaypoints ? mpLstWaypoints->GetSelectedItem() : -1;
	if(pPlan && lSel >= 0 && lSel < (int)pPlan->mvWaypoints.size())
	{
		pPlan->mvWaypoints.erase(pPlan->mvWaypoints.begin() + lSel);
		RebuildWaypointTable(cMath::Min(lSel, (int)pPlan->mvWaypoints.size() - 1));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnRemoveWp_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnClearPath_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan)
	{
		pPlan->mvWaypoints.clear();
		RebuildWaypointTable();
		SetStatus(_W("Cleared patrol route list (PathNodes in map were kept)"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnClearPath_Pressed);

bool cLevelEditorWindowPatrolDesigner::LoopCheck_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan && mpChkLoop)
		pPlan->mbLoop = mpChkLoop->IsChecked();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, LoopCheck_Changed);

bool cLevelEditorWindowPatrolDesigner::AlwaysShow_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbAlwaysShowOverlay = mpChkAlwaysShow ? mpChkAlwaysShow->IsChecked() : true;
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, AlwaysShow_Changed);

bool cLevelEditorWindowPatrolDesigner::TriggerCombo_Changed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbSyncingUI) return true;
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(pPlan && mpCmbTrigger)
		pPlan->mlTriggerMode = mpCmbTrigger->GetSelectedItem();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, TriggerCombo_Changed);

bool cLevelEditorWindowPatrolDesigner::BtnSyncScript_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tString sEnemy = GetSelectedEnemyName();
	cEnemyPatrolPlan* pPlan = GetActivePlan();
	if(sEnemy.empty() || pPlan == NULL || pPlan->mvWaypoints.empty())
	{
		SetStatus(_W("Add at least 1 waypoint before generating script!"), true);
		return true;
	}

	tString sFuncName;
	tString sCode = BuildGeneratedAngelScript(sEnemy, *pPlan, sFuncName);
	tString sTag = "PATROL_" + SanitizeScriptIdent(sEnemy);
	tString sCallHook = (pPlan->mlTriggerMode == 1) ? "OnStart" : ((pPlan->mlTriggerMode == 2) ? "OnEnter" : "");
	tString sCallLine = sCallHook.empty() ? "" : (sFuncName + "();");

	if(mpEditor && mpEditor->GetToolhubHost())
	{
		if(mpEditor->GetToolhubHost()->UpsertScriptManagedBlock(sTag, sCode, sCallHook, sCallLine))
		{
			tWString sMsg = _W("Synced ") + cString::To16Char(sFuncName) + _W("() (") +
				cString::ToStringW((int)pPlan->mvWaypoints.size()) + _W(" nodes) to Script Editor!");
			SetStatus(sMsg);
			return true;
		}
	}

	SetStatus(_W("Save your map or open a script in Script Editor first!"), true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnSyncScript_Pressed);

bool cLevelEditorWindowPatrolDesigner::BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	SetActive(false);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cLevelEditorWindowPatrolDesigner, BtnClose_Pressed);
