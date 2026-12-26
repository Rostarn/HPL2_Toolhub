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

#include "EntityWrapperJointHinge.h"
#include "EntityWrapperBody.h"


//-----------------------------------------------------------------------

cEntityWrapperTypeJointHinge::cEntityWrapperTypeJointHinge() : iEntityWrapperTypeJoint(eEditorEntityJointType_Hinge, "JointHinge")
{
	AddFloat(eJointHingeFloat_MinAngle, "MinAngle");
	AddFloat(eJointHingeFloat_MaxAngle, "MaxAngle");
}

iEntityWrapperData* cEntityWrapperTypeJointHinge::CreateSpecificData()
{
	return hplNew(cEntityWrapperDataJointHinge,(this));
}

//-----------------------------------------------------------------------

cEntityWrapperDataJointHinge::cEntityWrapperDataJointHinge(iEntityWrapperType* apType) : iEntityWrapperDataJoint(apType)
{
}


//-----------------------------------------------------------------------

iEntityWrapper* cEntityWrapperDataJointHinge::CreateSpecificEntity()
{
	return hplNew(cEntityWrapperJointHinge,(this));
}

////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cEntityWrapperJointHinge::cEntityWrapperJointHinge(iEntityWrapperData* apData) : iEntityWrapperJoint(apData)
{
//	mfMinAngle = 0;
//	mfMaxAngle = 0;
}

//-----------------------------------------------------------------------

////////////////////////////////////////////////////////////////
// PUBLIC METHODS
////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cEntityWrapperJointHinge::SetProperty(int alPropID, const float& afX)
{
	switch(alPropID)
	{
	case eJointHingeFloat_MinAngle:
		SetMinAngle(afX); break;
	case eJointHingeFloat_MaxAngle:
		SetMaxAngle(afX); break;
	default:
		return iEntityWrapperJoint::SetProperty(alPropID, afX);
	}
	
	return true;
}

bool cEntityWrapperJointHinge::GetProperty(int alPropID, float& afX)
{
	switch(alPropID)
	{
	case eJointHingeFloat_MinAngle:
		afX = GetMinAngle();	break;
	case eJointHingeFloat_MaxAngle:
		afX = GetMaxAngle();	break;
	default:
		return iEntityWrapperJoint::GetProperty(alPropID, afX);
	}
	
	return true;
}

//-----------------------------------------------------------------------

