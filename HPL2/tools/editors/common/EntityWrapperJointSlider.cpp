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

#include "EntityWrapperJointSlider.h"
#include "EntityWrapperBody.h"


//-----------------------------------------------------------------------

cEntityWrapperTypeJointSlider::cEntityWrapperTypeJointSlider() : iEntityWrapperTypeJoint(eEditorEntityJointType_Slider, "JointSlider")
{
	AddFloat(eJointSliderFloat_MinDistance, "MinDistance");
	AddFloat(eJointSliderFloat_MaxDistance, "MaxDistance");
}

iEntityWrapperData* cEntityWrapperTypeJointSlider::CreateSpecificData()
{
	return hplNew(cEntityWrapperDataJointSlider,(this));
}

//-----------------------------------------------------------------------

cEntityWrapperDataJointSlider::cEntityWrapperDataJointSlider(iEntityWrapperType* apType) : iEntityWrapperDataJoint(apType)
{
	//msName = "SliderJoint";

	//mfMinDistance = 0;
	//mfMaxDistance = 0;
}

//-----------------------------------------------------------------------
/*
void cEntityWrapperDataJointSlider::CopyFromEntity(iEntityWrapper* apEntity)
{
	cEntityWrapperDataJoint::CopyFromEntity(apEntity);
	cEntityWrapperJointSlider* pEnt = (cEntityWrapperJointSlider*)apEntity;
	
	mfMinDistance = pEnt->GetMinDistance();
	mfMaxDistance = pEnt->GetMaxDistance();
}

//-----------------------------------------------------------------------

void cEntityWrapperDataJointSlider::CopyToEntity(iEntityWrapper* apEntity)
{
	cEntityWrapperDataJoint::CopyToEntity(apEntity);
	cEntityWrapperJointSlider* pEnt = (cEntityWrapperJointSlider*)apEntity;
	
	pEnt->SetMinDistance(mfMinDistance);
	pEnt->SetMaxDistance(mfMaxDistance);
}

//-----------------------------------------------------------------------

void cEntityWrapperDataJointSlider::Load(cXmlElement* apElement)
{
	cEntityWrapperDataJoint::Load(apElement);

	mfMinDistance = apElement->GetAttributeFloat("MinDistance");
	mfMaxDistance = apElement->GetAttributeFloat("MaxDistance");
}
*/
//-----------------------------------------------------------------------

iEntityWrapper* cEntityWrapperDataJointSlider::CreateSpecificEntity()
{
	return hplNew(cEntityWrapperJointSlider,(this));
}

//-----------------------------------------------------------------------

////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEntityWrapperJointSlider::cEntityWrapperJointSlider(iEntityWrapperData* apData) : iEntityWrapperJoint(apData)
{
	mfMinDistance = 0;
	mfMaxDistance = 0;
}

//-----------------------------------------------------------------------

////////////////////////////////////////////////////////////////
// PUBLIC METHODS
////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cEntityWrapperJointSlider::SetProperty(int alPropID, const float& afX)
{
	switch(alPropID)
	{
	case eJointSliderFloat_MinDistance:
		SetMinDistance(afX);	break;
	case eJointSliderFloat_MaxDistance:
		SetMaxDistance(afX);	break;
	default:
		return iEntityWrapperJoint::SetProperty(alPropID, afX);
	}

	return true;
}

bool cEntityWrapperJointSlider::GetProperty(int alPropID, float& afX)
{
	switch(alPropID)
	{
	case eJointSliderFloat_MinDistance:
		afX = GetMinDistance();	break;
	case eJointSliderFloat_MaxDistance:
		afX = GetMaxDistance();	break;
	default:
		return iEntityWrapperJoint::GetProperty(alPropID, afX);
	}

	return true;
}

//-----------------------------------------------------------------------

