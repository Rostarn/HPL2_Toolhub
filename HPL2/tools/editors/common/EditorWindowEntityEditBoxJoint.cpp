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

#include "EditorWindowEntityEditBoxJoint.h"

#include "EntityWrapperBody.h"
#include "EntityWrapperJoint.h"
#include "EntityWrapperJointBall.h"
#include "EntityWrapperJointHinge.h"
#include "EntityWrapperJointScrew.h"
#include "EntityWrapperJointSlider.h"

#include "EditorEditModeSelect.h"
#include "EditorWindowViewport.h"
#include "EditorWorld.h"
#include "EditorActionMisc.h"
#include "EditorActionsBodies.h"
#include "EditorInput.h"

#include <cmath>
#include <cstdio>

//----------------------------------------------------------------------------

namespace
{
	static cWidgetFrame* CreateStudioCard(cGuiSet* apSet, iWidget* apParent,
										  const cVector3f& avPos, const cVector2f& avSize,
										  const cColor& aAccentCol, const tWString& asTitle)
	{
		bool bModern = (apSet && apSet->GetSkin() && apSet->GetSkin()->IsModernDarkTheme());
		cWidgetFrame* pCard = apSet->CreateWidgetFrame(avPos, avSize, true, apParent);
		pCard->SetDrawBackground(true);
		if(bModern)
			pCard->SetBackGroundColor(apSet->GetSkin()->GetThemeColors().mCardSurface);
		else
			pCard->SetBackGroundColor(cColor(0.84f, 0.84f, 0.84f, 1.0f));

		// Left accent ribbon (3px)
		cWidgetFrame* pBar = apSet->CreateWidgetFrame(cVector3f(0.0f, 0.0f, 0.2f), cVector2f(3.0f, avSize.y), false, pCard);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccentCol);

		if(asTitle.empty() == false)
		{
			cWidgetLabel* pLbl = apSet->CreateWidgetLabel(cVector3f(9.0f, 5.0f, 0.2f), cVector2f(avSize.x - 14.0f, 14.0f), asTitle, pCard);
			pLbl->SetDefaultFontSize(cVector2f(10.5f));
			pLbl->SetDefaultFontColor(bModern ? aAccentCol : cColor(0.15f, 0.15f, 0.2f, 1.0f));
		}
		return pCard;
	}

	static void Draw2DSegment(cGuiSet* apSet, cGuiGfxElement* apWhite,
							  float x0, float y0, float x1, float y1,
							  float afZ, float afThick, const cColor& aCol)
	{
		float dx = x1 - x0;
		float dy = y1 - y0;
		float fLen = sqrtf(dx * dx + dy * dy);
		if(fLen < 0.5f) return;
		int lSteps = cMath::Clamp((int)(fLen / 2.2f), 2, 48);
		float fHalf = afThick * 0.5f;
		for(int i = 0; i <= lSteps; ++i)
		{
			float t = (float)i / (float)lSteps;
			float px = x0 + dx * t - fHalf;
			float py = y0 + dy * t - fHalf;
			apSet->DrawGfx(apWhite, cVector3f(px, py, afZ), cVector2f(afThick, afThick), aCol);
		}
	}
}

//----------------------------------------------------------------------------
// CONSTRUCTORS
//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxJoint::cEditorWindowEntityEditBoxJoint(cEditorEditModeSelect* apEditMode, iEntityWrapperJoint* apObject)
	: cEditorWindowEntityEditBox(apEditMode, apObject)
{
	mpEntity = apObject;
	mpCurrentBodyHighlighter = NULL;

	mpTabGeneral = NULL;
	mpTabJointBase = NULL;
	mpTabSpecific = NULL;
	mpTabJointSounds = NULL;

	mvButtons[0] = mvButtons[1] = NULL;
	mpBtnClearParent = mpBtnClearChild = NULL;
	mpLblParentBodyStatus = mpLblChildBodyStatus = NULL;
	mpCheckBoxStickyMinLimit = mpCheckBoxStickyMaxLimit = NULL;
	mpLabelLimitStepCount = NULL; mpInputLimitStepCount = NULL;
	mpCheckBoxCollideBodies = mpCheckBoxBreakable = NULL;
	mpLabelBreakForce = NULL; mpInputBreakForce = NULL;

	mpSoundsScrollFrame = NULL;
	mpLabelMoveSound = NULL; mpInputMoveSound = NULL; mpButtonMoveSoundBrowse = NULL;
	mpInpMoveType = NULL;
	mpLabelMinMoveSpeed = NULL; mpInputMinMoveSpeed = NULL;
	mpLabelMinMoveFreq = NULL; mpInputMinMoveFreq = NULL;
	mpLabelMinMoveFreqSpeed = NULL; mpInputMinMoveFreqSpeed = NULL;
	mpLabelMinMoveVolume = NULL; mpInputMinMoveVolume = NULL;
	mpLabelMaxMoveSpeed = NULL; mpInputMaxMoveSpeed = NULL;
	mpLabelMaxMoveFreq = NULL; mpInputMaxMoveFreq = NULL;
	mpLabelMaxMoveFreqSpeed = NULL; mpInputMaxMoveFreqSpeed = NULL;
	mpLabelMaxMoveVolume = NULL; mpInputMaxMoveVolume = NULL;
	mpLabelMiddleMoveSpeed = NULL; mpInputMiddleMoveSpeed = NULL;
	mpLabelMiddleMoveVolume = NULL; mpInputMiddleMoveVolume = NULL;
	mpLabelMinLimitSound = NULL; mpInputMinLimitSound = NULL; mpButtonMinLimitSoundBrowse = NULL;
	mpLabelMaxLimitSound = NULL; mpInputMaxLimitSound = NULL; mpButtonMaxLimitSoundBrowse = NULL;
	mpLabelMinLimitMinSpeed = NULL; mpInputMinLimitMinSpeed = NULL;
	mpLabelMinLimitMaxSpeed = NULL; mpInputMinLimitMaxSpeed = NULL;
	mpLabelMaxLimitMinSpeed = NULL; mpInputMaxLimitMinSpeed = NULL;
	mpLabelMaxLimitMaxSpeed = NULL; mpInputMaxLimitMaxSpeed = NULL;
	mpLabelBreakSound = NULL; mpInputBreakSound = NULL; mpButtonBreakSoundBrowse = NULL;

	mpPreviewCanvas = NULL;
	mpLblPreviewCaption = NULL;
	mpLabelMaxConeAngle = NULL; mpInputMaxConeAngle = NULL;
	mpLabelMaxTwistAngle = NULL; mpInputMaxTwistAngle = NULL;
	mpLabelMinAngle = NULL; mpInputMinAngle = NULL;
	mpLabelMaxAngle = NULL; mpInputMaxAngle = NULL;
	mpLabelMinDistance = NULL; mpInputMinDistance = NULL;
	mpLabelMaxDistance = NULL; mpInputMaxDistance = NULL;

	mlDraggingSlider = -1;
	mfDragStartVal = 0.0f;
	mfDragCurrentVal = 0.0f;
	mpWhiteGfx = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxJoint::~cEditorWindowEntityEditBoxJoint()
{
	// Revert any interrupted live slider drag before destruction
	if(mlDraggingSlider >= 0 && mlDraggingSlider < (int)mvSliders.size() && mpEntity)
	{
		SetJointFloatLive(mvSliders[mlDraggingSlider].mlPropID, mfDragStartVal);
		mlDraggingSlider = -1;
	}
	// Detach & free active body highlighter so mpEditMode never calls back into a freed window
	if(mpCurrentBodyHighlighter)
	{
		if(mpEditMode && mpEditMode->GetCurrentEntitySelector() == mpCurrentBodyHighlighter)
			mpEditMode->SetCurrentEntitySelector(NULL);
		hplDelete(mpCurrentBodyHighlighter);
		mpCurrentBodyHighlighter = NULL;
	}
	if(mpWhiteGfx && mpSet && mpSet->GetGui())
	{
		mpSet->GetGui()->DestroyGfx(mpWhiteGfx);
		mpWhiteGfx = NULL;
	}
}

//----------------------------------------------------------------------------
// PUBLIC METHODS
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::Create()
{
	mpWhiteGfx = mpSet->GetGui()->CreateGfxFilledRect(cColor(1, 1), eGuiMaterial_Alpha);

	// Compact tab names so all 4 tabs fit cleanly with ZERO clipping!
	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabJointBase = mpTabs->AddTab(_W("Base"));
	mpTabSpecific = mpTabs->AddTab(_W("Limits"));
	mpTabJointSounds = mpTabs->AddTab(_W("Sounds"));

	// Tab 1: General
	AddPropertyName(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);

	cVector3f vPos = cVector3f(10, 10, 0.1f);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y + 4;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y + 4;
	mpInpRotation->SetPosition(vPos);

	// Tab 2: Base
	AddPropertySetJointBase(mpTabJointBase);

	// Tab 3: Specific Limits (with live 2D visualizer + glowing Min/Max sliders + presets!)
	switch(mpEntity->GetJointType())
	{
	case eEditorEntityJointType_Ball:
		AddPropertySetBall(mpTabSpecific);
		break;
	case eEditorEntityJointType_Hinge:
		AddPropertySetHinge(mpTabSpecific);
		break;
	case eEditorEntityJointType_Screw:
	case eEditorEntityJointType_Slider:
		AddPropertySetScrewSlider(mpTabSpecific);
		break;
	default:
		break;
	}

	// Tab 4: Sounds
	AddPropertySetJointSounds(mpTabJointSounds);
}

//----------------------------------------------------------------------------
// EYECANDY SLIDER HELPERS
//----------------------------------------------------------------------------

int cEditorWindowEntityEditBoxJoint::CreateEyecandySlider(iWidget* apParent,
														  const cVector3f& avPos,
														  float afWidth,
														  const tWString& asLabel,
														  const tWString& asUnit,
														  int alPropID,
														  float afMinRange,
														  float afMaxRange,
														  float afStep,
														  float afDefaultVal,
														  const cColor& aFillCol,
														  cWidgetTextBox* apLinkedBox,
														  bool abShowZeroTick,
														  bool abPercent)
{
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	cWidgetLabel* pReadout = mpSet->CreateWidgetLabel(avPos, cVector2f(afWidth, 14.0f), asLabel, apParent);
	pReadout->SetDefaultFontSize(cVector2f(10.8f));
	if(bModern)
		pReadout->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mTextTitle);

	cWidgetFrame* pTrack = mpSet->CreateWidgetFrame(avPos + cVector3f(0.0f, 15.0f, 0.1f), cVector2f(afWidth, 20.0f), false, apParent);
	pTrack->SetDrawBackground(false);
	pTrack->SetToolTip(_W("Drag to adjust live (Right-click to reset to default)"));
	pTrack->SetToolTipEnabled(true);
	pTrack->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Slider_OnDraw));
	pTrack->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(Slider_MouseDown));
	pTrack->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(Slider_MouseMove));
	pTrack->AddCallback(eGuiMessage_MouseUp, this, kGuiCallback(Slider_MouseUp));

	sJointEyecandySlider s;
	s.mpTrack = pTrack;
	s.mpReadout = pReadout;
	s.mpLinkedBox = apLinkedBox;
	s.mlPropID = alPropID;
	s.mfMinRange = afMinRange;
	s.mfMaxRange = afMaxRange;
	s.mfStep = afStep;
	s.mfDefaultVal = afDefaultVal;
	s.mFillColor = aFillCol;
	s.msUnit = asUnit;
	s.mbShowZeroTick = abShowZeroTick;
	s.mbPercent = abPercent;

	// Store base label in widget's name-compatible tag via readout text lookup
	pTrack->SetUserValue((int)mvSliders.size());
	pReadout->SetName(cString::To8Char(asLabel));

	mvSliders.push_back(s);
	return (int)mvSliders.size() - 1;
}

