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

#include "EditorEditModeSelectTool.h"

#include "EditorEditModeSelect.h"
#include "EditorSelection.h"

#include "EditorWindowViewport.h"

#include "EditorGrid.h"
#include "EditorWorld.h"
#include "EntityWrapper.h"
#include "EntityWrapperArea.h"
#include "EntityWrapperLight.h"
#include "EngineEntity.h"

//----------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// SELECT TOOL BASE
//////////////////////////////////////////////////////////////////

//----------------------------------------------------------------

cEditorEditModeSelectTool::cEditorEditModeSelectTool(eSelectToolMode aToolMode, cEditorEditModeSelect* apEditMode, cEditorSelection* apSelection)
{
	mToolMode = aToolMode;
	mpEditMode = apEditMode;
	mpSelection = apSelection;

	for(int i=eSelectToolAxis_X;i<eSelectToolAxis_LastEnum;++i)
	{
		mvAxisColor[i] = cColor(0,1);
		mvAxisColor[i].v[i] = 1;
	}
	
	mColorSelected = cColor(1,1,0,1);
	mColorMouseOver = cColor(0.5f,0.5f,0,1);

	mfAxisBaseLength = 3;
	mfUsedAxisLength = 3;
	mfOrthoAxisPercentSize = 0.2f;
	
	Reset();
}

//----------------------------------------------------------------

void cEditorEditModeSelectTool::OnEditorUpdate()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();
	if(pEditor->GetFlags(eEditorFlag_MouseMoved)==false)
		return;

	UpdateMouseRay();
	UpdateToolBoundingVolume();

	if(pEditor->GetFlags(eEditorFlag_Editing))
		UpdateTransformation();
	else
		CheckMouseOverAxis();
}

//----------------------------------------------------------------

bool cEditorEditModeSelectTool::OnViewportMouseDown(int alButtons)
{
	if((alButtons&eGuiMouseButton_Left)==0 || CheckAxisSelected()==false)
		return false;
	
	iEditorBase* pEditor = mpEditMode->GetEditor();
	pEditor->SetFlags(eEditorFlag_Editing, true);

	BuildEditPlane();

	cMath::CheckPlaneLineIntersection(mEditingPlane, mvRayStart, mvRayEnd, &mvEditVectorStart,NULL);
	mvEditVectorEnd = mvEditVectorStart;

	return true;
}


//----------------------------------------------------------------

bool cEditorEditModeSelectTool::OnViewportMouseUp(int alButtons)
{
	Reset();

	iEditorBase* pEditor = mpEditMode->GetEditor();

	if((alButtons&eGuiMouseButton_Left)==0 || pEditor->GetFlags(eEditorFlag_Editing)==false)
		return false;

	pEditor->SetFlags(eEditorFlag_Editing, false);

	return true;
}

//----------------------------------------------------------------

//----------------------------------------------------------------

//----------------------------------------------------------------

void cEditorEditModeSelectTool::Reset()
{
	for(int i=eSelectToolAxis_X;i<eSelectToolAxis_LastEnum;++i)
	{
		mvAxisSelected[i] = false;
		mvAxisMouseOver[i] = false;
	}
}

//----------------------------------------------------------------------
	
bool cEditorEditModeSelectTool::CheckAxisSelected()
{
	bool bAnySelected = false;
	for(int i=0; i<3; ++i)
	{
		mvAxisSelected[i] = mvAxisMouseOver[i];
		bAnySelected = bAnySelected || mvAxisSelected[i];
	}

	return bAnySelected;
}

//----------------------------------------------------------------------

void cEditorEditModeSelectTool::UpdateMouseRay()
{
	if(mpEditMode->GetEditor()->GetFlags(eEditorFlag_MouseMoved)==false)
		return;

	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();

	mvRayStart = pViewport->GetUnprojectedStart();
	mvRayEnd = mvRayStart + pViewport->GetUnprojectedDir()*pViewport->GetRayEndDistance();

	cMatrixf mtxTransform = GetTransformMatrix();

	mvTransformedRayStart = cMath::MatrixMul(mtxTransform,mvRayStart);
	mvTransformedRayEnd = cMath::MatrixMul(mtxTransform,mvRayEnd);

    return;
}

