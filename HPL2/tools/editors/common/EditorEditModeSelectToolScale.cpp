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

#include "EditorEditModeSelectToolScale.h"

#include "EditorWindowViewport.h"

#include "EditorEditModeSelect.h"
#include "EditorSelection.h"
#include "EditorWorld.h"
#include "EditorGrid.h"
#include "EditorActionSelection.h"

#include "EntityWrapper.h"
#include "EntityWrapperBodyShape.h"
#include "EntityWrapperArea.h"
#include "EntityWrapperFogArea.h"
#include "EntityWrapperLightBox.h"
#include "EntityWrapperSubMesh.h"
#include "EngineEntity.h"

#include <cmath>

//----------------------------------------------------------------------

static const cColor gvFaceAxisColors[3] = {
	cColor(0.96f, 0.28f, 0.32f, 1.0f), // X: Coral Red
	cColor(0.24f, 0.86f, 0.44f, 1.0f), // Y: Emerald Green
	cColor(0.26f, 0.58f, 0.98f, 1.0f)  // Z: Cobalt Blue
};

static cVector3f GetFaceLocalNormal(int alFace)
{
	cVector3f vN(0);
	vN.v[alFace / 2] = (alFace % 2 == 0) ? 1.0f : -1.0f;
	return vN;
}

//----------------------------------------------------------------------

cEditorEditModeSelectToolScale::cEditorEditModeSelectToolScale(cEditorEditModeSelect* apParent, cEditorSelection* apSelection)
	: cEditorEditModeSelectTool(eSelectToolMode_Scale, apParent, apSelection)
{
	for(int i=0;i<6;++i)
		mvCubeQuads[i].resize(4);

	mbPendingFaceAction = false;
	mbDraggingFace = false;
	mlHoverSurfaceFace = -1;
	mlMouseOverFace = -1;
	mlSelectedFace = -1;
	mlFaceDragAxis = 0;
	mfFaceDragStartT = 0;
	mbFaceDragCtrl = false;
	mbFaceDragShift = false;
	mbSnapVertexFound = false;

	Reset();
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::IsActive()
{
	return mpSelection->CanScale();
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::CanStartWithModifiers()
{
	return mlMouseOverFace != -1;
}

//----------------------------------------------------------------

iEntityWrapper* cEditorEditModeSelectToolScale::GetFaceScaleEntity()
{
	if(mpSelection==NULL || mpSelection->GetNumEntities()!=1)
		return NULL;

	iEntityWrapper* pEnt = mpSelection->GetEntities().front();
	if(pEnt==NULL || pEnt->CanScale()==false)
		return NULL;

	int lTypeID = pEnt->GetTypeID();
	if(lTypeID == eEditorEntityType_BodyShape)
		return pEnt;

	if(lTypeID == eEditorEntityType_Area)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)pEnt->GetType();
		if(pType && pType->IsScalable())
			return pEnt;
		return NULL;
	}

	if(lTypeID == eEditorEntityType_FogArea)
		return pEnt;

	if(lTypeID == eEditorEntityType_Light)
	{
		iEntityWrapperLight* pLight = (iEntityWrapperLight*)pEnt;
		if(pLight->GetLightType() == eEditorEntityLightType_Box)
			return pEnt;
	}

	return NULL;
}

//----------------------------------------------------------------

cMatrixf cEditorEditModeSelectToolScale::GetEntityFaceRotation(iEntityWrapper* apEnt)
{
	if(apEnt==NULL)
		return cMatrixf::Identity;

	// BoxLight is world-aligned in HPL2
	if(apEnt->GetTypeID() == eEditorEntityType_Light)
		return cMatrixf::Identity;

	return cMath::MatrixRotate(apEnt->GetRotation(), eEulerRotationOrder_XYZ);
}

//----------------------------------------------------------------

cVector3f cEditorEditModeSelectToolScale::GetEntityHalfExtents(iEntityWrapper* apEnt, const cVector3f& avScale)
{
	if(apEnt==NULL)
		return avScale * 0.5f;

	int lTypeID = apEnt->GetTypeID();
	if(lTypeID == eEditorEntityType_BodyShape)
	{
		cEntityWrapperBodyShape* pShape = (cEntityWrapperBodyShape*)apEnt;
		switch(pShape->GetShapeType())
		{
		case eEditorBodyShape_Box:
			return avScale * 0.5f;
		case eEditorBodyShape_Cylinder:
			return cVector3f(avScale.x, avScale.y * 0.5f, avScale.z);
		case eEditorBodyShape_Capsule:
			return cVector3f(avScale.x, cMath::Max(avScale.y * 0.5f, avScale.x), avScale.z);
		case eEditorBodyShape_Sphere:
			return cVector3f(avScale.x, avScale.x, avScale.x);
		default:
			return avScale * 0.5f;
		}
	}
	else if(lTypeID == eEditorEntityType_Area)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)apEnt->GetType();
		if(pType && pType->GetDrawAsSphere())
			return cVector3f(avScale.x * 0.25f);
		return avScale * 0.5f;
	}

	return avScale * 0.5f;
}

//----------------------------------------------------------------

float cEditorEditModeSelectToolScale::GetHalfExtentPerScaleUnit(iEntityWrapper* apEnt, int alAxis)
{
	if(apEnt==NULL)
		return 0.5f;

	int lTypeID = apEnt->GetTypeID();
	if(lTypeID == eEditorEntityType_BodyShape)
	{
		cEntityWrapperBodyShape* pShape = (cEntityWrapperBodyShape*)apEnt;
		switch(pShape->GetShapeType())
		{
		case eEditorBodyShape_Box:
			return 0.5f;
		case eEditorBodyShape_Cylinder:
		case eEditorBodyShape_Capsule:
			return (alAxis == 1) ? 0.5f : 1.0f;
		case eEditorBodyShape_Sphere:
			return 1.0f;
		default:
			return 0.5f;
		}
	}
	else if(lTypeID == eEditorEntityType_Area)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)apEnt->GetType();
		if(pType && pType->GetDrawAsSphere())
			return 0.25f;
		return 0.5f;
	}

	return 0.5f;
}

//----------------------------------------------------------------