//----------------------------------------------------------------------------

float cEditorWindowEntityEditBoxJoint::GetJointFloatProp(int alPropID) const
{
	if(mpEntity == NULL) return 0.0f;
	float fVal = 0.0f;
	mpEntity->GetProperty(alPropID, fVal);
	return fVal;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::SetJointFloatLive(int alPropID, float afVal)
{
	if(mpEntity == NULL) return;
	mpEntity->SetProperty(alPropID, afVal);
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::UpdateSliderReadout(const sJointEyecandySlider& aS, float afVal)
{
	if(aS.mpReadout == NULL) return;
	char szNum[32];
	if(aS.mbPercent)
		snprintf(szNum, sizeof(szNum), "%d%%", (int)(afVal * 100.0f + 0.5f));
	else if(aS.mfStep >= 0.99f)
		snprintf(szNum, sizeof(szNum), "%.0f", afVal);
	else
		snprintf(szNum, sizeof(szNum), "%.2f", afVal);

	tWString sTitle = cString::To16Char(aS.mpReadout->GetName()) + _W(": ") + cString::To16Char(tString(szNum)) + aS.msUnit;
	aS.mpReadout->SetText(sTitle);
}

//----------------------------------------------------------------------------

int cEditorWindowEntityEditBoxJoint::FindSliderByWidget(iWidget* apWidget) const
{
	if(apWidget == NULL) return -1;
	int lIdx = apWidget->GetUserValue();
	if(lIdx >= 0 && lIdx < (int)mvSliders.size() && mvSliders[lIdx].mpTrack == apWidget)
		return lIdx;
	return -1;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::UpdateSliderFromMouse(int alIdx, float afAbsMouseX)
{
	if(alIdx < 0 || alIdx >= (int)mvSliders.size()) return;
	const sJointEyecandySlider& s = mvSliders[alIdx];
	if(s.mpTrack == NULL) return;

	float fLeft = s.mpTrack->GetGlobalPosition().x + 5.0f;
	float fW = cMath::Max(1.0f, s.mpTrack->GetSize().x - 10.0f);
	float fT = cMath::Clamp((afAbsMouseX - fLeft) / fW, 0.0f, 1.0f);

	float fVal = s.mfMinRange + fT * (s.mfMaxRange - s.mfMinRange);
	if(s.mfStep > 0.0001f)
		fVal = floorf(fVal / s.mfStep + 0.5f) * s.mfStep;
	if(fabsf(fVal) < s.mfStep * 0.25f)
		fVal = 0.0f;
	fVal = cMath::Clamp(fVal, s.mfMinRange, s.mfMaxRange);

	mfDragCurrentVal = fVal;
	SetJointFloatLive(s.mlPropID, fVal);
	UpdateSliderReadout(s, fVal);
	if(s.mpLinkedBox)
		s.mpLinkedBox->SetNumericValue(fVal);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Slider_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lIdx = FindSliderByWidget(apWidget);
	if(lIdx < 0 || mpWhiteGfx == NULL) return true;

	const sJointEyecandySlider& s = mvSliders[lIdx];
	cVector3f vP = s.mpTrack->GetGlobalPosition();
	cVector2f vS = s.mpTrack->GetSize();
	float fZ = vP.z + 0.2f;

	float fVal = (mlDraggingSlider == lIdx) ? mfDragCurrentVal : GetJointFloatProp(s.mlPropID);
	float fSpan = cMath::Max(0.0001f, s.mfMaxRange - s.mfMinRange);
	float fT = cMath::Clamp((fVal - s.mfMinRange) / fSpan, 0.0f, 1.0f);

	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	cColor colWell = bModern ? mpSet->GetSkin()->GetThemeColors().mInputWell : cColor(0.25f, 0.25f, 0.28f, 1.0f);
	cColor colBorder = bModern ? mpSet->GetSkin()->GetThemeColors().mBorderStrong : cColor(0.45f, 0.45f, 0.5f, 1.0f);

	float fPad = 5.0f;
	float fTrackX = vP.x + fPad;
	float fTrackW = cMath::Max(10.0f, vS.x - fPad * 2.0f);
	float fTrackH = 7.0f;
	float fTrackY = vP.y + (vS.y - fTrackH) * 0.5f;

	// Outer border + recessed track well
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX - 1.0f, fTrackY - 1.0f, fZ), cVector2f(fTrackW + 2.0f, fTrackH + 2.0f), colBorder);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.04f), cVector2f(fTrackW, fTrackH), colWell);

	// Colored fill bar (from 0-tick when bidirectional, else from left)
	if(s.mbShowZeroTick && s.mfMinRange < 0.0f && s.mfMaxRange > 0.0f)
	{
		float fZeroT = (0.0f - s.mfMinRange) / fSpan;
		float fZeroX = fTrackX + fTrackW * fZeroT;
		float fCurX = fTrackX + fTrackW * fT;
		float fX0 = cMath::Min(fZeroX, fCurX);
		float fFW = fabsf(fCurX - fZeroX);
		if(fFW > 0.5f)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX0, fTrackY, fZ + 0.08f), cVector2f(fFW, fTrackH), s.mFillColor);
		// Crisp white 0 tick
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fZeroX - 0.75f, fTrackY - 3.0f, fZ + 0.14f), cVector2f(1.5f, fTrackH + 6.0f), cColor(0.95f, 0.97f, 1.0f, 0.85f));
	}
	else
	{
		float fFW = fTrackW * fT;
		if(fFW > 0.5f)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fTrackX, fTrackY, fZ + 0.08f), cVector2f(fFW, fTrackH), s.mFillColor);
	}

	// Glowing thumb handle
	float fThumbX = fTrackX + fTrackW * fT - 4.5f;
	float fThumbY = vP.y + 2.0f;
	float fThumbH = vS.y - 4.0f;
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX - 1.0f, fThumbY - 1.0f, fZ + 0.18f), cVector2f(11.0f, fThumbH + 2.0f), cColor(0.04f, 0.06f, 0.09f, 0.95f));
	cColor colThumb = (mlDraggingSlider == lIdx) ? cColor(1.0f, 1.0f, 1.0f, 1.0f) : cColor(0.90f, 0.94f, 0.99f, 1.0f);
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX, fThumbY, fZ + 0.22f), cVector2f(9.0f, fThumbH), colThumb);
	// Colored center stripe on thumb
	mpSet->DrawGfx(mpWhiteGfx, cVector3f(fThumbX + 3.0f, fThumbY + 3.0f, fZ + 0.26f), cVector2f(3.0f, fThumbH - 6.0f), s.mFillColor);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Slider_OnDraw);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Slider_MouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lIdx = FindSliderByWidget(apWidget);
	if(lIdx < 0) return false;

	if(aData.mlVal & eGuiMouseButton_Right)
	{
		if(mlDraggingSlider >= 0) return true;
		// Right-click resets slider to default cleanly with Undo!
		const sJointEyecandySlider& s = mvSliders[lIdx];
		mpEditor->AddAction(mpEntity->CreateSetPropertyActionFloat(s.mlPropID, s.mfDefaultVal));
		return true;
	}

	if(aData.mlVal & eGuiMouseButton_Left)
	{
		mlDraggingSlider = lIdx;
		mfDragStartVal = GetJointFloatProp(mvSliders[lIdx].mlPropID);
		mfDragCurrentVal = mfDragStartVal;
		UpdateSliderFromMouse(lIdx, aData.mvPos.x);
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Slider_MouseDown);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Slider_MouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lIdx = FindSliderByWidget(apWidget);
	if(lIdx >= 0 && mlDraggingSlider == lIdx)
	{
		if((aData.mlVal & eGuiMouseButton_Left) == 0)
		{
			const sJointEyecandySlider& s = mvSliders[mlDraggingSlider];
			float fFinal = mfDragCurrentVal;
			float fStart = mfDragStartVal;
			mlDraggingSlider = -1;
			if(fabsf(fFinal - fStart) > 1e-5f)
			{
				SetJointFloatLive(s.mlPropID, fStart);
				mpEditor->AddAction(mpEntity->CreateSetPropertyActionFloat(s.mlPropID, fFinal));
			}
			return true;
		}
		UpdateSliderFromMouse(lIdx, aData.mvPos.x);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Slider_MouseMove);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Slider_MouseUp(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0) return false;
	if(mlDraggingSlider >= 0 && mlDraggingSlider < (int)mvSliders.size())
	{
		const sJointEyecandySlider& s = mvSliders[mlDraggingSlider];
		float fFinal = mfDragCurrentVal;
		float fStart = mfDragStartVal;
		mlDraggingSlider = -1;

		if(fabsf(fFinal - fStart) > 1e-5f)
		{
			// Restore start value briefly so CreateSetPropertyActionFloat records accurate Undo state!
			SetJointFloatLive(s.mlPropID, fStart);
			mpEditor->AddAction(mpEntity->CreateSetPropertyActionFloat(s.mlPropID, fFinal));
		}
		return true;
	}
	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Slider_MouseUp);

