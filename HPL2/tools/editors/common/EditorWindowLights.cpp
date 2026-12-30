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

#include "EditorWindowLights.h"
#include "EditorEditModeLights.h"

#include "EntityWrapperLight.h"


//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cEditorWindowLights::cEditorWindowLights(cEditorEditModeLights* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
}

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

bool cEditorWindowLights::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput==mpInpLightType)
	{
		cEditorEditModeLights* pEditMode = (cEditorEditModeLights*)mpEditMode;
		pEditMode->SetSubType(mpInpLightType->GetValue());
	}
	

	return true;
}



//---------------------------------------------------------------------------

void cEditorWindowLights::OnInitLayout()
{	
	mpBGFrame->SetSize(cVector2f(204, 240));
	mpBGFrame->SetClipActive(false);

	const cColor colAmber(0.96f, 0.68f, 0.20f, 1.0f);
	mpSelectionGroup = mpSet->CreateWidgetGroup(cVector3f(8, 12, 0.1f), cVector2f(188, 152), _W("Light Source Type"), mpBGFrame);
	mpSelectionGroup->SetAccentColor(colAmber);

	cEditorEditModeLights* pEditMode = (cEditorEditModeLights*)mpEditMode;
	mpInpLightType = CreateInputEnum(cVector3f(10, 18, 0.1f), _W("Type"), "", tWStringList(), mpSelectionGroup, 168.0f);
	for(int i=0;i<pEditMode->GetTypeNum();++i)
	{
		iEntityWrapperTypeLight* pType = (iEntityWrapperTypeLight*)pEditMode->GetType(i);
		mpInpLightType->AddValue(cString::To16Char(pType->GetXmlElementName()));
	}

	cWidgetLabel* pHint = mpSet->CreateWidgetLabel(cVector3f(10, 68, 0.1f), cVector2f(168, 72),
		_W("Point: Omnidirectional lamp\nSpot: Directional cone + shadows\nBox: Ambient room fill light"), mpSelectionGroup);
	pHint->SetWordWrap(true);
	pHint->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	pHint->SetDefaultFontColor(cColor(0.64f, 0.72f, 0.84f, 1.0f));

	mpInpLightType->SetValue(0);
}

//---------------------------------------------------------------------------