//----------------------------------------------------------------------

void cEditorEditModeSelectTool::Draw(cEditorWindowViewport* apViewport,cRendererCallbackFunctions *apFunctions)
{
	if(mpSelection->IsEmpty()) return;

    apFunctions->SetDepthTest(false);
	apFunctions->SetTextureRange(NULL,0);

	cCamera *pCam = apViewport->GetCamera();

	float fAxisLength;

	apFunctions->SetMatrix(NULL);

	cVector3f vViewPos;
	switch(pCam->GetProjectionType())
	{
	case eProjectionType_Orthographic:
		fAxisLength = pCam->GetOrthoViewSize().x * mfOrthoAxisPercentSize;
		break;
	case eProjectionType_Perspective:
		vViewPos = cMath::MatrixMul(pCam->GetViewMatrix(), mpSelection->GetCenterTranslation());
		fAxisLength = cMath::Abs(vViewPos.z)/mfAxisBaseLength;
		break;
	default:
		break;
	}

	/*DEBUG*/
	//apFunctions->GetLowLevelGfx()->DrawLine(mvEditVectorStart, mvEditVectorEnd, cColor(1));

	//apFunctions->GetLowLevelGfx()->DrawSphere(mvEditVectorStart, 0.2f, cColor(0,0,1,1));
	//apFunctions->GetLowLevelGfx()->DrawSphere(mvEditVectorEnd, 0.2f, cColor(1,0,0,1));

	//apFunctions->GetLowLevelGfx()->DrawSphere(mpSelection->GetCenterTranslation(), mfUsedAxisLength, cColor(1));
	
	
	DrawAxes(apViewport, apFunctions, fAxisLength);

	apFunctions->SetMatrix(NULL);
}

//----------------------------------------------------------------------
 
void cEditorEditModeSelectTool::BuildEditPlane()
{
		cVector3f vNormal;
		cVector3f vForward = mpEditMode->GetEditor()->GetFocusedViewport()->GetCamera()->GetForward();
		
		if(mvAxisSelected[eSelectToolAxis_X])
		{
			if(mvAxisSelected[eSelectToolAxis_Y])
				vNormal = cVector3f(0,0,1);
			else if(mvAxisSelected[eSelectToolAxis_Z])
				vNormal = cVector3f(0,1,0);
			else
				vNormal = vForward;
		}
		else if(mvAxisSelected[eSelectToolAxis_Y])
		{
			if(mvAxisSelected[eSelectToolAxis_Z])
				vNormal = cVector3f(1,0,0);
			else
                vNormal = vForward;
		}
		else if(mvAxisSelected[eSelectToolAxis_Z])
		{
			vNormal = vForward;
		}
		
		mEditingPlane.FromNormalPoint(vNormal, mpSelection->GetCenterTranslation());

		//Log("Edit plane : %s %s\n", vNormal.ToString().c_str(), mpSelection->GetCenterTranslation().ToString().c_str());
}

//----------------------------------------------------------------------

void cEditorEditModeSelectTool::CheckPointForSnap(const cVector3f& avWorldPos, const cMatrixf& amtxViewProj,
												  const cVector2f& avVpSize, const cVector2f& avMousePos, float afSnapRadiusSq,
												  float& afBestDistSq, float& afBestDepth, cVector3f& avBestWorldPos, bool& abFound)
{
	float fW = amtxViewProj.m[3][0]*avWorldPos.x + amtxViewProj.m[3][1]*avWorldPos.y + amtxViewProj.m[3][2]*avWorldPos.z + amtxViewProj.m[3][3];
	if(fW <= 0.0001f)
		return;

	float fInvW = 1.0f / fW;
	float fNdcX = (amtxViewProj.m[0][0]*avWorldPos.x + amtxViewProj.m[0][1]*avWorldPos.y + amtxViewProj.m[0][2]*avWorldPos.z + amtxViewProj.m[0][3]) * fInvW;
	float fNdcY = (amtxViewProj.m[1][0]*avWorldPos.x + amtxViewProj.m[1][1]*avWorldPos.y + amtxViewProj.m[1][2]*avWorldPos.z + amtxViewProj.m[1][3]) * fInvW;
	float fNdcZ = (amtxViewProj.m[2][0]*avWorldPos.x + amtxViewProj.m[2][1]*avWorldPos.y + amtxViewProj.m[2][2]*avWorldPos.z + amtxViewProj.m[2][3]) * fInvW;

	if(fNdcX < -1.05f || fNdcX > 1.05f || fNdcY < -1.05f || fNdcY > 1.05f || fNdcZ < -1.0f || fNdcZ > 1.0f)
		return;

	float fSX = (fNdcX * 0.5f + 0.5f) * avVpSize.x;
	float fSY = (0.5f - fNdcY * 0.5f) * avVpSize.y;

	float fDX = fSX - avMousePos.x;
	float fDY = fSY - avMousePos.y;
	float fDistSq = fDX * fDX + fDY * fDY;

	if(fDistSq <= afSnapRadiusSq)
	{
		if(abFound==false || fDistSq < afBestDistSq - 2.25f || (cMath::Abs(fDistSq - afBestDistSq) <= 2.25f && fNdcZ < afBestDepth))
		{
			afBestDistSq = fDistSq;
			afBestDepth = fNdcZ;
			avBestWorldPos = avWorldPos;
			abFound = true;
		}
	}
}