//----------------------------------------------------------------------------
// LIVE 2D VISUALIZER CANVAS (Hinge Protractor / Slider Rail / Ball Cone)
//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPreviewCanvas == NULL || mpWhiteGfx == NULL || mpEntity == NULL)
		return true;

	cVector3f vP = mpPreviewCanvas->GetGlobalPosition();
	cVector2f vS = mpPreviewCanvas->GetSize();
	float fZ = vP.z + 0.3f;

	const cColor colGrid(0.24f, 0.28f, 0.36f, 0.55f);
	const cColor colZero(0.95f, 0.97f, 1.00f, 0.92f);
	const cColor colMin (0.22f, 0.94f, 0.52f, 0.98f);
	const cColor colMax (1.00f, 0.56f, 0.14f, 0.98f);
	const cColor colCyan(0.28f, 0.86f, 1.00f, 0.95f);

	int jType = mpEntity->GetJointType();
	if(jType == eEditorEntityJointType_Hinge)
	{
		float fMinDeg = ((cEntityWrapperJointHinge*)mpEntity)->GetMinAngle();
		float fMaxDeg = ((cEntityWrapperJointHinge*)mpEntity)->GetMaxAngle();
		float cx = vP.x + vS.x * 0.5f;
		float cy = vP.y + vS.y * 0.52f;
		float r = cMath::Min(vS.x, vS.y) * 0.39f;

		// Subtle reference crosshairs & circle
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx - r - 4, cy, fZ), cVector2f((r + 4) * 2.0f, 1.0f), colGrid);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx, cy - r - 4, fZ), cVector2f(1.0f, (r + 4) * 2.0f), colGrid);
		for(int i = 0; i < 36; ++i)
		{
			float a = ((float)i / 36.0f) * k2Pif;
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx + cosf(a) * r - 0.7f, cy - sinf(a) * r - 0.7f, fZ), cVector2f(1.5f, 1.5f), colGrid);
		}

		// 0 deg rest ray pointing UP
		Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx, cy - r, fZ + 0.08f, 2.0f, colZero);

		if(fabsf(fMinDeg) > 0.01f || fabsf(fMaxDeg) > 0.01f)
		{
			float fMinR = cMath::ToRad(fMinDeg);
			float fMaxR = cMath::ToRad(fMaxDeg);
			int lSteps = cMath::Clamp((int)(fabsf(fMaxDeg - fMinDeg) / 4.0f), 8, 60);
			float px = cx + sinf(fMinR) * r;
			float py = cy - cosf(fMinR) * r;
			for(int s = 1; s <= lSteps; ++s)
			{
				float t = (float)s / (float)lSteps;
				float a = fMinR + (fMaxR - fMinR) * t;
				float nx = cx + sinf(a) * r;
				float ny = cy - cosf(a) * r;
				cColor colSeg = colMin * (1.0f - t) + colMax * t;
				Draw2DSegment(mpSet, mpWhiteGfx, px, py, nx, ny, fZ + 0.14f, 3.2f, colSeg);
				if(s % 3 == 0)
					Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, nx, ny, fZ + 0.05f, 1.2f, cColor(colSeg.r, colSeg.g, colSeg.b, 0.25f));
				px = nx; py = ny;
			}
			Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx + sinf(fMinR) * r, cy - cosf(fMinR) * r, fZ + 0.16f, 2.5f, colMin);
			Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx + sinf(fMaxR) * r, cy - cosf(fMaxR) * r, fZ + 0.16f, 2.5f, colMax);
		}
		else
		{
			// 360 free spin ring
			for(int i = 0; i < 48; ++i)
			{
				float a0 = ((float)i / 48.0f) * k2Pif;
				float a1 = ((float)(i + 1) / 48.0f) * k2Pif;
				Draw2DSegment(mpSet, mpWhiteGfx, cx + cosf(a0) * r, cy - sinf(a0) * r, cx + cosf(a1) * r, cy - sinf(a1) * r, fZ + 0.14f, 2.5f, colCyan);
			}
		}

		// Center pivot dot
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx - 3.0f, cy - 3.0f, fZ + 0.22f), cVector2f(6.0f, 6.0f), colCyan);
	}
	else if(jType == eEditorEntityJointType_Slider || jType == eEditorEntityJointType_Screw)
	{
		float fMinD = (jType == eEditorEntityJointType_Screw)
			? ((cEntityWrapperJointScrew*)mpEntity)->GetMinDistance()
			: ((cEntityWrapperJointSlider*)mpEntity)->GetMinDistance();
		float fMaxD = (jType == eEditorEntityJointType_Screw)
			? ((cEntityWrapperJointScrew*)mpEntity)->GetMaxDistance()
			: ((cEntityWrapperJointSlider*)mpEntity)->GetMaxDistance();

		float cy = vP.y + vS.y * 0.5f;
		float fRailL = vP.x + 14.0f;
		float fRailW = vS.x - 28.0f;
		float fCenter = fRailL + fRailW * 0.5f;
		float fScaleMax = cMath::Max(2.0f, cMath::Max(fabsf(fMinD), fabsf(fMaxD)));

		// Background full scale track
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fRailL, cy - 1.5f, fZ), cVector2f(fRailW, 3.0f), colGrid);

		float fMinX = fCenter + (fMinD / fScaleMax) * (fRailW * 0.48f);
		float fMaxX = fCenter + (fMaxD / fScaleMax) * (fRailW * 0.48f);
		float fX0 = cMath::Min(fMinX, fMaxX);
		float fSpanW = fabsf(fMaxX - fMinX);

		if(fSpanW > 1.0f)
			mpSet->DrawGfx(mpWhiteGfx, cVector3f(fX0, cy - 4.0f, fZ + 0.10f), cVector2f(fSpanW, 8.0f), colCyan);

		// Origin tick
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fCenter - 1.0f, cy - 12.0f, fZ + 0.14f), cVector2f(2.0f, 24.0f), colZero);
		// Min & Max stop plates
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMinX - 2.5f, cy - 14.0f, fZ + 0.18f), cVector2f(5.0f, 28.0f), colMin);
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(fMaxX - 2.5f, cy - 14.0f, fZ + 0.18f), cVector2f(5.0f, 28.0f), colMax);
	}
	else if(jType == eEditorEntityJointType_Ball)
	{
		float fCone = ((cEntityWrapperJointBall*)mpEntity)->GetMaxConeAngle();
		float cx = vP.x + vS.x * 0.5f;
		float cy = vP.y + vS.y * 0.80f;
		float r = vS.y * 0.65f;

		Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx, cy - r, fZ + 0.08f, 1.8f, colZero);
		float fHalfRad = cMath::ToRad(cMath::Clamp(fCone, 0.0f, 180.0f) * 0.5f);
		if(fHalfRad > 0.01f)
		{
			Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx - sinf(fHalfRad) * r, cy - cosf(fHalfRad) * r, fZ + 0.14f, 2.8f, colCyan);
			Draw2DSegment(mpSet, mpWhiteGfx, cx, cy, cx + sinf(fHalfRad) * r, cy - cosf(fHalfRad) * r, fZ + 0.14f, 2.8f, colCyan);
			int lSteps = 20;
			float px = cx - sinf(fHalfRad) * r;
			float py = cy - cosf(fHalfRad) * r;
			for(int s = 1; s <= lSteps; ++s)
			{
				float a = -fHalfRad + (2.0f * fHalfRad) * ((float)s / (float)lSteps);
				float nx = cx + sinf(a) * r;
				float ny = cy - cosf(a) * r;
				Draw2DSegment(mpSet, mpWhiteGfx, px, py, nx, ny, fZ + 0.12f, 2.4f, colMax);
				px = nx; py = ny;
			}
		}
		mpSet->DrawGfx(mpWhiteGfx, cVector3f(cx - 3.0f, cy - 3.0f, fZ + 0.2f), cVector2f(6.0f, 6.0f), colCyan);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Preview_OnDraw);

//----------------------------------------------------------------------------
// QUICK LIMIT PRESETS
//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::PresetButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity == NULL || apWidget == NULL) return true;
	int lPresetID = apWidget->GetUserValue();
	int jType = mpEntity->GetJointType();

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Apply Joint Limit Preset"));
	bool bHasAction = false;

	if(jType == eEditorEntityJointType_Hinge)
	{
		cEntityWrapperJointHinge* pH = (cEntityWrapperJointHinge*)mpEntity;
		float fMin = pH->GetMinAngle(), fMax = pH->GetMaxAngle();
		switch(lPresetID)
		{
		case 0: fMin = 0.0f;    fMax = 90.0f;  break; // Door 90
		case 1: fMin = 0.0f;    fMax = 120.0f; break; // Door 120
		case 2: fMin = -90.0f;  fMax = 90.0f;  break; // Swing +-90
		case 3: fMin = -45.0f;  fMax = 45.0f;  break; // Lever +-45
		case 4: fMin = 0.0f;    fMax = 0.0f;   break; // Free 360
		case 5: { float oMin = fMin, oMax = fMax; fMin = -oMax; fMax = -oMin; break; } // Flip Dir
		default: break;
		}
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eJointHingeFloat_MinAngle, fMin));
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eJointHingeFloat_MaxAngle, fMax));
		bHasAction = true;
	}
	else if(jType == eEditorEntityJointType_Slider || jType == eEditorEntityJointType_Screw)
	{
		int pMin = (jType == eEditorEntityJointType_Screw) ? (int)eJointScrewFloat_MinDistance : (int)eJointSliderFloat_MinDistance;
		int pMax = (jType == eEditorEntityJointType_Screw) ? (int)eJointScrewFloat_MaxDistance : (int)eJointSliderFloat_MaxDistance;
		float fMin = GetJointFloatProp(pMin), fMax = GetJointFloatProp(pMax);
		switch(lPresetID)
		{
		case 0: fMin = 0.0f;   fMax = 0.5f;  break; // Drawer 0.5m
		case 1: fMin = 0.0f;   fMax = 0.85f; break; // Drawer 0.85m
		case 2: fMin = 0.0f;   fMax = 2.0f;  break; // Gate 2.0m
		case 3: fMin = -0.5f;  fMax = 0.5f;  break; // Slide +-0.5m
		case 4: fMin = 0.0f;   fMax = 0.0f;  break; // Reset 0
		case 5: { float oMin = fMin, oMax = fMax; fMin = -oMax; fMax = -oMin; break; } // Flip Dir
		default: break;
		}
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(pMin, fMin));
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(pMax, fMax));
		bHasAction = true;
	}
	else if(jType == eEditorEntityJointType_Ball)
	{
		float fCone = 0.0f, fTwist = 0.0f;
		switch(lPresetID)
		{
		case 0: fCone = 30.0f;  fTwist = 20.0f; break;
		case 1: fCone = 65.0f;  fTwist = 45.0f; break;
		case 2: fCone = 115.0f; fTwist = 90.0f; break;
		case 3: fCone = 0.0f;   fTwist = 0.0f;  break;
		default: break;
		}
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eJointBallFloat_MaxConeAngle, fCone));
		pComp->AddAction(mpEntity->CreateSetPropertyActionFloat(eJointBallFloat_MaxTwistAngle, fTwist));
		bHasAction = true;
	}

	if(bHasAction)
		mpEditor->AddAction(pComp);
	else
		hplDelete(pComp);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, PresetButton_OnPressed);

