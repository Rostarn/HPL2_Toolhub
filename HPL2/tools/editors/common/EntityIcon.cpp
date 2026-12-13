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

#include "EntityIcon.h"
#include "EntityWrapper.h"
#include "EditorWorld.h"
#include "EditorHelper.h"
#include "EditorWindowViewport.h"

///////////////////////////////////////////////////////////////////
// ENTITY ICON
///////////////////////////////////////////////////////////////////

//------------------------------------------------------------------

cEntityIcon::cEntityIcon(iEntityWrapper* apParent, const tString& asIconGfxName)
{
	mbVisible = true;

	mpParent = apParent;
	for(int i=0;i<2;++i)
		mvIconGfx[i] = NULL;

	cResources* pRes = apParent->GetEditorWorld()->GetEditor()->GetEngine()->GetResources();
	cTextureManager* pTexMgr = pRes->GetTextureManager();
	cFileSearcher* pSearcher = pRes->GetFileSearcher();
	bool bToolhub = apParent->GetEditorWorld()->GetEditor()->IsToolhubManaged();

	const tString sNames[2] = {
		"Billboard" + asIconGfxName,
		"Billboard" + asIconGfxName + "Selected"
	};

	for(int i=0; i<2; ++i)
	{
		if(bToolhub && pSearcher && pSearcher->GetFilePath(sNames[i] + ".png").empty() == false)
		{
			mvIconGfx[i] = pTexMgr->Create2D(sNames[i] + ".png", true);
			if(mvIconGfx[i])
			{
				mvIconGfx[i]->SetFilter(eTextureFilter_Trilinear);
				mvIconGfx[i]->SetWrapS(eTextureWrap_ClampToEdge);
				mvIconGfx[i]->SetWrapT(eTextureWrap_ClampToEdge);
			}
		}
		if(mvIconGfx[i] == NULL)
			mvIconGfx[i] = pTexMgr->Create2D(sNames[i] + ".tga", true);
	}
}

//------------------------------------------------------------------

cEntityIcon::~cEntityIcon()
{
	cTextureManager* pTexMgr = mpParent->GetEditorWorld()->GetEditor()->GetEngine()->GetResources()->GetTextureManager();

	for(int i=0; i<2; ++i)
		if(mvIconGfx[i]) pTexMgr->Destroy(mvIconGfx[i]);
}

//------------------------------------------------------------------

bool cEntityIcon::Check2DBoxIntersect(cEditorWindowViewport* apViewport, const cRect2l& aBox)
{
	cRect2l rect;
	cFrustum* pFrustum = apViewport->GetCamera()->GetFrustum();
	cBoundingVolume* pBV = GetPickBV(apViewport, cVector3f(0.06f));

	if(pFrustum->CollideBoundingVolume(pBV)== eCollision_Outside)
		return false;

	cMath::GetClipRectFromBV(rect,*pBV,pFrustum,apViewport->GetGuiViewportSizeInt(), pFrustum->GetFOV()*0.5f);

	return cMath::CheckRectIntersection(aBox, rect);
}

bool cEntityIcon::CheckRayIntersect(cEditorWindowViewport* apViewport, cVector3f* apIntersection, tVector3fVec* apTriangle, float *apT)
{
	cBoundingVolume* pBV = GetPickBV(apViewport, 0.06f);
	return cMath::CheckBVIntersection(*apViewport->GetRayBV(), *pBV) && 
		cMath::CheckAABBLineIntersection(pBV->GetMin(), pBV->GetMax(), apViewport->GetUnprojectedStart(),
											apViewport->GetUnprojectedEnd(), apIntersection, apT);
}

//------------------------------------------------------------------

void cEntityIcon::DrawIcon(cEditorWindowViewport* apViewport, 
						   cRendererCallbackFunctions* apFunctions, 
						   iEditorEditMode* apEditMode,
						   bool abIsSelected,
						   const cVector3f& avPos,
						   bool abIsActive,
						   const cColor& aDisabledCol)
{
	if(mbVisible==false)
		return;

	if(mvIconGfx[abIsSelected])
	{
		bool bToolhub = mpParent->GetEditorWorld()->GetEditor()->IsToolhubManaged();
		cColor bbColor = abIsSelected
			? cColor(1, 1)
			: (abIsActive ? (bToolhub ? cColor(0.90f, 0.92f, 0.96f, 0.95f) : cColor(0.5f, 1)) : aDisabledCol);
	
		cEditorHelper::DrawBillboard(mvIconGfx[abIsSelected], avPos, 0.1f, bbColor, apViewport, apFunctions);
	}
}

//-------------------------------------------------------------------

cRect2l cEntityIcon::GetIconClipRectangle(cEditorWindowViewport* apViewport, iEntityWrapper* apEntity)
{
	cVector3f vUpperLeftCorner =  apEntity->GetViewSpacePosition(apViewport) - cVector3f(0.1f,0.1f,0);

	return cRect2l((int)vUpperLeftCorner.x, (int)vUpperLeftCorner.y, 1, 1);
}

//-------------------------------------------------------------------

cBoundingVolume* cEntityIcon::GetPickBV(cEditorWindowViewport* apViewport, const cVector3f& avSize)
{
	mIconBV.SetPosition(mpParent->GetPosition());

	if(apViewport==NULL)
	{
		mIconBV.SetSize(0.06f);
	}
	else
	{
		cVector3f vPosition, vSize;
		cEditorHelper::GetViewSpacePosAndSize(apViewport->GetCamera(), mpParent->GetPosition(),avSize, vPosition, vSize);
		
		mIconBV.SetSize(vSize);
	}

	return &mIconBV;
}