cVector3f cEditorEditModeSelectToolScale::ComputeFaceScaledVector(iEntityWrapper* apEnt, const cVector3f& avStartScale, int alAxis, float afNewHalfExtent)
{
	float fRatio = GetHalfExtentPerScaleUnit(apEnt, alAxis);
	float fAxisScale = afNewHalfExtent / fRatio;
	cVector3f vNewScale = avStartScale;

	int lTypeID = apEnt->GetTypeID();
	if(lTypeID == eEditorEntityType_BodyShape)
	{
		cEntityWrapperBodyShape* pShape = (cEntityWrapperBodyShape*)apEnt;
		switch(pShape->GetShapeType())
		{
		case eEditorBodyShape_Box:
			vNewScale.v[alAxis] = fAxisScale;
			break;
		case eEditorBodyShape_Cylinder:
		case eEditorBodyShape_Capsule:
			if(alAxis == 1)
				vNewScale.y = fAxisScale;
			else
			{
				vNewScale.x = fAxisScale;
				vNewScale.z = fAxisScale;
			}
			break;
		case eEditorBodyShape_Sphere:
			vNewScale = cVector3f(fAxisScale);
			break;
		default:
			vNewScale.v[alAxis] = fAxisScale;
			break;
		}
	}
	else if(lTypeID == eEditorEntityType_Area)
	{
		cEntityWrapperTypeArea* pType = (cEntityWrapperTypeArea*)apEnt->GetType();
		if(pType && pType->GetDrawAsSphere())
			vNewScale = cVector3f(fAxisScale);
		else
			vNewScale.v[alAxis] = fAxisScale;
	}
	else
	{
		vNewScale.v[alAxis] = fAxisScale;
	}

	return vNewScale;
}

//----------------------------------------------------------------