//----------------------------------------------------------------------------
// ON UPDATE
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);

	// Connected bodies status labels
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	if(mpLblParentBodyStatus)
	{
		cEntityWrapperBody* pPar = mpEntity->GetParentBody();
		mpLblParentBodyStatus->SetText(pPar ? (_W("Parent: ") + cString::To16Char(pPar->GetName())) : _W("Parent: World (Static)"));
		if(bModern)
			mpLblParentBodyStatus->SetDefaultFontColor(pPar ? cColor(0.28f, 0.92f, 0.56f, 1.0f) : mpSet->GetSkin()->GetThemeColors().mTextMuted);
	}
	if(mpLblChildBodyStatus)
	{
		cEntityWrapperBody* pChi = mpEntity->GetChildBody();
		mpLblChildBodyStatus->SetText(pChi ? (_W("Child: ") + cString::To16Char(pChi->GetName())) : _W("Child: (Not Linked!)"));
		if(bModern)
			mpLblChildBodyStatus->SetDefaultFontColor(pChi ? cColor(0.35f, 0.82f, 1.0f, 1.0f) : cColor(1.0f, 0.62f, 0.22f, 1.0f));
	}

	mpCheckBoxStickyMinLimit->SetChecked(mpEntity->GetStickyMinLimit(), false);
	mpCheckBoxStickyMaxLimit->SetChecked(mpEntity->GetStickyMaxLimit(), false);

	mpInputMoveSound->SetText(cString::To16Char(mpEntity->GetMoveSound()));
	{
		tWString sValue = cString::To16Char(mpEntity->GetMoveType());
		for(int i = 0; i < mpInpMoveType->GetNumValues(); ++i)
		{
			if(sValue == mpInpMoveType->GetEnumValue(i))
			{
				mpInpMoveType->SetValue(i, false);
				break;
			}
		}
	}

	mpInputMinMoveSpeed->SetNumericValue(mpEntity->GetMinMoveSpeed());
	mpInputMinMoveFreq->SetNumericValue(mpEntity->GetMinMoveFreq());
	mpInputMinMoveFreqSpeed->SetNumericValue(mpEntity->GetMinMoveFreqSpeed());
	mpInputMinMoveVolume->SetNumericValue(mpEntity->GetMinMoveVolume());

	mpInputMaxMoveSpeed->SetNumericValue(mpEntity->GetMaxMoveSpeed());
	mpInputMaxMoveFreq->SetNumericValue(mpEntity->GetMaxMoveFreq());
	mpInputMaxMoveFreqSpeed->SetNumericValue(mpEntity->GetMaxMoveFreqSpeed());
	mpInputMaxMoveVolume->SetNumericValue(mpEntity->GetMaxMoveVolume());

	mpInputMiddleMoveSpeed->SetNumericValue(mpEntity->GetMiddleMoveSpeed());
	mpInputMiddleMoveVolume->SetNumericValue(mpEntity->GetMiddleMoveVolume());

	mpInputMinLimitSound->SetText(cString::To16Char(mpEntity->GetMinLimitSound()));
	mpInputMaxLimitSound->SetText(cString::To16Char(mpEntity->GetMaxLimitSound()));
	mpInputMinLimitMinSpeed->SetNumericValue(mpEntity->GetMinLimitMinSpeed());
	mpInputMinLimitMaxSpeed->SetNumericValue(mpEntity->GetMinLimitMaxSpeed());
	mpInputMaxLimitMinSpeed->SetNumericValue(mpEntity->GetMaxLimitMinSpeed());
	mpInputMaxLimitMaxSpeed->SetNumericValue(mpEntity->GetMaxLimitMaxSpeed());

	mpInputLimitStepCount->SetNumericValue((float)mpEntity->GetLimitStepCount());
	mpCheckBoxBreakable->SetChecked(mpEntity->IsBreakable(), false);
	mpInputBreakForce->SetNumericValue(mpEntity->GetBreakForce());
	mpInputBreakSound->SetText(cString::To16Char(mpEntity->GetBreakSound()));
	mpCheckBoxCollideBodies->SetChecked(mpEntity->GetCollideBodies(), false);

	// Specific limit numeric boxes
	switch(mpEntity->GetJointType())
	{
	case eEditorEntityJointType_Ball:
		if(mpInputMaxConeAngle) mpInputMaxConeAngle->SetNumericValue(((cEntityWrapperJointBall*)mpEntity)->GetMaxConeAngle());
		if(mpInputMaxTwistAngle) mpInputMaxTwistAngle->SetNumericValue(((cEntityWrapperJointBall*)mpEntity)->GetMaxTwistAngle());
		break;
	case eEditorEntityJointType_Hinge:
		if(mpInputMinAngle) mpInputMinAngle->SetNumericValue(((cEntityWrapperJointHinge*)mpEntity)->GetMinAngle());
		if(mpInputMaxAngle) mpInputMaxAngle->SetNumericValue(((cEntityWrapperJointHinge*)mpEntity)->GetMaxAngle());
		if(mpLblPreviewCaption)
		{
			float fMin = ((cEntityWrapperJointHinge*)mpEntity)->GetMinAngle();
			float fMax = ((cEntityWrapperJointHinge*)mpEntity)->GetMaxAngle();
			if(fabsf(fMin) < 0.01f && fabsf(fMax) < 0.01f)
				mpLblPreviewCaption->SetText(_W("Mode: Free 360 deg Spin"));
			else
			{
				char szB[64];
				snprintf(szB, sizeof(szB), "Sweep: %.0f deg (%.0f to %.0f)", fabsf(fMax - fMin), fMin, fMax);
				mpLblPreviewCaption->SetText(cString::To16Char(tString(szB)));
			}
		}
		break;
	case eEditorEntityJointType_Screw:
	case eEditorEntityJointType_Slider:
	{
		float fMin = (mpEntity->GetJointType() == eEditorEntityJointType_Screw)
			? ((cEntityWrapperJointScrew*)mpEntity)->GetMinDistance()
			: ((cEntityWrapperJointSlider*)mpEntity)->GetMinDistance();
		float fMax = (mpEntity->GetJointType() == eEditorEntityJointType_Screw)
			? ((cEntityWrapperJointScrew*)mpEntity)->GetMaxDistance()
			: ((cEntityWrapperJointSlider*)mpEntity)->GetMaxDistance();
		if(mpInputMinDistance) mpInputMinDistance->SetNumericValue(fMin);
		if(mpInputMaxDistance) mpInputMaxDistance->SetNumericValue(fMax);
		if(mpLblPreviewCaption)
		{
			char szB[64];
			snprintf(szB, sizeof(szB), "Travel: %.2fm (%.2f to %.2f)", fabsf(fMax - fMin), fMin, fMax);
			mpLblPreviewCaption->SetText(cString::To16Char(tString(szB)));
		}
		break;
	}
	default:
		break;
	}

	// Sync all live slider readouts
	for(size_t i = 0; i < mvSliders.size(); ++i)
	{
		if((int)i != mlDraggingSlider)
			UpdateSliderReadout(mvSliders[i], GetJointFloatProp(mvSliders[i].mlPropID));
	}
}

