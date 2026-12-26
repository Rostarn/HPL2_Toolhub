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

#include "ModelEditorWindowAnimations.h"
#include "ModelEditor.h"
#include "ModelEditorWorld.h"

#include <algorithm>
#include <cstdio>
#include <set>

//------------------------------------------------------------------------------------

namespace
{
	static const float kfSpeedPresets[4] = { 0.5f, 1.0f, 1.5f, 2.0f };
	static const wchar_t* kszSpeedPresetLabels[4] = { _W("0.5x"), _W("1.0x"), _W("1.5x"), _W("2.0x") };

	static tWString FormatTimeSecW(float afSec)
	{
		char szBuf[32];
		snprintf(szBuf, sizeof(szBuf), "%.2fs", afSec);
		return cString::To16Char(tString(szBuf));
	}

	static tWString BuildEventSummaryW(cAnimationEventWrapper& aEv)
	{
		tString sType = aEv.GetType();
		tString sVal = aEv.GetValue();
		tWString sPrefix = aEv.IsValid() ? _W("") : _W("[!] ");
		tWString sTime = FormatTimeSecW(aEv.GetTime());

		if(sType == "PlaySound")
		{
			tWString sDisp = sVal.empty() ? _W("(choose sound)") : cString::To16Char(sVal);
			return sPrefix + sTime + _W("  [Sound] ") + sDisp;
		}
		if(sType == "Step")
		{
			if(sVal.empty())
				return sPrefix + sTime + _W("  [Step]");
			return sPrefix + sTime + _W("  [Step] ") + cString::To16Char(sVal);
		}
		return sPrefix + sTime + _W("  [") + cString::To16Char(sType.empty() ? "Type?" : sType) + _W("] ") + cString::To16Char(sVal);
	}
}

//------------------------------------------------------------------------------------

