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

#include "EditorWindowDecals.h"
#include "EditorEditModeDecals.h"

#include "EditorTypes.h"
#include "EditorInput.h"

//-------------------------------------------------------------------


//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

cEditorWindowDecals::cEditorWindowDecals(cEditorEditModeDecals* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
}

cEditorWindowDecals::~cEditorWindowDecals()
{
}

//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

//-------------------------------------------------------------------

//-------------------------------------------------------------------

void cEditorWindowDecals::Reset()
{
	ResetInputs();
}

//-------------------------------------------------------------------

const tString& cEditorWindowDecals::GetMaterial()
{
	msMaterial = cString::To8Char(mpInpMaterial->GetValue());
	return msMaterial;
}

//-------------------------------------------------------------------

float cEditorWindowDecals::GetAngle()
{
	if(mpInpRandomizeAngle->GetValue())
		return cMath::ToRad(cMath::RandRectf(mpInpMinAngle->GetValue(), mpInpMaxAngle->GetValue()));
	else
		return cMath::ToRad(mpInpMinAngle->GetValue());
}

//-------------------------------------------------------------------

cVector3f cEditorWindowDecals::GetSize()
{
	cVector2f vSize2D;
	cVector2f vMinSize = mpInpMinSize->GetValue();
	cVector2f vMaxSize = mpInpMaxSize->GetValue();
	if(mpInpRandomizeSize->GetValue())
	{
		vSize2D = cMath::RandRectVector2f(vMinSize, vMaxSize);
		if(mpInpUniformSize->GetValue())
		{
			float fRatio = vMinSize.x/vMinSize.y;
			vSize2D.y = vSize2D.x*fRatio; 
		}
	}
	else
		vSize2D = vMinSize;

	float fDecalDepth = mpInpCustomDepthActive->GetValue()?mpInpCustomDepth->GetValue() : cMath::Max(vSize2D.x, vSize2D.y);

	return cVector3f(vSize2D.x, fDecalDepth, vSize2D.y);
}

//-------------------------------------------------------------------

cColor cEditorWindowDecals::GetColor()
{
	return mpInpColor->GetValue();
}

//-------------------------------------------------------------------

cVector2l cEditorWindowDecals::GetSubDivisions()
{
	cVector2l vSubDivs;
	int lValue = mpInpSubDivisions->GetValue();
	return cVector2l(lValue+1);
}

//-------------------------------------------------------------------

int cEditorWindowDecals::GetCurrentSubDiv()
{
	int lCurrentSubDiv = mpInpCurrentSubDiv->GetValue();
	int lSubDivs = mpInpSubDivisions->GetValue()+1;
	lSubDivs *= lSubDivs;
	if(lCurrentSubDiv==0)
	{
		lCurrentSubDiv = cMath::RandRectl(0, lSubDivs-1);
	}
	else
		--lCurrentSubDiv;

	return lCurrentSubDiv;
}

//-------------------------------------------------------------------

void cEditorWindowDecals::UpdateRotate()
{
	if(mbRotateUpdated==false && mpInpRandomizeAngle->GetValue()==false)
		return;

	mbRotateUpdated=false;

	float fDegRotate;
	if(mpInpRandomizeAngle->GetValue())
        fDegRotate = cMath::RandRectf(mpInpMinAngle->GetValue(), mpInpMaxAngle->GetValue());
	else
		fDegRotate = mpInpMinAngle->GetValue();

	mvRotate.x = 0;
	mvRotate.z = 0;
	mvRotate.y = cMath::ToRad(fDegRotate);
}

void cEditorWindowDecals::UpdateScale()
{
	if(mbScaleUpdated==false && mpInpRandomizeSize->GetValue()==false)
		return;

	cVector2f vSize2D;
	cVector2f vMinSize = mpInpMinSize->GetValue();
	cVector2f vMaxSize = mpInpMaxSize->GetValue();
	if(mpInpRandomizeSize->GetValue())
	{
		vSize2D = cMath::RandRectVector2f(vMinSize, vMaxSize);
		if(mpInpUniformSize->GetValue())
		{
			float fRatio = vMinSize.x/vMinSize.y;
			vSize2D.y = vSize2D.x*fRatio; 
		}
	}
	else
		vSize2D = vMinSize;

	float fDecalDepth = mpInpCustomDepthActive->GetValue()?mpInpCustomDepth->GetValue() : cMath::Max(vSize2D.x, vSize2D.y);

	mvScale = cVector3f(vSize2D.x, fDecalDepth, vSize2D.y);
}