//----------------------------------------------------------------------------
// TAB 2: BASE (MODERN STUDIO CARDS)
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AddPropertySetJointBase(cWidgetTab* apParentTab)
{
	const float fCardX = 6.0f;
	const float fCardW = 172.0f;
	float fY = 8.0f;

	// ---- Card 1: Connected Bodies ----
	cWidgetFrame* pBodyCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 114.0f),
											   cColor(0.28f, 0.82f, 1.0f, 1.0f), _W("CONNECTED BODIES"));

	mpLblParentBodyStatus = mpSet->CreateWidgetLabel(cVector3f(9.0f, 22.0f, 0.2f), cVector2f(fCardW - 14.0f, 15.0f), _W("Parent: World (Static)"), pBodyCard);
	mpLblParentBodyStatus->SetDefaultFontSize(cVector2f(10.8f));

	mvButtons[0] = mpSet->CreateWidgetButton(cVector3f(9.0f, 38.0f, 0.2f), cVector2f(124.0f, 23.0f), _W("Pick Parent Body"), pBodyCard);
	mvButtons[0]->SetDefaultFontSize(cVector2f(11.0f));
	mvButtons[0]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBtnClearParent = mpSet->CreateWidgetButton(cVector3f(137.0f, 38.0f, 0.2f), cVector2f(26.0f, 23.0f), _W("X"), pBodyCard);
	mpBtnClearParent->SetToolTip(_W("Unlink Parent Body (anchor to static World)"));
	mpBtnClearParent->SetToolTipEnabled(true);
	mpBtnClearParent->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpLblChildBodyStatus = mpSet->CreateWidgetLabel(cVector3f(9.0f, 67.0f, 0.2f), cVector2f(fCardW - 14.0f, 15.0f), _W("Child: (Not Linked!)"), pBodyCard);
	mpLblChildBodyStatus->SetDefaultFontSize(cVector2f(10.8f));

	mvButtons[1] = mpSet->CreateWidgetButton(cVector3f(9.0f, 83.0f, 0.2f), cVector2f(124.0f, 23.0f), _W("Pick Child Body"), pBodyCard);
	mvButtons[1]->SetDefaultFontSize(cVector2f(11.0f));
	mvButtons[1]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBtnClearChild = mpSet->CreateWidgetButton(cVector3f(137.0f, 83.0f, 0.2f), cVector2f(26.0f, 23.0f), _W("X"), pBodyCard);
	mpBtnClearChild->SetToolTip(_W("Unlink Child Body"));
	mpBtnClearChild->SetToolTipEnabled(true);
	mpBtnClearChild->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	fY += 122.0f;

	// ---- Card 2: Physics Behavior ----
	cWidgetFrame* pBehCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 148.0f),
											  cColor(0.32f, 0.65f, 1.0f, 1.0f), _W("BEHAVIOR"));

	mpCheckBoxStickyMinLimit = mpSet->CreateWidgetCheckBox(cVector3f(9.0f, 23.0f, 0.2f), cVector2f(156.0f, 20.0f), _W("Sticky Min Limit"), pBehCard);
	mpCheckBoxStickyMinLimit->SetToolTip(_W("Latch/stick when reaching the minimum limit"));
	mpCheckBoxStickyMinLimit->SetToolTipEnabled(true);
	mpCheckBoxStickyMinLimit->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(InputCallback));

	mpCheckBoxStickyMaxLimit = mpSet->CreateWidgetCheckBox(cVector3f(9.0f, 45.0f, 0.2f), cVector2f(156.0f, 20.0f), _W("Sticky Max Limit"), pBehCard);
	mpCheckBoxStickyMaxLimit->SetToolTip(_W("Latch/stick when reaching the maximum limit"));
	mpCheckBoxStickyMaxLimit->SetToolTipEnabled(true);
	mpCheckBoxStickyMaxLimit->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(InputCallback));

	mpCheckBoxCollideBodies = mpSet->CreateWidgetCheckBox(cVector3f(9.0f, 67.0f, 0.2f), cVector2f(156.0f, 20.0f), _W("Collide Bodies"), pBehCard);
	mpCheckBoxCollideBodies->SetToolTip(_W("Allow Parent and Child bodies to collide with each other"));
	mpCheckBoxCollideBodies->SetToolTipEnabled(true);
	mpCheckBoxCollideBodies->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(InputCallback));

	mpLabelLimitStepCount = mpSet->CreateWidgetLabel(cVector3f(9.0f, 92.0f, 0.2f), cVector2f(156.0f, 14.0f), _W("Auto-Sleep Steps"), pBehCard);
	mpLabelLimitStepCount->SetDefaultFontSize(cVector2f(10.8f));
	mpInputLimitStepCount = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 107.0f, 0.2f), cVector2f(90.0f, 22.0f), _W(""), pBehCard, eWidgetTextBoxInputType_Numeric, 1);
	mpInputLimitStepCount->SetLowerBound(true, 0.0f);
	mpInputLimitStepCount->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputLimitStepCount->SetDecimals(0);

	fY += 154.0f;

	// ---- Card 3: Breakability + Slider ----
	cWidgetFrame* pBrkCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 128.0f),
											  cColor(0.96f, 0.44f, 0.28f, 1.0f), _W("BREAKABILITY"));

	mpCheckBoxBreakable = mpSet->CreateWidgetCheckBox(cVector3f(9.0f, 23.0f, 0.2f), cVector2f(156.0f, 20.0f), _W("Breakable Joint"), pBrkCard);
	mpCheckBoxBreakable->AddCallback(eGuiMessage_CheckChange, this, kGuiCallback(InputCallback));

	mpInputBreakForce = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 84.0f, 0.2f), cVector2f(84.0f, 22.0f), _W(""), pBrkCard, eWidgetTextBoxInputType_Numeric, 5.0f);
	mpInputBreakForce->SetLowerBound(true, 0.0f);
	mpInputBreakForce->SetUpperBound(true, 250.0f);
	mpInputBreakForce->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputBreakForce->SetDecimals(2);

	CreateEyecandySlider(pBrkCard, cVector3f(9.0f, 46.0f, 0.2f), fCardW - 18.0f,
						 _W("Break Force"), _W(" N"), eJointFloat_BreakForce,
						 0.0f, 250.0f, 5.0f, 0.0f, cColor(0.96f, 0.44f, 0.28f, 1.0f),
						 mpInputBreakForce, false, false);
}

//----------------------------------------------------------------------------
// TAB 3A: HINGE LIMITS (LIVE 2D PROTRACTOR + MIN/MAX SLIDERS + PRESETS)
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AddPropertySetHinge(cWidgetTab* apParentTab)
{
	const float fCardX = 6.0f;
	const float fCardW = 172.0f;
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	float fY = 8.0f;

	// ---- Card 1: Live 2D Swing Arc Visualizer ----
	cWidgetFrame* pVisCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 122.0f),
											  cColor(0.28f, 0.86f, 1.0f, 1.0f), _W("LIVE SWING ARC"));

	mpPreviewCanvas = mpSet->CreateWidgetFrame(cVector3f(8.0f, 22.0f, 0.2f), cVector2f(fCardW - 16.0f, 78.0f), true, pVisCard);
	mpPreviewCanvas->SetDrawBackground(true);
	if(bModern) mpPreviewCanvas->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);
	mpPreviewCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Preview_OnDraw));

	mpLblPreviewCaption = mpSet->CreateWidgetLabel(cVector3f(8.0f, 103.0f, 0.2f), cVector2f(fCardW - 16.0f, 15.0f), _W(""), pVisCard);
	mpLblPreviewCaption->SetDefaultFontSize(cVector2f(10.2f));
	if(bModern) mpLblPreviewCaption->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mTextMuted);
	fY += 130.0f;

	// ---- Card 2: Interactive Min / Max Angle Sliders ----
	cWidgetFrame* pLimCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 184.0f),
											  cColor(0.22f, 0.94f, 0.52f, 1.0f), _W("ANGLE LIMITS"));

	mpInputMinAngle = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 60.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 5.0f);
	mpInputMinAngle->SetLowerBound(true, -180.0f);
	mpInputMinAngle->SetUpperBound(true, 180.0f);
	mpInputMinAngle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMinAngle->SetDecimals(1);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 22.0f, 0.2f), fCardW - 18.0f,
						 _W("Min Angle"), _W(" deg"), eJointHingeFloat_MinAngle,
						 -180.0f, 180.0f, 1.0f, 0.0f, cColor(0.22f, 0.94f, 0.52f, 1.0f),
						 mpInputMinAngle, true, false);

	mpInputMaxAngle = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 140.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 5.0f);
	mpInputMaxAngle->SetLowerBound(true, -180.0f);
	mpInputMaxAngle->SetUpperBound(true, 180.0f);
	mpInputMaxAngle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxAngle->SetDecimals(1);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 102.0f, 0.2f), fCardW - 18.0f,
						 _W("Max Angle"), _W(" deg"), eJointHingeFloat_MaxAngle,
						 -180.0f, 180.0f, 1.0f, 0.0f, cColor(1.00f, 0.56f, 0.14f, 1.0f),
						 mpInputMaxAngle, true, false);
	fY += 192.0f;

	// ---- Card 3: Quick Hinge Presets ----
	cWidgetFrame* pPreCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 108.0f),
											  cColor(1.00f, 0.56f, 0.14f, 1.0f), _W("QUICK PRESETS"));

	const wchar_t* kLabels[6] = { _W("Door 90"), _W("Door 120"), _W("Swing +-90"), _W("Lever +-45"), _W("Free 360"), _W("Flip Dir") };
	for(int i = 0; i < 6; ++i)
	{
		float bx = 9.0f + (float)(i % 2) * 80.0f;
		float by = 23.0f + (float)(i / 2) * 27.0f;
		cWidgetButton* pB = mpSet->CreateWidgetButton(cVector3f(bx, by, 0.2f), cVector2f(75.0f, 23.0f), kLabels[i], pPreCard);
		pB->SetDefaultFontSize(cVector2f(10.5f));
		pB->SetUserValue(i);
		pB->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetButton_OnPressed));
		mvPresetButtons.push_back(pB);
	}
}

//----------------------------------------------------------------------------
// TAB 3B: SLIDER / SCREW LIMITS (LIVE 2D RAIL + MIN/MAX SLIDERS + PRESETS)
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AddPropertySetScrewSlider(cWidgetTab* apParentTab)
{
	const float fCardX = 6.0f;
	const float fCardW = 172.0f;
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	bool bScrew = (mpEntity->GetJointType() == eEditorEntityJointType_Screw);
	int lPropMin = bScrew ? (int)eJointScrewFloat_MinDistance : (int)eJointSliderFloat_MinDistance;
	int lPropMax = bScrew ? (int)eJointScrewFloat_MaxDistance : (int)eJointSliderFloat_MaxDistance;
	float fY = 8.0f;

	// ---- Card 1: Live 2D Travel Rail Visualizer ----
	cWidgetFrame* pVisCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 102.0f),
											  cColor(0.28f, 0.86f, 1.0f, 1.0f), _W("LIVE TRAVEL RAIL"));

	mpPreviewCanvas = mpSet->CreateWidgetFrame(cVector3f(8.0f, 22.0f, 0.2f), cVector2f(fCardW - 16.0f, 58.0f), true, pVisCard);
	mpPreviewCanvas->SetDrawBackground(true);
	if(bModern) mpPreviewCanvas->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);
	mpPreviewCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Preview_OnDraw));

	mpLblPreviewCaption = mpSet->CreateWidgetLabel(cVector3f(8.0f, 83.0f, 0.2f), cVector2f(fCardW - 16.0f, 15.0f), _W(""), pVisCard);
	mpLblPreviewCaption->SetDefaultFontSize(cVector2f(10.2f));
	if(bModern) mpLblPreviewCaption->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mTextMuted);
	fY += 110.0f;

	// ---- Card 2: Interactive Min / Max Distance Sliders ----
	cWidgetFrame* pLimCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 184.0f),
											  cColor(0.22f, 0.94f, 0.52f, 1.0f), _W("DISTANCE LIMITS"));

	mpInputMinDistance = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 60.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMinDistance->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMinDistance->SetDecimals(3);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 22.0f, 0.2f), fCardW - 18.0f,
						 _W("Min Dist"), _W(" m"), lPropMin,
						 -2.5f, 2.5f, 0.02f, 0.0f, cColor(0.22f, 0.94f, 0.52f, 1.0f),
						 mpInputMinDistance, true, false);

	mpInputMaxDistance = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 140.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMaxDistance->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxDistance->SetDecimals(3);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 102.0f, 0.2f), fCardW - 18.0f,
						 _W("Max Dist"), _W(" m"), lPropMax,
						 -2.5f, 2.5f, 0.02f, 0.0f, cColor(1.00f, 0.56f, 0.14f, 1.0f),
						 mpInputMaxDistance, true, false);
	fY += 192.0f;

	// ---- Card 3: Quick Slider Presets ----
	cWidgetFrame* pPreCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 108.0f),
											  cColor(1.00f, 0.56f, 0.14f, 1.0f), _W("QUICK PRESETS"));

	const wchar_t* kLabels[6] = { _W("Drawer 0.5m"), _W("Drawer 0.85"), _W("Gate 2.0m"), _W("Slide +-0.5"), _W("Reset 0"), _W("Flip Dir") };
	for(int i = 0; i < 6; ++i)
	{
		float bx = 9.0f + (float)(i % 2) * 80.0f;
		float by = 23.0f + (float)(i / 2) * 27.0f;
		cWidgetButton* pB = mpSet->CreateWidgetButton(cVector3f(bx, by, 0.2f), cVector2f(75.0f, 23.0f), kLabels[i], pPreCard);
		pB->SetDefaultFontSize(cVector2f(10.2f));
		pB->SetUserValue(i);
		pB->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetButton_OnPressed));
		mvPresetButtons.push_back(pB);
	}
}