//----------------------------------------------------------------------

void cEditorEditModeSelectTool::CheckVertexBufferForSnap(iVertexBuffer* apVB, const cMatrixf& amtxWorld, cBoundingVolume* apBV,
														 cEditorWindowViewport* apViewport, const cMatrixf& amtxViewProj,
														 const cVector2f& avMousePos, float afSnapRadiusPx,
														 float& afBestDistSq, float& afBestDepth, cVector3f& avBestWorldPos, bool& abFound)
{
	if(apVB==NULL)
		return;

	cCamera* pCam = apViewport->GetCamera();
	cFrustum* pFrustum = pCam->GetFrustum();

	if(apBV)
	{
		if(pFrustum->CollideBoundingVolume(apBV) == eCollision_Outside)
			return;

		cRect2l clipRect;
		cMath::GetClipRectFromBV(clipRect, *apBV, pFrustum, apViewport->GetGuiViewportSizeInt(), pFrustum->GetFOV() * 0.5f);
		float fPad = afSnapRadiusPx + 6.0f;
		if(avMousePos.x < clipRect.x - fPad || avMousePos.x > clipRect.x + clipRect.w + fPad ||
		   avMousePos.y < clipRect.y - fPad || avMousePos.y > clipRect.y + clipRect.h + fPad)
			return;
	}

	float* pPos = apVB->GetFloatArray(eVertexBufferElement_Position);
	int lStride = apVB->GetElementNum(eVertexBufferElement_Position);
	int lVtxNum = apVB->GetVertexNum();
	if(pPos==NULL || lStride < 3 || lVtxNum <= 0)
		return;

	cMatrixf mtxMVP = cMath::MatrixMul(amtxViewProj, amtxWorld);
	const cVector2f& vVpSize = apViewport->GetGuiViewportSize();
	float fSnapRadiusSq = afSnapRadiusPx * afSnapRadiusPx;

	for(int v = 0; v < lVtxNum; ++v)
	{
		float vx = pPos[0];
		float vy = pPos[1];
		float vz = pPos[2];
		pPos += lStride;

		float fW = mtxMVP.m[3][0]*vx + mtxMVP.m[3][1]*vy + mtxMVP.m[3][2]*vz + mtxMVP.m[3][3];
		if(fW <= 0.0001f)
			continue;

		float fInvW = 1.0f / fW;
		float fNdcX = (mtxMVP.m[0][0]*vx + mtxMVP.m[0][1]*vy + mtxMVP.m[0][2]*vz + mtxMVP.m[0][3]) * fInvW;
		float fNdcY = (mtxMVP.m[1][0]*vx + mtxMVP.m[1][1]*vy + mtxMVP.m[1][2]*vz + mtxMVP.m[1][3]) * fInvW;
		float fNdcZ = (mtxMVP.m[2][0]*vx + mtxMVP.m[2][1]*vy + mtxMVP.m[2][2]*vz + mtxMVP.m[2][3]) * fInvW;

		if(fNdcX < -1.05f || fNdcX > 1.05f || fNdcY < -1.05f || fNdcY > 1.05f || fNdcZ < -1.0f || fNdcZ > 1.0f)
			continue;

		float fSX = (fNdcX * 0.5f + 0.5f) * vVpSize.x;
		float fSY = (0.5f - fNdcY * 0.5f) * vVpSize.y;

		float fDX = fSX - avMousePos.x;
		float fDY = fSY - avMousePos.y;
		float fDistSq = fDX * fDX + fDY * fDY;

		if(fDistSq <= fSnapRadiusSq)
		{
			if(abFound==false || fDistSq < afBestDistSq - 2.25f || (cMath::Abs(fDistSq - afBestDistSq) <= 2.25f && fNdcZ < afBestDepth))
			{
				afBestDistSq = fDistSq;
				afBestDepth = fNdcZ;
				avBestWorldPos = cMath::MatrixMul(amtxWorld, cVector3f(vx, vy, vz));
				abFound = true;
			}
		}
	}
}

