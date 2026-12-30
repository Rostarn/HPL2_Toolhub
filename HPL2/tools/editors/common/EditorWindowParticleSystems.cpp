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

#include "EditorWindowParticleSystems.h"
#include "EditorEditModeParticleSystems.h"



//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cEditorWindowParticleSystems::cEditorWindowParticleSystems(cEditorEditModeParticleSystems* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
}

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

//---------------------------------------------------------------------------

void cEditorWindowParticleSystems::OnInitLayout()
{
	mpBGFrame->SetSize(cVector2f(204, 600));
	mpBGFrame->SetClipActive(false);

	auto AddSectionHeader = [&](float& afY, const tWString& asTitle, const cColor& aAccent)
	{
		cWidgetFrame* pBar = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 1.0f, 0.2f), cVector2f(3.0f, 13.0f), false, mpBGFrame);
		pBar->SetDrawBackground(true);
		pBar->SetBackGroundColor(aAccent);
		cWidgetLabel* pLbl = mpSet->CreateWidgetLabel(cVector3f(17.0f, afY, 0.2f), cVector2f(174.0f, 15.0f), asTitle, mpBGFrame);
		pLbl->SetDefaultFontSize(cVector2f(10.5f, 10.5f));
		pLbl->SetDefaultFontColor(aAccent);
		cWidgetFrame* pLine = mpSet->CreateWidgetFrame(cVector3f(10.0f, afY + 16.0f, 0.2f), cVector2f(184.0f, 1.0f), false, mpBGFrame);
		pLine->SetDrawBackground(true);
		pLine->SetBackGroundColor(cColor(aAccent.r, aAccent.g, aAccent.b, 0.28f));
		afY += 22.0f;
	};

	const cColor colViolet(0.68f, 0.50f, 0.98f, 1.0f);
	const cColor colRose  (0.94f, 0.42f, 0.64f, 1.0f);

	cVector3f vPos = cVector3f(10, 12, 0.1f);
	AddSectionHeader(vPos.y, _W("PARTICLE SYSTEM"), colViolet);

	mpInpPSFile = CreateInputFile(vPos, _W("Particle File (.ps)"), "", mpBGFrame, 134.0f);
	mpInpPSFile->SetBrowserType(eEditorResourceType_ParticleSystem);
	vPos.y += mpInpPSFile->GetSize().y + 18.0f;

	AddSectionHeader(vPos.y, _W("TINT & MULTIPLIER"), colRose);
	mpInpColor = CreateInputColorFrame(vPos, _W("Particle Color"), "", mpBGFrame);
	vPos.y += mpInpColor->GetSize().y + 16.0f;

	cWidgetLabel* pHint = mpSet->CreateWidgetLabel(vPos, cVector2f(184, 56),
		_W("Tip: Edit or build custom .ps emitters anytime in the Particle Editor tab above."), mpBGFrame);
	pHint->SetWordWrap(true);
	pHint->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	pHint->SetDefaultFontColor(cColor(0.62f, 0.70f, 0.82f, 1.0f));
}

//---------------------------------------------------------------------------

/*
bool cEditorWindowParticleSystems::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput==mpInpPSFile)
	{
		msPSFile = mpInpPSFile->GetFullPath();
	}
	else
		return iEditModeObjectCreatorWindow::WindowSpecificInputCallback(apInput);

	return true;
}
*/

//---------------------------------------------------------------------------
