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

#include "EditorWindowEditModeSidebar.h"
#include "EditorBaseClasses.h"
#include "EditorEditMode.h"

//----------------------------------------------------------------

iEditorWindowEditModeSidebar::iEditorWindowEditModeSidebar(iEditorBase* apEditor) : iEditorWindow(apEditor,"Edit Mode Sidebar")
{
	mpBottomHeroButton = NULL;
	mpBottomHeroDivider = NULL;
	mfNextButtonY = 8.0f;
}

//----------------------------------------------------------------

iEditorWindowEditModeSidebar::~iEditorWindowEditModeSidebar()
{
}

//----------------------------------------------------------------

void iEditorWindowEditModeSidebar::OnInitLayout()
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	cVector3f vPos = bModern ? cVector3f(5, 8, 0.1f) : cVector3f(3, 5, 0.1f);
	float fButtonW = bModern ? 130.0f : 25.0f;
	float fButtonH = bModern ? 30.0f : 25.0f;
	float fStepGap = bModern ? 4.0f : 2.0f;
	cVector2f vIconSize = bModern ? cVector2f(18, 18) : cVector2f(22, 22);
	eKey key = eKey_1;
	int lKeyMod = 0;
	tWString sModStrings[] = { _W("Ctrl"), _W("Shift"), _W("Alt") };

	tEditorEditModeVec& vEditModes = mpEditor->GetEditModes();
	for(int i=0;i<(int)vEditModes.size();++i)
	{
		iEditorEditMode* pEditMode = vEditModes[i];
		tString sModeName = pEditMode->GetName();
		tString sFilename = cString::ToLowerCase(cString::ReplaceCharTo(sModeName, " ", ""));
		cGuiGfxElement* pImg = mpEditor->LoadIconGfx("editmode_" + sFilename + ".tga", vIconSize);

		tWString sLabel = _W("");
		if(bModern)
		{
			if(sModeName == "Particle Systems")
				sLabel = _W("Particles");
			else
				sLabel = cString::To16Char(sModeName);
		}

		cWidgetButton* pButton = mpSet->CreateWidgetButton(vPos, cVector2f(fButtonW, fButtonH), sLabel, mpBGFrame, true);
		pButton->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_Pressed));
		mpSet->AddGlobalShortcut(lKeyMod, key, pButton, eGuiMessage_ButtonPressed);
		pButton->SetUserData(pEditMode);
		pButton->SetImage(pImg);
		if(bModern)
		{
			pButton->SetDefaultFontSize(cVector2f(12.5f));
			pButton->SetToolTipEnabled(true);
		}

		tWString sTooltip = cString::ToStringW(key-eKey_0);
		if(lKeyMod!=0)
			sTooltip = sModStrings[lKeyMod-1] + _W("+") + sTooltip;
		sTooltip = cString::To16Char(sModeName) + _W(" (") + sTooltip + _W(")");
		pButton->SetToolTip(sTooltip);

		mvEditModeButtons.push_back(pButton);

		vPos.y += fButtonH + fStepGap;

		////////////////
		// Assign key
		key = (eKey)(key+1);
		if(key==eKey_1 && lKeyMod==0)
			lKeyMod = 1;
		if(key>eKey_9)
		{
			lKeyMod = lKeyMod<<1;
			key=eKey_0;
		}
	}

	mfNextButtonY = vPos.y;
	float fSidebarW = bModern ? (fButtonW + 10.0f) : (fButtonW + 6.0f);
	SetSize(cVector2f(fSidebarW, vPos.y + 6.0f));
}

//----------------------------------------------------------------

void iEditorWindowEditModeSidebar::AddSectionSeparator(const tWString& asTitle)
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	float fPadX = bModern ? 8.0f : 3.0f;
	float fLineW = bModern ? 124.0f : 25.0f;

	mfNextButtonY += bModern ? 8.0f : 5.0f;

	cWidgetFrame* pLine = mpSet->CreateWidgetFrame(cVector3f(fPadX, mfNextButtonY, 0.2f), cVector2f(fLineW, 1.0f), false, mpBGFrame);
	pLine->SetDrawBackground(true);
	pLine->SetBackGroundColor(bModern ? mpSet->GetSkin()->GetThemeColors().mBorderStrong : cColor(0.45f, 0.45f, 0.45f, 1.0f));
	mvSectionDividers.push_back(pLine);
	mfNextButtonY += bModern ? 7.0f : 4.0f;

	if(bModern && asTitle.empty() == false)
	{
		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(8.0f, mfNextButtonY, 0.2f), cVector2f(124.0f, 14.0f), asTitle, mpBGFrame);
		pLbl->SetDefaultFontSize(cVector2f(10.5f));
		pLbl->SetDefaultFontColor(mpSet->GetSkin()->GetThemeColors().mTextMuted);
		mvSectionLabels.push_back(pLbl);
		mfNextButtonY += 17.0f;
	}

	if(mfNextButtonY + 6.0f > GetSize().y)
		SetSize(cVector2f(GetSize().x, mfNextButtonY + 6.0f));
}