//----------------------------------------------------------------------

bool cEditorEditModeSelectTool::FindNearestMeshVertex(cEditorWindowViewport* apViewport, const std::list<iEntityWrapper*>* apExcludeList, cVector3f& avOutWorldPos)
{
	if(apViewport==NULL || mpEditMode==NULL || mpEditMode->GetEditorWorld()==NULL)
		return false;

	cCamera* pCam = apViewport->GetCamera();
	if(pCam==NULL)
		return false;

	cVector2f vVpSize = apViewport->GetGuiViewportSize();
	cVector2f vMousePos = apViewport->GetMouseViewportPosition();
	cMatrixf mtxViewProj = cMath::MatrixMul(pCam->GetProjectionMatrix(), pCam->GetViewMatrix());

	const float fSnapRadiusPx = 44.0f;
	float fSnapRadiusSq = fSnapRadiusPx * fSnapRadiusPx;
	float fBestDistSq = fSnapRadiusSq;
	float fBestDepth = 2.0f;
	bool bFound = false;

	tEntityWrapperMap& mapEntities = mpEditMode->GetEditorWorld()->GetEntities();
	for(tEntityWrapperMapIt it = mapEntities.begin(); it != mapEntities.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt==NULL || pEnt->IsVisible()==false)
			continue;

		if(apExcludeList)
		{
			bool bExcluded = false;
			for(std::list<iEntityWrapper*>::const_iterator itEx = apExcludeList->begin(); itEx != apExcludeList->end(); ++itEx)
			{
				if(*itEx == pEnt) { bExcluded = true; break; }
			}
			if(bExcluded)
				continue;
		}

		iEngineEntity* pEngEnt = pEnt->GetEngineEntity();
		int lTypeID = pEnt->GetTypeID();

		// 1. Model Editor SubMesh entities
		if(lTypeID == eEditorEntityType_SubMesh)
		{
			if(pEngEnt && pEngEnt->GetEntity())
			{
				cSubMeshEntity* pSub = (cSubMeshEntity*)pEngEnt->GetEntity();
				CheckVertexBufferForSnap(pSub->GetVertexBuffer(), pSub->GetWorldMatrix(), pSub->GetBoundingVolume(),
										 apViewport, mtxViewProj, vMousePos, fSnapRadiusPx,
										 fBestDistSq, fBestDepth, avOutWorldPos, bFound);
			}
			continue;
		}

		// 2. Mesh entities (StaticObjects, Entities, Primitives, BodyShapes, etc.)
		if(pEngEnt && pEngEnt->GetMeshEntity())
		{
			cMeshEntity* pMeshEnt = pEngEnt->GetMeshEntity();
			for(int i = 0; i < pMeshEnt->GetSubMeshEntityNum(); ++i)
			{
				cSubMeshEntity* pSub = pMeshEnt->GetSubMeshEntity(i);
				if(pSub==NULL)
					continue;
				CheckVertexBufferForSnap(pSub->GetVertexBuffer(), pSub->GetWorldMatrix(), pSub->GetBoundingVolume(),
										 apViewport, mtxViewProj, vMousePos, fSnapRadiusPx,
										 fBestDistSq, fBestDepth, avOutWorldPos, bFound);
			}
			continue;
		}

		// 3. Other Areas, FogAreas, and BoxLights: allow snapping to their 8 corners
		if(lTypeID == eEditorEntityType_Area || lTypeID == eEditorEntityType_FogArea ||
		   (lTypeID == eEditorEntityType_Light && ((iEntityWrapperLight*)pEnt)->GetLightType() == eEditorEntityLightType_Box))
		{
			cVector3f vHalf = pEnt->GetScale() * 0.5f;
			if(lTypeID == eEditorEntityType_Area)
			{
				cEntityWrapperTypeArea* pAreaType = (cEntityWrapperTypeArea*)pEnt->GetType();
				if(pAreaType && pAreaType->GetDrawAsSphere())
					vHalf = cVector3f(pEnt->GetScale().x * 0.25f);
			}
			cMatrixf mtxRot = (lTypeID == eEditorEntityType_Light)
								? cMatrixf::Identity
								: cMath::MatrixRotate(pEnt->GetRotation(), eEulerRotationOrder_XYZ);
			cMatrixf mtxRT = cMath::MatrixMul(cMath::MatrixTranslate(pEnt->GetPosition()), mtxRot);
			for(int cx = -1; cx <= 1; cx += 2)
			for(int cy = -1; cy <= 1; cy += 2)
			for(int cz = -1; cz <= 1; cz += 2)
			{
				cVector3f vCorner = cMath::MatrixMul(mtxRT, cVector3f(cx * vHalf.x, cy * vHalf.y, cz * vHalf.z));
				CheckPointForSnap(vCorner, mtxViewProj, vVpSize, vMousePos, fSnapRadiusSq,
								  fBestDistSq, fBestDepth, avOutWorldPos, bFound);
			}
		}
	}

	return bFound;
}