float cEditorEditModeSelectToolScale::ComputeFaceHandleHalfSize(cCamera* apCam, const cVector3f& avFaceWorldPos)
{
	if(apCam==NULL)
		return 0.05f;

	if(apCam->GetProjectionType() == eProjectionType_Orthographic)
	{
		return cMath::Clamp(apCam->GetOrthoViewSize().x * 0.011f, 0.012f, 0.6f);
	}
	else
	{
		cVector3f vViewPos = cMath::MatrixMul(apCam->GetViewMatrix(), avFaceWorldPos);
		return cMath::Clamp(cMath::Abs(vViewPos.z) * 0.015f, 0.012f, 0.45f);
	}
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::IsFaceHiddenInOrtho(cCamera* apCam, const cVector3f& avFaceWorldNormal)
{
	if(apCam==NULL || apCam->GetProjectionType() != eProjectionType_Orthographic)
		return false;

	return cMath::Abs(cMath::Vector3Dot(avFaceWorldNormal, apCam->GetForward())) > 0.95f;
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::ComputeFaceAxisDragT(cEditorWindowViewport* apViewport, float& afOutT)
{
	if(apViewport==NULL)
		return false;

	cCamera* pCam = apViewport->GetCamera();
	if(pCam==NULL)
		return false;

	cVector3f vCamFwd = pCam->GetForward();
	cVector3f vPlaneNormal = vCamFwd - mvFaceDragNormal * cMath::Vector3Dot(vCamFwd, mvFaceDragNormal);
	if(vPlaneNormal.SqrLength() < 0.0025f)
	{
		cVector3f vCamUp = pCam->GetUp();
		vPlaneNormal = vCamUp - mvFaceDragNormal * cMath::Vector3Dot(vCamUp, mvFaceDragNormal);
		if(vPlaneNormal.SqrLength() < 0.0025f)
		{
			cVector3f vCamRight = pCam->GetRight();
			vPlaneNormal = vCamRight - mvFaceDragNormal * cMath::Vector3Dot(vCamRight, mvFaceDragNormal);
		}
	}
	if(vPlaneNormal.SqrLength() < 0.00001f)
		return false;
	vPlaneNormal.Normalize();

	cPlanef dragPlane;
	dragPlane.FromNormalPoint(vPlaneNormal, mvFaceDragOrigin);

	cVector3f vHit;
	if(cMath::CheckPlaneLineIntersection(dragPlane, mvRayStart, mvRayEnd, &vHit, NULL)==false)
		return false;

	afOutT = cMath::Vector3Dot(vHit - mvFaceDragOrigin, mvFaceDragNormal);
	return true;
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::DrawFaceQuadHighlight(cRendererCallbackFunctions* apFunctions, int alFace, const cVector3f& avHalf,
														   const cColor& aFillCol, const cColor& aLineCol, bool abDrawFill)
{
	int lAxis = alFace / 2;
	float fSign = (alFace % 2 == 0) ? 1.0f : -1.0f;
	int lU = (lAxis + 1) % 3;
	int lV = (lAxis + 2) % 3;

	cVector3f vCorners[4];
	const float fSignsU[4] = { -1.0f,  1.0f,  1.0f, -1.0f };
	const float fSignsV[4] = { -1.0f, -1.0f,  1.0f,  1.0f };

	for(int i = 0; i < 4; ++i)
	{
		vCorners[i] = 0;
		vCorners[i].v[lAxis] = fSign * avHalf.v[lAxis];
		vCorners[i].v[lU] = fSignsU[i] * avHalf.v[lU];
		vCorners[i].v[lV] = fSignsV[i] * avHalf.v[lV];
	}

	if(abDrawFill)
	{
		tVertexVec vQuad(4);
		for(int i = 0; i < 4; ++i)
			vQuad[i].pos = vCorners[i];

		apFunctions->SetBlendMode(eMaterialBlendMode_Alpha);
		apFunctions->GetLowLevelGfx()->SetCullActive(false);
		apFunctions->GetLowLevelGfx()->DrawQuad(vQuad, aFillCol);
		apFunctions->GetLowLevelGfx()->SetCullActive(true);
		apFunctions->SetBlendMode(eMaterialBlendMode_None);
	}

	for(int i = 0; i < 4; ++i)
		apFunctions->GetLowLevelGfx()->DrawLine(vCorners[i], vCorners[(i + 1) % 4], aLineCol);
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::DrawFaceCenterIcon(cRendererCallbackFunctions* apFunctions, int alFace, const cVector3f& avHalf,
														float afHandleHalf, const cColor& aCol, bool abArmed)
{
	// Drawn in entity local space around the face's exact center point:
	// 1) Target diamond reticle flat on the face plane pointing at the middle drag point
	// 2) Double-headed push/pull arrow along the face normal
	int lAxis = alFace / 2;
	float fSign = (alFace % 2 == 0) ? 1.0f : -1.0f;
	int lU = (lAxis + 1) % 3;
	int lV = (lAxis + 2) % 3;

	cVector3f vCenter(0);
	vCenter.v[lAxis] = fSign * avHalf.v[lAxis];

	cVector3f vN(0); vN.v[lAxis] = fSign;
	cVector3f vU(0); vU.v[lU] = 1.0f;
	cVector3f vV(0); vV.v[lV] = 1.0f;

	float fRingR = afHandleHalf * (abArmed ? 2.6f : 2.3f);
	float fTickIn = afHandleHalf * 1.45f;
	float fTickOut = afHandleHalf * 3.1f;

	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();

	// 1. Diamond target ring around middle point
	cVector3f vP0 = vCenter + vU * fRingR;
	cVector3f vP1 = vCenter + vV * fRingR;
	cVector3f vP2 = vCenter - vU * fRingR;
	cVector3f vP3 = vCenter - vV * fRingR;

	pGfx->DrawLine(vP0, vP1, aCol);
	pGfx->DrawLine(vP1, vP2, aCol);
	pGfx->DrawLine(vP2, vP3, aCol);
	pGfx->DrawLine(vP3, vP0, aCol);

	// 4 small crosshair ticks pointing inward to the exact center
	pGfx->DrawLine(vCenter + vU * fTickIn, vCenter + vU * fTickOut, aCol);
	pGfx->DrawLine(vCenter - vU * fTickIn, vCenter - vU * fTickOut, aCol);
	pGfx->DrawLine(vCenter + vV * fTickIn, vCenter + vV * fTickOut, aCol);
	pGfx->DrawLine(vCenter - vV * fTickIn, vCenter - vV * fTickOut, aCol);

	// 2. Double-headed push/pull arrow along the face normal
	float fArrowLen = afHandleHalf * (abArmed ? 3.8f : 3.2f);
	float fHeadLen = afHandleHalf * 1.05f;
	float fHeadW = afHandleHalf * 0.72f;

	cVector3f vTipOut = vCenter + vN * fArrowLen;
	cVector3f vTipIn  = vCenter - vN * fArrowLen;
	pGfx->DrawLine(vTipIn, vTipOut, aCol);

	// Outward arrowhead (4 barbs so it reads cleanly from any camera angle)
	cVector3f vBaseOut = vTipOut - vN * fHeadLen;
	pGfx->DrawLine(vTipOut, vBaseOut + vU * fHeadW, aCol);
	pGfx->DrawLine(vTipOut, vBaseOut - vU * fHeadW, aCol);
	pGfx->DrawLine(vTipOut, vBaseOut + vV * fHeadW, aCol);
	pGfx->DrawLine(vTipOut, vBaseOut - vV * fHeadW, aCol);

	// Inward arrowhead
	cVector3f vBaseIn = vTipIn + vN * fHeadLen;
	pGfx->DrawLine(vTipIn, vBaseIn + vU * fHeadW, aCol);
	pGfx->DrawLine(vTipIn, vBaseIn - vU * fHeadW, aCol);
	pGfx->DrawLine(vTipIn, vBaseIn + vV * fHeadW, aCol);
	pGfx->DrawLine(vTipIn, vBaseIn - vV * fHeadW, aCol);
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::DrawFaceHandleCube(cRendererCallbackFunctions* apFunctions, const cMatrixf& amtxBase,
														const cVector3f& avLocalCenter, float afHalfSize, const cColor& aCol)
{
	tVertexVec vQuads[6];
	for(int i = 0; i < 6; ++i) vQuads[i].resize(4);

	float h = afHalfSize;
	vQuads[0][0].pos = cVector3f( h,-h, h); vQuads[0][1].pos = cVector3f( h, h, h); vQuads[0][2].pos = cVector3f( h, h,-h); vQuads[0][3].pos = cVector3f( h,-h,-h);
	vQuads[1][0].pos = cVector3f(-h, h, h); vQuads[1][1].pos = cVector3f(-h,-h, h); vQuads[1][2].pos = cVector3f(-h,-h,-h); vQuads[1][3].pos = cVector3f(-h, h,-h);
	vQuads[2][0].pos = cVector3f( h, h,-h); vQuads[2][1].pos = cVector3f(-h, h,-h); vQuads[2][2].pos = cVector3f(-h,-h,-h); vQuads[2][3].pos = cVector3f( h,-h,-h);
	vQuads[3][0].pos = cVector3f( h, h, h); vQuads[3][1].pos = cVector3f( h,-h, h); vQuads[3][2].pos = cVector3f(-h,-h, h); vQuads[3][3].pos = cVector3f(-h, h, h);
	vQuads[4][0].pos = cVector3f( h, h,-h); vQuads[4][1].pos = cVector3f( h, h, h); vQuads[4][2].pos = cVector3f(-h, h, h); vQuads[4][3].pos = cVector3f(-h, h,-h);
	vQuads[5][0].pos = cVector3f( h,-h, h); vQuads[5][1].pos = cVector3f( h,-h,-h); vQuads[5][2].pos = cVector3f(-h,-h,-h); vQuads[5][3].pos = cVector3f(-h,-h, h);

	cMatrixf mtxHandle = cMath::MatrixMul(amtxBase, cMath::MatrixTranslate(avLocalCenter));
	apFunctions->SetMatrix(&mtxHandle);

	for(int j = 0; j < 6; ++j)
		apFunctions->GetLowLevelGfx()->DrawQuad(vQuads[j], aCol);

	// Crisp dark outline so handles pop against bright and dark backgrounds alike
	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(cVector3f(-h), cVector3f(h), cColor(0.06f, 0.08f, 0.12f, 1.0f));
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::DrawAxes(cEditorWindowViewport* apViewport, cRendererCallbackFunctions *apFunctions, float afAxisLength)
{
	float fHalfSide = 0.05f*afAxisLength;

	mvCubeQuads[0][0].pos = cVector3f(fHalfSide,-fHalfSide,fHalfSide);
	mvCubeQuads[0][1].pos = cVector3f(fHalfSide,fHalfSide,fHalfSide);
	mvCubeQuads[0][2].pos = cVector3f(fHalfSide,fHalfSide,-fHalfSide);
	mvCubeQuads[0][3].pos = cVector3f(fHalfSide,-fHalfSide,-fHalfSide);

	mvCubeQuads[1][0].pos = cVector3f(-fHalfSide,fHalfSide,fHalfSide);
	mvCubeQuads[1][1].pos = cVector3f(-fHalfSide,-fHalfSide,fHalfSide);
	mvCubeQuads[1][2].pos = cVector3f(-fHalfSide,-fHalfSide,-fHalfSide);
	mvCubeQuads[1][3].pos = cVector3f(-fHalfSide,fHalfSide,-fHalfSide);

	mvCubeQuads[2][0].pos = cVector3f(fHalfSide,fHalfSide,-fHalfSide);
	mvCubeQuads[2][1].pos = cVector3f(-fHalfSide,fHalfSide,-fHalfSide);
	mvCubeQuads[2][2].pos = cVector3f(-fHalfSide,-fHalfSide,-fHalfSide);
	mvCubeQuads[2][3].pos = cVector3f(fHalfSide,-fHalfSide,-fHalfSide);

	mvCubeQuads[3][0].pos = cVector3f(fHalfSide,fHalfSide,fHalfSide);
	mvCubeQuads[3][1].pos = cVector3f(fHalfSide,-fHalfSide,fHalfSide);
	mvCubeQuads[3][2].pos = cVector3f(-fHalfSide,-fHalfSide,fHalfSide);
	mvCubeQuads[3][3].pos = cVector3f(-fHalfSide,fHalfSide,fHalfSide);

	mvCubeQuads[4][0].pos = cVector3f(fHalfSide,fHalfSide,-fHalfSide);
	mvCubeQuads[4][1].pos = cVector3f(fHalfSide,fHalfSide,fHalfSide);
	mvCubeQuads[4][2].pos = cVector3f(-fHalfSide,fHalfSide,fHalfSide);
	mvCubeQuads[4][3].pos = cVector3f(-fHalfSide,fHalfSide,-fHalfSide);

	mvCubeQuads[5][0].pos = cVector3f(fHalfSide,-fHalfSide,fHalfSide);
	mvCubeQuads[5][1].pos = cVector3f(fHalfSide,-fHalfSide,-fHalfSide);
	mvCubeQuads[5][2].pos = cVector3f(-fHalfSide,-fHalfSide,-fHalfSide);
	mvCubeQuads[5][3].pos = cVector3f(-fHalfSide,-fHalfSide,fHalfSide);


	cMatrixf mtxTransform = cMath::MatrixMul(cMath::MatrixTranslate(mpSelection->GetCenterTranslation()),
											 cMath::MatrixRotate(mpSelection->GetCenterRotation(),eEulerRotationOrder_XYZ));

	apFunctions->SetMatrix(&mtxTransform);

	cVector3f vAxes[3];
	vAxes[0] = cVector3f(afAxisLength + mvAxisAddedLength.x,0,0);
	vAxes[1] = cVector3f(0,afAxisLength + mvAxisAddedLength.y,0);
	vAxes[2] = cVector3f(0,0,afAxisLength + mvAxisAddedLength.z);

	cColor col[3];

	for(int i=eSelectToolAxis_X; i<eSelectToolAxis_LastEnum; ++i)
	{
		col[i] = mvAxisSelected[i]?mColorSelected:(mvAxisMouseOver[i]?mColorMouseOver:mvAxisColor[i]);
		apFunctions->GetLowLevelGfx()->DrawLine(0, vAxes[i], col[i]);

		for(int j=0; j<6;++j)
			apFunctions->GetLowLevelGfx()->DrawQuad(mvCubeQuads[j],col[0] + col[1] + col[2]);
	}
	
	float fCubeCenterOffset = 0.05f*afAxisLength;
	cMatrixf mtxTranslate[3];
	mtxTranslate[0] = cMath::MatrixMul(mtxTransform,cMath::MatrixTranslate(vAxes[0] - cVector3f(fCubeCenterOffset,0,0)));
	mtxTranslate[1] = cMath::MatrixMul(mtxTransform,cMath::MatrixTranslate(vAxes[1] - cVector3f(0,fCubeCenterOffset,0)));
	mtxTranslate[2] = cMath::MatrixMul(mtxTransform,cMath::MatrixTranslate(vAxes[2] - cVector3f(0,0,fCubeCenterOffset)));

	for(int i=0;i<3;++i)
	{
		apFunctions->SetMatrix(&mtxTranslate[i]);
		for(int j=0; j<6;++j)
			apFunctions->GetLowLevelGfx()->DrawQuad(mvCubeQuads[j],col[i]);
	}

	//////////////////////////////////////////////////////////////////////////
	// Face Scaling Handles (Shapes, Areas, FogAreas, BoxLights)
	iEntityWrapper* pFaceEnt = GetFaceScaleEntity();
	if(pFaceEnt && apViewport)
	{
		cCamera* pCam = apViewport->GetCamera();
		cMatrixf mtxRot = GetEntityFaceRotation(pFaceEnt);
		cMatrixf mtxFaceBase = cMath::MatrixMul(cMath::MatrixTranslate(pFaceEnt->GetPosition()), mtxRot);
		cVector3f vHalf = GetEntityHalfExtents(pFaceEnt, pFaceEnt->GetScale());

		// First pass: draw translucent face highlight quads & anchor outlines in entity local space
		apFunctions->SetMatrix(&mtxFaceBase);
		for(int f = 0; f < 6; ++f)
		{
			cVector3f vLocalN = GetFaceLocalNormal(f);
			cVector3f vWorldN = cMath::MatrixMul(mtxRot, vLocalN);
			if(IsFaceHiddenInOrtho(pCam, vWorldN))
				continue;

			int lAxis = f / 2;
			const cColor& baseCol = gvFaceAxisColors[lAxis];

			bool bIsDragged = (mbDraggingFace && mlSelectedFace == f);
			bool bIsMirrorDragged = (mbDraggingFace && mbFaceDragCtrl && mlSelectedFace == (f ^ 1));
			bool bIsAnchorFace = (mbDraggingFace && !mbFaceDragCtrl && mlSelectedFace == (f ^ 1));
			bool bIsHandleHovered = (!mbDraggingFace && mlMouseOverFace == f);
			bool bIsSurfaceHovered = (!mbDraggingFace && mlHoverSurfaceFace == f);

			cVector3f vLocalCenter = vLocalN * vHalf.v[lAxis];
			cVector3f vWorldCenter = cMath::MatrixMul(mtxFaceBase, vLocalCenter);
			float fHandleHalf = ComputeFaceHandleHalfSize(pCam, vWorldCenter);

			if(bIsDragged)
			{
				cColor fillCol(baseCol.r, baseCol.g, baseCol.b, 0.24f);
				cColor lineCol(1.0f, 0.92f, 0.35f, 1.0f);
				DrawFaceQuadHighlight(apFunctions, f, vHalf, fillCol, lineCol, true);
				DrawFaceCenterIcon(apFunctions, f, vHalf, fHandleHalf, lineCol, true);

				if(mbFaceDragCtrl)
				{
					// Draw symmetry centerline between both faces
					apFunctions->GetLowLevelGfx()->DrawLine(vLocalCenter * -1.0f, vLocalCenter, cColor(0.35f, 0.85f, 1.0f, 1.0f));
				}
			}
			else if(bIsMirrorDragged)
			{
				cColor fillCol(0.25f, 0.78f, 1.0f, 0.20f);
				cColor lineCol(0.35f, 0.85f, 1.0f, 1.0f);
				DrawFaceQuadHighlight(apFunctions, f, vHalf, fillCol, lineCol, true);
				DrawFaceCenterIcon(apFunctions, f, vHalf, fHandleHalf, lineCol, false);
			}
			else if(bIsAnchorFace)
			{
				// Subtle outline showing opposite face staying put
				DrawFaceQuadHighlight(apFunctions, f, vHalf, cColor(0), cColor(0.85f, 0.88f, 0.95f, 0.85f), false);
			}
			else if(bIsHandleHovered)
			{
				cColor fillCol(baseCol.r, baseCol.g, baseCol.b, 0.16f);
				cColor lineCol(1.0f, 0.88f, 0.30f, 1.0f);
				DrawFaceQuadHighlight(apFunctions, f, vHalf, fillCol, lineCol, true);
				DrawFaceCenterIcon(apFunctions, f, vHalf, fHandleHalf, lineCol, true);
			}
			else if(bIsSurfaceHovered)
			{
				// Cursor hovering anywhere on this face: highlight face & show middle drag point icon!
				cColor fillCol(baseCol.r, baseCol.g, baseCol.b, 0.10f);
				cColor lineCol(baseCol.r, baseCol.g, baseCol.b, 0.85f);
				cColor iconCol(1.0f, 0.92f, 0.45f, 1.0f);
				DrawFaceQuadHighlight(apFunctions, f, vHalf, fillCol, lineCol, true);
				DrawFaceCenterIcon(apFunctions, f, vHalf, fHandleHalf, iconCol, false);
			}
		}

		// Second pass: draw the 6 face handle cubes
		for(int f = 0; f < 6; ++f)
		{
			cVector3f vLocalN = GetFaceLocalNormal(f);
			cVector3f vWorldN = cMath::MatrixMul(mtxRot, vLocalN);
			if(IsFaceHiddenInOrtho(pCam, vWorldN))
				continue;

			int lAxis = f / 2;
			cVector3f vLocalCenter = vLocalN * vHalf.v[lAxis];
			cVector3f vWorldCenter = cMath::MatrixMul(mtxFaceBase, vLocalCenter);
			float fHandleHalf = ComputeFaceHandleHalfSize(pCam, vWorldCenter);

			bool bIsDragged = (mbDraggingFace && mlSelectedFace == f);
			bool bIsMirrorDragged = (mbDraggingFace && mbFaceDragCtrl && mlSelectedFace == (f ^ 1));
			bool bIsHovered = (!mbDraggingFace && mlMouseOverFace == f);
			bool bIsSurfaceHovered = (!mbDraggingFace && mlHoverSurfaceFace == f);

			cColor handleCol = gvFaceAxisColors[lAxis];
			if(bIsDragged)
			{
				handleCol = cColor(1.0f, 0.95f, 0.45f, 1.0f);
				fHandleHalf *= 1.25f;
			}
			else if(bIsMirrorDragged)
			{
				handleCol = cColor(0.35f, 0.85f, 1.0f, 1.0f);
				fHandleHalf *= 1.15f;
			}
			else if(bIsHovered)
			{
				handleCol = cColor(1.0f, 0.86f, 0.24f, 1.0f);
				fHandleHalf *= 1.25f;
			}
			else if(bIsSurfaceHovered)
			{
				handleCol = cColor(1.0f, 0.90f, 0.40f, 1.0f);
				fHandleHalf *= 1.12f;
			}

			DrawFaceHandleCube(apFunctions, mtxFaceBase, vLocalCenter, fHandleHalf, handleCol);
		}

		// Third pass: Shift Vertex Snap visual marker & alignment guide line
		if(mbDraggingFace && mbSnapVertexFound && mlSelectedFace != -1)
		{
			int lAxis = mlSelectedFace / 2;
			cVector3f vFaceWorld = cMath::MatrixMul(mtxFaceBase, GetFaceLocalNormal(mlSelectedFace) * vHalf.v[lAxis]);
			DrawVertexSnapMarker(apViewport, apFunctions, vFaceWorld, mvSnapVertexPos);
		}
	}

	apFunctions->SetMatrix(NULL);
}

//----------------------------------------------------------------

cMatrixf& cEditorEditModeSelectToolScale::GetTransformMatrix()
{
	mmtxTransformMatrix = cMath::MatrixMul(cMath::MatrixRotate(mpSelection->GetCenterRotation()*-1,eEulerRotationOrder_ZYX),
										   cMath::MatrixTranslate(mpSelection->GetCenterTranslation()*-1));
	return mmtxTransformMatrix;
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::OnEditorUpdate()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();

	// Live-update when pressing/releasing Ctrl or Shift while dragging a face, even if the mouse is still
	if(pEditor->GetFlags(eEditorFlag_Editing) && mbDraggingFace)
	{
		cInput* pInput = pEditor->GetEngine()->GetInput();
		int lMods = pInput->GetKeyboard()->GetModifier();
		bool bCtrl = (lMods & eKeyModifier_Ctrl) != 0;
		bool bShift = (lMods & eKeyModifier_Shift) != 0;

		if(pEditor->GetFlags(eEditorFlag_MouseMoved) || bCtrl != mbFaceDragCtrl || bShift != mbFaceDragShift)
		{
			cEditorWindowViewport* pViewport = pEditor->GetFocusedViewport();
			if(pViewport)
			{
				mvRayStart = pViewport->GetUnprojectedStart();
				mvRayEnd = mvRayStart + pViewport->GetUnprojectedDir() * pViewport->GetRayEndDistance();
			}
			UpdateTransformation();
		}
		return;
	}

	cEditorEditModeSelectTool::OnEditorUpdate();
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::OnViewportMouseDown(int alButtons)
{
	if((alButtons & eGuiMouseButton_Left) == 0)
		return false;

	// Prioritize face handle drag when hovering over a shape/area face handle
	if(mlMouseOverFace != -1)
	{
		iEntityWrapper* pEnt = GetFaceScaleEntity();
		cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
		if(pEnt && pViewport)
		{
			iEditorBase* pEditor = mpEditMode->GetEditor();
			pEditor->SetFlags(eEditorFlag_Editing, true);

			mvRayStart = pViewport->GetUnprojectedStart();
			mvRayEnd = mvRayStart + pViewport->GetUnprojectedDir() * pViewport->GetRayEndDistance();

			mlSelectedFace = mlMouseOverFace;
			mlFaceDragAxis = mlSelectedFace / 2;
			mbDraggingFace = true;
			mbPendingFaceAction = false;
			mbSnapVertexFound = false;

			mvFaceStartPos = pEnt->GetPosition();
			mvFaceStartScale = pEnt->GetScale();
			mvFaceCurrentPos = mvFaceStartPos;
			mvFaceCurrentScale = mvFaceStartScale;

			cMatrixf mtxRot = GetEntityFaceRotation(pEnt);
			cVector3f vHalf = GetEntityHalfExtents(pEnt, mvFaceStartScale);
			cVector3f vLocalN = GetFaceLocalNormal(mlSelectedFace);
			mvFaceDragNormal = cMath::MatrixMul(mtxRot, vLocalN);
			mvFaceDragNormal.Normalize();
			mvFaceDragOrigin = mvFaceStartPos + mvFaceDragNormal * vHalf.v[mlFaceDragAxis];

			mfFaceDragStartT = 0.0f;
			ComputeFaceAxisDragT(pViewport, mfFaceDragStartT);

			cInput* pInput = pEditor->GetEngine()->GetInput();
			int lMods = pInput->GetKeyboard()->GetModifier();
			mbFaceDragCtrl = (lMods & eKeyModifier_Ctrl) != 0;
			mbFaceDragShift = (lMods & eKeyModifier_Shift) != 0;

			return true;
		}
	}

	return cEditorEditModeSelectTool::OnViewportMouseDown(alButtons);
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolScale::OnViewportMouseUp(int alButtons)
{
	bool bWasDraggingFace = mbDraggingFace;
	bool bRet = cEditorEditModeSelectTool::OnViewportMouseUp(alButtons);
	if(bRet && bWasDraggingFace)
		mbPendingFaceAction = true;

	return bRet;
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolScale::UpdateTransformation()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();

	/////////////////////////////////////////////////////////////
	// Face Scaling Drag (Opposite side fixed; Ctrl: both sides; Shift: vertex snap)
	if(mbDraggingFace)
	{
		iEntityWrapper* pEnt = GetFaceScaleEntity();
		cEditorWindowViewport* pViewport = pEditor->GetFocusedViewport();
		if(pEnt==NULL || pViewport==NULL || mlSelectedFace==-1)
			return;

		cInput* pInput = pEditor->GetEngine()->GetInput();
		int lMods = pInput->GetKeyboard()->GetModifier();
		mbFaceDragCtrl = (lMods & eKeyModifier_Ctrl) != 0;
		mbFaceDragShift = (lMods & eKeyModifier_Shift) != 0;

		float fDelta = 0.0f;
		mbSnapVertexFound = false;

		if(mbFaceDragShift)
		{
			cVector3f vSnapVert;
			if(FindNearestMeshVertex(pViewport, &mpSelection->GetEntities(), vSnapVert))
			{
				mbSnapVertexFound = true;
				mvSnapVertexPos = vSnapVert;
				fDelta = cMath::Vector3Dot(vSnapVert - mvFaceDragOrigin, mvFaceDragNormal);
			}
		}

		if(mbSnapVertexFound==false)
		{
			float fCurT = mfFaceDragStartT;
			if(ComputeFaceAxisDragT(pViewport, fCurT)==false)
				return;

			fDelta = fCurT - mfFaceDragStartT;

			if(mbFaceDragShift==false && pEditor->GetGrid()->GetSnapToGrid())
			{
				float fSnap = pEditor->GetGrid()->GetSnapSeparation();
				if(fSnap > 0.0001f)
					fDelta = floorf(fDelta / fSnap + 0.5f) * fSnap;
			}
		}

		cVector3f vStartHalf = GetEntityHalfExtents(pEnt, mvFaceStartScale);
		float fStartHalf = vStartHalf.v[mlFaceDragAxis];

		bool bIsCapsule = (pEnt->GetTypeID() == eEditorEntityType_BodyShape &&
						   ((cEntityWrapperBodyShape*)pEnt)->GetShapeType() == eEditorBodyShape_Capsule);
		float fMinHalf = (bIsCapsule && mlFaceDragAxis == 1) ? cMath::Max(0.01f, mvFaceStartScale.x) : 0.01f;

		cVector3f vNewPos = mvFaceStartPos;
		float fNewHalf = fStartHalf;

		if(mbFaceDragCtrl)
		{
			// Ctrl held: symmetric scaling — center stays fixed, both faces grow/shrink equally
			fNewHalf = cMath::Max(fMinHalf, fStartHalf + fDelta);
			vNewPos = mvFaceStartPos;
		}
		else
		{
			// Default: single-face scaling — opposite face stays locked in place
			float fNewSpan = cMath::Max(fMinHalf * 2.0f, fStartHalf * 2.0f + fDelta);
			fNewHalf = fNewSpan * 0.5f;
			float fCenterShift = fNewHalf - fStartHalf;
			vNewPos = mvFaceStartPos + mvFaceDragNormal * fCenterShift;
		}

		cVector3f vNewScale = ComputeFaceScaledVector(pEnt, mvFaceStartScale, mlFaceDragAxis, fNewHalf);

		mvFaceCurrentPos = vNewPos;
		mvFaceCurrentScale = vNewScale;

		pEnt->SetAbsPosition(vNewPos);
		pEnt->SetAbsScale(vNewScale, mlFaceDragAxis);
		pEnt->UpdateEntity();
		mpSelection->UpdateCenter();

		pEditor->SetLayoutNeedsUpdate(true);
		return;
	}

	/////////////////////////////////////////////////////////////
	// Standard 3-axis Scale Gizmo
	if(pEditor->GetFlags(eEditorFlag_MouseMoved)==false)
		return;

	float fScaleAmount = 0;

	cEditorWindowViewport* pViewport = pEditor->GetFocusedViewport();
	cVector2f vMousePos = pViewport->GetMouseViewportPosition();
	vMousePos.y = pViewport->GetGuiViewportSize().y - vMousePos.y;

	cVector3f vDisplacement = (vMousePos - mvOldMousePos);
	vDisplacement.z = 0;
	vDisplacement = vDisplacement * 0.05f;

	fScaleAmount = cMath::Vector3Dot(vDisplacement,mvScreenSpaceAxis);

	for(int i=0;i<3;++i)
	{
		if(mvAxisSelected[i])
		{
			vDisplacement.v[i] = fScaleAmount;
		}
		else
		{
			vDisplacement.v[i] = 0;
		}
		mvAxisAddedLength.v[i] = vDisplacement.v[i];
	}

	mpSelection->SetRelativeScale(vDisplacement,mpEditMode->GetEditor()->GetGrid()->GetSnapToGrid());

	mvEditVectorEnd = mvEditVectorStart + vDisplacement;

	pEditor->SetLayoutNeedsUpdate(true);
}

//----------------------------------------------------------------------

void cEditorEditModeSelectToolScale::CheckMouseOverAxis()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();
	cEditorWindowViewport* pViewport = pEditor->GetFocusedViewport();

	mlHoverSurfaceFace = -1;
	mlMouseOverFace = -1;

	/////////////////////////////////////////////////////////////////
	// Test Face Scaling Handles first (closest intersected handle wins)
	// Also test hovering anywhere over a face surface to show the middle drag icon
	iEntityWrapper* pFaceEnt = GetFaceScaleEntity();
	if(pFaceEnt && pViewport)
	{
		cCamera* pCam = pViewport->GetCamera();
		cMatrixf mtxRot = GetEntityFaceRotation(pFaceEnt);
		cMatrixf mtxEntRT = cMath::MatrixMul(cMath::MatrixTranslate(pFaceEnt->GetPosition()), mtxRot);
		cMatrixf mtxInvEntRT = cMath::MatrixInverse(mtxEntRT);

		cVector3f vLocalRayStart = cMath::MatrixMul(mtxInvEntRT, mvRayStart);
		cVector3f vLocalRayEnd = cMath::MatrixMul(mtxInvEntRT, mvRayEnd);
		cVector3f vLocalRayDir = vLocalRayEnd - vLocalRayStart;
		cVector3f vHalf = GetEntityHalfExtents(pFaceEnt, pFaceEnt->GetScale());

		float fBestHandleDistSq = 1e30f;
		float fBestSurfaceT = 1e30f;

		for(int f = 0; f < 6; ++f)
		{
			cVector3f vLocalN = GetFaceLocalNormal(f);
			cVector3f vWorldN = cMath::MatrixMul(mtxRot, vLocalN);
			if(IsFaceHiddenInOrtho(pCam, vWorldN))
				continue;

			int lAxis = f / 2;
			float fSign = (f % 2 == 0) ? 1.0f : -1.0f;
			cVector3f vLocalCenter = vLocalN * vHalf.v[lAxis];
			cVector3f vWorldCenter = cMath::MatrixMul(mtxEntRT, vLocalCenter);
			float fPickHalf = ComputeFaceHandleHalfSize(pCam, vWorldCenter) * 1.65f;

			// 1. Center handle cube hit test
			cVector3f vHitPos;
			if(cMath::CheckAABBLineIntersection(vLocalCenter - cVector3f(fPickHalf),
												vLocalCenter + cVector3f(fPickHalf),
												vLocalRayStart, vLocalRayEnd, &vHitPos, NULL))
			{
				float fDistSq = cMath::Vector3DistSqr(vLocalRayStart, vHitPos);
				if(fDistSq < fBestHandleDistSq)
				{
					fBestHandleDistSq = fDistSq;
					mlMouseOverFace = f;
				}
			}

			// 2. Full face surface hover test (to show the middle drag icon!)
			float fDenom = vLocalRayDir.v[lAxis];
			if(cMath::Abs(fDenom) > 0.00001f)
			{
				float fPlaneVal = fSign * vHalf.v[lAxis];
				float fT = (fPlaneVal - vLocalRayStart.v[lAxis]) / fDenom;
				if(fT >= 0.0f && fT <= 1.0f && fT < fBestSurfaceT)
				{
					cVector3f vPlaneHit = vLocalRayStart + vLocalRayDir * fT;
					int lU = (lAxis + 1) % 3;
					int lV = (lAxis + 2) % 3;
					if(cMath::Abs(vPlaneHit.v[lU]) <= vHalf.v[lU] && cMath::Abs(vPlaneHit.v[lV]) <= vHalf.v[lV])
					{
						fBestSurfaceT = fT;
						mlHoverSurfaceFace = f;
					}
				}
			}
		}

		if(mlMouseOverFace != -1)
			mlHoverSurfaceFace = mlMouseOverFace;
	}

	if(mlMouseOverFace != -1)
	{
		for(int i=eSelectToolAxis_X; i<eSelectToolAxis_LastEnum; ++i)
			mvAxisMouseOver[i] = false;
		return;
	}

	/////////////////////////////////////////////////////////////////
	// Standard 3-axis Scale Gizmo picking
	bool bAllAxesSelected = cMath::CheckAABBLineIntersection(mvAllAxesHandleMin, 
															 mvAllAxesHandleMax, 
															 mvTransformedRayStart, 
															 mvTransformedRayEnd, 
															 NULL,NULL);

	for(int i=eSelectToolAxis_X;i<eSelectToolAxis_LastEnum;++i)
	{
		mvAxisMouseOver[i] = bAllAxesSelected ? true :
												(
													cMath::CheckAABBLineIntersection(mvAxisMin[i],
																					 mvAxisMax[i],
																					 mvTransformedRayStart,
																					 mvTransformedRayEnd,
																					 NULL,NULL) ||
													cMath::CheckAABBLineIntersection(mvHeadMin[i],
																					 mvHeadMax[i],
																					 mvTransformedRayStart,
																					 mvTransformedRayEnd,
																					 NULL,NULL));

		if(mvAxisMouseOver[i])
			mvScreenSpaceAxis.v[i] = 1;
		else
			mvScreenSpaceAxis.v[i] = 0;
	}

	mvScreenSpaceAxis = cMath::MatrixMul(cMath::MatrixRotate(mpSelection->GetCenterRotation(), eEulerRotationOrder_XYZ), mvScreenSpaceAxis);

	cCamera* pCam = pViewport->GetCamera();

	mvScreenSpaceAxis = cMath::MatrixMul(pCam->GetViewMatrix().GetRotation(), mvScreenSpaceAxis);
	mvScreenSpaceAxis.z = 0;
	mvScreenSpaceAxis.Normalize();

	mvOldMousePos = pViewport->GetMouseViewportPosition();
	mvOldMousePos.y = pViewport->GetGuiViewportSize().y - mvOldMousePos.y;
}

//----------------------------------------------------------------------

bool cEditorEditModeSelectToolScale::CheckRayIntersectsAxis(eSelectToolAxis aeAxis, const cVector3f& avRayStart, const cVector3f& avRayEnd)
{
	cVector3f vMin = mvAxisMin[aeAxis];
	cVector3f vMax = mvAxisMax[aeAxis];

	return cMath::CheckAABBLineIntersection(vMin,vMax,avRayStart,avRayEnd, NULL, NULL);
}

//----------------------------------------------------------------------

void cEditorEditModeSelectToolScale::Reset()
{
	cEditorEditModeSelectTool::Reset();

	mvAxisAddedLength = 0;
	mlHoverSurfaceFace = -1;
	mlMouseOverFace = -1;
	mlSelectedFace = -1;
	mbDraggingFace = false;
	mbPendingFaceAction = false;
	mbSnapVertexFound = false;
}

//----------------------------------------------------------------------

void cEditorEditModeSelectToolScale::UpdateToolBoundingVolume()
{
	cEditorWindowViewport *pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	cCamera* pCam = pViewport->GetCamera();

	cVector3f vViewpos = cMath::MatrixMul(pCam->GetViewMatrix(), mpSelection->GetCenterTranslation());

	if(pViewport->GetCamera()->GetProjectionType()==eProjectionType_Orthographic)
	{
		mfUsedAxisLength = pViewport->GetCamera()->GetOrthoViewSize().x*0.2f;
	}
	else
	{
		mfUsedAxisLength =  cMath::Abs(vViewpos.z)/mfAxisBaseLength;
	}

	float fAxisHalfWidth = mfUsedAxisLength*0.04f;
	float fAxisWidth = fAxisHalfWidth*2;
	float fAxisLength = mfUsedAxisLength*0.9f;

	float fHeadHalfWidth = mfUsedAxisLength*0.07f;
	float fHeadWidth = fHeadHalfWidth*2;
	float fHeadLength = mfUsedAxisLength*0.1f;

	mvAllAxesHandleMin = cVector3f(-fHeadHalfWidth);
	mvAllAxesHandleMax = cVector3f(fHeadHalfWidth);

	mvAxisMin[eSelectToolAxis_X] = cVector3f(0,-fAxisHalfWidth,-fAxisHalfWidth);
	mvAxisMin[eSelectToolAxis_Y] = cVector3f(-fAxisHalfWidth,0, -fAxisHalfWidth);
	mvAxisMin[eSelectToolAxis_Z] = cVector3f(-fAxisHalfWidth,-fAxisHalfWidth,0);
	
	mvAxisMax[eSelectToolAxis_X] = mvAxisMin[eSelectToolAxis_X] + cVector3f(fAxisLength,fAxisWidth,fAxisWidth);
	mvAxisMax[eSelectToolAxis_Y] = mvAxisMin[eSelectToolAxis_Y] + cVector3f(fAxisWidth,fAxisLength,fAxisWidth);
	mvAxisMax[eSelectToolAxis_Z] = mvAxisMin[eSelectToolAxis_Z] + cVector3f(fAxisWidth,fAxisWidth,fAxisLength);

	mvHeadMin[eSelectToolAxis_X] = cVector3f(fAxisLength, -fHeadHalfWidth, -fHeadHalfWidth);
	mvHeadMin[eSelectToolAxis_Y] = cVector3f(-fHeadHalfWidth, fAxisLength, -fHeadHalfWidth);
	mvHeadMin[eSelectToolAxis_Z] = cVector3f(-fHeadHalfWidth, -fHeadHalfWidth, fAxisLength);

	mvHeadMax[eSelectToolAxis_X] = mvHeadMin[eSelectToolAxis_X] + cVector3f(fHeadLength,fHeadWidth,fHeadWidth);
	mvHeadMax[eSelectToolAxis_Y] = mvHeadMin[eSelectToolAxis_Y] + cVector3f(fHeadWidth,fHeadLength,fHeadWidth);
	mvHeadMax[eSelectToolAxis_Z] = mvHeadMin[eSelectToolAxis_Z] + cVector3f(fHeadWidth,fHeadWidth,fHeadLength);
}

//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelectToolScale::CreateAction()
{
	if(mbPendingFaceAction)
	{
		mbPendingFaceAction = false;

		iEntityWrapper* pEnt = GetFaceScaleEntity();
		if(pEnt==NULL)
			return NULL;

		if(mvFaceCurrentPos == mvFaceStartPos && mvFaceCurrentScale == mvFaceStartScale)
			return NULL;

		return hplNew(cEditorActionSelectionFaceScale, (mpEditMode, mpEditMode->GetEditorWorld(),
														pEnt->GetID(),
														mvFaceStartPos, mvFaceStartScale,
														mvFaceCurrentPos, mvFaceCurrentScale,
														mlFaceDragAxis));
	}

	bool bUseSnap = mpEditMode->GetEditor()->GetGrid()->GetSnapToGrid();

	cVector3f vDisplacement = mvEditVectorEnd - mvEditVectorStart;
	mvEditVectorStart = 0;
	mvEditVectorEnd = 0;

	if(vDisplacement==0)
		return NULL;

	return hplNew(cEditorActionSelectionScale,(mpEditMode,mpEditMode->GetEditorWorld(), vDisplacement, bUseSnap) );
}

//----------------------------------------------------------------------