//----------------------------------------------------------------------------
// TAB 3C: BALL LIMITS (LIVE 2D CONE + SLIDERS + PRESETS)
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AddPropertySetBall(cWidgetTab* apParentTab)
{
	const float fCardX = 6.0f;
	const float fCardW = 172.0f;
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	float fY = 8.0f;

	cWidgetFrame* pVisCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 104.0f),
											  cColor(0.28f, 0.86f, 1.0f, 1.0f), _W("CONE PREVIEW"));

	mpPreviewCanvas = mpSet->CreateWidgetFrame(cVector3f(8.0f, 22.0f, 0.2f), cVector2f(fCardW - 16.0f, 72.0f), true, pVisCard);
	mpPreviewCanvas->SetDrawBackground(true);
	if(bModern) mpPreviewCanvas->SetBackGroundColor(mpSet->GetSkin()->GetThemeColors().mInputWell);
	mpPreviewCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(Preview_OnDraw));
	fY += 112.0f;

	cWidgetFrame* pLimCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 184.0f),
											  cColor(0.28f, 0.86f, 1.0f, 1.0f), _W("BALL LIMITS"));

	mpInputMaxConeAngle = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 60.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 5.0f);
	mpInputMaxConeAngle->SetLowerBound(true, 0.0f);
	mpInputMaxConeAngle->SetUpperBound(true, 180.0f);
	mpInputMaxConeAngle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxConeAngle->SetDecimals(1);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 22.0f, 0.2f), fCardW - 18.0f,
						 _W("Max Cone"), _W(" deg"), eJointBallFloat_MaxConeAngle,
						 0.0f, 180.0f, 1.0f, 0.0f, cColor(0.28f, 0.86f, 1.0f, 1.0f),
						 mpInputMaxConeAngle, false, false);

	mpInputMaxTwistAngle = mpSet->CreateWidgetTextBox(cVector3f(9.0f, 140.0f, 0.2f), cVector2f(78.0f, 22.0f), _W(""), pLimCard, eWidgetTextBoxInputType_Numeric, 5.0f);
	mpInputMaxTwistAngle->SetLowerBound(true, 0.0f);
	mpInputMaxTwistAngle->SetUpperBound(true, 180.0f);
	mpInputMaxTwistAngle->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxTwistAngle->SetDecimals(1);

	CreateEyecandySlider(pLimCard, cVector3f(9.0f, 102.0f, 0.2f), fCardW - 18.0f,
						 _W("Max Twist"), _W(" deg"), eJointBallFloat_MaxTwistAngle,
						 0.0f, 180.0f, 1.0f, 0.0f, cColor(1.00f, 0.56f, 0.14f, 1.0f),
						 mpInputMaxTwistAngle, false, false);
	fY += 192.0f;

	cWidgetFrame* pPreCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 82.0f),
											  cColor(1.00f, 0.56f, 0.14f, 1.0f), _W("QUICK PRESETS"));

	const wchar_t* kLabels[4] = { _W("Tight 30"), _W("Medium 65"), _W("Loose 115"), _W("Free 0") };
	for(int i = 0; i < 4; ++i)
	{
		float bx = 9.0f + (float)(i % 2) * 80.0f;
		float by = 23.0f + (float)(i / 2) * 27.0f;
		cWidgetButton* pB = mpSet->CreateWidgetButton(cVector3f(bx, by, 0.2f), cVector2f(75.0f, 23.0f), kLabels[i], pPreCard);
		pB->SetDefaultFontSize(cVector2f(10.5f));
		pB->SetUserValue(i);
		pB->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(PresetButton_OnPressed));
		mvPresetButtons.push_back(pB);
	}
}