//-------------------------------------------------------------------

eDecalAffectedType cEditorWindowDecals::TranslateTypeToAffectedType(eEditorEntityType aType)
{
	switch(aType)
	{
	case eEditorEntityType_StaticObject:
		return eDecalAffectedType_StaticObject;
	case eEditorEntityType_Entity:
		return eDecalAffectedType_Entity;
	case eEditorEntityType_Primitive:
		return eDecalAffectedType_Primitive;
	}

	return eDecalAffectedType_LastEnum;
}

//-------------------------------------------------------------------
//-------------------------------------------------------------------

////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

//-------------------------------------------------------------------

void cEditorWindowDecals::OnInitLayout()
{
	//////////////////////
	// Set up layout
	mpBGFrame->SetSize(cVector2f(204, 650));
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

	const cColor colBlue (0.36f, 0.68f, 0.98f, 1.0f);
	const cColor colRose (0.94f, 0.42f, 0.64f, 1.0f);
	const cColor colAmber(0.96f, 0.68f, 0.20f, 1.0f);
	const cColor colTeal (0.18f, 0.84f, 0.72f, 1.0f);

	cVector3f vPos = cVector3f(10, 10, 0.1f);

	// ---- Section 1: Surface Target ----
	AddSectionHeader(vPos.y, _W("SURFACE TARGET"), colBlue);

	AddCreateOnSurfaceControls(true);
	mpGSurface->SetPosition(cVector3f(4.0f, vPos.y, 0.1f));
	mpInpCreateOnSurface->SetValue(true, false);
	mpInpCreateOnSurface->GetHandle()->SetEnabled(false);

	vPos.y += mpGSurface->GetSize().y + 14.0f;

	// ---- Section 2: Material & Tint ----
	AddSectionHeader(vPos.y, _W("MATERIAL & TINT"), colRose);

	mpInpMaterial = CreateInputFile(vPos, _W("Decal Material (.mat)"), "", mpBGFrame, 134.0f);
	mpInpMaterial->SetBrowserType(eEditorResourceType_Material);
	mpInpMaterial->SetInitialPath(mpEditor->GetMainLookUpDir(eDir_Decals));
	vPos.y += mpInpMaterial->GetSize().y + 10.0f;

	mpInpColor = CreateInputColorFrame(vPos, _W("Tint Color"), "", mpBGFrame);
	vPos.y += mpInpColor->GetSize().y + 16.0f;

	// ---- Section 3: Rotation & Size ----
	AddSectionHeader(vPos.y, _W("ROTATION & SIZE"), colAmber);

	mpInpRandomizeAngle = CreateInputBool(vPos, _W("Randomize Angle"), "", mpBGFrame);
	vPos.y += mpInpRandomizeAngle->GetSize().y + 6.0f;

	mpInpMinAngle = CreateInputNumber(vPos, _W("Min Angle (deg)"), "", mpBGFrame, 88.0f, 15.0f);
	mpInpMinAngle->SetLowerBound(true, 0.0f);
	mpInpMinAngle->SetUpperBound(true, 360.0f);

	mpInpMaxAngle = CreateInputNumber(vPos + cVector3f(96.0f, 0, 0), _W("Max Angle (deg)"), "", mpBGFrame, 88.0f, 15.0f);
	mpInpMaxAngle->SetLowerBound(true, 0.0f);
	mpInpMaxAngle->SetUpperBound(true, 360.0f);
	vPos.y += mpInpMinAngle->GetSize().y + 12.0f;

	mpInpRandomizeSize = CreateInputBool(vPos, _W("Randomize Size"), "", mpBGFrame);
	mpInpUniformSize = CreateInputBool(vPos + cVector3f(114.0f, 0, 0), _W("Uniform"), "", mpBGFrame);
	vPos.y += mpInpRandomizeSize->GetSize().y + 6.0f;

	tWStringList vXY;
	vXY.push_back(_W("W"));
	vXY.push_back(_W("H"));
	mpInpMinSize = CreateInputVec2(vPos, _W("Min Size (m)"), "", mpBGFrame, 72.0f, vXY, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
	mpInpMinSize->SetLowerBound(true, 0.05f);
	mpInpMinSize->SetUpperBound(true, 20.0f);
	vPos.y += mpInpMinSize->GetSize().y + 8.0f;

	mpInpMaxSize = CreateInputVec2(vPos, _W("Max Size (m)"), "", mpBGFrame, 72.0f, vXY, eEditorInputLayoutStyle_RowLabelOnTop, 0.25f);
	mpInpMaxSize->SetLowerBound(true, 0.05f);
	mpInpMaxSize->SetUpperBound(true, 20.0f);
	vPos.y += mpInpMaxSize->GetSize().y + 16.0f;

	// ---- Section 4: Depth & UV Atlas Grid ----
	AddSectionHeader(vPos.y, _W("DEPTH & UV ATLAS"), colTeal);

	mpInpCustomDepthActive = CreateInputBool(vPos, _W("Custom Projection Depth"), "", mpBGFrame);
	vPos.y += mpInpCustomDepthActive->GetSize().y + 5.0f;

	mpInpCustomDepth = CreateInputNumber(vPos, _W("Depth (m)"), "", mpBGFrame, 110.0f, 0.25f);
	mpInpCustomDepth->SetLayoutStyle(eEditorInputLayoutStyle_RowLabelOnLeft);
	mpInpCustomDepth->UpdateLayout();
	mpInpCustomDepth->SetLowerBound(true, 0.05f);
	mpInpCustomDepth->SetUpperBound(true, 10.0f);
	vPos.y += mpInpCustomDepth->GetSize().y + 12.0f;

	mpInpSubDivisions = CreateInputEnum(vPos, _W("UV Grid"), "", tWStringList(), mpBGFrame, 84.0f);
	mpInpSubDivisions->AddValue(_W("1x1"));
	mpInpSubDivisions->AddValue(_W("2x2"));
	mpInpSubDivisions->AddValue(_W("3x3"));
	mpInpSubDivisions->AddValue(_W("4x4"));

	mpInpCurrentSubDiv = CreateInputEnum(vPos + cVector3f(96.0f, 0, 0), _W("Use Tile"), "", tWStringList(), mpBGFrame, 88.0f);
	mpInpCurrentSubDiv->SetMaxShownItems(4);

	mpInpMaterial->SetValue(_W(""), false);
	mpInpMinAngle->SetValue(0, false);
	mpInpMaxAngle->SetValue(360, false);
	mpInpMinSize->SetValue(1, false);
	mpInpMaxSize->SetValue(1, false);
	mpInpCustomDepthActive->SetValue(false);
	mpInpCustomDepth->SetValue(1);
	mpInpRandomizeAngle->SetValue(false);
	mpInpRandomizeSize->SetValue(false);
	mpInpUniformSize->SetValue(true);

	mpInpColor->SetValue(1, false);
	mpInpSubDivisions->SetValue(0, true);
}

void cEditorWindowDecals::OnUpdate(float afTimeStep)
{
}

void cEditorWindowDecals::OnSetActive(bool abX)
{
	if(abX)
	{
		Reset();
	}
}

//-------------------------------------------------------------------

void cEditorWindowDecals::ResetInputs()
{
}


//-------------------------------------------------------------------

bool cEditorWindowDecals::InputCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowDecals, InputCallback);