void cEntityWrapperJointSlider::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions, iEditorEditMode* apEditMode, bool abIsSelected, const cColor& aHighlightCol, const cColor& aDisabledCol)
{
	iEntityWrapperJoint::Draw(apViewport, apFunctions, apEditMode, abIsSelected, aHighlightCol, aDisabledCol);

	bool bHasLimits = (fabsf(mfMinDistance) > 0.001f || fabsf(mfMaxDistance) > 0.001f);
	if(!bHasLimits && !abIsSelected)
		return;

	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
	cMatrixf mtxOrient = mmtxRotate.GetTranspose();
	cVector3f vPin = mtxOrient.GetUp();
	if(vPin.Length() < 1e-5f) vPin = cVector3f(0, 1, 0);
	vPin.Normalize();

	cVector3f vU = mtxOrient.GetRight();
	vU = vU - vPin * cMath::Vector3Dot(vU, vPin);
	if(vU.Length() < 1e-5f)
		vU = (fabsf(vPin.y) < 0.9f) ? cMath::Vector3Cross(cVector3f(0,1,0), vPin) : cMath::Vector3Cross(cVector3f(1,0,0), vPin);
	vU.Normalize();
	cVector3f vV = cMath::Vector3Cross(vPin, vU);
	vV.Normalize();

	float fMinD = bHasLimits ? mfMinDistance : -0.35f;
	float fMaxD = bHasLimits ? mfMaxDistance : 0.35f;

	cVector3f vMinPt = mvPosition + vPin * fMinD;
	cVector3f vMaxPt = mvPosition + vPin * fMaxD;

	const float fAlpha = abIsSelected ? 0.95f : 0.48f;
	const float fRodHalf = abIsSelected ? 0.015f : 0.009f;
	const cColor colRail(0.30f, 0.85f, 1.00f, fAlpha);
	const cColor colRailSoft(0.30f, 0.85f, 1.00f, abIsSelected ? 0.32f : 0.14f);
	const cColor colMin(0.22f, 0.94f, 0.52f, fAlpha);
	const cColor colMax(1.00f, 0.56f, 0.14f, fAlpha);
	const cColor colOrigin(0.96f, 0.98f, 1.00f, fAlpha);

	auto DrawQuad3D = [&](const cVector3f& p0, const cVector3f& p1, const cVector3f& p2, const cVector3f& p3, const cColor& col)
	{
		tVertexVec vQuad;
		vQuad.reserve(4);
		vQuad.push_back(cVertex(p0, col));
		vQuad.push_back(cVertex(p1, col));
		vQuad.push_back(cVertex(p2, col));
		vQuad.push_back(cVertex(p3, col));
		pGfx->DrawQuad(vQuad, col);
	};

	auto DrawThickRod = [&](const cVector3f& a, const cVector3f& b, float afHalfW, const cColor& col)
	{
		cVector3f vDir = b - a;
		if(vDir.Length() < 1e-5f) return;
		vDir.Normalize();
		cVector3f vTmp = (fabsf(vDir.y) < 0.9f) ? cVector3f(0,1,0) : cVector3f(1,0,0);
		cVector3f vS1 = cMath::Vector3Cross(vTmp, vDir); vS1.Normalize();
		cVector3f vS2 = cMath::Vector3Cross(vDir, vS1); vS2.Normalize();
		vS1 = vS1 * afHalfW;
		vS2 = vS2 * afHalfW;
		DrawQuad3D(a - vS1, a + vS1, b + vS1, b - vS1, col);
		DrawQuad3D(a - vS2, a + vS2, b + vS2, b - vS2, col);
	};

	apFunctions->SetMatrix(NULL);
	apFunctions->SetProgram(NULL);
	apFunctions->SetTextureRange(NULL, 0);
	apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);
	apFunctions->SetCullActive(false);

	// Bold 3D central travel beam + translucent travel strip
	DrawThickRod(vMinPt, vMaxPt, fRodHalf * 1.15f, colRail);
	if(abIsSelected)
	{
		cVector3f vStrip = vU * 0.042f;
		DrawQuad3D(vMinPt - vStrip, vMinPt + vStrip, vMaxPt + vStrip, vMaxPt - vStrip, colRailSoft);
	}

	// Bold Origin (0.0m) crossbar
	const float fTick = abIsSelected ? 0.095f : 0.060f;
	DrawThickRod(mvPosition - vU * fTick, mvPosition + vU * fTick, fRodHalf * 0.75f, colOrigin);
	DrawThickRod(mvPosition - vV * fTick, mvPosition + vV * fTick, fRodHalf * 0.75f, colOrigin);

	// Bold Min & Max end-stop plates + crossbars + spheres
	const float fCap = abIsSelected ? 0.125f : 0.075f;
	DrawThickRod(vMinPt - vU * fCap, vMinPt + vU * fCap, fRodHalf * 0.95f, colMin);
	DrawThickRod(vMinPt - vV * fCap, vMinPt + vV * fCap, fRodHalf * 0.95f, colMin);
	DrawThickRod(vMaxPt - vU * fCap, vMaxPt + vU * fCap, fRodHalf * 0.95f, colMax);
	DrawThickRod(vMaxPt - vV * fCap, vMaxPt + vV * fCap, fRodHalf * 0.95f, colMax);

	if(abIsSelected)
	{
		// Translucent end-stop square plates perpendicular to travel axis
		cVector3f pU = vU * (fCap * 0.72f);
		cVector3f pV = vV * (fCap * 0.72f);
		DrawQuad3D(vMinPt - pU - pV, vMinPt + pU - pV, vMinPt + pU + pV, vMinPt - pU + pV, cColor(colMin.r, colMin.g, colMin.b, 0.30f));
		DrawQuad3D(vMaxPt - pU - pV, vMaxPt + pU - pV, vMaxPt + pU + pV, vMaxPt - pU + pV, cColor(colMax.r, colMax.g, colMax.b, 0.30f));

		pGfx->DrawSphere(vMinPt, 0.032f, colMin);
		pGfx->DrawSphere(vMaxPt, 0.032f, colMax);

		// Also show bold child body travel preview if attached
		if(mpChildBody)
		{
			cVector3f vBodyPos = mpChildBody->GetPosition();
			DrawThickRod(vBodyPos + vPin * fMinD, vBodyPos + vPin * fMaxD, fRodHalf * 0.75f, cColor(0.45f, 0.88f, 1.0f, 0.55f));
		}
	}

	apFunctions->SetCullActive(true);
	apFunctions->SetDepthWrite(true);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);
}

//-----------------------------------------------------------------------