cModelEditorWindowAnimations::cModelEditorWindowAnimations(cModelEditor* apEditor)
	: iEditorWindowPopUp(apEditor, "Animation edition window", true, true, false, cVector2f(880, 585))
{
	mpEditor = apEditor;

	mpHeaderBanner = NULL;
	mpHeaderAccent = NULL;
	mpLblHeaderTitle = NULL;
	mpLblHeaderSub = NULL;

	mpLeftCard = NULL;
	mpLblClipsHeader = NULL;
	mpLeftDivider = NULL;
	mpListAnimations = NULL;
	mpBAddAnimation = NULL;
	mpBDupAnimation = NULL;
	mpBRemAnimation = NULL;

	mpClipCard = NULL;
	mpClipAccent = NULL;
	mpLblClipHeader = NULL;
	mpInpAnimName = NULL;
	mpLblHintName = NULL;
	mpInpAnimFile = NULL;
	mpLblHintFile = NULL;
	mpInpAnimSpeed = NULL;
	for(int i = 0; i < 4; ++i) mvBtnSpeedPresets[i] = NULL;
	mpLblHintSpeed = NULL;
	mpInpAnimSpecialEventTime = NULL;
	mpLblHintSpecial = NULL;

	mpEventsCard = NULL;
	mpEventsAccent = NULL;
	mpLblEventsHeader = NULL;
	mpListEvents = NULL;
	mpBAddEvent = NULL;
	mpBRemEvent = NULL;

	mpEventInspectorCard = NULL;
	mpLblEventInspectorTitle = NULL;
	mpInpEventTime = NULL;
	mpInpEventType = NULL;
	mpInpEventValue = NULL;
	mpBtnBrowseSound = NULL;
	mpLblEventHelp = NULL;

	mpFooterDivider = NULL;
	mpLblStatus = NULL;
	mpBOK = NULL;
	mpBCancel = NULL;
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::OnSetActive(bool abX)
{
	iEditorWindowPopUp::OnSetActive(abX);
	if(abX)
	{
		mpEditor->SetFlags(eModelEditorFlag_TestWindowActive, false);

		mvTempAnimations = ((cModelEditorWorld*)mpEditor->GetEditorWorld())->GetAnimations();
		ApplyThemeColors();
		RefreshAnimList(mvTempAnimations.empty() ? -1 : 0);
		UpdateAnimInputs();
		UpdateValidationStatus();
	}
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::OnInitLayout()
{
	iEditorWindowPopUp::OnInitLayout();
	mpWindow->SetText(_W("Model Animations - Clips & Timed Events"));

	const float fWinW = mpWindow->GetSize().x;
	const float fWinH = mpWindow->GetSize().y;
	const float fPad = 14.0f;
	const float fInnerW = fWinW - fPad * 2.0f;

	// =========================================================================
	// 1. Top Overview Banner
	// =========================================================================
	float fY = 30.0f;
	mpHeaderBanner = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fInnerW, 48.0f), true, mpWindow);
	mpHeaderBanner->SetDrawBackground(true);

	mpHeaderAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(4.0f, 48.0f), false, mpHeaderBanner);
	mpHeaderAccent->SetDrawBackground(true);

	mpLblHeaderTitle = mpSet->CreateWidgetLabel(cVector3f(14.0f, 6.0f, 0.2f), cVector2f(fInnerW - 28.0f, 17.0f),
		_W("Skeletal Animation States & Timed Events"), mpHeaderBanner);
	mpLblHeaderTitle->SetDefaultFontSize(cVector2f(12.5f));

	mpLblHeaderSub = mpSet->CreateWidgetLabel(cVector3f(14.0f, 25.0f, 0.2f), cVector2f(fInnerW - 28.0f, 18.0f),
		_W("Map .dae_anim files to named states (Idle, Walk, Attack, Open) and schedule PlaySound or Step triggers along each clip."), mpHeaderBanner);
	mpLblHeaderSub->SetDefaultFontSize(cVector2f(10.8f));

	fY += 56.0f;

	// =========================================================================
	// 2. Left Column: Animation Clips Library Card
	// =========================================================================
	const float fFooterH = 48.0f;
	const float fBodyH = fWinH - fY - fFooterH - 8.0f;
	const float fLeftW = 250.0f;

	mpLeftCard = mpSet->CreateWidgetFrame(cVector3f(fPad, fY, 0.1f), cVector2f(fLeftW, fBodyH), true, mpWindow);
	mpLeftCard->SetDrawBackground(true);

	mpLblClipsHeader = mpSet->CreateWidgetLabel(cVector3f(12.0f, 9.0f, 0.2f), cVector2f(fLeftW - 24.0f, 16.0f),
		_W("ANIMATION CLIPS (0)"), mpLeftCard);
	mpLblClipsHeader->SetDefaultFontSize(cVector2f(11.0f));

	mpLeftDivider = mpSet->CreateWidgetFrame(cVector3f(10.0f, 29.0f, 0.2f), cVector2f(fLeftW - 20.0f, 1.0f), false, mpLeftCard);
	mpLeftDivider->SetDrawBackground(true);

	const float fListH = fBodyH - 76.0f;
	mpListAnimations = mpSet->CreateWidgetListBox(cVector3f(10.0f, 36.0f, 1.0f), cVector2f(fLeftW - 20.0f, fListH), mpLeftCard);
	mpListAnimations->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(InputCallback));

	float fBtnY = 36.0f + fListH + 8.0f;
	float fBtnW = (fLeftW - 28.0f) / 3.0f;
	mpBAddAnimation = mpSet->CreateWidgetButton(cVector3f(10.0f, fBtnY, 0.2f), cVector2f(fBtnW, 26.0f), _W("+ Add"), mpLeftCard);
	mpBAddAnimation->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBAddAnimation->SetToolTip(_W("Add a new animation state to this model"));
	mpBAddAnimation->SetToolTipEnabled(true);

	mpBDupAnimation = mpSet->CreateWidgetButton(cVector3f(14.0f + fBtnW, fBtnY, 0.2f), cVector2f(fBtnW, 26.0f), _W("Clone"), mpLeftCard);
	mpBDupAnimation->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBDupAnimation->SetToolTip(_W("Duplicate the selected animation clip and all its events"));
	mpBDupAnimation->SetToolTipEnabled(true);

	mpBRemAnimation = mpSet->CreateWidgetButton(cVector3f(18.0f + fBtnW * 2.0f, fBtnY, 0.2f), cVector2f(fBtnW, 26.0f), _W("Remove"), mpLeftCard);
	mpBRemAnimation->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBRemAnimation->SetToolTip(_W("Delete the selected animation clip"));
	mpBRemAnimation->SetToolTipEnabled(true);

	// =========================================================================
	// 3. Right Top Card: Clip Properties
	// =========================================================================
	const float fRightX = fPad + fLeftW + 10.0f;
	const float fRightW = fInnerW - fLeftW - 10.0f;
	const float fClipCardH = 200.0f;

	mpClipCard = mpSet->CreateWidgetFrame(cVector3f(fRightX, fY, 0.1f), cVector2f(fRightW, fClipCardH), true, mpWindow);
	mpClipCard->SetDrawBackground(true);

	mpClipAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(3.0f, fClipCardH), false, mpClipCard);
	mpClipAccent->SetDrawBackground(true);

	mpLblClipHeader = mpSet->CreateWidgetLabel(cVector3f(14.0f, 9.0f, 0.2f), cVector2f(fRightW - 28.0f, 16.0f),
		_W("CLIP PROPERTIES"), mpClipCard);
	mpLblClipHeader->SetDefaultFontSize(cVector2f(11.0f));

	const float fCol1X = 14.0f;
	const float fCol2X = fRightW * 0.50f + 6.0f;
	const float fColW = fRightW * 0.50f - 22.0f;

	// Row 1: State Name & Animation File
	mpInpAnimName = CreateInputString(cVector3f(fCol1X, 32.0f, 0.2f), _W("State Name"), "", mpClipCard, fColW - 4.0f);
	mpInpAnimName->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpAnimName->UpdateLayout();

	mpLblHintName = mpSet->CreateWidgetLabel(cVector3f(fCol1X, 78.0f, 0.2f), cVector2f(fColW, 24.0f),
		_W("Name used by scripts & AI (e.g. Idle, Walk, Run, Attack)"), mpClipCard);
	mpLblHintName->SetDefaultFontSize(cVector2f(10.0f));
	mpLblHintName->SetWordWrap(true);

	mpInpAnimFile = CreateInputFile(cVector3f(fCol2X, 32.0f, 0.2f), _W("Animation File (.dae_anim)"), "", mpClipCard, fColW - 34.0f);
	mpInpAnimFile->SetBrowserType(eEditorResourceType_ModelAnim);
	mpInpAnimFile->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpAnimFile->UpdateLayout();

	mpLblHintFile = mpSet->CreateWidgetLabel(cVector3f(fCol2X, 78.0f, 0.2f), cVector2f(fColW, 24.0f),
		_W("Skeletal animation file matching this model's rig"), mpClipCard);
	mpLblHintFile->SetDefaultFontSize(cVector2f(10.0f));
	mpLblHintFile->SetWordWrap(true);

	// Row 2: Playback Speed (+ preset chips) & Special Event Time
	mpInpAnimSpeed = CreateInputNumber(cVector3f(fCol1X, 114.0f, 0.2f), _W("Playback Speed"), "", mpClipCard, 72.0f, 0.1f);
	mpInpAnimSpeed->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpAnimSpeed->UpdateLayout();

	float fChipX = fCol1X + 82.0f;
	for(int i = 0; i < 4; ++i)
	{
		mvBtnSpeedPresets[i] = mpSet->CreateWidgetButton(cVector3f(fChipX, 134.0f, 0.2f), cVector2f(42.0f, 22.0f), kszSpeedPresetLabels[i], mpClipCard);
		mvBtnSpeedPresets[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
		mvBtnSpeedPresets[i]->SetDefaultFontSize(cVector2f(10.5f));
		fChipX += 45.0f;
	}

	mpLblHintSpeed = mpSet->CreateWidgetLabel(cVector3f(fCol1X, 166.0f, 0.2f), cVector2f(fColW, 28.0f),
		_W("Speed multiplier (1.0 = normal, 2.0 = double speed)"), mpClipCard);
	mpLblHintSpeed->SetDefaultFontSize(cVector2f(10.0f));
	mpLblHintSpeed->SetWordWrap(true);

	mpInpAnimSpecialEventTime = CreateInputNumber(cVector3f(fCol2X, 114.0f, 0.2f), _W("Special Event Time (sec)"), "", mpClipCard, 110.0f, 0.05f);
	mpInpAnimSpecialEventTime->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpAnimSpecialEventTime->UpdateLayout();

	mpLblHintSpecial = mpSet->CreateWidgetLabel(cVector3f(fCol2X, 166.0f, 0.2f), cVector2f(fColW, 28.0f),
		_W("Key moment in seconds for gameplay logic (e.g. hit frame)"), mpClipCard);
	mpLblHintSpecial->SetDefaultFontSize(cVector2f(10.0f));
	mpLblHintSpecial->SetWordWrap(true);

	// =========================================================================
	// 4. Right Bottom Card: Timed Events Editor
	// =========================================================================
	const float fEvCardY = fY + fClipCardH + 10.0f;
	const float fEvCardH = fBodyH - fClipCardH - 10.0f;

	mpEventsCard = mpSet->CreateWidgetFrame(cVector3f(fRightX, fEvCardY, 0.1f), cVector2f(fRightW, fEvCardH), true, mpWindow);
	mpEventsCard->SetDrawBackground(true);

	mpEventsAccent = mpSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(3.0f, fEvCardH), false, mpEventsCard);
	mpEventsAccent->SetDrawBackground(true);

	mpLblEventsHeader = mpSet->CreateWidgetLabel(cVector3f(14.0f, 9.0f, 0.2f), cVector2f(fRightW - 28.0f, 16.0f),
		_W("TIMED ANIMATION EVENTS (0)"), mpEventsCard);
	mpLblEventsHeader->SetDefaultFontSize(cVector2f(11.0f));

	const float fEvListW = 240.0f;
	const float fEvListH = fEvCardH - 72.0f;

	mpListEvents = mpSet->CreateWidgetListBox(cVector3f(14.0f, 32.0f, 1.0f), cVector2f(fEvListW, fEvListH), mpEventsCard);
	mpListEvents->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(InputCallback));

	float fEvBtnY = 32.0f + fEvListH + 8.0f;
	mpBAddEvent = mpSet->CreateWidgetButton(cVector3f(14.0f, fEvBtnY, 0.2f), cVector2f(118.0f, 25.0f), _W("+ Add Event"), mpEventsCard);
	mpBAddEvent->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBRemEvent = mpSet->CreateWidgetButton(cVector3f(138.0f, fEvBtnY, 0.2f), cVector2f(116.0f, 25.0f), _W("Remove"), mpEventsCard);
	mpBRemEvent->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	// Event Inspector sub-card (right side of Timed Events card)
	const float fInspX = 14.0f + fEvListW + 12.0f;
	const float fInspW = fRightW - fInspX - 12.0f;
	const float fInspH = fEvCardH - 44.0f;

	mpEventInspectorCard = mpSet->CreateWidgetFrame(cVector3f(fInspX, 32.0f, 0.2f), cVector2f(fInspW, fInspH), true, mpEventsCard);
	mpEventInspectorCard->SetDrawBackground(true);

	mpLblEventInspectorTitle = mpSet->CreateWidgetLabel(cVector3f(12.0f, 7.0f, 0.2f), cVector2f(fInspW - 24.0f, 15.0f),
		_W("Selected Event Settings"), mpEventInspectorCard);
	mpLblEventInspectorTitle->SetDefaultFontSize(cVector2f(11.5f));

	mpInpEventTime = CreateInputNumber(cVector3f(12.0f, 28.0f, 0.2f), _W("Time (sec)"), "", mpEventInspectorCard, 92.0f, 0.05f);
	mpInpEventTime->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpEventTime->UpdateLayout();

	mpInpEventType = CreateInputEnum(cVector3f(118.0f, 28.0f, 0.2f), _W("Event Type"), "", tWStringList(), mpEventInspectorCard, fInspW - 130.0f);
	mpInpEventType->AddValue(_W("PlaySound"));
	mpInpEventType->AddValue(_W("Step"));
	mpInpEventType->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpEventType->UpdateLayout();

	mpInpEventValue = CreateInputString(cVector3f(12.0f, 76.0f, 0.2f), _W("Sound / Event Value"), "", mpEventInspectorCard, fInspW - 64.0f);
	mpInpEventValue->SetLayoutStyle(eEditorInputLayoutStyle_ColumnLabelOnTop);
	mpInpEventValue->UpdateLayout();

	mpBtnBrowseSound = mpSet->CreateWidgetButton(cVector3f(fInspW - 44.0f, 96.0f, 0.2f), cVector2f(32.0f, 22.0f), _W("..."), mpEventInspectorCard);
	mpBtnBrowseSound->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));
	mpBtnBrowseSound->SetToolTip(_W("Browse for a .snt sound entity file"));
	mpBtnBrowseSound->SetToolTipEnabled(true);

	mpLblEventHelp = mpSet->CreateWidgetLabel(cVector3f(12.0f, 126.0f, 0.2f), cVector2f(fInspW - 24.0f, fInspH - 132.0f),
		_W("Select or add an event on the left to trigger sounds or footsteps during this animation."), mpEventInspectorCard);
	mpLblEventHelp->SetDefaultFontSize(cVector2f(10.5f));
	mpLblEventHelp->SetWordWrap(true);

	// =========================================================================
	// 5. Footer Validation Status & Save / Cancel
	// =========================================================================
	float fFooterY = fWinH - fFooterH;
	mpFooterDivider = mpSet->CreateWidgetFrame(cVector3f(fPad, fFooterY, 0.1f), cVector2f(fInnerW, 1.0f), false, mpWindow);
	mpFooterDivider->SetDrawBackground(true);

	mpLblStatus = mpSet->CreateWidgetLabel(cVector3f(fPad, fFooterY + 13.0f, 0.1f), cVector2f(fInnerW - 252.0f, 22.0f),
		_W("Ready"), mpWindow);
	mpLblStatus->SetDefaultFontSize(cVector2f(11.5f));

	mpBCancel = mpSet->CreateWidgetButton(cVector3f(fWinW - fPad - 238.0f, fFooterY + 10.0f, 0.1f), cVector2f(102.0f, 28.0f), _W("Cancel"), mpWindow);
	mpBCancel->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBOK = mpSet->CreateWidgetButton(cVector3f(fWinW - fPad - 128.0f, fFooterY + 10.0f, 0.1f), cVector2f(128.0f, 28.0f), _W("Save & Apply"), mpWindow);
	mpBOK->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	ApplyThemeColors();
	UpdateAnimInputs();
	UpdateValidationStatus();
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::ApplyThemeColors()
{
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	if(!bModern) return;

	const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();

	if(mpHeaderBanner) mpHeaderBanner->SetBackGroundColor(tc.mCardSurface);
	if(mpHeaderAccent) mpHeaderAccent->SetBackGroundColor(tc.mAccent);
	if(mpLblHeaderTitle) mpLblHeaderTitle->SetDefaultFontColor(tc.mTextTitle);
	if(mpLblHeaderSub)   mpLblHeaderSub->SetDefaultFontColor(tc.mTextMuted);

	if(mpLeftCard)       mpLeftCard->SetBackGroundColor(tc.mCardSurface);
	if(mpLblClipsHeader) mpLblClipsHeader->SetDefaultFontColor(tc.mAccentBright);
	if(mpLeftDivider)    mpLeftDivider->SetBackGroundColor(tc.mBorderSubtle);

	if(mpClipCard)       mpClipCard->SetBackGroundColor(tc.mCardSurface);
	if(mpClipAccent)     mpClipAccent->SetBackGroundColor(tc.mAccent);
	if(mpLblClipHeader)  mpLblClipHeader->SetDefaultFontColor(tc.mAccentBright);
	if(mpLblHintName)    mpLblHintName->SetDefaultFontColor(tc.mTextMuted);
	if(mpLblHintFile)    mpLblHintFile->SetDefaultFontColor(tc.mTextMuted);
	if(mpLblHintSpeed)   mpLblHintSpeed->SetDefaultFontColor(tc.mTextMuted);
	if(mpLblHintSpecial) mpLblHintSpecial->SetDefaultFontColor(tc.mTextMuted);

	if(mpEventsCard)             mpEventsCard->SetBackGroundColor(tc.mCardSurface);
	if(mpEventsAccent)           mpEventsAccent->SetBackGroundColor(tc.mAccent);
	if(mpLblEventsHeader)        mpLblEventsHeader->SetDefaultFontColor(tc.mAccentBright);
	if(mpEventInspectorCard)     mpEventInspectorCard->SetBackGroundColor(tc.mInputWell);
	if(mpLblEventInspectorTitle) mpLblEventInspectorTitle->SetDefaultFontColor(tc.mTextTitle);
	if(mpLblEventHelp)           mpLblEventHelp->SetDefaultFontColor(tc.mTextMuted);

	if(mpFooterDivider) mpFooterDivider->SetBackGroundColor(tc.mBorderStrong);
	if(mpLblStatus)     mpLblStatus->SetDefaultFontColor(tc.mTextPrimary);
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::OnUpdate(float afTimeStep)
{
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::RefreshAnimList(int alSelectIndex)
{
	if(mpListAnimations == NULL) return;
	int lPrev = (alSelectIndex == -2) ? mpListAnimations->GetSelectedItem() : alSelectIndex;

	mpListAnimations->ClearItems();
	for(int i = 0; i < (int)mvTempAnimations.size(); ++i)
	{
		cAnimationWrapper& anim = mvTempAnimations[i];
		tWString sEntry = cString::To16Char(anim.GetName().empty() ? "(unnamed)" : anim.GetName());

		if(anim.GetFile().empty())
			sEntry = _W("[!] ") + sEntry + _W("  (no file)");
		else if(anim.IsValid() == false)
			sEntry = _W("[!] ") + sEntry + _W("  (check events)");
		else if(anim.GetEvents().empty() == false)
			sEntry += _W("  (") + cString::ToStringW((int)anim.GetEvents().size()) + _W(" ev)");

		mpListAnimations->AddItem(sEntry);
	}

	if(mpLblClipsHeader)
		mpLblClipsHeader->SetText(_W("ANIMATION CLIPS (") + cString::ToStringW((int)mvTempAnimations.size()) + _W(")"));

	if(lPrev >= (int)mvTempAnimations.size())
		lPrev = (int)mvTempAnimations.size() - 1;
	if(lPrev < 0 && mvTempAnimations.empty() == false && alSelectIndex != -1)
		lPrev = 0;

	mpListAnimations->SetSelectedItem(lPrev, false, false);
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowAnimations::InputCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBAddAnimation)
	{
		mvTempAnimations.push_back(cAnimationWrapper());
		cAnimationWrapper& anim = mvTempAnimations.back();

		tString sName;
		int i = (int)mvTempAnimations.size();
		do
		{
			sName = "Animation_" + cString::ToString(i++);
		}
		while(CheckAnimNameAvailable(sName) == false);

		anim.SetName(sName);
		anim.SetSpeed(1.0f);
		anim.SetSpecialEventTime(0.0f);

		int lNewIdx = (int)mvTempAnimations.size() - 1;
		RefreshAnimList(lNewIdx);
		UpdateAnimInputs(-1);
		UpdateValidationStatus();
	}
	else if(apWidget == mpBDupAnimation)
	{
		int lSel = mpListAnimations->GetSelectedItem();
		if(lSel >= 0 && lSel < (int)mvTempAnimations.size())
		{
			cAnimationWrapper copyAnim = mvTempAnimations[lSel];
			tString sBase = copyAnim.GetName();
			tString sCand;
			int n = 2;
			do
			{
				sCand = sBase + "_" + cString::ToString(n++);
			}
			while(CheckAnimNameAvailable(sCand) == false);
			copyAnim.SetName(sCand);

			mvTempAnimations.push_back(copyAnim);
			int lNewIdx = (int)mvTempAnimations.size() - 1;
			RefreshAnimList(lNewIdx);
			UpdateAnimInputs(copyAnim.GetEvents().empty() ? -1 : 0);
			UpdateValidationStatus();
		}
	}
	else if(apWidget == mpBRemAnimation)
	{
		int lSel = mpListAnimations->GetSelectedItem();
		if(lSel >= 0 && lSel < (int)mvTempAnimations.size())
		{
			mvTempAnimations.erase(mvTempAnimations.begin() + lSel);
			int lNext = (lSel < (int)mvTempAnimations.size()) ? lSel : ((int)mvTempAnimations.size() - 1);
			RefreshAnimList(lNext);
			UpdateAnimInputs(-1);
			UpdateValidationStatus();
		}
	}
	else if(apWidget == mpBAddEvent)
	{
		int lSelAnim = mpListAnimations->GetSelectedItem();
		if(lSelAnim >= 0 && lSelAnim < (int)mvTempAnimations.size())
		{
			cAnimationWrapper* pAnim = &mvTempAnimations[lSelAnim];
			pAnim->AddEvent();
			int lNewEv = (int)pAnim->GetEvents().size() - 1;
			cAnimationEventWrapper* pEv = pAnim->GetEvent(lNewEv);
			if(pEv)
			{
				pEv->SetTime(0.0f);
				pEv->SetType("PlaySound");
				pEv->SetValue("");
			}
			RefreshAnimList(lSelAnim);
			UpdateAnimInputs(lNewEv);
			UpdateValidationStatus();
		}
	}
	else if(apWidget == mpBRemEvent)
	{
		int lSelAnim = mpListAnimations->GetSelectedItem();
		int lSelEv = mpListEvents->GetSelectedItem();
		if(lSelAnim >= 0 && lSelAnim < (int)mvTempAnimations.size() && lSelEv >= 0)
		{
			cAnimationWrapper* pAnim = &mvTempAnimations[lSelAnim];
			if(lSelEv < (int)pAnim->GetEvents().size())
			{
				pAnim->RemoveEvent(lSelEv);
				int lNextEv = (lSelEv < (int)pAnim->GetEvents().size()) ? lSelEv : ((int)pAnim->GetEvents().size() - 1);
				RefreshAnimList(lSelAnim);
				UpdateAnimInputs(lNextEv);
				UpdateValidationStatus();
			}
		}
	}
	else if(apWidget == mpBtnBrowseSound)
	{
		int lSelAnim = mpListAnimations->GetSelectedItem();
		int lSelEv = mpListEvents->GetSelectedItem();
		if(lSelAnim >= 0 && lSelAnim < (int)mvTempAnimations.size() && lSelEv >= 0)
		{
			tWString sStartDir = msLastSoundBrowseDir;
			if(sStartDir.empty())
				sStartDir = mpEditor->GetWorkingDir() + _W("sounds");
			tWStringList lstFilters;
			lstFilters.push_back(_W("*.snt"));
			mvPickedSoundFiles.clear();
			mpEditor->ShowLoadFilePicker(mvPickedSoundFiles, sStartDir, this, kGuiCallback(SoundBrowse_Callback), _W("Sound Entities"), lstFilters);
		}
	}
	else if(apWidget == mpBOK)
	{
		tWString sFirstError;
		tAnimWrapperVec vTemp;
		std::set<tString> setSeenNames;
		for(int i = 0; i < (int)mvTempAnimations.size(); ++i)
		{
			cAnimationWrapper& anim = mvTempAnimations[i];
			if(anim.IsValid())
			{
				if(setSeenNames.count(anim.GetName()) > 0)
				{
					sFirstError = _W("Duplicate animation State Name '") + cString::To16Char(anim.GetName()) + _W("'. Each animation must have a unique name.");
					break;
				}
				setSeenNames.insert(anim.GetName());
				vTemp.push_back(anim);
			}
			else
			{
				tWString sName = cString::To16Char(anim.GetName().empty() ? "(unnamed)" : anim.GetName());
				if(anim.GetName().empty())
					sFirstError = _W("An animation clip is missing a State Name.");
				else if(anim.GetFile().empty())
					sFirstError = _W("'") + sName + _W("' is missing an Animation File (.dae_anim).");
				else
					sFirstError = _W("'") + sName + _W("' has an event with a missing Type or Sound Value.");
				break;
			}
		}

		if(sFirstError.empty())
		{
			((cModelEditorWorld*)mpEditor->GetEditorWorld())->SetAnimations(vTemp);
			if(mpEditor && mpEditor->GetEditorWorld())
				mpEditor->GetEditorWorld()->IncModifications();
			SetActive(false);
		}
		else
		{
			mpEditor->ShowMessageBox(_W("Cannot Save Animations"), sFirstError, _W("OK"), _W(""), NULL, NULL);
		}
	}
	else if(apWidget == mpBCancel)
	{
		SetActive(false);
	}
	else if(apWidget == mpListAnimations)
	{
		UpdateAnimInputs(-1);
	}
	else if(apWidget == mpListEvents)
	{
		UpdateEventInputs();
	}
	else
	{
		// Speed preset chips (0.5x / 1.0x / 1.5x / 2.0x)
		for(int i = 0; i < 4; ++i)
		{
			if(apWidget == mvBtnSpeedPresets[i])
			{
				int lSelAnim = mpListAnimations->GetSelectedItem();
				if(lSelAnim >= 0 && lSelAnim < (int)mvTempAnimations.size())
				{
					mvTempAnimations[lSelAnim].SetSpeed(kfSpeedPresets[i]);
					mpInpAnimSpeed->SetValue(kfSpeedPresets[i], false);
				}
				break;
			}
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowAnimations, InputCallback);

//------------------------------------------------------------------------------------

bool cModelEditorWindowAnimations::SoundBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal != 1 || mvPickedSoundFiles.empty())
		return true;

	tWString sFullPath = mvPickedSoundFiles.front();
	msLastSoundBrowseDir = cString::GetFilePathW(sFullPath);

	// Format HPL2 PlaySound event value cleanly (filename without .snt, or relative to sounds/)
	tString sUtf8 = cString::ReplaceCharTo(cString::To8Char(sFullPath), "\\", "/");
	tString sSoundVal = cString::SetFileExt(cString::GetFileName(sUtf8), "");
	size_t lSoundsPos = cString::ToLowerCase(sUtf8).rfind("/sounds/");
	if(lSoundsPos != tString::npos)
	{
		tString sRel = sUtf8.substr(lSoundsPos + 8);
		sSoundVal = cString::SetFileExt(sRel, "");
	}

	int lSelAnim = mpListAnimations->GetSelectedItem();
	int lSelEv = mpListEvents->GetSelectedItem();
	if(lSelAnim >= 0 && lSelAnim < (int)mvTempAnimations.size())
	{
		cAnimationEventWrapper* pEv = mvTempAnimations[lSelAnim].GetEvent(lSelEv);
		if(pEv)
		{
			pEv->SetValue(sSoundVal);
			mpInpEventValue->SetValue(cString::To16Char(sSoundVal), false);
			RefreshAnimList(lSelAnim);
			UpdateAnimInputs(lSelEv);
			UpdateValidationStatus();
		}
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorWindowAnimations, SoundBrowse_Callback);

//------------------------------------------------------------------------------------

bool cModelEditorWindowAnimations::WindowSpecificInputCallback(iEditorInput* apInput)
{
	int lSelectedItem = mpListAnimations->GetSelectedItem();
	if(lSelectedItem < 0 || lSelectedItem >= (int)mvTempAnimations.size())
		return true;

	cAnimationWrapper* pAnim = &mvTempAnimations[lSelectedItem];
	int lSelectedEvent = mpListEvents->GetSelectedItem();
	cAnimationEventWrapper* pEvent = pAnim->GetEvent(lSelectedEvent);

	if(apInput == mpInpAnimName)
	{
		tString sNewName = cString::To8Char(mpInpAnimName->GetValue());
		bool bDup = false;
		if(!sNewName.empty() && sNewName != pAnim->GetName())
		{
			for(int i = 0; i < (int)mvTempAnimations.size(); ++i)
			{
				if(i != lSelectedItem && mvTempAnimations[i].GetName() == sNewName)
				{
					bDup = true;
					break;
				}
			}
		}
		if(bDup)
		{
			mpInpAnimName->SetValue(cString::To16Char(pAnim->GetName()), false);
			mpEditor->ShowMessageBox(_W("Duplicate Name"), _W("An animation with that State Name already exists."), _W("OK"), _W(""), NULL, NULL);
		}
		else
		{
			pAnim->SetName(sNewName);
			RefreshAnimList(lSelectedItem);
			UpdateValidationStatus();
		}
	}
	else if(apInput == mpInpAnimFile)
	{
		pAnim->SetFile(cString::To8Char(mpInpAnimFile->GetValue()));
		RefreshAnimList(lSelectedItem);
		UpdateValidationStatus();
	}
	else if(apInput == mpInpAnimSpeed)
	{
		pAnim->SetSpeed(mpInpAnimSpeed->GetValue());
	}
	else if(apInput == mpInpAnimSpecialEventTime)
	{
		pAnim->SetSpecialEventTime(mpInpAnimSpecialEventTime->GetValue());
	}
	else if(pEvent != NULL)
	{
		if(apInput == mpInpEventTime)
		{
			pEvent->SetTime(mpInpEventTime->GetValue());
			UpdateAnimInputs(lSelectedEvent);
		}
		else if(apInput == mpInpEventType)
		{
			pEvent->SetType(cString::To8Char(mpInpEventType->GetEnumValue(mpInpEventType->GetValue())));
			RefreshAnimList(lSelectedItem);
			UpdateAnimInputs(lSelectedEvent);
			UpdateValidationStatus();
		}
		else if(apInput == mpInpEventValue)
		{
			pEvent->SetValue(cString::To8Char(mpInpEventValue->GetValue()));
			RefreshAnimList(lSelectedItem);
			UpdateAnimInputs(lSelectedEvent);
			UpdateValidationStatus();
		}
	}

	return true;
}

//------------------------------------------------------------------------------------

bool cModelEditorWindowAnimations::CheckAnimNameAvailable(const tString& asName)
{
	for(int i = 0; i < (int)mvTempAnimations.size(); ++i)
	{
		if(asName == mvTempAnimations[i].GetName())
			return false;
	}
	return true;
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::UpdateAnimInputs(int alSelectEvent)
{
	int lSelectedItem = mpListAnimations->GetSelectedItem();
	tString sName = "";
	tString sFile = "";
	float fSpeed = 1.0f;
	float fSpecialEventTime = 0.0f;
	bool bValidAnimation = (lSelectedItem >= 0 && lSelectedItem < (int)mvTempAnimations.size());
	std::vector<cAnimationEventWrapper> vTempEvents;

	if(bValidAnimation)
	{
		cAnimationWrapper* pAnim = &mvTempAnimations[lSelectedItem];
		sName = pAnim->GetName();
		sFile = pAnim->GetFile();
		fSpeed = pAnim->GetSpeed();
		fSpecialEventTime = pAnim->GetSpecialEventTime();
		vTempEvents = pAnim->GetEvents();
	}

	mpInpAnimName->SetValue(cString::To16Char(sName), false);
	mpInpAnimFile->SetValue(cString::To16Char(sFile), false);
	mpInpAnimSpeed->SetValue(fSpeed, false);
	mpInpAnimSpecialEventTime->SetValue(fSpecialEventTime, false);

	int lPrevEv = (alSelectEvent == -2) ? mpListEvents->GetSelectedItem() : alSelectEvent;
	mpListEvents->ClearItems();
	for(int i = 0; i < (int)vTempEvents.size(); ++i)
		mpListEvents->AddItem(BuildEventSummaryW(vTempEvents[i]));

	if(lPrevEv >= (int)vTempEvents.size())
		lPrevEv = (int)vTempEvents.size() - 1;
	if(lPrevEv < 0 && vTempEvents.empty() == false && alSelectEvent != -1)
		lPrevEv = 0;
	mpListEvents->SetSelectedItem(lPrevEv, false, false);

	if(mpLblEventsHeader)
		mpLblEventsHeader->SetText(_W("TIMED ANIMATION EVENTS (") + cString::ToStringW((int)vTempEvents.size()) + _W(")"));

	mpBDupAnimation->SetEnabled(bValidAnimation);
	mpBRemAnimation->SetEnabled(bValidAnimation);

	mpBAddEvent->SetEnabled(bValidAnimation);
	mpBRemEvent->SetEnabled(bValidAnimation && lPrevEv >= 0);

	mpInpAnimName->GetHandle()->SetEnabled(bValidAnimation);
	mpInpAnimFile->GetHandle()->SetEnabled(bValidAnimation);
	mpInpAnimSpeed->GetHandle()->SetEnabled(bValidAnimation);
	mpInpAnimSpecialEventTime->GetHandle()->SetEnabled(bValidAnimation);
	for(int i = 0; i < 4; ++i)
		if(mvBtnSpeedPresets[i]) mvBtnSpeedPresets[i]->SetEnabled(bValidAnimation);

	mpListEvents->SetEnabled(bValidAnimation);

	UpdateEventInputs();
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::UpdateEventInputs()
{
	int lSelectedAnim = mpListAnimations->GetSelectedItem();
	cAnimationWrapper* pAnim = NULL;
	if(lSelectedAnim >= 0 && lSelectedAnim < (int)mvTempAnimations.size())
		pAnim = &mvTempAnimations[lSelectedAnim];

	int lSelectedItem = mpListEvents->GetSelectedItem();
	cAnimationEventWrapper* pEvent = pAnim ? pAnim->GetEvent(lSelectedItem) : NULL;
	bool bValidEvent = (pEvent != NULL);

	float fEventTime = bValidEvent ? pEvent->GetTime() : 0.0f;
	tString sType = bValidEvent ? pEvent->GetType() : "";
	tString sValue = bValidEvent ? pEvent->GetValue() : "";

	mpInpEventTime->SetValue(fEventTime, false);
	((iEditorInput*)mpInpEventType)->SetValue(cString::To16Char(sType), false);
	mpInpEventValue->SetValue(cString::To16Char(sValue), false);

	mpBRemEvent->SetEnabled(bValidEvent);
	mpEventInspectorCard->SetEnabled(bValidEvent);
	mpInpEventTime->GetHandle()->SetEnabled(bValidEvent);
	mpInpEventType->GetHandle()->SetEnabled(bValidEvent);
	mpInpEventValue->GetHandle()->SetEnabled(bValidEvent);

	bool bIsSound = (bValidEvent && (sType == "PlaySound" || sType.empty()));
	if(mpBtnBrowseSound)
		mpBtnBrowseSound->SetEnabled(bIsSound);

	if(mpLblEventHelp)
	{
		if(!bValidEvent)
		{
			mpLblEventHelp->SetText(_W("Select or add an event on the left to trigger sounds or footsteps during this animation."));
		}
		else if(sType == "Step")
		{
			mpLblEventHelp->SetText(_W("Step: triggers a surface-aware footstep sound/dust effect beneath the model. Value can be left blank."));
		}
		else
		{
			mpLblEventHelp->SetText(_W("PlaySound: plays a .snt sound entity at this timestamp. Enter a sound name or click '...' to browse .snt files."));
		}
	}
}

//------------------------------------------------------------------------------------

void cModelEditorWindowAnimations::UpdateValidationStatus()
{
	if(mpLblStatus == NULL) return;

	if(mvTempAnimations.empty())
	{
		mpLblStatus->SetText(_W("No animations defined yet - click '+ Add' to bind a .dae_anim clip."));
		return;
	}

	int lIssues = 0;
	tWString sFirstIssue;
	for(int i = 0; i < (int)mvTempAnimations.size(); ++i)
	{
		cAnimationWrapper& anim = mvTempAnimations[i];
		if(anim.IsValid() == false)
		{
			++lIssues;
			if(sFirstIssue.empty())
			{
				tWString sName = cString::To16Char(anim.GetName().empty() ? "(unnamed)" : anim.GetName());
				if(anim.GetName().empty())
					sFirstIssue = _W("Action needed: an animation is missing a State Name.");
				else if(anim.GetFile().empty())
					sFirstIssue = _W("Action needed: '") + sName + _W("' needs a .dae_anim file before saving.");
				else
					sFirstIssue = _W("Action needed: '") + sName + _W("' has an incomplete PlaySound event.");
			}
		}
	}

	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	if(lIssues > 0)
	{
		mpLblStatus->SetText(sFirstIssue);
		if(bModern)
			mpLblStatus->SetDefaultFontColor(cColor(0.98f, 0.72f, 0.30f, 1.0f));
	}
	else
	{
		tWString sMsg = _W("All ") + cString::ToStringW((int)mvTempAnimations.size()) + _W(" animation(s) valid - click Save & Apply to store on model.");
		mpLblStatus->SetText(sMsg);
		if(bModern)
			mpLblStatus->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mAccentBright);
	}
}

//------------------------------------------------------------------------------------