//----------------------------------------------------------------------------
// TAB 4: SOUNDS (CLEAN SCROLLABLE CARDS WITH VOLUME SLIDERS!)
//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AddPropertySetJointSounds(cWidgetTab* apParentTab)
{
	mpSoundsScrollFrame = NULL;
	if(mpTabs) mpTabs->SetVerticalScrollEnabled(true);

	const float fCardX = 4.0f;
	const float fCardW = 160.0f;
	const float fHalfW = 68.0f;
	const cVector2f vSmallFont(10.5f);
	float fY = 6.0f;

	// ---- Card 1: Movement Loop Sound + Volume Faders ----
	cWidgetFrame* pMoveCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 378.0f),
											   cColor(0.28f, 0.86f, 1.0f, 1.0f), _W("MOVEMENT SOUND"));

	mpInpMoveType = CreateInputEnum(cVector3f(8.0f, 22.0f, 0.2f), _W("Move Type"), "", tWStringList(), pMoveCard, 142.0f);
	mpInpMoveType->AddValue(_W("Angular"));
	mpInpMoveType->AddValue(_W("Linear"));

	mpLabelMoveSound = mpSet->CreateWidgetLabel(cVector3f(8.0f, 64.0f, 0.2f), cVector2f(140.0f, 14.0f), _W("Move Sound (.snt)"), pMoveCard);
	mpLabelMoveSound->SetDefaultFontSize(vSmallFont);
	mpInputMoveSound = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 79.0f, 0.2f), cVector2f(116.0f, 22.0f), _W(""), pMoveCard);
	mpInputMoveSound->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpButtonMoveSoundBrowse = mpSet->CreateWidgetButton(cVector3f(128.0f, 79.0f, 0.2f), cVector2f(24.0f, 22.0f), _W("..."), pMoveCard);
	mpButtonMoveSoundBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseButton_OnPressed));

	// Compact 3-column exact Volume boxes right below the 3 glowing volume faders
	mpInputMinMoveVolume = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 226.0f, 0.2f), cVector2f(45.0f, 20.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMinMoveVolume->SetLowerBound(true, 0.0f); mpInputMinMoveVolume->SetUpperBound(true, 1.0f);
	mpInputMinMoveVolume->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMinMoveVolume->SetDecimals(2);

	mpInputMiddleMoveVolume = mpSet->CreateWidgetTextBox(cVector3f(57.0f, 226.0f, 0.2f), cVector2f(45.0f, 20.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMiddleMoveVolume->SetLowerBound(true, 0.0f); mpInputMiddleMoveVolume->SetUpperBound(true, 1.0f);
	mpInputMiddleMoveVolume->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMiddleMoveVolume->SetDecimals(2);

	mpInputMaxMoveVolume = mpSet->CreateWidgetTextBox(cVector3f(106.0f, 226.0f, 0.2f), cVector2f(45.0f, 20.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMaxMoveVolume->SetLowerBound(true, 0.0f); mpInputMaxMoveVolume->SetUpperBound(true, 1.0f);
	mpInputMaxMoveVolume->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxMoveVolume->SetDecimals(2);

	CreateEyecandySlider(pMoveCard, cVector3f(8.0f, 108.0f, 0.2f), fCardW - 16.0f,
						 _W("Min Vol"), _W(""), eJointFloat_MinMoveVolume,
						 0.0f, 1.0f, 0.01f, 0.01f, cColor(0.22f, 0.94f, 0.52f, 1.0f),
						 mpInputMinMoveVolume, false, true);

	CreateEyecandySlider(pMoveCard, cVector3f(8.0f, 146.0f, 0.2f), fCardW - 16.0f,
						 _W("Mid Vol"), _W(""), eJointFloat_MiddleMoveVolume,
						 0.0f, 1.0f, 0.01f, 0.5f, cColor(0.32f, 0.72f, 1.0f, 1.0f),
						 mpInputMiddleMoveVolume, false, true);

	CreateEyecandySlider(pMoveCard, cVector3f(8.0f, 184.0f, 0.2f), fCardW - 16.0f,
						 _W("Max Vol"), _W(""), eJointFloat_MaxMoveVolume,
						 0.0f, 1.0f, 0.01f, 0.8f, cColor(1.00f, 0.56f, 0.14f, 1.0f),
						 mpInputMaxMoveVolume, false, true);

	// Compact Speed & Pitch grid (spaced cleanly for taller knurled scrub wheels!)
	float fy = 266.0f;
	mpLabelMinMoveSpeed = mpSet->CreateWidgetLabel(cVector3f(8.0f, fy, 0.2f), cVector2f(fHalfW, 13.0f), _W("Min Spd"), pMoveCard);
	mpLabelMinMoveSpeed->SetDefaultFontSize(vSmallFont);
	mpLabelMaxMoveSpeed = mpSet->CreateWidgetLabel(cVector3f(82.0f, fy, 0.2f), cVector2f(fHalfW, 13.0f), _W("Max Spd"), pMoveCard);
	mpLabelMaxMoveSpeed->SetDefaultFontSize(vSmallFont);
	fy += 14.0f;
	mpInputMinMoveSpeed = mpSet->CreateWidgetTextBox(cVector3f(8.0f, fy, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.1f);
	mpInputMinMoveSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxMoveSpeed = mpSet->CreateWidgetTextBox(cVector3f(82.0f, fy, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.1f);
	mpInputMaxMoveSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));

	fy += 38.0f;
	mpLabelMinMoveFreq = mpSet->CreateWidgetLabel(cVector3f(8.0f, fy, 0.2f), cVector2f(fHalfW, 13.0f), _W("Min Freq"), pMoveCard);
	mpLabelMinMoveFreq->SetDefaultFontSize(vSmallFont);
	mpLabelMaxMoveFreq = mpSet->CreateWidgetLabel(cVector3f(82.0f, fy, 0.2f), cVector2f(fHalfW, 13.0f), _W("Max Freq"), pMoveCard);
	mpLabelMaxMoveFreq->SetDefaultFontSize(vSmallFont);
	fy += 14.0f;
	mpInputMinMoveFreq = mpSet->CreateWidgetTextBox(cVector3f(8.0f, fy, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMinMoveFreq->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxMoveFreq = mpSet->CreateWidgetTextBox(cVector3f(82.0f, fy, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.05f);
	mpInputMaxMoveFreq->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));

	fy += 38.0f;
	mpLabelMinMoveFreqSpeed = mpSet->CreateWidgetLabel(cVector3f(8.0f, fy, 0.2f), cVector2f(46.0f, 13.0f), _W("MinFS"), pMoveCard);
	mpLabelMinMoveFreqSpeed->SetDefaultFontSize(cVector2f(9.8f));
	mpLabelMiddleMoveSpeed = mpSet->CreateWidgetLabel(cVector3f(57.0f, fy, 0.2f), cVector2f(46.0f, 13.0f), _W("MidSpd"), pMoveCard);
	mpLabelMiddleMoveSpeed->SetDefaultFontSize(cVector2f(9.8f));
	mpLabelMaxMoveFreqSpeed = mpSet->CreateWidgetLabel(cVector3f(106.0f, fy, 0.2f), cVector2f(46.0f, 13.0f), _W("MaxFS"), pMoveCard);
	mpLabelMaxMoveFreqSpeed->SetDefaultFontSize(cVector2f(9.8f));
	fy += 14.0f;
	mpInputMinMoveFreqSpeed = mpSet->CreateWidgetTextBox(cVector3f(8.0f, fy, 0.2f), cVector2f(45.0f, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.1f);
	mpInputMinMoveFreqSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMiddleMoveSpeed = mpSet->CreateWidgetTextBox(cVector3f(57.0f, fy, 0.2f), cVector2f(45.0f, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.1f);
	mpInputMiddleMoveSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxMoveFreqSpeed = mpSet->CreateWidgetTextBox(cVector3f(106.0f, fy, 0.2f), cVector2f(45.0f, 21.0f), _W(""), pMoveCard, eWidgetTextBoxInputType_Numeric, 0.1f);
	mpInputMaxMoveFreqSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));

	pMoveCard->SetSize(cVector2f(fCardW, fy + 42.0f));
	fY += fy + 50.0f;

	// ---- Card 2: Min Limit Impact Sound ----
	cWidgetFrame* pMinCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 118.0f),
											  cColor(0.22f, 0.94f, 0.52f, 1.0f), _W("MIN LIMIT IMPACT"));

	mpLabelMinLimitSound = mpSet->CreateWidgetLabel(cVector3f(8.0f, 21.0f, 0.2f), cVector2f(140.0f, 13.0f), _W("Sound (.snt)"), pMinCard);
	mpLabelMinLimitSound->SetDefaultFontSize(vSmallFont);
	mpInputMinLimitSound = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 35.0f, 0.2f), cVector2f(116.0f, 22.0f), _W(""), pMinCard);
	mpInputMinLimitSound->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpButtonMinLimitSoundBrowse = mpSet->CreateWidgetButton(cVector3f(128.0f, 35.0f, 0.2f), cVector2f(24.0f, 22.0f), _W("..."), pMinCard);
	mpButtonMinLimitSoundBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseButton_OnPressed));

	mpLabelMinLimitMinSpeed = mpSet->CreateWidgetLabel(cVector3f(8.0f, 60.0f, 0.2f), cVector2f(fHalfW, 13.0f), _W("Min Spd"), pMinCard);
	mpLabelMinLimitMinSpeed->SetDefaultFontSize(vSmallFont);
	mpLabelMinLimitMaxSpeed = mpSet->CreateWidgetLabel(cVector3f(82.0f, 60.0f, 0.2f), cVector2f(fHalfW, 13.0f), _W("Max Spd"), pMinCard);
	mpLabelMinLimitMaxSpeed->SetDefaultFontSize(vSmallFont);
	mpInputMinLimitMinSpeed = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 74.0f, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMinCard, eWidgetTextBoxInputType_Numeric, 0.2f);
	mpInputMinLimitMinSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMinLimitMaxSpeed = mpSet->CreateWidgetTextBox(cVector3f(82.0f, 74.0f, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMinCard, eWidgetTextBoxInputType_Numeric, 0.2f);
	mpInputMinLimitMaxSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));

	fY += 126.0f;

	// ---- Card 3: Max Limit Impact Sound ----
	cWidgetFrame* pMaxCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 118.0f),
											  cColor(1.00f, 0.56f, 0.14f, 1.0f), _W("MAX LIMIT IMPACT"));

	mpLabelMaxLimitSound = mpSet->CreateWidgetLabel(cVector3f(8.0f, 21.0f, 0.2f), cVector2f(140.0f, 13.0f), _W("Sound (.snt)"), pMaxCard);
	mpLabelMaxLimitSound->SetDefaultFontSize(vSmallFont);
	mpInputMaxLimitSound = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 35.0f, 0.2f), cVector2f(116.0f, 22.0f), _W(""), pMaxCard);
	mpInputMaxLimitSound->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpButtonMaxLimitSoundBrowse = mpSet->CreateWidgetButton(cVector3f(128.0f, 35.0f, 0.2f), cVector2f(24.0f, 22.0f), _W("..."), pMaxCard);
	mpButtonMaxLimitSoundBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseButton_OnPressed));

	mpLabelMaxLimitMinSpeed = mpSet->CreateWidgetLabel(cVector3f(8.0f, 60.0f, 0.2f), cVector2f(fHalfW, 13.0f), _W("Min Spd"), pMaxCard);
	mpLabelMaxLimitMinSpeed->SetDefaultFontSize(vSmallFont);
	mpLabelMaxLimitMaxSpeed = mpSet->CreateWidgetLabel(cVector3f(82.0f, 60.0f, 0.2f), cVector2f(fHalfW, 13.0f), _W("Max Spd"), pMaxCard);
	mpLabelMaxLimitMaxSpeed->SetDefaultFontSize(vSmallFont);
	mpInputMaxLimitMinSpeed = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 74.0f, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMaxCard, eWidgetTextBoxInputType_Numeric, 0.2f);
	mpInputMaxLimitMinSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpInputMaxLimitMaxSpeed = mpSet->CreateWidgetTextBox(cVector3f(82.0f, 74.0f, 0.2f), cVector2f(fHalfW, 21.0f), _W(""), pMaxCard, eWidgetTextBoxInputType_Numeric, 0.2f);
	mpInputMaxLimitMaxSpeed->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));

	fY += 126.0f;

	// ---- Card 4: Break Sound ----
	cWidgetFrame* pBrkSndCard = CreateStudioCard(mpSet, apParentTab, cVector3f(fCardX, fY, 0.1f), cVector2f(fCardW, 64.0f),
												 cColor(0.96f, 0.44f, 0.28f, 1.0f), _W("BREAK SOUND"));

	mpLabelBreakSound = mpSet->CreateWidgetLabel(cVector3f(8.0f, 21.0f, 0.2f), cVector2f(140.0f, 13.0f), _W("Sound (.snt)"), pBrkSndCard);
	mpLabelBreakSound->SetDefaultFontSize(vSmallFont);
	mpInputBreakSound = mpSet->CreateWidgetTextBox(cVector3f(8.0f, 35.0f, 0.2f), cVector2f(116.0f, 22.0f), _W(""), pBrkSndCard);
	mpInputBreakSound->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(InputCallback));
	mpButtonBreakSoundBrowse = mpSet->CreateWidgetButton(cVector3f(128.0f, 35.0f, 0.2f), cVector2f(24.0f, 22.0f), _W("..."), pBrkSndCard);
	mpButtonBreakSoundBrowse->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(BrowseButton_OnPressed));
}

