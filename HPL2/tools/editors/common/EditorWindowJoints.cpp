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

#include "EditorWindowJoints.h"
#include "EditorEditModeJoints.h"

#include "EditorGrid.h"
#include "EntityWrapper.h"

//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

cEditorWindowJoints::cEditorWindowJoints(cEditorEditModeJoints* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
}

cEditorWindowJoints::~cEditorWindowJoints()
{
}

//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

//-------------------------------------------------------------------

void cEditorWindowJoints::Reset()
{
	ResetInputs();
}

//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

void cEditorWindowJoints::OnInitLayout()
{
	//////////////////////
	// Set up layout
	mpBGFrame->SetSize(cVector2f(204, 600));
	mpBGFrame->SetClipActive(false);

	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);
	cWidgetGroup* pGroup = mpSet->CreateWidgetGroup(cVector3f(8, 12, 0.1f), cVector2f(188, 178), _W("Physics Joint Type"), mpBGFrame);
	pGroup->SetAccentColor(colViolet);

	cEditorEditModeJoints* pEditMode = (cEditorEditModeJoints*)mpEditMode;
	mpInpJointType = CreateInputEnum(cVector3f(10, 18, 0.1f), _W("Joint Type"), "", tWStringList(), pGroup, 168.0f);
	for(int i=0;i<pEditMode->GetTypeNum();++i)
	{
		iEntityWrapperType* pType = pEditMode->GetType(i);
		mpInpJointType->AddValue(cString::To16Char(pType->GetXmlElementName()));
	}
	mpInpJointType->SetValue(0);

	cWidgetLabel* pHint = mpSet->CreateWidgetLabel(cVector3f(10, 70, 0.1f), cVector2f(168, 96),
		_W("Hinge: Swing doors & levers\nSlider: Drawers & gates\nScrew: Valves & cranks\nBall: Hanging chains & lamps"), pGroup);
	pHint->SetWordWrap(true);
	pHint->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	pHint->SetDefaultFontColor(cColor(0.64f, 0.72f, 0.84f, 1.0f));
}

//-------------------------------------------------------------------

void cEditorWindowJoints::OnSetActive(bool abX)
{
	Reset();
}

//-------------------------------------------------------------------

void cEditorWindowJoints::ResetInputs()
{
	
}

//-------------------------------------------------------------------

bool cEditorWindowJoints::WindowSpecificInputCallback(iEditorInput* apInput)
{
	cEditorEditModeJoints* pEditMode = (cEditorEditModeJoints*)mpEditMode;
	if(apInput==mpInpJointType)
		pEditMode->SetSubType(mpInpJointType->GetValue());

	return true;
}

