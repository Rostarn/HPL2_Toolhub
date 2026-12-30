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

#include "ModelEditorLowerToolbar.h"

#include "ModelEditor.h"

#include "../common/EditorActionHandler.h"

#include "../common/EditorWindowViewport.h"
#include "../common/EditorGrid.h"
#include "../common/EditorActionMisc.h"

#include "ModelEditorWindowPhysicsTest.h"



//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

cModelEditorLowerToolbar::cModelEditorLowerToolbar(iEditorBase* apEditor) : iEditorWindowLowerToolbar(apEditor)
{
	mpTestWindow = NULL;
	mpButtonMultiJoint = NULL;
}

//---------------------------------------------------------------

cModelEditorLowerToolbar::~cModelEditorLowerToolbar()
{
}

//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

void cModelEditorLowerToolbar::OnInitLayout()
{
	//Set up size of window
	bool bModern = (mpSet->GetSkin() && mpSet->GetSkin()->IsModernDarkTheme());
	SetSize(cVector2f(mpEditor->GetLayoutVec2f(eLayoutVec2_ViewportAreaSize).x - 4.0f, bModern ? 74.0f : 50.0f));

	cVector3f vPos = cVector3f(6, bModern ? 8.0f : 5.0f, 0.1f);
	float fGap = bModern ? 6.0f : 10.0f;
	float fBtnYOff = bModern ? 8.0f : 0.0f;

	iWidget* pHandle = AddGridControls();
	pHandle->SetPosition(vPos);
	vPos.x += pHandle->GetSize().x + fGap;
	pHandle = AddViewportControls();
	pHandle->SetPosition(vPos + cVector3f(0, fBtnYOff, 0));
	vPos.x += pHandle->GetSize().x + fGap;
	
	cGuiGfxElement* pImg = mpEditor->LoadIconGfx("button_test.tga", cVector2f(24, 24));
	mpButtonTest = mpSet->CreateWidgetButton(vPos + cVector3f(0, fBtnYOff, 0), bModern ? cVector2f(42, 42) : cVector2f(40, 40), _W(""), mpBGFrame, true);
	mpButtonTest->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPressed));
	mpButtonTest->SetImage(pImg);
	mpButtonTest->SetToolTip(_W("Start model test"));
	mpButtonTest->SetToolTipEnabled(true);

	pHandle = mpButtonTest;
	vPos.x += pHandle->GetSize().x + fGap;

	mpButtonMultiJoint = mpSet->CreateWidgetButton(vPos + cVector3f(0, bModern ? 14.0f : 6.0f, 0), cVector2f(84, 30), _W("Multi-Joint"), mpBGFrame);
	mpButtonMultiJoint->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ButtonPressed));
	mpButtonMultiJoint->SetToolTip(_W("Auto-split mixed joint types into vanilla Amnesia entities + Level Editor Compound"));
	mpButtonMultiJoint->SetToolTipEnabled(true);
	vPos.x += mpButtonMultiJoint->GetSize().x + fGap;

	pHandle = AddLightingControls();
	pHandle->SetPosition(vPos + cVector3f(0, fBtnYOff, 0));
	vPos.x += pHandle->GetSize().x + fGap;
	pHandle = AddCameraControls();
	pHandle->SetPosition(vPos + cVector3f(0, fBtnYOff, 0));

}

//---------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// PROTECTED METHODS
//////////////////////////////////////////////////////////////////

//---------------------------------------------------------------

bool cModelEditorLowerToolbar::ButtonPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget==mpButtonTest)
	{
		bool bTestActive = mpEditor->GetFlags(eModelEditorFlag_TestWindowActive);
		mpEditor->SetFlags(eModelEditorFlag_TestWindowActive, !bTestActive);
	}
	else if(apWidget==mpButtonMultiJoint)
	{
		((cModelEditor*)mpEditor)->OpenMultiJointWindow();
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cModelEditorLowerToolbar, ButtonPressed);

//---------------------------------------------------------------

void cModelEditorLowerToolbar::OnUpdate(float afTimeStep)
{
	iEditorWindowLowerToolbar::OnUpdate(afTimeStep);

	mpButtonTest->SetPressed(mpEditor->GetFlags(eModelEditorFlag_TestWindowActive), false);
}


//---------------------------------------------------------------