//----------------------------------------------------------------

cWidgetButton* iEditorWindowEditModeSidebar::AddToolButton(const tWString& asLabel,
														   const tString& asIconFile,
														   const tWString& asTooltip,
														   void* apCallbackObject,
														   tGuiCallbackFunc apCallback,
														   bool abToggleable)
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	cVector3f vPos = bModern ? cVector3f(5.0f, mfNextButtonY, 0.1f) : cVector3f(3.0f, mfNextButtonY, 0.1f);
	float fButtonW = bModern ? 130.0f : 25.0f;
	float fButtonH = bModern ? 30.0f : 25.0f;
	float fStepGap = bModern ? 4.0f : 2.0f;
	cVector2f vIconSize = bModern ? cVector2f(18, 18) : cVector2f(22, 22);

	cGuiGfxElement* pImg = asIconFile.empty() ? NULL : mpEditor->LoadIconGfx(asIconFile, vIconSize);
	tWString sBtnText = bModern ? asLabel : _W("");

	cWidgetButton* pButton = mpSet->CreateWidgetButton(vPos, cVector2f(fButtonW, fButtonH), sBtnText, mpBGFrame, abToggleable);
	if(apCallbackObject && apCallback)
		pButton->AddCallback(eGuiMessage_ButtonPressed, apCallbackObject, apCallback);
	if(pImg)
		pButton->SetImage(pImg);
	if(bModern)
	{
		pButton->SetDefaultFontSize(cVector2f(12.5f));
		pButton->SetToolTipEnabled(true);
	}
	if(asTooltip.empty() == false)
		pButton->SetToolTip(asTooltip);

	mvToolButtons.push_back(pButton);
	mfNextButtonY += fButtonH + fStepGap;

	if(mfNextButtonY + 6.0f > GetSize().y)
		SetSize(cVector2f(GetSize().x, mfNextButtonY + 6.0f));

	return pButton;
}

//----------------------------------------------------------------

cWidgetButton* iEditorWindowEditModeSidebar::AddBottomHeroButton(const tWString& asLabel,
																 const tString& asIconFile,
																 const tWString& asTooltip,
																 const cColor& aAccentColor,
																 void* apCallbackObject,
																 tGuiCallbackFunc apCallback)
{
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	float fBtnW = bModern ? 130.0f : 25.0f;
	float fBtnH = bModern ? 48.0f : 32.0f;
	float fY = cMath::Max(mfNextButtonY + 14.0f, GetSize().y - fBtnH - 10.0f);

	mpBottomHeroDivider = mpSet->CreateWidgetFrame(cVector3f(8.0f, fY - 8.0f, 0.2f), cVector2f(bModern ? 124.0f : 25.0f, 1.0f), false, mpBGFrame);
	mpBottomHeroDivider->SetDrawBackground(true);
	mpBottomHeroDivider->SetBackGroundColor(bModern ? mpSet->GetSkin()->GetThemeColors().mBorderStrong : cColor(0.45f, 0.45f, 0.45f, 1.0f));

	cGuiGfxElement* pImg = asIconFile.empty() ? NULL : mpEditor->LoadIconGfx(asIconFile, cVector2f(20.0f, 20.0f));
	mpBottomHeroButton = mpSet->CreateWidgetButton(cVector3f(bModern ? 5.0f : 3.0f, fY, 0.2f), cVector2f(fBtnW, fBtnH), bModern ? asLabel : _W(""), mpBGFrame, false);
	if(apCallbackObject && apCallback)
		mpBottomHeroButton->AddCallback(eGuiMessage_ButtonPressed, apCallbackObject, apCallback);
	if(pImg)
		mpBottomHeroButton->SetImage(pImg);
	if(bModern)
	{
		mpBottomHeroButton->SetDefaultFontSize(cVector2f(13.5f));
		mpBottomHeroButton->SetAccentColor(aAccentColor);
		mpBottomHeroButton->SetToolTipEnabled(true);
	}
	if(asTooltip.empty() == false)
		mpBottomHeroButton->SetToolTip(asTooltip);

	OnChangeSize();
	return mpBottomHeroButton;
}

//----------------------------------------------------------------

