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

#include "EditorWindowBillboards.h"
#include "EditorEditModeBillboards.h"

#include "EditorVar.h"


//---------------------------------------------------------------------------

/////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
/////////////////////////////////////////////////////////////////////////////

//---------------------------------------------------------------------------

cEditorWindowBillboards::cEditorWindowBillboards(cEditorEditModeBillboards* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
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

void cEditorWindowBillboards::OnInitLayout()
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

	const cColor colCyan(0.18f, 0.82f, 0.92f, 1.0f);
	const cColor colAmber(0.96f, 0.68f, 0.20f, 1.0f);

	cVector3f vPos = cVector3f(10, 12, 0.1f);
	AddSectionHeader(vPos.y, _W("BILLBOARD MATERIAL"), colCyan);

	mpInpMaterial = CreateInputFile(vPos, _W("Material (.mat)"), "", mpBGFrame, 134.0f);
	mpInpMaterial->SetBrowserType(eEditorResourceType_Material);
	vPos.y += mpInpMaterial->GetSize().y + 18.0f;

	AddSectionHeader(vPos.y, _W("COLOR & GLOW TINT"), colAmber);
	mpInpColor = CreateInputColorFrame(vPos, _W("Billboard Color"), "", mpBGFrame);
	vPos.y += mpInpColor->GetSize().y + 16.0f;

	cWidgetLabel* pHint = mpSet->CreateWidgetLabel(vPos, cVector2f(184, 56),
		_W("Tip: Place additive halo or light-shaft billboards near lamps, then link them to a PointLight in Select mode."), mpBGFrame);
	pHint->SetWordWrap(true);
	pHint->SetDefaultFontSize(cVector2f(10.2f, 10.2f));
	pHint->SetDefaultFontColor(cColor(0.62f, 0.70f, 0.82f, 1.0f));
}

//---------------------------------------------------------------------------