void cEntityWrapperJointHinge::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions, iEditorEditMode* apEditMode, bool abIsSelected, const cColor& aHighlightCol, const cColor& aDisabledCol)
{
	iEntityWrapperJoint::Draw(apViewport, apFunctions, apEditMode, abIsSelected, aHighlightCol, aDisabledCol);

	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
	cMatrixf mtxOrient = mmtxRotate.GetTranspose();
	cVector3f vPin = mtxOrient.GetUp();
	if(vPin.Length() < 1e-5f) vPin = cVector3f(0, 1, 0);
	vPin.Normalize();

	// Pick natural reference direction (toward ChildBody if attached, else local +X)
	cVector3f vRef = mtxOrient.GetRight();
	float fRadius = 0.78f;
	if(mpChildBody)
	{
		cVector3f vToChild = mpChildBody->GetPosition() - mvPosition;
		cVector3f vProj = vToChild - vPin * cMath::Vector3Dot(vToChild, vPin);
		float fProjLen = vProj.Length();
		if(fProjLen > 0.05f)
		{
			vRef = vProj / fProjLen;
			fRadius = cMath::Clamp(fProjLen * 1.15f, 0.45f, 1.85f);
		}
	}
	vRef = vRef - vPin * cMath::Vector3Dot(vRef, vPin);
	if(vRef.Length() < 1e-5f)
		vRef = (fabsf(vPin.y) < 0.9f) ? cMath::Vector3Cross(cVector3f(0,1,0), vPin) : cMath::Vector3Cross(cVector3f(1,0,0), vPin);
	vRef.Normalize();

	cVector3f vPerp = cMath::Vector3Cross(vPin, vRef);
	vPerp.Normalize();

	const float fAlpha = abIsSelected ? 0.95f : 0.48f;
	const float fFillAlpha = abIsSelected ? 0.24f : 0.10f;
	const float fRodHalf = abIsSelected ? 0.014f : 0.008f;
	const float fBandW = abIsSelected ? cMath::Clamp(fRadius * 0.065f, 0.028f, 0.065f) : cMath::Clamp(fRadius * 0.04f, 0.018f, 0.04f);

	const cColor colPin(0.28f, 0.88f, 1.0f, fAlpha);
	const cColor colZero(0.96f, 0.98f, 1.0f, fAlpha);
	const cColor colMin(0.22f, 0.94f, 0.52f, fAlpha);
	const cColor colMax(1.00f, 0.56f, 0.14f, fAlpha);
	const cColor colArc(0.36f, 0.82f, 1.00f, fAlpha);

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

	// Bold 3D Hinge pin axis rod
	DrawThickRod(mvPosition - vPin * 0.45f, mvPosition + vPin * 0.58f, fRodHalf * 1.15f, colPin);

	// Bold 0-degree rest pose spoke
	DrawThickRod(mvPosition, mvPosition + vRef * fRadius, fRodHalf * 0.85f, colZero);

	bool bHasLimits = (fabsf(mfMinAngle) > 0.01f || fabsf(mfMaxAngle) > 0.01f);
	if(bHasLimits)
	{
		float fMinRad = cMath::ToRad(mfMinAngle);
		float fMaxRad = cMath::ToRad(mfMaxAngle);
		float fSpan = fMaxRad - fMinRad;

		auto DirAt = [&](float afRad) -> cVector3f
		{
			return vRef * cosf(afRad) + vPerp * sinf(afRad);
		};

		cVector3f vMinDir = DirAt(fMinRad);
		cVector3f vMaxDir = DirAt(fMaxRad);
		cVector3f vMinEnd = mvPosition + vMinDir * fRadius;
		cVector3f vMaxEnd = mvPosition + vMaxDir * fRadius;

		// Bold Min & Max limit spokes + endpoint spheres
		DrawThickRod(mvPosition, vMinEnd, fRodHalf, colMin);
		DrawThickRod(mvPosition, vMaxEnd, fRodHalf, colMax);
		pGfx->DrawSphere(vMinEnd, abIsSelected ? 0.032f : 0.020f, colMin);
		pGfx->DrawSphere(vMaxEnd, abIsSelected ? 0.032f : 0.020f, colMax);

		// Thick solid outer arc ribbon + translucent filled sweep wedge!
		int lSteps = cMath::Clamp((int)(fabsf(mfMaxAngle - mfMinAngle) / 4.0f), 12, 72);
		float fInnerR = fRadius - fBandW;
		float fHubR = cMath::Min(0.08f, fInnerR * 0.25f);

		cVector3f vPrevOuter = mvPosition + vMinDir * fRadius;
		cVector3f vPrevInner = mvPosition + vMinDir * fInnerR;
		cVector3f vPrevHub   = mvPosition + vMinDir * fHubR;

		for(int s = 1; s <= lSteps; ++s)
		{
			float t = (float)s / (float)lSteps;
			float rad = fMinRad + fSpan * t;
			cVector3f d = DirAt(rad);
			cVector3f vOuter = mvPosition + d * fRadius;
			cVector3f vInner = mvPosition + d * fInnerR;
			cVector3f vHub   = mvPosition + d * fHubR;

			cColor colSeg = colMin * (1.0f - t) + colMax * t;
			cColor colRibbon(colSeg.r, colSeg.g, colSeg.b, fAlpha);
			cColor colWedge(colSeg.r, colSeg.g, colSeg.b, fFillAlpha);

			// Bold flat arc ribbon + vertical lip so arc reads thick from side views too!
			DrawQuad3D(vPrevInner, vPrevOuter, vOuter, vInner, colRibbon);
			cVector3f vLift = vPin * (fRodHalf * 0.9f);
			DrawQuad3D(vPrevOuter - vLift, vPrevOuter + vLift, vOuter + vLift, vOuter - vLift, colRibbon);

			// Translucent filled wedge interior
			DrawQuad3D(vPrevHub, vPrevInner, vInner, vHub, colWedge);

			vPrevOuter = vOuter;
			vPrevInner = vInner;
			vPrevHub   = vHub;
		}
	}
	else if(abIsSelected)
	{
		// Unlimited 360-degree rotary joint (Valve / Wheel): bold 3D ring ribbon
		const int lSteps = 48;
		float fRingR = fRadius * 0.78f;
		float fRingInner = fRingR - fBandW * 0.85f;
		cVector3f vPrevOuter = mvPosition + vRef * fRingR;
		cVector3f vPrevInner = mvPosition + vRef * fRingInner;
		cVector3f vLift = vPin * (fRodHalf * 0.85f);
		for(int s = 1; s <= lSteps; ++s)
		{
			float rad = ((float)s / (float)lSteps) * k2Pif;
			cVector3f d = vRef * cosf(rad) + vPerp * sinf(rad);
			cVector3f vOuter = mvPosition + d * fRingR;
			cVector3f vInner = mvPosition + d * fRingInner;
			DrawQuad3D(vPrevInner, vPrevOuter, vOuter, vInner, colArc);
			DrawQuad3D(vPrevOuter - vLift, vPrevOuter + vLift, vOuter + vLift, vOuter - vLift, colArc);
			vPrevOuter = vOuter;
			vPrevInner = vInner;
		}
	}

	apFunctions->SetCullActive(true);
	apFunctions->SetDepthWrite(true);
	apFunctions->SetBlendMode(eMaterialBlendMode_None);
}

//-----------------------------------------------------------------------