//----------------------------------------------------------------------------
// INPUT & BUTTON CALLBACKS
//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::InputCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	cResources* pRes = mpEditor->GetEngine()->GetResources();
	tString sFile = cString::To8Char(apWidget->GetText());
	iEditorAction* pAction = NULL;

	if(apWidget == mpCheckBoxStickyMinLimit)
	{
		pAction = mpEntity->CreateSetPropertyActionBool(eJointBool_StickyMinLimit, mpCheckBoxStickyMinLimit->IsChecked());
	}
	else if(apWidget == mpCheckBoxStickyMaxLimit)
	{
		pAction = mpEntity->CreateSetPropertyActionBool(eJointBool_StickyMaxLimit, mpCheckBoxStickyMaxLimit->IsChecked());
	}
	else if(apWidget == mpInputMoveSound)
	{
		cSoundEntityData* pSound = sFile.empty() ? NULL : pRes->GetSoundEntityManager()->CreateSoundEntity(sFile);
		if(pSound == NULL && !sFile.empty()) apWidget->SetText(_W(""));
		else pAction = mpEntity->CreateSetPropertyActionString(eJointStr_MoveSound, sFile);
	}
	else if(apWidget == mpInputMinLimitSound)
	{
		cSoundEntityData* pSound = sFile.empty() ? NULL : pRes->GetSoundEntityManager()->CreateSoundEntity(sFile);
		if(pSound == NULL && !sFile.empty()) apWidget->SetText(_W(""));
		else pAction = mpEntity->CreateSetPropertyActionString(eJointStr_MinLimitSound, sFile);
	}
	else if(apWidget == mpInputMaxLimitSound)
	{
		cSoundEntityData* pSound = sFile.empty() ? NULL : pRes->GetSoundEntityManager()->CreateSoundEntity(sFile);
		if(pSound == NULL && !sFile.empty()) apWidget->SetText(_W(""));
		else pAction = mpEntity->CreateSetPropertyActionString(eJointStr_MaxLimitSound, sFile);
	}
	else if(apWidget == mpInputMinLimitMinSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinLimitMinSpeed, mpInputMinLimitMinSpeed->GetNumericValue());
	else if(apWidget == mpInputMinLimitMaxSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinLimitMaxSpeed, mpInputMinLimitMaxSpeed->GetNumericValue());
	else if(apWidget == mpInputMaxLimitMinSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxLimitMinSpeed, mpInputMaxLimitMinSpeed->GetNumericValue());
	else if(apWidget == mpInputMaxLimitMaxSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxLimitMaxSpeed, mpInputMaxLimitMaxSpeed->GetNumericValue());
	else if(apWidget == mpInputMinMoveSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinMoveSpeed, mpInputMinMoveSpeed->GetNumericValue());
	else if(apWidget == mpInputMinMoveFreq)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinMoveFreq, mpInputMinMoveFreq->GetNumericValue());
	else if(apWidget == mpInputMinMoveFreqSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinMoveFreqSpeed, mpInputMinMoveFreqSpeed->GetNumericValue());
	else if(apWidget == mpInputMinMoveVolume)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MinMoveVolume, mpInputMinMoveVolume->GetNumericValue());
	else if(apWidget == mpInputMaxMoveSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxMoveSpeed, mpInputMaxMoveSpeed->GetNumericValue());
	else if(apWidget == mpInputMaxMoveFreq)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxMoveFreq, mpInputMaxMoveFreq->GetNumericValue());
	else if(apWidget == mpInputMaxMoveFreqSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxMoveFreqSpeed, mpInputMaxMoveFreqSpeed->GetNumericValue());
	else if(apWidget == mpInputMaxMoveVolume)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MaxMoveVolume, mpInputMaxMoveVolume->GetNumericValue());
	else if(apWidget == mpInputMiddleMoveSpeed)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MiddleMoveSpeed, mpInputMiddleMoveSpeed->GetNumericValue());
	else if(apWidget == mpInputMiddleMoveVolume)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_MiddleMoveVolume, mpInputMiddleMoveVolume->GetNumericValue());
	else if(apWidget == mpInputLimitStepCount)
		pAction = mpEntity->CreateSetPropertyActionInt(eJointInt_LimitAutoSleepNumSteps, (int)mpInputLimitStepCount->GetNumericValue());
	else if(apWidget == mpCheckBoxCollideBodies)
		pAction = mpEntity->CreateSetPropertyActionBool(eJointBool_CollideBodies, mpCheckBoxCollideBodies->IsChecked());
	else if(apWidget == mpCheckBoxBreakable)
		pAction = mpEntity->CreateSetPropertyActionBool(eJointBool_Breakable, mpCheckBoxBreakable->IsChecked());
	else if(apWidget == mpInputBreakForce)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointFloat_BreakForce, mpInputBreakForce->GetNumericValue());
	else if(apWidget == mpInputBreakSound)
	{
		cSoundEntityData* pSound = sFile.empty() ? NULL : pRes->GetSoundEntityManager()->CreateSoundEntity(sFile);
		if(pSound == NULL && !sFile.empty()) apWidget->SetText(_W(""));
		else pAction = mpEntity->CreateSetPropertyActionString(eJointStr_BreakSound, sFile);
	}
	else if(apWidget == mpInputMaxConeAngle)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointBallFloat_MaxConeAngle, mpInputMaxConeAngle->GetNumericValue());
	else if(apWidget == mpInputMaxTwistAngle)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointBallFloat_MaxTwistAngle, mpInputMaxTwistAngle->GetNumericValue());
	else if(apWidget == mpInputMinAngle)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointHingeFloat_MinAngle, mpInputMinAngle->GetNumericValue());
	else if(apWidget == mpInputMaxAngle)
		pAction = mpEntity->CreateSetPropertyActionFloat(eJointHingeFloat_MaxAngle, mpInputMaxAngle->GetNumericValue());
	else if(apWidget == mpInputMinDistance)
	{
		int prop = (mpEntity->GetJointType() == eEditorEntityJointType_Screw) ? (int)eJointScrewFloat_MinDistance : (int)eJointSliderFloat_MinDistance;
		pAction = mpEntity->CreateSetPropertyActionFloat(prop, mpInputMinDistance->GetNumericValue());
	}
	else if(apWidget == mpInputMaxDistance)
	{
		int prop = (mpEntity->GetJointType() == eEditorEntityJointType_Screw) ? (int)eJointScrewFloat_MaxDistance : (int)eJointSliderFloat_MaxDistance;
		pAction = mpEntity->CreateSetPropertyActionFloat(prop, mpInputMaxDistance->GetNumericValue());
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, InputCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == mpBtnClearParent)
	{
		mpEditor->AddAction(mpEntity->CreateSetPropertyActionInt(eJointInt_ParentID, -1));
		return true;
	}
	if(apWidget == mpBtnClearChild)
	{
		mpEditor->AddAction(mpEntity->CreateSetPropertyActionInt(eJointInt_ChildID, -1));
		return true;
	}

	if(mpCurrentBodyHighlighter)
	{
		if(mpEditMode && mpEditMode->GetCurrentEntitySelector() == mpCurrentBodyHighlighter)
			mpEditMode->SetCurrentEntitySelector(NULL);
		hplDelete(mpCurrentBodyHighlighter);
		mpCurrentBodyHighlighter = NULL;
	}

	mpCurrentBodyHighlighter = hplNew(cEntitySelectorHighlighter, (mpEditMode));
	mpCurrentBodyHighlighter->GetFilter()->SetTypeFilter(eEditorEntityType_Body, true);

	if(apWidget == mvButtons[0])
		mpCurrentBodyHighlighter->SetMouseUpCallback(this, kGuiCallback(SetParentBodyCallback));
	else if(apWidget == mvButtons[1])
		mpCurrentBodyHighlighter->SetMouseUpCallback(this, kGuiCallback(SetChildBodyCallback));

	mpEditMode->SetCurrentEntitySelector(mpCurrentBodyHighlighter);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, Button_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::BrowseButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tGuiCallbackFunc pFunc = NULL;
	if(apWidget == mpButtonMoveSoundBrowse)          pFunc = kGuiCallback(FileMoveSoundCallback);
	else if(apWidget == mpButtonBreakSoundBrowse)    pFunc = kGuiCallback(FileBreakSoundCallback);
	else if(apWidget == mpButtonMinLimitSoundBrowse) pFunc = kGuiCallback(FileMinLimitSoundCallback);
	else if(apWidget == mpButtonMaxLimitSoundBrowse) pFunc = kGuiCallback(FileMaxLimitSoundCallback);

	tWString sStartDir = msLastPath.empty() ? (mpEditor->GetWorkingDir() + _W("sounds")) : msLastPath;
	mpEditor->ShowLoadFilePicker(mvLoadedFiles, sStartDir, this, pFunc, _W("Sounds"), tWStringList(1, _W("*.snt")));
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, BrowseButton_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::SetParentBodyCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	AttachBodyToJoint(eJointInt_ParentID);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, SetParentBodyCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::SetChildBodyCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	AttachBodyToJoint(eJointInt_ChildID);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, SetChildBodyCallback);

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxJoint::AttachBodyToJoint(int alBodyType)
{
	if(mpCurrentBodyHighlighter == NULL)
		return;

	cEntityWrapperBody* pOldBody = NULL;
	cEntityWrapperBody* pOtherBody = NULL;
	if(alBodyType == eJointInt_ParentID)
	{
		pOldBody = mpEntity->GetParentBody();
		pOtherBody = mpEntity->GetChildBody();
	}
	else if(alBodyType == eJointInt_ChildID)
	{
		pOldBody = mpEntity->GetChildBody();
		pOtherBody = mpEntity->GetParentBody();
	}

	cEntityWrapperBody* pNewBody = (cEntityWrapperBody*)mpCurrentBodyHighlighter->GetPickedEntity();

	if(pOldBody == pNewBody)
	{
		hplDelete(mpCurrentBodyHighlighter);
		mpCurrentBodyHighlighter = NULL;
		mpEditMode->SetCurrentEntitySelector(NULL);
		return;
	}

	if(pNewBody != NULL && pNewBody == pOtherBody)
	{
		mpSet->CreatePopUpMessageBox(_W("Warning"), _W("Parent and child bodies must be different"), _W("Continue"), _W(""), this, NULL);
	}
	else
	{
		int lBodyID = pNewBody ? pNewBody->GetID() : -1;
		mpEditor->AddAction(mpEntity->CreateSetPropertyActionInt(alBodyType, lBodyID));
	}

	hplDelete(mpCurrentBodyHighlighter);
	mpCurrentBodyHighlighter = NULL;
	mpEditMode->SetCurrentEntitySelector(NULL);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::FileMoveSoundCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvLoadedFiles.empty())
	{
		msLastPath = cString::GetFilePathW(mvLoadedFiles.front());
		mpInputMoveSound->SetText(cString::GetFileNameW(mvLoadedFiles.front()));
		InputCallback(mpInputMoveSound, cGuiMessageData());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, FileMoveSoundCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::FileBreakSoundCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvLoadedFiles.empty())
	{
		msLastPath = cString::GetFilePathW(mvLoadedFiles.front());
		mpInputBreakSound->SetText(cString::GetFileNameW(mvLoadedFiles.front()));
		InputCallback(mpInputBreakSound, cGuiMessageData());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, FileBreakSoundCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::FileMinLimitSoundCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvLoadedFiles.empty())
	{
		msLastPath = cString::GetFilePathW(mvLoadedFiles.front());
		mpInputMinLimitSound->SetText(cString::GetFileNameW(mvLoadedFiles.front()));
		InputCallback(mpInputMinLimitSound, cGuiMessageData());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, FileMinLimitSoundCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::FileMaxLimitSoundCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && !mvLoadedFiles.empty())
	{
		msLastPath = cString::GetFilePathW(mvLoadedFiles.front());
		mpInputMaxLimitSound->SetText(cString::GetFileNameW(mvLoadedFiles.front()));
		InputCallback(mpInputMaxLimitSound, cGuiMessageData());
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxJoint, FileMaxLimitSoundCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxJoint::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput) == true)
		return true;

	iEditorAction* pAction = NULL;
	if(apInput == mpInpMoveType)
		pAction = mpEntity->CreateSetPropertyActionString(eJointStr_MoveType, cString::To8Char(mpInpMoveType->GetEnumValue(mpInpMoveType->GetValue())));

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}

//----------------------------------------------------------------------------