//----------------------------------------------------------------------

void cEditorEditModeSelectTool::DrawVertexSnapMarker(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions,
													 const cVector3f& avAnchorWorldPos, const cVector3f& avSnapWorldPos)
{
	if(apViewport==NULL || apFunctions==NULL)
		return;

	cCamera* pCam = apViewport->GetCamera();
	float fMarker = 0.05f;
	if(pCam)
	{
		if(pCam->GetProjectionType() == eProjectionType_Orthographic)
			fMarker = cMath::Clamp(pCam->GetOrthoViewSize().x * 0.016f, 0.018f, 0.7f);
		else
		{
			cVector3f vViewPos = cMath::MatrixMul(pCam->GetViewMatrix(), avSnapWorldPos);
			fMarker = cMath::Clamp(cMath::Abs(vViewPos.z) * 0.022f, 0.018f, 0.55f);
		}
	}

	apFunctions->SetMatrix(NULL);

	cColor snapCol(0.18f, 0.96f, 0.92f, 1.0f);
	cColor lineCol(1.0f, 0.88f, 0.25f, 1.0f);

	// Golden guide line showing which vertex is being snapped to
	apFunctions->GetLowLevelGfx()->DrawLine(avAnchorWorldPos, avSnapWorldPos, lineCol);

	// Crisp golden box around the moving source anchor / corner vertex
	float fAnchorMarker = fMarker * 0.6f;
	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(avAnchorWorldPos - cVector3f(fAnchorMarker), avAnchorWorldPos + cVector3f(fAnchorMarker), lineCol);

	// Crisp 3D crosshair + box around snapped target vertex
	apFunctions->GetLowLevelGfx()->DrawLine(avSnapWorldPos - cVector3f(fMarker * 1.8f, 0, 0), avSnapWorldPos + cVector3f(fMarker * 1.8f, 0, 0), snapCol);
	apFunctions->GetLowLevelGfx()->DrawLine(avSnapWorldPos - cVector3f(0, fMarker * 1.8f, 0), avSnapWorldPos + cVector3f(0, fMarker * 1.8f, 0), snapCol);
	apFunctions->GetLowLevelGfx()->DrawLine(avSnapWorldPos - cVector3f(0, 0, fMarker * 1.8f), avSnapWorldPos + cVector3f(0, 0, fMarker * 1.8f), snapCol);
	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(avSnapWorldPos - cVector3f(fMarker * 0.7f), avSnapWorldPos + cVector3f(fMarker * 0.7f), snapCol);
}

//----------------------------------------------------------------------
