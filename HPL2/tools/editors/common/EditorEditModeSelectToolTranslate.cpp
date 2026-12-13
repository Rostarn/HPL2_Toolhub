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

#include "EditorEditModeSelectToolTranslate.h"

#include "EditorWindowViewport.h"
#include "EditorEditModeSelect.h"

#include "EditorGrid.h"

//#include "EditorActionSelectionTranslate.h"
#include "EditorActionSelection.h"
#include "EditorSelection.h"

#include "EntityWrapper.h"
#include "EntityWrapperBodyShape.h"
#include "EntityWrapperArea.h"
#include "EntityWrapperLight.h"
#include "EngineEntity.h"

//----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////
// TOOL TRANSLATE
//////////////////////////////////////////////////////////////////

//----------------------------------------------------------------

cEditorEditModeSelectToolTranslate::cEditorEditModeSelectToolTranslate(cEditorEditModeSelect* apParent, cEditorSelection* apSelection) : cEditorEditModeSelectTool(eSelectToolMode_Translate,apParent, apSelection)
{
	for(int i=0;i<4;++i)
		mvArrowQuads[i].resize(4);

	mbDragShift = false;
	mbSnapVertexFound = false;
	mbUsedVertexSnap = false;
	mbPendingVertexSnapAction = false;
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolTranslate::IsActive()
{
	return mpSelection->CanTranslate();
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::Reset()
{
	cEditorEditModeSelectTool::Reset();

	mvDragStartSnapPoints.clear();
	mbDragShift = false;
	mbSnapVertexFound = false;
	mbUsedVertexSnap = false;
	mbPendingVertexSnapAction = false;
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::CollectDragStartSnapPoints()
{
	mvDragStartSnapPoints.clear();
	if(mpSelection==NULL)
		return;

	tEntityWrapperList& lstEnts = mpSelection->GetEntities();
	for(tEntityWrapperListIt it = lstEnts.begin(); it != lstEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt==NULL)
			continue;

		int lTypeID = pEnt->GetTypeID();

		// 1. Shapes, Areas, FogAreas, and BoxLights: exact rotated corners (+ poles for round shapes)
		if(lTypeID == eEditorEntityType_BodyShape ||
		   lTypeID == eEditorEntityType_Area ||
		   lTypeID == eEditorEntityType_FogArea ||
		   (lTypeID == eEditorEntityType_Light && ((iEntityWrapperLight*)pEnt)->GetLightType() == eEditorEntityLightType_Box))
		{
			cVector3f vScale = pEnt->GetScale();
			cVector3f vHalf = vScale * 0.5f;
			bool bRoundShape = false;

			if(lTypeID == eEditorEntityType_BodyShape)
			{
				cEntityWrapperBodyShape* pShape = (cEntityWrapperBodyShape*)pEnt;
				switch(pShape->GetShapeType())
				{
				case eEditorBodyShape_Box:
					vHalf = vScale * 0.5f;
					break;
				case eEditorBodyShape_Cylinder:
					vHalf = cVector3f(vScale.x, vScale.y * 0.5f, vScale.z);
					bRoundShape = true;
					break;
				case eEditorBodyShape_Capsule:
					vHalf = cVector3f(vScale.x, cMath::Max(vScale.y * 0.5f, vScale.x), vScale.z);
					bRoundShape = true;
					break;
				case eEditorBodyShape_Sphere:
					vHalf = cVector3f(vScale.x, vScale.x, vScale.x);
					bRoundShape = true;
					break;
				default:
					break;
				}
			}
			else if(lTypeID == eEditorEntityType_Area)
			{
				cEntityWrapperTypeArea* pAreaType = (cEntityWrapperTypeArea*)pEnt->GetType();
				if(pAreaType && pAreaType->GetDrawAsSphere())
				{
					vHalf = cVector3f(vScale.x * 0.25f);
					bRoundShape = true;
				}
			}

			cMatrixf mtxRot = (lTypeID == eEditorEntityType_Light)
								? cMatrixf::Identity
								: cMath::MatrixRotate(pEnt->GetRotation(), eEulerRotationOrder_XYZ);
			cMatrixf mtxRT = cMath::MatrixMul(cMath::MatrixTranslate(pEnt->GetPosition()), mtxRot);

			for(int cx = -1; cx <= 1; cx += 2)
			for(int cy = -1; cy <= 1; cy += 2)
			for(int cz = -1; cz <= 1; cz += 2)
			{
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(cx * vHalf.x, cy * vHalf.y, cz * vHalf.z)));
			}

			if(bRoundShape)
			{
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f( vHalf.x, 0, 0)));
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(-vHalf.x, 0, 0)));
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(0,  vHalf.y, 0)));
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(0, -vHalf.y, 0)));
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(0, 0,  vHalf.z)));
				mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxRT, cVector3f(0, 0, -vHalf.z)));
			}
			continue;
		}

		// 2. Mesh entities (StaticObjects, Entities, Primitives, SubMeshes): actual vertices (or BV corners if very high-poly)
		iEngineEntity* pEngEnt = pEnt->GetEngineEntity();
		bool bAddedMeshVerts = false;
		if(pEngEnt)
		{
			if(lTypeID == eEditorEntityType_SubMesh && pEngEnt->GetEntity())
			{
				cSubMeshEntity* pSub = (cSubMeshEntity*)pEngEnt->GetEntity();
				iVertexBuffer* pVB = pSub->GetVertexBuffer();
				if(pVB && pVB->GetVertexNum() > 0 && pVB->GetVertexNum() <= 4096)
				{
					float* pPos = pVB->GetFloatArray(eVertexBufferElement_Position);
					int lStride = pVB->GetElementNum(eVertexBufferElement_Position);
					const cMatrixf& mtxWorld = pSub->GetWorldMatrix();
					if(pPos && lStride >= 3)
					{
						for(int v = 0; v < pVB->GetVertexNum(); ++v)
						{
							mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxWorld, cVector3f(pPos[0], pPos[1], pPos[2])));
							pPos += lStride;
						}
						bAddedMeshVerts = true;
					}
				}
			}
			else if(pEngEnt->GetMeshEntity())
			{
				cMeshEntity* pMesh = pEngEnt->GetMeshEntity();
				int lTotalVerts = 0;
				for(int i = 0; i < pMesh->GetSubMeshEntityNum(); ++i)
				{
					iVertexBuffer* pVB = pMesh->GetSubMeshEntity(i)->GetVertexBuffer();
					if(pVB) lTotalVerts += pVB->GetVertexNum();
				}

				if(lTotalVerts > 0 && lTotalVerts <= 4096)
				{
					for(int i = 0; i < pMesh->GetSubMeshEntityNum(); ++i)
					{
						cSubMeshEntity* pSub = pMesh->GetSubMeshEntity(i);
						iVertexBuffer* pVB = pSub->GetVertexBuffer();
						if(pVB==NULL) continue;
						float* pPos = pVB->GetFloatArray(eVertexBufferElement_Position);
						int lStride = pVB->GetElementNum(eVertexBufferElement_Position);
						const cMatrixf& mtxWorld = pSub->GetWorldMatrix();
						if(pPos && lStride >= 3)
						{
							for(int v = 0; v < pVB->GetVertexNum(); ++v)
							{
								mvDragStartSnapPoints.push_back(cMath::MatrixMul(mtxWorld, cVector3f(pPos[0], pPos[1], pPos[2])));
								pPos += lStride;
							}
							bAddedMeshVerts = true;
						}
					}
				}
			}

			// High-poly mesh fallback: 8 bounding-volume corners
			if(bAddedMeshVerts==false && pEngEnt->GetRenderBV())
			{
				cBoundingVolume* pBV = pEngEnt->GetRenderBV();
				const cVector3f& vMin = pBV->GetMin();
				const cVector3f& vMax = pBV->GetMax();
				for(int cx = 0; cx < 2; ++cx)
				for(int cy = 0; cy < 2; ++cy)
				for(int cz = 0; cz < 2; ++cz)
				{
					mvDragStartSnapPoints.push_back(cVector3f(cx ? vMax.x : vMin.x,
															  cy ? vMax.y : vMin.y,
															  cz ? vMax.z : vMin.z));
				}
				bAddedMeshVerts = true;
			}
		}

		// 3. Fallback for point entities (Lights, Sounds, Billboards, etc.)
		if(bAddedMeshVerts==false)
			mvDragStartSnapPoints.push_back(pEnt->GetPosition());
	}
}