//-------------------------------------------------------------------

bool cEditorWindowDecals::WindowSpecificInputCallback(iEditorInput* apInput)
{
	cEditorEditModeDecals* pEditMode = (cEditorEditModeDecals*)mpEditMode;

	if(apInput==mpInpRandomizeAngle)
	{
		bool bRandomizeEnabled = mpInpRandomizeAngle->GetValue();

		mpInpMaxAngle->GetHandle()->SetEnabled(bRandomizeEnabled);

		pEditMode->UpdateLocalRotation();
	}
	else if(apInput==mpInpRandomizeSize)
	{
		bool bRandomizeEnabled = mpInpRandomizeSize->GetValue();

		mpInpUniformSize->GetHandle()->SetEnabled(bRandomizeEnabled);
		mpInpMaxSize->GetHandle()->SetEnabled(bRandomizeEnabled);

		pEditMode->UpdateCreatorScale();
	}
	else if(apInput==mpInpCustomDepthActive)
	{
		mbScaleUpdated = true;
		mpInpCustomDepth->GetHandle()->SetEnabled(mpInpCustomDepthActive->GetValue());

		pEditMode->UpdateCreatorScale();
	}
	else if(apInput==mpInpMinSize)
	{
		mbScaleUpdated = true;
		cVector2f vMinSize = mpInpMinSize->GetValue();
		cVector2f vMaxSize = mpInpMaxSize->GetValue();
		if(vMinSize.x>vMaxSize.x)
		{
			if(vMinSize.y>vMaxSize.y)
				mpInpMaxSize->SetValue(vMinSize, false);
			else
				mpInpMaxSize->SetValue(cVector2f(vMinSize.x, vMaxSize.y), false);
		}
		else
		{
			if(vMinSize.y>vMaxSize.y)
				mpInpMaxSize->SetValue(cVector2f(vMaxSize.x, vMinSize.y), false);
		}

		pEditMode->UpdateCreatorScale();
	}
	else if(apInput==mpInpMaxSize)
	{
		mbScaleUpdated = true;

		cVector2f vMinSize = mpInpMinSize->GetValue();
		cVector2f vMaxSize = mpInpMaxSize->GetValue();
		if(vMinSize.x>vMaxSize.x)
		{
			if(vMinSize.y>vMaxSize.y)
				mpInpMinSize->SetValue(vMaxSize, false);
			else
				mpInpMinSize->SetValue(cVector2f(vMaxSize.x, vMinSize.y), false);
		}
		else
		{
			if(vMinSize.y>vMaxSize.y)
				mpInpMinSize->SetValue(cVector2f(vMinSize.x, vMaxSize.y), false);
		}

		pEditMode->UpdateCreatorScale();
	}
	else if(apInput==mpInpMinAngle)
	{
		mbRotateUpdated = true;
		float fMinAngle = mpInpMinAngle->GetValue();
		float fMaxAngle = mpInpMaxAngle->GetValue();
		if(fMinAngle>fMaxAngle)
			mpInpMaxAngle->SetValue(fMinAngle, false);

		pEditMode->UpdateLocalRotation();
	}
	else if(apInput==mpInpMaxAngle)
	{
		mbRotateUpdated = true;
		float fMinAngle = mpInpMinAngle->GetValue();
		float fMaxAngle = mpInpMaxAngle->GetValue();
		if(fMinAngle>fMaxAngle)
			mpInpMinAngle->SetValue(fMaxAngle, false);

		pEditMode->UpdateLocalRotation();
	}
	else if(apInput==mpInpSubDivisions)
	{
		int lValue = mpInpSubDivisions->GetValue()+1;
		int lSubDivAmount = lValue*lValue;
		mpInpCurrentSubDiv->ClearValues();
		for(int i=0;i<lSubDivAmount+1;++i)
		{
			tWString sValue;
			if(i==0)
				sValue = _W("Random");
			else
				sValue = cString::ToStringW(i-1);

			mpInpCurrentSubDiv->AddValue(sValue);
		}

		mpInpCurrentSubDiv->SetValue(0);
	}
	else if(apInput==mpInpCurrentSubDiv)
	{
		((cEditorEditModeDecals*)mpEditMode)->SetCurrentSubDiv(GetCurrentSubDiv());
	}

	mpEditMode->Reset();

	return true;
}

//-------------------------------------------------------------------
//-------------------------------------------------------------------