void iEditorWindowEditModeSidebar::OnChangeSize()
{
	bool bModern = (mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	if(bModern && (!mvEditModeButtons.empty() || !mvToolButtons.empty()))
	{
		float fAvailH = GetSize().y;
		int nEdit = (int)mvEditModeButtons.size();
		int nTool = (int)mvToolButtons.size();
		int nTotalBtns = nEdit + nTool;
		bool bHasSep = !mvSectionDividers.empty();
		bool bHasHero = (mpBottomHeroButton != NULL);

		float fBtnH = 30.0f;
		float fGap  = 4.0f;
		float fSepH = bHasSep ? 32.0f : 0.0f;
		float fHeroH = bHasHero ? 48.0f : 0.0f;
		float fHeroPad = bHasHero ? 24.0f : 8.0f; // divider + bottom margin
		float fTopY = 8.0f;

		float fNeedH = fTopY + (float)nTotalBtns * (fBtnH + fGap) + fSepH + fHeroH + fHeroPad;
		if(fAvailH > 200.0f && fNeedH > fAvailH && nTotalBtns > 0)
		{
			// Gracefully compact button heights on 1280x720 or 125-150% UI scale so Play Dev stays 100% visible!
			fHeroH = bHasHero ? 38.0f : 0.0f;
			fHeroPad = bHasHero ? 16.0f : 6.0f;
			fSepH = bHasSep ? 22.0f : 0.0f;
			fTopY = 4.0f;
			float fPerBtn = (fAvailH - fTopY - fSepH - fHeroH - fHeroPad) / (float)nTotalBtns;
			fGap = (fPerBtn < 26.0f) ? 2.0f : 3.0f;
			fBtnH = cMath::Clamp(floorf(fPerBtn - fGap), 19.0f, 30.0f);
		}

		float fY = fTopY;
		float fBtnW = 130.0f;
		for(int i = 0; i < nEdit; ++i)
		{
			mvEditModeButtons[i]->SetPosition(cVector3f(5.0f, fY, 0.1f));
			mvEditModeButtons[i]->SetSize(cVector2f(fBtnW, fBtnH));
			fY += fBtnH + fGap;
		}
		if(bHasSep)
		{
			fY += (fBtnH < 25.0f) ? 3.0f : 8.0f;
			mvSectionDividers[0]->SetPosition(cVector3f(8.0f, fY, 0.2f));
			fY += (fBtnH < 25.0f) ? 4.0f : 7.0f;
			if(!mvSectionLabels.empty())
			{
				mvSectionLabels[0]->SetPosition(cVector3f(8.0f, fY, 0.2f));
				fY += (fBtnH < 25.0f) ? 14.0f : 17.0f;
			}
		}
		for(int i = 0; i < nTool; ++i)
		{
			mvToolButtons[i]->SetPosition(cVector3f(5.0f, fY, 0.1f));
			mvToolButtons[i]->SetSize(cVector2f(fBtnW, fBtnH));
			fY += fBtnH + fGap;
		}
		mfNextButtonY = fY;

		if(mpBottomHeroButton)
		{
			mpBottomHeroButton->SetSize(cVector2f(fBtnW, fHeroH));
			float fHeroY = cMath::Max(mfNextButtonY + 8.0f, fAvailH - fHeroH - 8.0f);
			mpBottomHeroButton->SetPosition(cVector3f(5.0f, fHeroY, 0.2f));
			if(mpBottomHeroDivider)
				mpBottomHeroDivider->SetPosition(cVector3f(8.0f, fHeroY - 5.0f, 0.2f));
		}
		return;
	}

	if(mpBottomHeroButton)
	{
		float fBtnH = mpBottomHeroButton->GetSize().y;
		float fY = cMath::Max(mfNextButtonY + 14.0f, GetSize().y - fBtnH - 10.0f);
		mpBottomHeroButton->SetPosition(cVector3f(mpBottomHeroButton->GetLocalPosition().x, fY, 0.2f));
		if(mpBottomHeroDivider)
			mpBottomHeroDivider->SetPosition(cVector3f(mpBottomHeroDivider->GetLocalPosition().x, fY - 8.0f, 0.2f));
	}
}

//----------------------------------------------------------------

bool iEditorWindowEditModeSidebar::Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mpEditor->CloseSidePanelLowerToolbar();
	mpEditor->SetCurrentEditMode((iEditorEditMode*)apWidget->GetUserData());
	mpEditor->SetLayoutNeedsUpdate(true);

	return true;
}
kGuiCallbackDeclaredFuncEnd(iEditorWindowEditModeSidebar, Button_Pressed);

//----------------------------------------------------------------

void iEditorWindowEditModeSidebar::OnUpdate(float afTimeStep)
{
	iEditorEditMode* pEditMode = mpEditor->GetCurrentEditMode();
	for(int i=0; i<(int)mvEditModeButtons.size(); ++i)
	{
		bool bPressed = (pEditMode==(iEditorEditMode*)mvEditModeButtons[i]->GetUserData());

		mvEditModeButtons[i]->SetPressed(bPressed, false);
	}

	if(mpSet && mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme())
	{
		const cGuiSkinThemeColors& tc = mpSet->GetSkin()->GetThemeColors();
		for(size_t i = 0; i < mvSectionDividers.size(); ++i)
			mvSectionDividers[i]->SetBackGroundColor(tc.mBorderStrong);
		for(size_t i = 0; i < mvSectionLabels.size(); ++i)
			mvSectionLabels[i]->SetDefaultFontColor(tc.mTextMuted);
		if(mpBottomHeroDivider)
			mpBottomHeroDivider->SetBackGroundColor(tc.mBorderStrong);
	}
	OnChangeSize();
}


//----------------------------------------------------------------