//----------------------------------------------------------------

cVector3f cEditorEditModeSelectToolTranslate::FindClosestDragStartSnapPoint(const cVector3f& avTargetWorldPos)
{
	if(mvDragStartSnapPoints.empty())
		return mvDragStartCenter;

	float fBestDistSq = 1e30f;
	cVector3f vBest = mvDragStartSnapPoints[0];

	for(size_t i = 0; i < mvDragStartSnapPoints.size(); ++i)
	{
		float fDistSq = cMath::Vector3DistSqr(mvDragStartSnapPoints[i], avTargetWorldPos);
		if(fDistSq < fBestDistSq)
		{
			fBestDistSq = fDistSq;
			vBest = mvDragStartSnapPoints[i];
		}
	}

	return vBest;
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolTranslate::CanStartWithModifiers()
{
	cInput* pInput = mpEditMode->GetEditor()->GetEngine()->GetInput();
	int lMods = pInput->GetKeyboard()->GetModifier();
	bool bShiftOnly = ((lMods & eKeyModifier_Shift) != 0) && ((lMods & eKeyModifier_Ctrl) == 0);
	return bShiftOnly && (mvAxisMouseOver[eSelectToolAxis_X] || mvAxisMouseOver[eSelectToolAxis_Y] || mvAxisMouseOver[eSelectToolAxis_Z]);
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::OnEditorUpdate()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();

	// Live-update when pressing/releasing Shift while dragging, even if the mouse is still
	if(pEditor->GetFlags(eEditorFlag_Editing))
	{
		cInput* pInput = pEditor->GetEngine()->GetInput();
		bool bShift = (pInput->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
		if(pEditor->GetFlags(eEditorFlag_MouseMoved) || bShift != mbDragShift)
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

bool cEditorEditModeSelectToolTranslate::OnViewportMouseDown(int alButtons)
{
	if(cEditorEditModeSelectTool::OnViewportMouseDown(alButtons)==false)
		return false;

	mvDragStartCenter = mpSelection->GetCenterTranslation();
	CollectDragStartSnapPoints();
	mbDragShift = (mpEditMode->GetEditor()->GetEngine()->GetInput()->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
	mbSnapVertexFound = false;
	mbUsedVertexSnap = false;
	mbPendingVertexSnapAction = false;

	return true;
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolTranslate::OnViewportMouseUp(int alButtons)
{
	bool bWasVertexSnapped = mbUsedVertexSnap;
	bool bRet = cEditorEditModeSelectTool::OnViewportMouseUp(alButtons);
	if(bRet && bWasVertexSnapped)
		mbPendingVertexSnapAction = true;

	return bRet;
}

//----------------------------------------------------------------

bool cEditorEditModeSelectToolTranslate::CheckRayIntersectsAxis(eSelectToolAxis aeAxis, const cVector3f& avRayStart, const cVector3f& avRayEnd)
{
	cVector3f vMin = mvAxisMin[aeAxis];
	cVector3f vMax = mvAxisMax[aeAxis];

	return cMath::CheckAABBLineIntersection(vMin,vMax,avRayStart,avRayEnd, NULL, NULL);
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::CheckMouseOverAxis()
{
	cVector3f vAxisIntersect[3];
	cVector3f vHeadIntersect[3];
	cVector3f vPlaneIntersect[3];

	bool bRayIntersectedAxis[3];
	bool bRayIntersectedPlane[3];

	float fMinDist = 999999999.0f;

	for(int i=eSelectToolAxis_X;i<eSelectToolAxis_LastEnum;++i)
	{
		vAxisIntersect[i] = 99999999999.0f;
		vHeadIntersect[i] = 99999999999.0f;
		vPlaneIntersect[i] = 99999999999.0f;

		bRayIntersectedAxis[i] = cMath::CheckAABBLineIntersection(mvAxisMin[i],
															  mvAxisMax[i], 
															  mvTransformedRayStart,
															  mvTransformedRayEnd,
															  &vAxisIntersect[i],
															  NULL) ||
							 cMath::CheckAABBLineIntersection(mvHeadMin[i],
															  mvHeadMax[i], 
															  mvTransformedRayStart,
															  mvTransformedRayEnd,
															  &vHeadIntersect[i],
															  NULL);
		
		bRayIntersectedPlane[i] = cMath::CheckAABBLineIntersection(mvAxesPlaneBoxMin, 
																   mvAxesPlaneBoxMax[i],
																   mvTransformedRayStart,
																   mvTransformedRayEnd,
																   &vPlaneIntersect[i],
																   NULL);


		//////////////////////////////////////////////////////
		// Check closest intersection
		{
			float fDistToAxis;
			float fDistToHead;
			fDistToAxis = cMath::Vector3DistSqr(mvTransformedRayStart, vAxisIntersect[i]);
			fDistToHead = cMath::Vector3DistSqr(mvTransformedRayStart, vHeadIntersect[i]);
			if(fDistToAxis < fMinDist)
			{
				fMinDist = fDistToAxis;
			}
			else if(fDistToHead < fMinDist)
			{
				fMinDist = fDistToHead;
			}
			else
				bRayIntersectedAxis[i] = false;
		
			float fDistToPlane = cMath::Vector3DistSqr(mvTransformedRayStart, vPlaneIntersect[i]);
			if(fDistToPlane < fMinDist)
			{
				fMinDist = fDistToPlane;
			}
			else
				bRayIntersectedPlane[i] = false;
		}
	}

	mvAxisMouseOver[eSelectToolAxis_X] = bRayIntersectedAxis[eSelectToolAxis_X] || bRayIntersectedPlane[0] || bRayIntersectedPlane[2];
	mvAxisMouseOver[eSelectToolAxis_Y] = bRayIntersectedAxis[eSelectToolAxis_Y] || bRayIntersectedPlane[0] || bRayIntersectedPlane[1];
	mvAxisMouseOver[eSelectToolAxis_Z] = bRayIntersectedAxis[eSelectToolAxis_Z] || bRayIntersectedPlane[1] || bRayIntersectedPlane[2];	
}

//----------------------------------------------------------------

cMatrixf& cEditorEditModeSelectToolTranslate::GetTransformMatrix()
{
	//if(mpSelection->mbTransformed)
	//{
	mmtxTransformMatrix = cMath::MatrixTranslate(mpSelection->GetCenterTranslation()*-1);
	//	mpSelection->mbTransformed = false;
	//}
	
	return mmtxTransformMatrix;
}

//----------------------------------------------------------------

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::UpdateTransformation()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();
	cEditorWindowViewport* pViewport = pEditor->GetFocusedViewport();
	if(pViewport==NULL)
		return;

	cInput* pInput = pEditor->GetEngine()->GetInput();
	mbDragShift = (pInput->GetKeyboard()->GetModifier() & eKeyModifier_Shift) != 0;
	mbSnapVertexFound = false;

	if(mbDragShift)
	{
		cVector3f vSnapVert;
		if(FindNearestMeshVertex(pViewport, &mpSelection->GetEntities(), vSnapVert))
		{
			mbSnapVertexFound = true;
			mvSnapVertexPos = vSnapVert;

			// Snap the moving shape/selection's closest corner vertex (not its center!) to the target vertex
			cVector3f vSourceCorner = FindClosestDragStartSnapPoint(vSnapVert);
			cVector3f vDisplacement = vSnapVert - vSourceCorner;
			for(int i=eSelectToolAxis_X; i<eSelectToolAxis_LastEnum; ++i)
			{
				if(mvAxisSelected[i]==false)
					vDisplacement.v[i] = 0;
			}

			mvSnapSourcePos = vSourceCorner + vDisplacement;
			mvEditVectorEnd = mvEditVectorStart + vDisplacement;
			mpSelection->SetRelativeTranslation(vDisplacement, false);
			mbUsedVertexSnap = true;
			pEditor->SetLayoutNeedsUpdate(true);
			return;
		}
	}

	mbUsedVertexSnap = false;

	bool bIntersect = cMath::CheckPlaneLineIntersection(mEditingPlane, mvRayStart, mvRayEnd, &mvEditVectorEnd,NULL);

	if(bIntersect)
	{
		cVector3f vDisplacement = mvEditVectorEnd - mvEditVectorStart;

		for(int i=eSelectToolAxis_X; i<eSelectToolAxis_LastEnum; ++i)
		{
			if(mvAxisSelected[i]==false) 
				vDisplacement.v[i] = 0;
		}

		mvEditVectorEnd = mvEditVectorStart + vDisplacement;
		
		mpSelection->SetRelativeTranslation(vDisplacement, cEditorGrid::GetSnapToGrid());

		mpEditMode->GetEditor()->SetLayoutNeedsUpdate(true);
	}
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::UpdateToolBoundingVolume()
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
	float fAxisLength = mfUsedAxisLength*0.8f;

	float fHeadHalfWidth = mfUsedAxisLength*0.07f;
	float fHeadWidth = fHeadHalfWidth*2;
	float fHeadLength = mfUsedAxisLength*0.2f;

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
	

	mvAxesPlaneBoxMin = 0;
	mvAxesPlaneBoxMax[0] = cVector3f(mfUsedAxisLength,mfUsedAxisLength,0) * 0.2f;
	mvAxesPlaneBoxMax[1] = cVector3f(0,mfUsedAxisLength, mfUsedAxisLength) * 0.2f;
	mvAxesPlaneBoxMax[2] = cVector3f(mfUsedAxisLength,0,mfUsedAxisLength) * 0.2f;
}

//----------------------------------------------------------------

void cEditorEditModeSelectToolTranslate::DrawAxes(cEditorWindowViewport* apViewport, cRendererCallbackFunctions *apFunctions, float afAxisLength)
{
	cVector3f vAxes[3];
	cColor col[3];

	float fX = 0.2f*afAxisLength;
	float fYZ = 0.05f*afAxisLength;

	mvArrowQuads[0][0].pos = cVector3f(-fX,fYZ,fYZ);
	mvArrowQuads[0][1].pos = cVector3f(0,0,0);
	mvArrowQuads[0][2].pos = cVector3f(0,0,0);
	mvArrowQuads[0][3].pos = cVector3f(-fX,-fYZ,fYZ);

	mvArrowQuads[1][0].pos = cVector3f(-fX,-fYZ,-fYZ);
	mvArrowQuads[1][1].pos = cVector3f(0,0,0);
	mvArrowQuads[1][2].pos = cVector3f(0,0,0);
	mvArrowQuads[1][3].pos = cVector3f(-fX,fYZ,-fYZ);

	mvArrowQuads[2][0].pos = cVector3f(-fX,fYZ,-fYZ);
	mvArrowQuads[2][1].pos = cVector3f(0,0,0);
	mvArrowQuads[2][2].pos = cVector3f(0,0,0);
	mvArrowQuads[2][3].pos = cVector3f(-fX,fYZ,fYZ);

	mvArrowQuads[3][0].pos = cVector3f(-fX,-fYZ,fYZ);
	mvArrowQuads[3][1].pos = cVector3f(0,0,0);
	mvArrowQuads[3][2].pos = cVector3f(0,0,0);
	mvArrowQuads[3][3].pos = cVector3f(-fX,-fYZ,-fYZ);

	
	cMatrixf mtxTransform = cMath::MatrixTranslate(mpSelection->GetCenterTranslation());
	apFunctions->SetMatrix(&mtxTransform);

	for(int i=eSelectToolAxis_X; i<eSelectToolAxis_LastEnum; ++i)
	{
		col[i] = mvAxisSelected[i] ? mColorSelected : (mvAxisMouseOver[i] ? mColorMouseOver : mvAxisColor[i]);
		vAxes[i] = 0;
		vAxes[i].v[i] = afAxisLength;

		apFunctions->GetLowLevelGfx()->DrawLine(0, vAxes[i], col[i]);

		// DEBUG: Draw axes bounding boxes
		//apFunctions->GetLowLevelGfx()->DrawBoxMinMax(mvAxisMin[i], mvAxisMax[i], cColor(1,1));
		//apFunctions->GetLowLevelGfx()->DrawBoxMinMax(mvHeadMin[i], mvHeadMax[i], cColor(1,1));
	}

	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(0, (vAxes[0]+vAxes[1])*.2f, col[0] + col[1]);
	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(0, (vAxes[0]+vAxes[2])*.2f, col[0] + col[2]);
	apFunctions->GetLowLevelGfx()->DrawBoxMinMax(0, (vAxes[1]+vAxes[2])*.2f, col[1] + col[2]);

	cMatrixf mtxXAxisHeadTransform = cMath::MatrixMul(cMath::MatrixTranslate(cVector3f(afAxisLength,0,0)),mtxTransform);
	cMatrixf mtxYAxisHeadTransform = cMath::MatrixMul(cMath::MatrixTranslate(cVector3f(0,afAxisLength,0)),
													  cMath::MatrixMul(mtxTransform, cMath::MatrixRotate(cVector3f(0,0,kPi2f),eEulerRotationOrder_XYZ)));
	cMatrixf mtxZAxisHeadTransform = cMath::MatrixMul(cMath::MatrixTranslate(cVector3f(0,0,afAxisLength)),
													  cMath::MatrixMul(mtxTransform, cMath::MatrixRotate(cVector3f(0,-kPi2f,0),eEulerRotationOrder_XYZ)));

	// TODO: Fixed
	apFunctions->SetMatrix(&mtxXAxisHeadTransform);
	for(int i=0; i<4;++i)
		apFunctions->GetLowLevelGfx()->DrawQuad(mvArrowQuads[i],col[0]);

	apFunctions->SetMatrix(&mtxYAxisHeadTransform);
	for(int i=0; i<4;++i)
		apFunctions->GetLowLevelGfx()->DrawQuad(mvArrowQuads[i],col[1]);

	apFunctions->SetMatrix(&mtxZAxisHeadTransform);
	for(int i=0; i<4;++i)
		apFunctions->GetLowLevelGfx()->DrawQuad(mvArrowQuads[i],col[2]);

	// Shift Vertex Snap guide line + source corner highlight + 3D target crosshair marker
	if(mpEditMode->GetEditor()->GetFlags(eEditorFlag_Editing) && mbSnapVertexFound)
	{
		DrawVertexSnapMarker(apViewport, apFunctions, mvSnapSourcePos, mvSnapVertexPos);
	}
}

//-----------------------------------------------------------------------------------

iEditorAction* cEditorEditModeSelectToolTranslate::CreateAction()
{
	bool bUseSnap = mbPendingVertexSnapAction ? false : mpEditMode->GetEditor()->GetGrid()->GetSnapToGrid();
	mbPendingVertexSnapAction = false;

	cVector3f vDisplacement = mvEditVectorEnd - mvEditVectorStart;

	mvEditVectorStart = 0;
	mvEditVectorEnd = 0;

	if(vDisplacement==0)
		return NULL;

	return hplNew(cEditorActionSelectionTranslate,(mpEditMode, vDisplacement, bUseSnap) );
}

//-----------------------------------------------------------------------------------
