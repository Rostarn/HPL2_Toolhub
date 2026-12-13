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

	float fSidebarW = bModern ? (fButtonW + 10.0f) : (fButtonW + 6.0f);
	SetSize(cVector2f(fSidebarW, vPos.y + 6.0f));
}

//----------------------------------------------------------------

bool iEditorWindowEditModeSidebar::Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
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
}


//----------------------------------------------------------------
