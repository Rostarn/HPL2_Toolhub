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

#include "EditorEditModeSelect.h"

#include "EditorBaseClasses.h"
#include "EditorWindowViewport.h"
#include "EditorWorld.h"
#include "EditorGrid.h"
#include "EditorSelection.h"

#include "EditorWindowFactory.h"
#include "EditorWindowSelect.h"
#include "EditorWindowEntityEditBox.h"
#include "EditorWindowEntityEditBoxGroup.h"

#include "EditorAction.h"
#include "EditorActionEntity.h"
#include "EditorActionCompoundObject.h"

#include "EditorHelper.h"

#include "EditorEditModeSelectToolTranslate.h"
#include "EditorEditModeSelectToolRotate.h"
#include "EditorEditModeSelectToolScale.h"


#include "EntityWrapper.h"
#include "EntityWrapperCompoundObject.h"
#include "EntityWrapperEntity.h"
#include "EntityWrapperLight.h"
#include "EditorVar.h"

#include <algorithm>
#include <set>

namespace
{
	static bool ProjectWorldToViewport2D(cEditorWindowViewport* apViewport, const cVector3f& avWorldPos, cVector2f& avOutLocalPx)
	{
		if(apViewport == NULL) return false;
		cCamera* pCam = apViewport->GetCamera();
		if(pCam == NULL) return false;

		cVector3f vCamSpace = cMath::MatrixMul(pCam->GetViewMatrix(), avWorldPos);
		if(pCam->GetProjectionType() == eProjectionType_Perspective && vCamSpace.z >= -pCam->GetNearClipPlane())
			return false;

		cVector3f vNdc = cMath::MatrixMulDivideW(pCam->GetProjectionMatrix(), vCamSpace);
		if(vNdc.x < -1.05f || vNdc.x > 1.05f || vNdc.y < -1.05f || vNdc.y > 1.05f)
			return false;

		const cVector2f& vVPSize = apViewport->GetGuiViewportSize();
		avOutLocalPx.x = (vNdc.x * 0.5f + 0.5f) * vVPSize.x;
		avOutLocalPx.y = (0.5f - vNdc.y * 0.5f) * vVPSize.y;
		return true;
	}
}


//----------------------------------------------------------------------

/////////////////////////////////////////////////////

cUIPickFilter::cUIPickFilter(const tString& asName)
{
	msName = asName;
	mpViewport = NULL;
	mbAllPass = false;
}

//----------------------------------------------------------------------

void cUIPickFilter::Init()
{
}

//----------------------------------------------------------------------

bool cUIPickFilter::Passes(iEntityWrapper* apEntity)
{
	return (FirstPass(apEntity) && SecondPass(apEntity));
}

//----------------------------------------------------------------------

void cUIPickFilter::SetTypeFilter(int aType, bool abX)
{
	mmapTypeFilters[aType] = abX;
}

//----------------------------------------------------------------------

bool cUIPickFilter::GetTypeFilter(int aType)
{
	std::map<int, bool>::const_iterator it = mmapTypeFilters.find(aType);
	if(it==mmapTypeFilters.end())
		return false;

	return it->second;
}

//----------------------------------------------------------------------

int cUIPickFilter::GetNumTypeFilters()
{
	return (int)mmapTypeFilters.size();
}

int cUIPickFilter::GetNumActiveTypeFilters()
{
	int lCount = 0;

	// Count how many bools are set to true in the filters map
	std::map<int, bool>::iterator it = mmapTypeFilters.begin();
	for(;it!=mmapTypeFilters.end();++it)
	{
		if(it->second)
			++lCount;
	}

	return lCount;
}

//----------------------------------------------------------------------

bool cUIPickFilter::FirstPass(iEntityWrapper* apEntity)
{
	if(apEntity->IsVisible()==false)
		return false;

	bool bPasses = GetTypeFilter(apEntity->GetTypeID());

	if(apEntity->BelongsToCompoundObject())
	{
		if(mbAllPass)
			bPasses = false;
	}
	else
	{
		bPasses = apEntity->EntitySpecificFilterCheck(mbAllPass, bPasses);
	}

	if(bPasses) OnFirstPass(apEntity);

	return bPasses;
}

bool cUIPickFilter::SecondPass(iEntityWrapper* apEntity)
{
	if(apEntity->IsCulledByFrustum(mpViewport->GetCamera())==false)
	{
		OnSecondPass(apEntity);
		return true;
	}

	return false;
}

//----------------------------------------------------------------------

cUIPickMethod::cUIPickMethod()
{
	mpViewport = NULL;

	mpEntity = NULL;
	mfTempDistance = 0;
	mvTempPosition = 0;
}

cPickData cUIPickMethod::GetPickData()
{
	cPickData data;

	data.mpEntity = mpEntity;
	data.mfDistance = mfTempDistance;
	data.mvIntersection = mvTempPosition;
	data.mvTriangle = mTempTriangle;

	return data;
}

void cUIPickMethod::PreIterateSetUp()
{
}

bool cUIPickMethod::Picks(iEntityWrapper* apEnt)
{
	if(PickSpecific(apEnt))
	{
		mpEntity = apEnt;
		mfTempDistance = cMath::Vector3Dist(mpViewport->GetUnprojectedStart(), mvTempPosition);

		return true;
	}

	return false;
}

void cUIPickMethod::PostPickCleanUp()
{
	mpEntity = NULL;
	mTempTriangle.clear();
}

//----------------------------------------------------------------------

bool cUIPickMethodRay::PickSpecific(iEntityWrapper* apEnt)
{
	return apEnt->CheckRayIntersect(mpViewport, &mvTempPosition, &mTempTriangle);
}

bool cUIPickMethodBox::PickSpecific(iEntityWrapper* apEnt)
{
	if(apEnt->Check2DBoxIntersect(mpViewport, mRect, NULL))
	{
		mvTempPosition = apEnt->GetPosition();
		return true;
	}
	return false;
}

//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------
//----------------------------------------------------------------------

//----------------------------------------------------------------------
//----------------------------------------------------------------------
//////////////////////////////////////////////////////////////////
// SELECT EDIT MODE
//////////////////////////////////////////////////////////////////
//----------------------------------------------------------------------
//----------------------------------------------------------------------

//----------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------


cEditorEditModeSelect::cEditorEditModeSelect(iEditorBase* apEditor, 
											 iEditorWorld* apEditorWorld) : iEditorEditMode(apEditor,"Select")
{
	mpEditorWorld = apEditorWorld;
	mpType = hplNew(cEntityWrapperTypeCompoundObject,());
	mpEditorWorld->AddEntityType(mpType);
	
	mpEditBox = NULL;

	mfPickingLength = 100;

	cEditorSelection* pSelection = mpEditor->GetSelection();
	pSelection->ClearEntities();

	mvTools.resize(eSelectToolMode_LastEnum+1);
	mvTools[eSelectToolMode_Translate] = hplNew(cEditorEditModeSelectToolTranslate,(this,pSelection));
	mvTools[eSelectToolMode_Rotate] = hplNew(cEditorEditModeSelectToolRotate,(this,pSelection));
	mvTools[eSelectToolMode_Scale] = hplNew(cEditorEditModeSelectToolScale,(this,pSelection));
	mvTools[eSelectToolMode_LastEnum] = NULL;

	mpCurrentTool = mvTools[eSelectToolMode_Translate];

	mpFilter = hplNew(cUIPickFilter,("EditModeSelect filter"));
	mpFilter->SetAllPass(true);

	mpCurrentSelector = NULL;
	mpDefaultSelector = hplNew(cEntitySelectorNormal, (this));
	SetCurrentEntitySelector(NULL);

	mbToggleSelect = false;
	mbAlwaysDeselect = false;
	mbCloneOnTransform = false;

	mbEditBoxNeedsRefresh = true;

	mpCurrentCompoundAction = NULL;

	mbLampConnectMode = false;
	mlLampConnectEntityID = -1;
	mpLampLightSelector = hplNew(cEntitySelectorLampLight, (this));
	mpBtnLampConnect = NULL;
	mpBtnLampCreateLight = NULL;
	mpBtnLampClear = NULL;
	mpGfxLampConnectIcon = NULL;

	mbLampPlaceMode = false;
	mbLampPlaceIgnoreNextMouseUp = false;
	mbLampPlaceHasMouseRef = false;
	mpLampPlaceLastViewport = NULL;
	mlLampPlaceEntityID = -1;
	mvLampPlacePos = 0;
	mfLampPlaceDefaultY = 0.0f;
	mfLampPlaceLampMinY = 0.0f;
	mfLampPlaceLampMaxY = 0.0f;
	mfLampPlaceRadius = 4.0f;
	mfLampPlaceLastRayY = 0.0f;
	mfLampPlaceLastMouseY = 0.0f;
	mbLampPlaceRadiusKeyHeld = false;
	mpLampPlacePreviewLight = NULL;
}

cEditorEditModeSelect::~cEditorEditModeSelect()
{
	CancelLampPlaceLightMode();

	if(mpCurrentSelector == mpLampLightSelector)
		mpCurrentSelector = NULL;

	if(mpEditor && mpEditor->GetSet())
	{
		if(mpBtnLampConnect)     mpEditor->GetSet()->DestroyWidget(mpBtnLampConnect);
		if(mpBtnLampCreateLight) mpEditor->GetSet()->DestroyWidget(mpBtnLampCreateLight);
		if(mpBtnLampClear)       mpEditor->GetSet()->DestroyWidget(mpBtnLampClear);
	}
	mpBtnLampConnect = NULL;
	mpBtnLampCreateLight = NULL;
	mpBtnLampClear = NULL;

	for(int i=0; i< eSelectToolMode_LastEnum;++i)
	{
		hplDelete(mvTools[i]);
	}

	hplDelete(mpFilter);
	hplDelete(mpDefaultSelector);
	hplDelete(mpLampLightSelector);
}

//----------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

void cEditorEditModeSelect::SetCurrentEntitySelector(iEntitySelector* apSelector)
{
	if(apSelector==NULL) 
		apSelector = mpDefaultSelector;
	if(apSelector == mpCurrentSelector)
		return;

	
	if(mpCurrentSelector)
		mpCurrentSelector->OnSetCurrent(false);
	
	mpCurrentSelector = apSelector;

	if(mpCurrentSelector)
		mpCurrentSelector->OnSetCurrent(true);
}

//----------------------------------------------------------------------

eSelectActionType cEditorEditModeSelect::GetSelectActionType()
{
	if(mbToggleSelect)
		return eSelectActionType_Toggle;
	else if(mbAlwaysDeselect)
		return eSelectActionType_Deselect;

	return eSelectActionType_Select;
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::PostEditModesCreation()
{
	for(int i=0;i<mpEditorWorld->GetEntityTypeNum();++i)
	{
		iEntityWrapperType* pType = mpEditorWorld->GetEntityType(i);
		AddEntityFilter((eEditorEntityType)pType->GetID());
	}
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::Reset()
{
	StopLampConnectMode();
	CancelLampPlaceLightMode();
	HideLampConnectWidgets();

	mpEditor->GetSelection()->ClearEntities();

	mpCurrentTool = mvTools[eSelectToolMode_Translate];
	if(mpCurrentTool) mpCurrentTool->Reset();

	SetCurrentEntitySelector(NULL);
	if(mpCurrentSelector) mpCurrentSelector->Reset();

	mbToggleSelect = false;
	mbAlwaysDeselect = false;
	mbCloneOnTransform = false;

	mbEditBoxNeedsRefresh = true;
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::OnEditorUpdate(float afTimeStep)
{
	cEditorSelection* pSelection = mpEditor->GetSelection();
	cInput* pInput = mpEditor->GetEngine()->GetInput();
	int lKeyModifiers = pInput->GetKeyboard()->GetModifier();
	
	mbToggleSelect = (lKeyModifiers&eKeyModifier_Shift)!=0;
	mbAlwaysDeselect = (lKeyModifiers&eKeyModifier_Ctrl)!=0;
	mbCloneOnTransform = pInput->IsTriggerd("Duplicate");

	if(mpCurrentTool && mbAllowTransform && pSelection->IsEmpty()==false)
		mpCurrentTool->OnEditorUpdate();
	
	if(mpCurrentSelector)
		mpCurrentSelector->OnEditorUpdate();
	
	if(mpEditor->GetSelection()->IsUpdated())
	{
		ShowEditBox();

		mpEditor->GetSelection()->SetUpdated(false);
	}

	if(mbLampConnectMode)
	{
		cEntityWrapperEntity* pLamp = GetSelectedLamp();
		if(pLamp == NULL || pLamp->GetID() != mlLampConnectEntityID ||
		   pInput->GetKeyboard()->KeyIsDown(eKey_Escape) ||
		   mpEditor->GetFlags(eEditorFlag_PopUpActive))
		{
			StopLampConnectMode();
		}
	}

	if(mbLampPlaceMode)
	{
		cEntityWrapperEntity* pLamp = GetSelectedLamp();
		iKeyboard* pKB = pInput->GetKeyboard();
		if(pLamp == NULL || pLamp->GetID() != mlLampPlaceEntityID ||
		   pKB->KeyIsDown(eKey_Escape) ||
		   mpEditor->GetFlags(eEditorFlag_PopUpActive))
		{
			CancelLampPlaceLightMode();
		}
		else if(pKB->KeyIsDown(eKey_Return) || pKB->KeyIsDown(eKey_KP_Enter))
		{
			ConfirmLampPlaceLightMode();
		}
		else
		{
			UpdateLampPlaceLightMode();
		}
	}

	UpdateLampConnectOverlay();
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::OnViewportMouseDown(int alButtons)
{
	if(mbLampPlaceMode)
	{
		if(alButtons & eGuiMouseButton_Right)
		{
			CancelLampPlaceLightMode();
			return;
		}
		if(alButtons & eGuiMouseButton_Left)
		{
			mbLampPlaceIgnoreNextMouseUp = true;
			ConfirmLampPlaceLightMode();
			return;
		}
		return;
	}

	if(mbLampConnectMode && (alButtons & eGuiMouseButton_Right))
	{
		StopLampConnectMode();
		return;
	}

	if((alButtons&eGuiMouseButton_Left)==0)
		return;

	bool bAllowTool = mbAllowTransform && mpCurrentTool &&
		((mbAlwaysDeselect==false && mbToggleSelect==false) || mpCurrentTool->CanStartWithModifiers());

	if(bAllowTool && mpCurrentTool->OnViewportMouseDown(alButtons))
	{
		cEditorSelection* pSelection = mpEditor->GetSelection();
		pSelection->UpdateReferenceTransforms();

		if(mpEditor->GetFlags(eEditorFlag_Editing))
		{
			mpCurrentCompoundAction = hplNew(cEditorActionCompoundAction,("Transformation"));

			if(mbCloneOnTransform)
			{
				mpCurrentCompoundAction->AddAction(CreateCloneEntitiesAction(pSelection->GetEntityIDs()));
				mpCurrentCompoundAction->StepForward();
				mpEditor->SetLayoutNeedsUpdate(true);
			}
		}
	}
	else
	{
		mpEditor->SetFlags(eEditorFlag_Selecting,true);
		if(mpCurrentSelector) mpCurrentSelector->OnViewportMouseDown();
	}
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::OnViewportMouseUp(int alButtons)
{
	if(mbLampPlaceIgnoreNextMouseUp && (alButtons & eGuiMouseButton_Left))
	{
		mbLampPlaceIgnoreNextMouseUp = false;
		return;
	}

	if(mbLampPlaceMode)
		return;

	/////////////////////////////////////////////
	// If not left mouse button, nothing to do
	if((alButtons&eGuiMouseButton_Left)==0)
		return;

	///////////////////////////////////////////////////////////////////
	// If transforms are allowed and the tool is working, use tool, else use selector
	if(mbAllowTransform && mpCurrentTool && mpCurrentTool->OnViewportMouseUp(alButtons))
	{
		cEditorActionCompoundAction* pAction = GetCurrentCompoundAction();
		if(pAction)
		{
			pAction->AddAction(mpCurrentTool->CreateAction());
			EndCurrentCompoundAction();
		}
	}
	else
	{
		if(mpCurrentSelector) 
		{
			mpCurrentSelector->OnViewportMouseUp();
		}
	}

	mpEditor->SetFlags(eEditorFlag_Selecting | eEditorFlag_Editing, false);
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::DrawPostGrid(cEditorWindowViewport* apViewport, cRendererCallbackFunctions *apFunctions, const cVector3f &avPos)
{
	iEditorEditMode::DrawPostGrid(apViewport,apFunctions,avPos);

	apFunctions->SetProgram(NULL);
	apFunctions->SetTextureRange(NULL,0);
	
	apFunctions->SetMatrix(NULL);

	if(mpCurrentSelector)
		mpCurrentSelector->Draw(apViewport, apFunctions);

	if(mpCurrentTool && mbAllowTransform)
		mpCurrentTool->Draw(apViewport,apFunctions);

	DrawLampConnectionOverlay(apViewport, apFunctions);

	apFunctions->SetBlendMode(eMaterialBlendMode_None);
	apFunctions->SetMatrix(NULL);

	//Debug
	/*
	if(mvTriangle.empty()==false)
	{
		apFunctions->SetDepthTest(false);
		float fColor = 0;
		for(int i=0;i<(int)mvTriangle.size();i+=3)
		{
			fColor = ((float)i)/30.0f;
			apFunctions->GetLowLevelGfx()->DrawLine(mvTriangle[i], mvTriangle[i+1], cColor(fColor,0,0,1));
			apFunctions->GetLowLevelGfx()->DrawLine(mvTriangle[i+1], mvTriangle[i+2], cColor(1,0,0,1));
			apFunctions->GetLowLevelGfx()->DrawLine(mvTriangle[i+2], mvTriangle[i], cColor(1,0,0,1));
		}
		apFunctions->SetDepthTest(true);
	}*/
	//apFunctions->GetLowLevelGfx()->DrawLine(mvRayStart, mvRayEnd, cColor(0,1,0,1));
}

//----------------------------------------------------------------------

////////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

iEditorWindow* cEditorEditModeSelect::CreateSpecificWindow()
{
	return hplNew(cEditorWindowSelect,(this));
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::ShowEditBox()
{
	cEditorWindowSelect* pWin = (cEditorWindowSelect*)mpWindow;
	///////////////////////////////////////////
	// Destroy old EditBox (if any)
	if(mpEditBox!=NULL) 
	{
		mpEditBox->SetActive(false);
		cEditorWindowFactory::DestroyEditorWindow((iEditorWindow*)mpEditBox);
		mpEditBox = NULL;

		((cEditorWindowSelect*)mpWindow)->SetSelectableTools(true,true,true);
	}

	//////////////////////////////////////////
	// Open new one according to selection
	if(mpEditor->GetSelection()->IsEmpty()==false)
	{
		mpEditBox = CreateEditBoxWindow();
		if(mpEditBox)
			mpEditBox->SetActive(true);
	}
}

//----------------------------------------------------------------------

cEditorWindowEntityEditBox* cEditorEditModeSelect::CreateEditBoxWindow()
{
	cEditorWindowEntityEditBox* pWindow = NULL;
	cEditorSelection* pSelection = mpEditor->GetSelection();

	tEntityWrapperList& lstEntities = pSelection->GetEntities();
	bool bCanTranslate = pSelection->CanTranslate();
	bool bCanRotate = pSelection->CanRotate();
	bool bCanScale = pSelection->CanScale();

	iEntityWrapper* pFirstEnt = lstEntities.front();
	

	///////////////////////////////////////////////////////////
	// If only one entity in selection, show specific EditBox
	if(lstEntities.size()==1)
	{
		pWindow = pFirstEnt->CreateEditBox(this);
	}
	///////////////////////////////////////////////////////////
	// If more than one, show group EditBox
	else if(lstEntities.size()>1)
	{
		if(pSelection->IsHomogeneousSelection())
			pWindow = pFirstEnt->CreateGroupAllSameTypeEditBox(this, lstEntities);
		if(pWindow == NULL)
			pWindow = hplNew(cEditorWindowEntityEditBoxGroup,(this, lstEntities));
	}
	else
	{
		bCanTranslate = false;
		bCanRotate = false;
		bCanScale = false;
	}

	((cEditorWindowSelect*)mpWindow)->SetSelectableTools(bCanTranslate, bCanRotate, bCanScale);
	/////////////////////////////
	// Check if pointer is valid
	if(pWindow==NULL)
		return NULL;

	pWindow->Init();
	mpEditor->AddWindow(pWindow);
	pWindow->SetPosition(mpWindow->GetPosition() + cVector2f(0,mpWindow->GetSize().y));
	pWindow->UpdateEditBoxHeight();

	return pWindow;
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::OnScreenResized()
{
	if(mpEditBox && mpWindow)
	{
		mpEditBox->SetPosition(mpWindow->GetPosition() + cVector2f(0, mpWindow->GetSize().y));
		mpEditBox->UpdateEditBoxHeight();
	}
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::SetSelectToolMode(eSelectToolMode aMode)
{
	if(mpCurrentTool==mvTools[aMode])
		return;

	mpCurrentTool = mvTools[aMode];
	if(mpCurrentTool)
		mpCurrentTool->Reset();		
}

void cEditorEditModeSelect::OnSetCurrent(bool abX)
{
	if(abX == false)
	{
		StopLampConnectMode();
		CancelLampPlaceLightMode();
		HideLampConnectWidgets();

		if(mpEditBox!=NULL)
		{
			mpEditBox->SetActive(false);
			cEditorWindowFactory::DestroyEditorWindow((iEditorWindow*)mpEditBox);
			mpEditBox = NULL;
		}

		if(mpEditor->GetSelection()->IsEmpty()==false)
		{
			tIntList lstIDs;
			mpEditor->AddAction(CreateSelectEntityAction(lstIDs,eSelectActionType_Clear));
		}
	}
	else
	{
		((cEditorWindowSelect*)mpWindow)->SetSelectableTools(false,false,false);
	}
}

//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelect::CreateDeleteEntitiesAction(const tIntList& alstEntityIDs)
{
	if(alstEntityIDs.empty())
		return NULL;

	iEditorAction* pAction = hplNew(cEditorActionEntityDelete,(mpEditorWorld, mpEditor->GetSelection(), alstEntityIDs));
	return pAction;
}

//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelect::CreateCloneEntitiesAction(const tIntList& alstEntityIDs)
{
	if(alstEntityIDs.empty())
		return NULL;

	iEditorAction* pAction = hplNew(cEditorActionEntityClone,(mpEditorWorld, mpEditor->GetSelection(), alstEntityIDs));
	return pAction;
}

//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelect::CreateSnapToSurfaceAction(const tIntList& alstEntityIDs)
{
	if(alstEntityIDs.empty() || mpEditorWorld == NULL)
		return NULL;

	// Build set of all selected IDs (including compound components) so objects never snap onto themselves
	std::set<int> setIgnoreIDs;
	for(tIntList::const_iterator it = alstEntityIDs.begin(); it != alstEntityIDs.end(); ++it)
	{
		setIgnoreIDs.insert(*it);
		iEntityWrapper* pSel = mpEditorWorld->GetEntity(*it);
		if(pSel && pSel->GetTypeID() == eEditorEntityType_Compound)
		{
			cEntityWrapperCompoundObject* pCompObj = static_cast<cEntityWrapperCompoundObject*>(pSel);
			const tEntityWrapperList& lstComps = pCompObj->GetComponents();
			for(tEntityWrapperList::const_iterator cIt = lstComps.begin(); cIt != lstComps.end(); ++cIt)
			{
				if(*cIt) setIgnoreIDs.insert((*cIt)->GetID());
			}
		}
	}

	// Collect candidate surface meshes (Static Objects, Primitives, Entities, SubMeshes)
	std::vector<cMeshEntity*> vFloorMeshes;
	tEntityWrapperMap& mapAll = mpEditorWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapAll.begin(); it != mapAll.end(); ++it)
	{
		iEntityWrapper* pOther = it->second;
		if(pOther == NULL || !pOther->IsVisible() || pOther->IsCulledByClipPlanes())
			continue;
		if(setIgnoreIDs.find(pOther->GetID()) != setIgnoreIDs.end())
			continue;

		int lType = pOther->GetTypeID();
		if(lType != eEditorEntityType_StaticObject &&
		   lType != eEditorEntityType_Primitive &&
		   lType != eEditorEntityType_Entity)
			continue;

		cMeshEntity* pMeshEnt = pOther->GetMeshEntity();
		if(pMeshEnt == NULL)
			continue;

		vFloorMeshes.push_back(pMeshEnt);
	}

	if(vFloorMeshes.empty())
		return NULL;

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Snap to Floor / Surface"));

	for(tIntList::const_iterator it = alstEntityIDs.begin(); it != alstEntityIDs.end(); ++it)
	{
		iEntityWrapper* pEnt = mpEditorWorld->GetEntity(*it);
		if(pEnt == NULL || !pEnt->CanTranslate())
			continue;

		cVector3f vPos = pEnt->GetPosition();
		float fBottomOffset = 0.0f;
		float fMinY = vPos.y;
		float fMaxY = vPos.y;
		bool bHasBV = false;

		if(cMeshEntity* pOwnMesh = pEnt->GetMeshEntity())
		{
			cBoundingVolume* pBV = pOwnMesh->GetBoundingVolume();
			if(pBV)
			{
				fMinY = pBV->GetMin().y;
				fMaxY = pBV->GetMax().y;
				fBottomOffset = vPos.y - fMinY;
				bHasBV = true;
			}
		}
		else if(pEnt->GetTypeID() == eEditorEntityType_Compound ||
				pEnt->GetTypeID() == eEditorEntityType_Area ||
				pEnt->GetTypeID() == eEditorEntityType_FogArea)
		{
			cBoundingVolume* pBV = pEnt->GetRenderBV();
			if(pBV)
			{
				fMinY = pBV->GetMin().y;
				fMaxY = pBV->GetMax().y;
				fBottomOffset = vPos.y - fMinY;
				bHasBV = true;
			}
		}

		// Try casting straight down from slightly above the object's bottom first (avoids hitting ceilings above)
		// If nothing found (e.g. object buried deeply below floor), retry from above its top.
		float vRayOrigins[2] = { (bHasBV ? fMinY : vPos.y) + 0.25f, (bHasBV ? fMaxY : vPos.y) + 1.5f };
		bool bFoundHit = false;
		float fBestHitY = -1e9f;

		for(int lPass = 0; lPass < 2 && !bFoundHit; ++lPass)
		{
			cVector3f vStart(vPos.x, vRayOrigins[lPass], vPos.z);
			cVector3f vEnd(vPos.x, vRayOrigins[lPass] - 120.0f, vPos.z);

			for(size_t m = 0; m < vFloorMeshes.size(); ++m)
			{
				cMeshEntity* pFloor = vFloorMeshes[m];
				cBoundingVolume* pFBV = pFloor->GetBoundingVolume();
				if(pFBV)
				{
					const cVector3f& vFMin = pFBV->GetMin();
					const cVector3f& vFMax = pFBV->GetMax();
					if(vPos.x < vFMin.x - 0.01f || vPos.x > vFMax.x + 0.01f ||
					   vPos.z < vFMin.z - 0.01f || vPos.z > vFMax.z + 0.01f ||
					   vFMin.y > vRayOrigins[lPass] + 0.01f)
						continue;
				}

				cVector3f vHitPos;
				float fT = 0.0f;
				if(cEditorHelper::CheckRayMeshEntityIntersect(vStart, vEnd, pFloor, &vHitPos, NULL, &fT))
				{
					if(vHitPos.y <= vRayOrigins[lPass] + 0.01f && vHitPos.y > fBestHitY)
					{
						fBestHitY = vHitPos.y;
						bFoundHit = true;
					}
				}
			}
		}

		if(bFoundHit)
		{
			cVector3f vNewPos(vPos.x, fBestHitY + fBottomOffset, vPos.z);
			if(cMath::Abs(vNewPos.y - vPos.y) > 0.0005f)
			{
				iEditorAction* pMoveAct = pEnt->CreateSetPropertyActionVector3f(eObjVec3f_Position, vNewPos);
				if(pMoveAct)
					pCompound->AddAction(pMoveAct);
			}
		}
	}

	if(pCompound->IsEmpty())
	{
		hplDelete(pCompound);
		return NULL;
	}

	return pCompound;
}
//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelect::CreateSelectEntityAction(const tIntList& alstEntityIDs, eSelectActionType aType)
{
	cEditorSelection* pSelection = mpEditor->GetSelection();

	bool bListsEqual = (alstEntityIDs==pSelection->GetEntityIDs());

	if(aType==eSelectActionType_Select)
	{
		//if(alstEntityIDs.size()==1)
		//{
		//	int lID = alstEntityIDs.front();
		//	if(pSelection->HasEntity(lID))
		//		aType=eSelectActionType_Toggle;
		//}
		//else
		//{
			if(bListsEqual)
				return NULL;
		//}
	}
	else if(aType==eSelectActionType_Clear || aType==eSelectActionType_Deselect)
	{
		if(pSelection->IsEmpty())
			return NULL;
	}

	return hplNew(cEditorActionEntitySelect,(this, alstEntityIDs,aType));
}

//----------------------------------------------------------------------

iEditorAction* cEditorEditModeSelect::CreateCompoundObjectAction()
{
	iEditorAction* pAction = NULL;

	cEditorSelection* pSelection = mpEditor->GetSelection();

	tIntList lstEntityIDs;

	int lCompoundObjectsFound = 0;
	bool bDetachObjectsFromCompound = true;

	tEntityWrapperList& lstEntities = pSelection->GetEntities();
	tEntityWrapperListIt it = lstEntities.begin();
	for(;it!=lstEntities.end();++it)
	{
		iEntityWrapper* pEnt = *it;

		if(pEnt->GetTypeID()==eEditorEntityType_Compound)
		{
			++lCompoundObjectsFound;
			cEntityWrapperCompoundObject* pCompound = (cEntityWrapperCompoundObject*)pEnt;
			cEditorHelper::GetIDsFromEntityList(pCompound->GetComponents(), lstEntityIDs, false);
		}
		else
		{
			if(pEnt->GetCompoundObject()==NULL)
				bDetachObjectsFromCompound = false;

			lstEntityIDs.push_back(pEnt->GetID());
		}
	}

	if(lstEntityIDs.empty())
		return NULL;

	if(bDetachObjectsFromCompound)
	{
		if(lCompoundObjectsFound==1)
			pAction = hplNew(cEditorActionCompoundObjectRemoveEntities,(mpEditorWorld, lstEntityIDs));
	}
	else
	{
		// XXX
		cEditorActionCompoundAction* pCompoundAction = hplNew(cEditorActionCompoundAction,("Create compound object"));
		int lNewCompoundID = mpEditorWorld->GetFreeID();
		iEntityWrapperData* pData = mpType->CreateData();
		pData->SetID(lNewCompoundID);
		pData->SetName(mpEditorWorld->GenerateName(pData->GetName()));

		pCompoundAction->AddAction(hplNew(cEditorActionObjectCreate,(mpEditorWorld, pData)));
		pCompoundAction->AddAction(hplNew(cEditorActionCompoundObjectAddEntities,(mpEditorWorld, lNewCompoundID, lstEntityIDs)));
		pCompoundAction->AddAction(CreateSelectEntityAction(tIntList(1,lNewCompoundID), eSelectActionType_Select));

		pAction = pCompoundAction;
	}

	return pAction;
}

//----------------------------------------------------------------------

cEditorActionCompoundAction* cEditorEditModeSelect::BeginCompoundAction()
{
	mpCurrentCompoundAction = hplNew( cEditorActionCompoundAction,("Transformation"));

	return mpCurrentCompoundAction;
}

//----------------------------------------------------------------------

cEditorActionCompoundAction* cEditorEditModeSelect::GetCurrentCompoundAction()
{
	return mpCurrentCompoundAction;
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::EndCurrentCompoundAction()
{
	mpEditor->AddAction(mpCurrentCompoundAction);
	mpCurrentCompoundAction = NULL;
}

//----------------------------------------------------------------------

void cEditorEditModeSelect::AddEntityFilter(eEditorEntityType aType)
{
    mlstEntityFilters.remove(aType);
	mlstEntityFilters.push_back(aType);

	mpFilter->SetTypeFilter(aType, false);
}

//----------------------------------------------------------------------

//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// ENTITY SELECTOR BASE
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

iEntitySelector::iEntitySelector(cEditorEditModeSelect* apEditMode)
{
	mpEditMode = apEditMode;
	mpRay = hplNew(cUIPickMethodRay,());
}

iEntitySelector::~iEntitySelector()
{
	if(mpEditMode->GetCurrentEntitySelector()==this)
		mpEditMode->SetCurrentEntitySelector(NULL);

	hplDelete(mpRay);
}

//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PROTECTED METHODS
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------


//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// NORMAL ENTITY SELECTOR
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

cEntitySelectorNormal::cEntitySelectorNormal(cEditorEditModeSelect* apEditMode) : iEntitySelector(apEditMode)
{
	mpBox = hplNew(cUIPickMethodBox,());

	mbIsSelecting = false;
}

//----------------------------------------------------------------------

cEntitySelectorNormal::~cEntitySelectorNormal()
{
	hplDelete(mpBox);
}

//----------------------------------------------------------------------

///////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
///////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------

bool cEntitySelectorNormal::OnViewportMouseDown()
{
	iEditorBase* pEditor = mpEditMode->GetEditor();
	if(pEditor->GetFlags(eEditorFlag_Selecting)==false)
		return false;

	mbIsSelecting = true;

	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();

	cVector2f vMousePos = pViewport->GetMouseViewportPosition();

	mMouseRect.x = (int) vMousePos.x;
	mMouseRect.y = (int) vMousePos.y;

	return true;
}

//----------------------------------------------------------------------

bool cEntitySelectorNormal::OnViewportMouseUp()
{
	if(mbIsSelecting==false)
		return false;

	mbIsSelecting = false;

	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	cEditorWindowSelect* pWSelect = (cEditorWindowSelect*)mpEditMode->GetEditorWindow();

	cEntityPicker* pPicker = mpEditMode->GetEditorWorld()->GetPicker();
	
	cEditorSelection* pSelection = mpEditMode->GetEditor()->GetSelection();

	////////////////////////////////////////////////////////
	// Set up Mouse parameters
	mpBox->SetMouseBox(mMouseRect);

	bool bRayPickingActive = IsRayPickingActive();
	cUIPickMethod* pMethod = bRayPickingActive ? (cUIPickMethod*)mpRay : (cUIPickMethod*)mpBox;

	// Set up and perform picking
	tIntList lstEntityIDs;
	cUIPickFilter* pFilter = mpEditMode->GetFilter();
	pFilter->SetViewport(pViewport);
	pPicker->SetPickFilter(pFilter);
	pMethod->SetViewport(pViewport);
	pPicker->SetPickMethod(pMethod);

	pPicker->Update();

	/////////////////////////////////////////////////////
	// Check if the selection has changed
	eSelectActionType type = mpEditMode->GetSelectActionType();
	bool bMustUpdateSelection = false;

	// Ray picking == single entity
	if(bRayPickingActive)
	{
		bMustUpdateSelection = true;

		if(ComparePickVectors(pPicker->GetPicks(), mvPicks)==false)
		{
			iEntityWrapper* pEnt = pPicker->GetClosestPick();
			if(pEnt)
                lstEntityIDs.push_back(pEnt->GetID());
		}
		else
		{
			int lPickIndex = 0;
			for(int i=0;i<pPicker->GetNumPicks();++i)
			{
				if(type==eSelectActionType_Select)
				{
					cPickData* pData = pPicker->GetPick(i);
					if(pSelection->HasEntity(pData->mpEntity))
					{
						lPickIndex=i+1;
						break;
					}
				}
			}
			cPickData* pData = pPicker->GetPick(lPickIndex);
			if(pData)
				lstEntityIDs.push_back(pData->mpEntity->GetID());
		}

		mvPicks = pPicker->GetPicks();
	}
	//////////////////////////////////////
	// Box picking
	else
	{
		for(int i=0;i<pPicker->GetNumPicks();++i)
			lstEntityIDs.push_back(pPicker->GetPick(i)->mpEntity->GetID());

		int lSelectionSize = pSelection->GetNumEntities();
		int lBoxSelectionSize = (int)lstEntityIDs.size();

		if(lSelectionSize != lBoxSelectionSize)
			bMustUpdateSelection = true;
		else
		{
			if(type!=eSelectActionType_Select)
				bMustUpdateSelection = true;
			else
			{
				tIntListIt it = lstEntityIDs.begin();
				for(;it!=lstEntityIDs.end(); ++it)
				{
					int lEntityID = *it;
					if(pSelection->HasEntity(lEntityID)==false)
					{
						bMustUpdateSelection = true;
						break;
					}
				}
			}
		}
	}
	

	if(bMustUpdateSelection)
	{
		iEditorAction *pAction = mpEditMode->CreateSelectEntityAction(lstEntityIDs, type);

		mpEditMode->GetEditor()->AddAction(pAction);
	}

	return true;
}

//----------------------------------------------------------------------

void cEntitySelectorNormal::OnEditorUpdate()
{
	if(mbIsSelecting)
	{
		cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
		const cVector2f& vMouseViewportPos = pViewport->GetMouseViewportPosition();
		mMouseRect.w = (int)vMouseViewportPos.x - mMouseRect.x;
		mMouseRect.h = (int)vMouseViewportPos.y - mMouseRect.y;
	}
}

//----------------------------------------------------------------------

void cEntitySelectorNormal::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{

	///////////////////////////////////////////////////
	// Highlight current selection
	apFunctions->SetBlendMode(eMaterialBlendMode_None);

	apFunctions->SetDepthTest(true);
	apFunctions->SetDepthWrite(false);

	// Iterate through entities and draw them selected
	cEditorSelection* pSelection = mpEditMode->GetEditor()->GetSelection();
	tEntityWrapperListIt selectionIt = pSelection->GetEntities().begin();
	for(;selectionIt!=pSelection->GetEntities().end();++selectionIt)
	{
		iEntityWrapper* pEnt = *selectionIt;

		if(pEnt->IsVisible())
			pEnt->Draw(apViewport,apFunctions, mpEditMode, true);
	}

	if(apViewport->IsFocused()==false || mbIsSelecting==false)
		return;

	///////////////////////////////////////////////////
	// If selecting, show the selection rectangle
	if(IsRayPickingActive()==false)
	{
		apFunctions->SetDepthTest(false);
		apFunctions->GetLowLevelGfx()->SetOrthoProjection(apViewport->GetGuiViewportSize(),-1000,1000);
		apFunctions->GetLowLevelGfx()->SetIdentityMatrix(eMatrix_ModelView);
		apFunctions->GetLowLevelGfx()->DrawLineQuad(cRect2f((float)mMouseRect.x,(float)mMouseRect.y,
															(float)mMouseRect.w,(float)mMouseRect.h),
															0,
															cColor(1,1)); 
		apFunctions->SetNormalFrustumProjection();
	}
}

//--------------------------------------------------------------------

void cEntitySelectorNormal::OnSetCurrent(bool abX)
{
	mpEditMode->SetAllowTransform(abX);
}

//--------------------------------------------------------------------

void cEntitySelectorNormal::Reset()
{
}

//--------------------------------------------------------------------

bool cEntitySelectorNormal::IsRayPickingActive()
{
	return (cMath::Abs(mMouseRect.w)<5 && cMath::Abs(mMouseRect.h)<5);
}

//--------------------------------------------------------------------

bool cEntitySelectorNormal::ComparePickVectors(const tPickVec& av1, const tPickVec& av2)
{
	if(av1.size()!=av2.size())
		return false;

	for(int i=0;i<(int)av1.size();++i)
	{
		if(av1[i].mpEntity!=av2[i].mpEntity)
			return false;
	}

	return true;
}

//--------------------------------------------------------------------

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// BODY HIGHLIGHTER
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

cEntitySelectorHighlighter::cEntitySelectorHighlighter(cEditorEditModeSelect* apEditMode) : iEntitySelector(apEditMode)
{
	mpFilter = hplNew(cUIPickFilter,("Highlighter filter"));
	mpEntityUnderPointer = NULL;

	mpMouseDownCallbackObject = NULL;
	mpMouseDownCallback = NULL;

	mpMouseUpCallbackObject = NULL;
	mpMouseUpCallback = NULL;

	mpMouseOverCallbackObject = NULL;
	mpMouseOverCallback = NULL;
}

cEntitySelectorHighlighter::~cEntitySelectorHighlighter()
{
	hplDelete(mpFilter);
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////////

//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

bool cEntitySelectorHighlighter::IsAtLeastOneFilterActive()
{
	return mpFilter->GetNumActiveTypeFilters()>0;
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::OnSetCurrent(bool abX)
{
	mpEditMode->SetAllowTransform(false);
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::OnEditorUpdate()
{
	////////////////////////////////////////////
	// If mouse has not moved, do nothing
	if(mpEditMode->GetEditor()->GetFlags(eEditorFlag_MouseMoved)==false)
		return;

	//////////////////////////////////////////////////////
	// Set up variables
	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	cEntityPicker* pPicker = mpEditMode->GetEditorWorld()->GetPicker();
	mpFilter->SetViewport(pViewport);
	pPicker->SetPickFilter(mpFilter);
	mpRay->SetViewport(pViewport);
	pPicker->SetPickMethod(mpRay);

	pPicker->Update();
	mpEntityUnderPointer = pPicker->GetClosestPick();

	if(mpEntityUnderPointer && mpMouseOverCallbackObject && mpMouseOverCallback)
		mpMouseOverCallback(mpMouseOverCallbackObject, NULL, cGuiMessageData());
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{
	cCamera* pCam = apViewport->GetCamera();
	if(mpEntityUnderPointer)
	{
		//cBoundingVolume* pBV = mpEntityUnderPointer->GetPickBV(apViewport);
		mpEntityUnderPointer->Draw(apViewport, apFunctions, NULL, true, cColor(0,0.5f,1,1));
		apFunctions->GetLowLevelGfx()->DrawSphere(mpEntityUnderPointer->GetPosition(), 0.1f, cColor(0,0.5f,1,1));
	}
	tEntityWrapperListIt it = mlstHighlightedEntities.begin();
	for(;it!=mlstHighlightedEntities.end();++it)
	{
		iEntityWrapper* pEnt = *it;
		pEnt->Draw(apViewport, apFunctions, NULL, true, cColor(0,0.5f,1,1));
		//cBoundingVolume* pBV = pEnt->GetPickBV(apViewport);
		//apFunctions->GetLowLevelGfx()->DrawBoxMinMax(pBV->GetMin(), pBV->GetMax(), cColor(0,0.5f,1,1));
	}
}

//----------------------------------------------------------------------------

bool cEntitySelectorHighlighter::OnViewportMouseDown()
{
	if(mpMouseDownCallbackObject && mpMouseDownCallback)
		return mpMouseDownCallback(mpMouseDownCallbackObject,NULL, cGuiMessageData());

	return false;
}

//----------------------------------------------------------------------------

bool cEntitySelectorHighlighter::OnViewportMouseUp()
{
	if(mpMouseUpCallbackObject && mpMouseUpCallback)
		return mpMouseUpCallback(mpMouseUpCallbackObject,NULL, cGuiMessageData());

	return false;
}
//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::SetMouseDownCallback(void *apCallbackObject, tGuiCallbackFunc apCallback)
{
	mpMouseDownCallbackObject = apCallbackObject;
	mpMouseDownCallback = apCallback;
}



//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::SetMouseUpCallback(void *apCallbackObject, tGuiCallbackFunc apCallback)
{
	mpMouseUpCallbackObject = apCallbackObject;
	mpMouseUpCallback = apCallback;
}


//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::SetMouseOverCallback(void *apCallbackObject, tGuiCallbackFunc apCallback)
{
	mpMouseOverCallbackObject = apCallbackObject;
	mpMouseOverCallback = apCallback;
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::SetHighlightedEntities(const tEntityWrapperList& alstHighlightedEntities)
{
	mlstHighlightedEntities = alstHighlightedEntities;
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::AddHighlightedEntity(iEntityWrapper* apEntity)
{
	if(apEntity==NULL)
		return;

	tEntityWrapperListIt it = find(mlstHighlightedEntities.begin(), mlstHighlightedEntities.end(), apEntity);
	if(it==mlstHighlightedEntities.end())
		mlstHighlightedEntities.push_back(apEntity);
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::RemoveHighlightedEntity(iEntityWrapper* apEntity)
{
	if(apEntity==NULL)
		return;

	tEntityWrapperListIt it = find(mlstHighlightedEntities.begin(), mlstHighlightedEntities.end(), apEntity);
	if(it!=mlstHighlightedEntities.end())
		mlstHighlightedEntities.erase(it);
}

//----------------------------------------------------------------------------

void cEntitySelectorHighlighter::ClearHighlightedEntities()
{
	mlstHighlightedEntities.clear();
}

//----------------------------------------------------------------------------
// FLOATING LAMP -> POINTLIGHT QUICK CONNECTOR
//----------------------------------------------------------------------------

cEntityWrapperEntity* cEditorEditModeSelect::GetSelectedLamp() const
{
	if(mpEditor == NULL || mpEditorWorld == NULL) return NULL;
	cEditorSelection* pSel = mpEditor->GetSelection();
	if(pSel == NULL || pSel->GetNumEntities() != 1) return NULL;

	iEntityWrapper* pEnt = pSel->GetEntities().front();
	if(pEnt == NULL || pEnt->GetTypeID() != eEditorEntityType_Entity) return NULL;

	cEntityWrapperEntity* pWrapper = (cEntityWrapperEntity*)pEnt;
	if(pWrapper->GetVar(_W("ConnectedLight")) == NULL) return NULL;

	return pWrapper;
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::EnsureLampConnectWidgets()
{
	if(mpBtnLampConnect != NULL || mpEditor == NULL || mpEditor->GetSet() == NULL)
		return;

	cGuiSet* pSet = mpEditor->GetSet();
	mpBtnLampConnect = pSet->CreateWidgetButton(cVector3f(0, 0, 3.5f), cVector2f(116, 24), _W("Connect Light"), NULL, true);
	mpBtnLampConnect->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpBtnLampConnect->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LampConnectButton_Pressed));
	mpBtnLampConnect->SetToolTip(_W("Click, then click a PointLight in the viewport to connect to this lamp"));
	mpBtnLampConnect->SetToolTipEnabled(true);
	mpGfxLampConnectIcon = mpEditor->LoadIconGfx("editmode_lights.tga", cVector2f(14, 14));
	if(mpGfxLampConnectIcon)
		mpBtnLampConnect->SetImage(mpGfxLampConnectIcon, true);
	mpBtnLampConnect->SetVisible(false);
	mpBtnLampConnect->SetEnabled(false);

	mpBtnLampCreateLight = pSet->CreateWidgetButton(cVector3f(0, 0, 3.5f), cVector2f(96, 24), _W("+ PointLight"), NULL, false);
	mpBtnLampCreateLight->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
	mpBtnLampCreateLight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LampCreateLightButton_Pressed));
	mpBtnLampCreateLight->SetToolTip(_W("Create a new PointLight right above this lamp and connect them automatically"));
	mpBtnLampCreateLight->SetToolTipEnabled(true);
	mpBtnLampCreateLight->SetVisible(false);
	mpBtnLampCreateLight->SetEnabled(false);

	mpBtnLampClear = pSet->CreateWidgetButton(cVector3f(0, 0, 3.5f), cVector2f(22, 24), _W("X"), NULL, false);
	mpBtnLampClear->SetDefaultFontSize(cVector2f(11.0f, 11.0f));
	mpBtnLampClear->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(LampClearButton_Pressed));
	mpBtnLampClear->SetToolTip(_W("Disconnect light"));
	mpBtnLampClear->SetToolTipEnabled(true);
	mpBtnLampClear->SetVisible(false);
	mpBtnLampClear->SetEnabled(false);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::HideLampConnectWidgets()
{
	if(mpBtnLampConnect)
	{
		mpBtnLampConnect->SetVisible(false);
		mpBtnLampConnect->SetEnabled(false);
	}
	if(mpBtnLampCreateLight)
	{
		mpBtnLampCreateLight->SetVisible(false);
		mpBtnLampCreateLight->SetEnabled(false);
	}
	if(mpBtnLampClear)
	{
		mpBtnLampClear->SetVisible(false);
		mpBtnLampClear->SetEnabled(false);
	}
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::StartLampConnectMode()
{
	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	if(pLamp == NULL || mpLampLightSelector == NULL) return;

	CancelLampPlaceLightMode();
	mbLampConnectMode = true;
	mlLampConnectEntityID = pLamp->GetID();
	mpLampLightSelector->Reset();
	SetCurrentEntitySelector(mpLampLightSelector);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::StopLampConnectMode()
{
	if(!mbLampConnectMode) return;

	mbLampConnectMode = false;
	mlLampConnectEntityID = -1;
	if(mpLampLightSelector)
		mpLampLightSelector->Reset();
	if(mpCurrentSelector == mpLampLightSelector)
		SetCurrentEntitySelector(NULL);
	SetAllowTransform(true);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::ApplyLampLightConnection(iEntityWrapperLight* apLight)
{
	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	if(pLamp == NULL)
	{
		StopLampConnectMode();
		return;
	}

	tWString sNewLightName = apLight ? cString::To16Char(apLight->GetName()) : _W("");
	cEditorVarInstance* pVar = pLamp->GetVar(_W("ConnectedLight"));
	if(pVar && pVar->GetValue() != sNewLightName)
	{
		cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Connect Lamp Light"));
		iEditorAction* pSetLight = pLamp->CreateActionSetUserVariable(_W("ConnectedLight"), sNewLightName);
		if(pSetLight) pCompound->AddAction(pSetLight);

		// When connecting a light, ensure ConnectionLightAmount is non-zero so it actually responds in-game
		if(!sNewLightName.empty())
		{
			cEditorVarInstance* pAmtVar = pLamp->GetVar(_W("ConnectionLightAmount"));
			if(pAmtVar)
			{
				float fAmt = cString::ToFloat(cString::To8Char(pAmtVar->GetValue()).c_str(), 0.0f);
				if(fAmt <= 0.0001f)
				{
					iEditorAction* pSetAmt = pLamp->CreateActionSetUserVariable(_W("ConnectionLightAmount"), _W("1"));
					if(pSetAmt) pCompound->AddAction(pSetAmt);
				}
			}
		}

		if(!pCompound->IsEmpty())
		{
			mpEditor->AddAction(pCompound);
			mpEditor->SetLayoutNeedsUpdate(true);
		}
		else
		{
			hplDelete(pCompound);
		}
	}

	StopLampConnectMode();
}

//----------------------------------------------------------------------------

cVector3f cEditorEditModeSelect::ComputeSmartLampLightPos(cEntityWrapperEntity* apLamp, cEditorWindowViewport* apViewport) const
{
	if(apLamp == NULL) return 0;

	cVector3f vLightPos = apLamp->GetPosition() + cVector3f(0.0f, 0.40f, 0.0f);
	cBoundingVolume* pBV = apLamp->GetPickBV(apViewport);
	if(pBV == NULL)
		return vLightPos;

	tString sFile;
	apLamp->GetProperty(eEntityStr_Filename, sFile);
	tString sHint = cString::ToLowerCase(apLamp->GetName() + " " + sFile);

	cVector3f vCenter = pBV->GetWorldCenter();
	float fMinY = pBV->GetMin().y;
	float fMaxY = pBV->GetMax().y;
	float fHeight = fMaxY - fMinY;

	// Hanging / ceiling chandeliers: start near the lower bulb/candle ring instead of the ceiling chain
	if(sHint.find("chandelier") != tString::npos ||
	   sHint.find("hanging") != tString::npos ||
	   sHint.find("ceiling") != tString::npos ||
	   sHint.find("pendant") != tString::npos ||
	   sHint.find("chain") != tString::npos)
	{
		float fY = (fHeight > 0.25f) ? (fMinY + fHeight * 0.22f) : (fMinY - 0.12f);
		return cVector3f(vCenter.x, fY, vCenter.z);
	}

	// Wall sconces / mounted wall lamps: start near the upper flame/bulb zone
	if(sHint.find("wall") != tString::npos ||
	   sHint.find("sconce") != tString::npos ||
	   sHint.find("bracket") != tString::npos ||
	   sHint.find("torch_static") != tString::npos)
	{
		float fY = (fHeight > 0.2f) ? (fMinY + fHeight * 0.78f) : (fMaxY + 0.08f);
		return cVector3f(vCenter.x, fY, vCenter.z);
	}

	// Default (candles, table lamps, floor lamps, bonfires): right above top flame
	return cVector3f(vCenter.x, fMaxY + 0.14f, vCenter.z);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::CreateAndConnectPointLightForLamp()
{
	StartLampPlaceLightMode();
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::StartLampPlaceLightMode()
{
	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	if(pLamp == NULL || mpEditorWorld == NULL) return;

	StopLampConnectMode();
	CancelLampPlaceLightMode();

	cEditorWindowViewport* pVP = mpEditor->GetFocusedViewport();
	mvLampPlacePos = ComputeSmartLampLightPos(pLamp, pVP);
	mfLampPlaceDefaultY = mvLampPlacePos.y;
	mfLampPlaceRadius = 4.0f;

	cBoundingVolume* pBV = pLamp->GetPickBV(pVP);
	if(pBV)
	{
		mfLampPlaceLampMinY = pBV->GetMin().y;
		mfLampPlaceLampMaxY = pBV->GetMax().y;
	}
	else
	{
		mfLampPlaceLampMinY = pLamp->GetPosition().y - 0.25f;
		mfLampPlaceLampMaxY = pLamp->GetPosition().y + 0.50f;
	}

	mbLampPlaceMode = true;
	mbLampPlaceIgnoreNextMouseUp = false;
	mbLampPlaceHasMouseRef = false;
	mpLampPlaceLastViewport = NULL;
	mbLampPlaceRadiusKeyHeld = false;
	mlLampPlaceEntityID = pLamp->GetID();
	SetAllowTransform(false);

	// Spawn a live real-time PointLight preview in the scene so lighting can be judged interactively
	if(cWorld* pWorld = mpEditorWorld->GetWorld())
	{
		mpLampPlacePreviewLight = pWorld->CreateLightPoint("Toolhub_LampPlacePreview");
		if(mpLampPlacePreviewLight)
		{
			mpLampPlacePreviewLight->SetPosition(mvLampPlacePos);
			mpLampPlacePreviewLight->SetRadius(mfLampPlaceRadius);
			mpLampPlacePreviewLight->SetDiffuseColor(cColor(0.95f, 0.72f, 0.42f, 1.0f));
			mpLampPlacePreviewLight->SetVisible(true);
		}
	}
}

//----------------------------------------------------------------------------

bool cEditorEditModeSelect::OnViewportMouseWheel(int alDelta, bool abCtrl, bool abShift)
{
	if(mbLampPlaceMode && abCtrl)
	{
		float fStep = abShift ? 0.25f : 0.5f;
		mfLampPlaceRadius = cMath::Clamp(mfLampPlaceRadius + (float)alDelta * fStep, 0.5f, 20.0f);
		if(mpLampPlacePreviewLight)
			mpLampPlacePreviewLight->SetRadius(mfLampPlaceRadius);
		return true;
	}
	return false;
}

bool cEditorEditModeSelect::OnEscapePressed()
{
	if(mbLampPlaceMode)
	{
		CancelLampPlaceLightMode();
		return true;
	}
	if(mbLampConnectMode)
	{
		StopLampConnectMode();
		return true;
	}
	return false;
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::UpdateLampPlaceLightMode()
{
	if(!mbLampPlaceMode || mpEditor == NULL) return;

	cEditorWindowViewport* pVP = mpEditor->GetFocusedViewport();
	if(pVP == NULL || !pVP->IsActive()) return;

	// Don't adjust light height/radius while orbiting camera (Alt+drag) or typing in a TextBox!
	if(mpEditor->GetFlags(eEditorFlag_ViewModeActive))
	{
		mbLampPlaceHasMouseRef = false;
		return;
	}
	bool bTypingInTextBox = (mpEditor->GetSet() && mpEditor->GetSet()->GetFocusedWidget() &&
							 mpEditor->GetSet()->GetFocusedWidget()->GetType() == eWidgetType_TextBox);

	iKeyboard* pKB = mpEditor->GetEngine()->GetInput()->GetKeyboard();
	bool bShift = pKB && (pKB->KeyIsDown(eKey_LeftShift) || pKB->KeyIsDown(eKey_RightShift));

	// Reset back to smart starting height with Home
	if(pKB && !bTypingInTextBox && pKB->KeyIsDown(eKey_Home))
	{
		mvLampPlacePos.y = mfLampPlaceDefaultY;
	}

	// Adjust preview light radius live with Left/Right arrows or Numpad +/- (safe on all keyboard layouts!)
	if(pKB && !bTypingInTextBox)
	{
		bool bGrow   = pKB->KeyIsDown(eKey_Right) || pKB->KeyIsDown(eKey_KP_Plus);
		bool bShrink = pKB->KeyIsDown(eKey_Left)  || pKB->KeyIsDown(eKey_KP_Minus);
		if(bGrow || bShrink)
		{
			if(!mbLampPlaceRadiusKeyHeld)
			{
				float fStep = bShift ? 0.25f : 0.5f;
				mfLampPlaceRadius = cMath::Clamp(mfLampPlaceRadius + (bGrow ? fStep : -fStep), 0.5f, 20.0f);
				mbLampPlaceRadiusKeyHeld = true;
			}
		}
		else
		{
			mbLampPlaceRadiusKeyHeld = false;
		}
	}

	// Compute cursor projection onto the lamp's vertical Y axis (closest point between camera ray & vertical line)
	const cVector2f& vMouseVP = pVP->GetMouseViewportPosition();
	cVector3f vRayStart = pVP->GetUnprojectedStart();
	cVector3f vRayDir   = pVP->GetUnprojectedDir();
	vRayDir.Normalize();

	// Vertical axis: L(t) = (X0, t, Z0), direction u = (0, 1, 0)
	// Ray: R(s) = P + s*D
	// Closest point parameter t on vertical axis:
	//   b = u.D = D.y,  w = (X0, 0, Z0) - P
	//   d = u.w = -P.y, e = D.w
	//   denom = 1 - b^2
	//   t = (b*e - d) / denom
	float fB = vRayDir.y;
	float fDenom = 1.0f - fB * fB;
	bool bHaveRayY = (fDenom > 0.03f);
	float fCurRayY = mvLampPlacePos.y;
	if(bHaveRayY)
	{
		cVector3f vW(mvLampPlacePos.x - vRayStart.x, -vRayStart.y, mvLampPlacePos.z - vRayStart.z);
		float fD = -vRayStart.y;
		float fE = cMath::Vector3Dot(vRayDir, vW);
		fCurRayY = (fB * fE - fD) / fDenom;
	}

	// Reset mouse reference if user moved cursor across viewports in 4-viewport mode
	if(pVP != mpLampPlaceLastViewport)
	{
		mbLampPlaceHasMouseRef = false;
		mpLampPlaceLastViewport = pVP;
	}

	// Wait until the cursor is actually inside the viewport before capturing initial reference
	const cVector2f& vVpSz = pVP->GetGuiViewportSize();
	bool bCursorInVP = (vMouseVP.x >= 0.0f && vMouseVP.x <= vVpSz.x && vMouseVP.y >= 0.0f && vMouseVP.y <= vVpSz.y);
	if(bCursorInVP)
	{
		if(!mbLampPlaceHasMouseRef)
		{
			mfLampPlaceLastRayY = fCurRayY;
			mfLampPlaceLastMouseY = vMouseVP.y;
			mbLampPlaceHasMouseRef = true;
		}
		else
		{
			float fMouseDY = vMouseVP.y - mfLampPlaceLastMouseY;
			if(cMath::Abs(fMouseDY) > 0.01f)
			{
				float fDeltaY = 0.0f;
				if(bHaveRayY)
				{
					fDeltaY = fCurRayY - mfLampPlaceLastRayY;
					// Clamp extreme single-frame jumps near horizon angles
					fDeltaY = cMath::Clamp(fDeltaY, -1.5f, 1.5f);
				}
				else
				{
					// Top-down orthographic fallback: screen up raises light
					fDeltaY = -fMouseDY * 0.012f;
				}

				if(bShift)
					fDeltaY *= 0.25f;

				float fMinAllowed = mfLampPlaceLampMinY - 4.0f;
				float fMaxAllowed = mfLampPlaceLampMaxY + 4.0f;
				mvLampPlacePos.y = cMath::Clamp(mvLampPlacePos.y + fDeltaY, fMinAllowed, fMaxAllowed);
			}
			mfLampPlaceLastRayY = fCurRayY;
			mfLampPlaceLastMouseY = vMouseVP.y;
		}
	}

	if(mpLampPlacePreviewLight)
	{
		mpLampPlacePreviewLight->SetPosition(mvLampPlacePos);
		mpLampPlacePreviewLight->SetRadius(mfLampPlaceRadius);
	}
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::ConfirmLampPlaceLightMode()
{
	if(!mbLampPlaceMode) return;

	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	cVector3f vFinalPos = mvLampPlacePos;
	float fFinalRadius = mfLampPlaceRadius;

	// Tear down preview light before committing the real undoable PointLight entity
	CancelLampPlaceLightMode();

	if(pLamp == NULL || mpEditorWorld == NULL) return;

	// Find the registered PointLight entity type in this world
	iEntityWrapperType* pPointLightType = NULL;
	for(int i = 0; i < mpEditorWorld->GetEntityTypeNum(); ++i)
	{
		iEntityWrapperType* pType = mpEditorWorld->GetEntityType(i);
		if(pType && pType->GetID() == eEditorEntityType_Light)
		{
			iEntityWrapperTypeLight* pLightType = (iEntityWrapperTypeLight*)pType;
			if(pLightType->GetLightType() == eEditorEntityLightType_Point)
			{
				pPointLightType = pType;
				break;
			}
		}
	}
	if(pPointLightType == NULL) return;

	iEntityWrapperData* pData = pPointLightType->CreateData();
	if(pData == NULL) return;

	int lNewID = mpEditorWorld->GetFreeID();
	tString sNewName = mpEditorWorld->GenerateName(pLamp->GetName() + "_Light");
	pData->SetID(lNewID);
	pData->SetName(sNewName);
	pData->SetVec3f(eObjVec3f_Position, vFinalPos);
	pData->SetFloat(eLightFloat_Radius, fFinalRadius);
	// In HPL2 (LuxProp_Lamp), ConnectedLight is additive on top of Base Diffuse:
	// finalColor = BaseDiffuse + lampLightColor * ConnectionLightAmount * LitAlpha.
	// Keeping BaseDiffuse black (0,0,0,0) and Active=true ensures Conn. Amount & Lit work 1:1 in-game!
	pData->SetColor(eLightCol_Diffuse, cColor(0.0f, 0.0f, 0.0f, 0.0f));
	pData->SetBool(eObjBool_Active, true);

	cEditorActionCompoundAction* pCompound = hplNew(cEditorActionCompoundAction, ("Create & Connect Lamp PointLight"));
	pCompound->AddAction(hplNew(cEditorActionObjectCreate, (mpEditorWorld, pData)));

	iEditorAction* pLinkAction = pLamp->CreateActionSetUserVariable(_W("ConnectedLight"), cString::To16Char(sNewName));
	if(pLinkAction) pCompound->AddAction(pLinkAction);

	cEditorVarInstance* pAmtVar = pLamp->GetVar(_W("ConnectionLightAmount"));
	if(pAmtVar)
	{
		float fAmt = cString::ToFloat(cString::To8Char(pAmtVar->GetValue()).c_str(), 0.0f);
		if(fAmt <= 0.0001f)
		{
			iEditorAction* pSetAmt = pLamp->CreateActionSetUserVariable(_W("ConnectionLightAmount"), _W("1"));
			if(pSetAmt) pCompound->AddAction(pSetAmt);
		}
	}

	mpEditor->AddAction(pCompound);
	mpEditor->SetLayoutNeedsUpdate(true);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::CancelLampPlaceLightMode()
{
	if(mpLampPlacePreviewLight)
	{
		if(mpEditorWorld && mpEditorWorld->GetWorld())
			mpEditorWorld->GetWorld()->DestroyLight(mpLampPlacePreviewLight);
		mpLampPlacePreviewLight = NULL;
	}

	if(!mbLampPlaceMode) return;

	mbLampPlaceMode = false;
	mbLampPlaceHasMouseRef = false;
	mpLampPlaceLastViewport = NULL;
	mlLampPlaceEntityID = -1;
	SetAllowTransform(true);
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::UpdateLampConnectOverlay()
{
	if(mpEditor == NULL || mpEditor->GetCurrentEditMode() != this || mpEditor->GetFlags(eEditorFlag_PopUpActive))
	{
		HideLampConnectWidgets();
		return;
	}

	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	cEditorWindowViewport* pVP = mpEditor->GetFocusedViewport();
	if(pLamp == NULL || pVP == NULL || !pVP->IsActive())
	{
		HideLampConnectWidgets();
		return;
	}

	EnsureLampConnectWidgets();
	if(mpBtnLampConnect == NULL || mpBtnLampClear == NULL)
		return;

	cVector3f vTopPos = pLamp->GetPosition() + cVector3f(0, 0.55f, 0);
	cBoundingVolume* pBV = pLamp->GetPickBV(pVP);
	if(pBV)
	{
		cVector3f vCenter = pBV->GetWorldCenter();
		vTopPos = cVector3f(vCenter.x, pBV->GetMax().y + 0.18f, vCenter.z);
	}

	cVector2f vLocalPx;
	if(!ProjectWorldToViewport2D(pVP, vTopPos, vLocalPx))
	{
		HideLampConnectWidgets();
		return;
	}

	cEditorVarInstance* pVar = pLamp->GetVar(_W("ConnectedLight"));
	tWString sConnected = pVar ? pVar->GetValue() : _W("");

	tWString sLabel;
	bool bShowCreate = false;
	bool bShowClear = false;
	if(mbLampPlaceMode)
	{
		float fRelY = mvLampPlacePos.y - pLamp->GetPosition().y;
		char buf[96];
		snprintf(buf, sizeof(buf), "Place Light  Y:%+.2fm  R:%.1fm  (LMB: OK)", fRelY, mfLampPlaceRadius);
		sLabel = cString::To16Char(buf);
		bShowClear = true;
		mpBtnLampConnect->SetToolTip(_W("Move mouse up/down: height (Shift: fine) | Ctrl+Wheel or Left/Right: radius | Home: reset | LMB/Enter: confirm | RMB/Esc: cancel"));
		mpBtnLampClear->SetToolTip(_W("Cancel PointLight placement (Esc / Right-click)"));
	}
	else if(mbLampConnectMode)
	{
		iEntityWrapperLight* pHover = mpLampLightSelector ? mpLampLightSelector->GetHoveredLight() : NULL;
		if(pHover)
			sLabel = _W("Link -> ") + cString::To16Char(pHover->GetName());
		else
			sLabel = _W("Pick a PointLight...");
		bShowClear = true;
		mpBtnLampConnect->SetToolTip(_W("Click a PointLight in the viewport to connect (Right-click or Esc to cancel)"));
		mpBtnLampClear->SetToolTip(_W("Cancel light connection (Esc / Right-click)"));
	}
	else if(!sConnected.empty())
	{
		sLabel = _W("Light: ") + sConnected;
		bShowClear = true;
		mpBtnLampConnect->SetToolTip(_W("Connected to ") + sConnected + _W(" — click to reconnect to another PointLight (edit settings in the Light tab)"));
		mpBtnLampClear->SetToolTip(_W("Disconnect ") + sConnected);
	}
	else
	{
		sLabel = _W("Connect Light");
		bShowCreate = true;
		bShowClear = false;
		mpBtnLampConnect->SetToolTip(_W("Click, then click an existing PointLight in the viewport to connect"));
	}

	mpBtnLampConnect->SetText(sLabel);
	mpBtnLampConnect->SetPressed(mbLampConnectMode || mbLampPlaceMode, false);

	float fBtnW = cMath::Clamp(34.0f + (float)sLabel.size() * 7.0f, 110.0f, 320.0f);
	float fBtnH = 24.0f;
	float fCreateW = bShowCreate ? 94.0f : 0.0f;
	float fCreateGap = bShowCreate ? 3.0f : 0.0f;
	float fClearW = bShowClear ? 22.0f : 0.0f;
	float fClearGap = bShowClear ? 2.0f : 0.0f;
	float fTotalW = fCreateW + fCreateGap + fBtnW + fClearGap + fClearW;

	const cVector3f& vVpPos = pVP->GetGuiViewportPos();
	const cVector2f& vVpSize = pVP->GetGuiViewportSize();

	float fMinX = vVpPos.x + 8.0f;
	float fMaxX = cMath::Max(fMinX, vVpPos.x + vVpSize.x - fTotalW - 8.0f);
	float fMinY = vVpPos.y + 8.0f;
	float fMaxY = cMath::Max(fMinY, vVpPos.y + vVpSize.y - fBtnH - 8.0f);

	float fPosX = cMath::Clamp(vVpPos.x + vLocalPx.x - fTotalW * 0.5f, fMinX, fMaxX);
	float fPosY = cMath::Clamp(vVpPos.y + vLocalPx.y - fBtnH - 12.0f, fMinY, fMaxY);

	float fCurX = fPosX;
	if(bShowCreate && mpBtnLampCreateLight)
	{
		mpBtnLampCreateLight->SetSize(cVector2f(fCreateW, fBtnH));
		mpBtnLampCreateLight->SetPosition(cVector3f(fCurX, fPosY, 3.5f));
		mpBtnLampCreateLight->SetVisible(true);
		mpBtnLampCreateLight->SetEnabled(true);
		fCurX += fCreateW + fCreateGap;
	}
	else if(mpBtnLampCreateLight)
	{
		mpBtnLampCreateLight->SetVisible(false);
		mpBtnLampCreateLight->SetEnabled(false);
	}

	mpBtnLampConnect->SetSize(cVector2f(fBtnW, fBtnH));
	mpBtnLampConnect->SetPosition(cVector3f(fCurX, fPosY, 3.5f));
	mpBtnLampConnect->SetVisible(true);
	mpBtnLampConnect->SetEnabled(true);
	fCurX += fBtnW + fClearGap;

	if(bShowClear)
	{
		mpBtnLampClear->SetSize(cVector2f(fClearW, fBtnH));
		mpBtnLampClear->SetPosition(cVector3f(fCurX, fPosY, 3.5f));
		mpBtnLampClear->SetVisible(true);
		mpBtnLampClear->SetEnabled(true);
	}
	else
	{
		mpBtnLampClear->SetVisible(false);
		mpBtnLampClear->SetEnabled(false);
	}
}

//----------------------------------------------------------------------------

void cEditorEditModeSelect::DrawLampConnectionOverlay(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{
	cEntityWrapperEntity* pLamp = GetSelectedLamp();
	if(pLamp == NULL || mpEditorWorld == NULL) return;

	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
	cVector3f vLampPos = pLamp->GetPosition();

	// Interactive PointLight vertical placement guide & live radius preview
	if(mbLampPlaceMode)
	{
		apFunctions->SetDepthTest(false);

		float fRailMinY = cMath::Min(mfLampPlaceLampMinY - 0.8f, mvLampPlacePos.y - 0.5f);
		float fRailMaxY = cMath::Max(mfLampPlaceLampMaxY + 0.8f, mvLampPlacePos.y + 0.5f);
		cVector3f vRailBot(mvLampPlacePos.x, fRailMinY, mvLampPlacePos.z);
		cVector3f vRailTop(mvLampPlacePos.x, fRailMaxY, mvLampPlacePos.z);

		// Vertical guide rail
		pGfx->DrawLine(vRailBot, vRailTop, cColor(0.35f, 0.78f, 1.0f, 0.55f));

		// Subtle horizontal tick at smart default height
		cVector3f vDefPos(mvLampPlacePos.x, mfLampPlaceDefaultY, mvLampPlacePos.z);
		pGfx->DrawLine(vDefPos - cVector3f(0.14f, 0, 0), vDefPos + cVector3f(0.14f, 0, 0), cColor(0.35f, 0.78f, 1.0f, 0.80f));
		pGfx->DrawLine(vDefPos - cVector3f(0, 0, 0.14f), vDefPos + cVector3f(0, 0, 0.14f), cColor(0.35f, 0.78f, 1.0f, 0.80f));

		// Glowing tether from lamp center to live preview PointLight
		cColor colGold(1.0f, 0.82f, 0.28f, 0.98f);
		pGfx->DrawLine(vLampPos, mvLampPlacePos, colGold);
		pGfx->DrawSphere(vLampPos, 0.06f, colGold);

		// Bright core + crosshair at preview PointLight position
		pGfx->DrawSphere(mvLampPlacePos, 0.13f, colGold);
		pGfx->DrawLine(mvLampPlacePos - cVector3f(0.24f, 0, 0), mvLampPlacePos + cVector3f(0.24f, 0, 0), cColor(1.0f, 0.95f, 0.70f, 0.95f));
		pGfx->DrawLine(mvLampPlacePos - cVector3f(0, 0, 0.24f), mvLampPlacePos + cVector3f(0, 0, 0.24f), cColor(1.0f, 0.95f, 0.70f, 0.95f));

		// Subtle 3D light radius ring (horizontal XZ circle)
		const int kRingSegs = 36;
		cColor colRad(1.0f, 0.76f, 0.34f, 0.36f);
		for(int i = 0; i < kRingSegs; ++i)
		{
			float a0 = ((float)i / (float)kRingSegs) * k2Pif;
			float a1 = ((float)(i + 1) / (float)kRingSegs) * k2Pif;
			cVector3f p0 = mvLampPlacePos + cVector3f(cosf(a0) * mfLampPlaceRadius, 0.0f, sinf(a0) * mfLampPlaceRadius);
			cVector3f p1 = mvLampPlacePos + cVector3f(cosf(a1) * mfLampPlaceRadius, 0.0f, sinf(a1) * mfLampPlaceRadius);
			pGfx->DrawLine(p0, p1, colRad);
		}

		apFunctions->SetDepthTest(true);
		return;
	}

	// Draw existing ConnectedLight link when selected (and not overriding in pick mode)
	cEditorVarInstance* pVar = pLamp->GetVar(_W("ConnectedLight"));
	if(pVar && !pVar->GetValue().empty())
	{
		tString sLightName = cString::To8Char(pVar->GetValue());
		iEntityWrapper* pEnt = mpEditorWorld->GetEntityByName(sLightName);
		if(pEnt && pEnt->GetTypeID() == eEditorEntityType_Light)
		{
			cVector3f vLightPos = pEnt->GetPosition();
			cColor colLink = mbLampConnectMode ? cColor(1.0f, 0.78f, 0.22f, 0.35f) : cColor(1.0f, 0.78f, 0.22f, 0.92f);

			apFunctions->SetDepthTest(false);
			pGfx->DrawLine(vLampPos, vLightPos, colLink);
			pGfx->DrawSphere(vLightPos, 0.16f, colLink);
			pGfx->DrawSphere(vLampPos, 0.08f, colLink);
			apFunctions->SetDepthTest(true);
		}
	}
}

//----------------------------------------------------------------------------

bool cEditorEditModeSelect::LampConnectButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbLampPlaceMode)
		ConfirmLampPlaceLightMode();
	else if(mbLampConnectMode)
		StopLampConnectMode();
	else
		StartLampConnectMode();
	if(mpEditor && mpEditor->GetSet())
		mpEditor->GetSet()->SetFocusedWidget(NULL);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorEditModeSelect, LampConnectButton_Pressed);

//----------------------------------------------------------------------------

bool cEditorEditModeSelect::LampCreateLightButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	CreateAndConnectPointLightForLamp();
	if(mpEditor && mpEditor->GetSet())
		mpEditor->GetSet()->SetFocusedWidget(NULL);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorEditModeSelect, LampCreateLightButton_Pressed);

//----------------------------------------------------------------------------

bool cEditorEditModeSelect::LampClearButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbLampPlaceMode)
		CancelLampPlaceLightMode();
	else if(mbLampConnectMode)
		StopLampConnectMode();
	else
		ApplyLampLightConnection(NULL);
	if(mpEditor && mpEditor->GetSet())
		mpEditor->GetSet()->SetFocusedWidget(NULL);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorEditModeSelect, LampClearButton_Pressed);

//----------------------------------------------------------------------------
// cEntitySelectorLampLight
//----------------------------------------------------------------------------

cEntitySelectorLampLight::cEntitySelectorLampLight(cEditorEditModeSelect* apEditMode) : iEntitySelector(apEditMode)
{
	mpHoveredLight = NULL;
	mpFilter = hplNew(cUIPickFilter, ("LampLightConnect filter"));
	mpFilter->SetTypeFilter(eEditorEntityType_Light, true);
}

cEntitySelectorLampLight::~cEntitySelectorLampLight()
{
	hplDelete(mpFilter);
}

void cEntitySelectorLampLight::Reset()
{
	mpHoveredLight = NULL;
}

void cEntitySelectorLampLight::OnSetCurrent(bool abX)
{
	mpEditMode->SetAllowTransform(!abX);
	if(!abX)
		mpHoveredLight = NULL;
}

iEntityWrapperLight* cEntitySelectorLampLight::PickLightUnderCursor(cEditorWindowViewport* apViewport)
{
	if(apViewport == NULL) return NULL;
	iEditorWorld* pWorld = mpEditMode->GetEditorWorld();
	if(pWorld == NULL) return NULL;

	// 1. Standard ray pick filtered to lights (prioritizing PointLights)
	cEntityPicker* pPicker = pWorld->GetPicker();
	mpFilter->SetViewport(apViewport);
	pPicker->SetPickFilter(mpFilter);
	mpRay->SetViewport(apViewport);
	pPicker->SetPickMethod(mpRay);
	pPicker->Update();

	iEntityWrapper* pClosest = pPicker->GetClosestPick();
	if(pClosest && pClosest->GetTypeID() == eEditorEntityType_Light)
		return (iEntityWrapperLight*)pClosest;

	// 2. Forgiving screen-space proximity pick (24px radius) so small PointLight icons are effortless to click
	const cVector2f& vMouseVP = apViewport->GetMouseViewportPosition();
	float fBestDistSq = 24.0f * 24.0f;
	iEntityWrapperLight* pBestLight = NULL;

	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || !pEnt->IsVisible() || pEnt->GetTypeID() != eEditorEntityType_Light)
			continue;

		iEntityWrapperLight* pLight = (iEntityWrapperLight*)pEnt;
		if(pLight->GetLightType() == eEditorEntityLightType_Box)
			continue;

		cVector2f vLightPx;
		if(!ProjectWorldToViewport2D(apViewport, pLight->GetPosition(), vLightPx))
			continue;

		float fDx = vLightPx.x - vMouseVP.x;
		float fDy = vLightPx.y - vMouseVP.y;
		float fDistSq = fDx * fDx + fDy * fDy;

		// Slight preference for PointLights if two lights overlap
		if(pLight->GetLightType() != eEditorEntityLightType_Point)
			fDistSq += 36.0f;

		if(fDistSq < fBestDistSq)
		{
			fBestDistSq = fDistSq;
			pBestLight = pLight;
		}
	}

	return pBestLight;
}

void cEntitySelectorLampLight::OnEditorUpdate()
{
	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	mpHoveredLight = PickLightUnderCursor(pViewport);
}

bool cEntitySelectorLampLight::OnViewportMouseDown()
{
	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	mpHoveredLight = PickLightUnderCursor(pViewport);
	return true;
}

bool cEntitySelectorLampLight::OnViewportMouseUp()
{
	cEditorWindowViewport* pViewport = mpEditMode->GetEditor()->GetFocusedViewport();
	mpHoveredLight = PickLightUnderCursor(pViewport);

	if(mpHoveredLight)
		mpEditMode->ApplyLampLightConnection(mpHoveredLight);
	else
		mpEditMode->StopLampConnectMode();

	return true;
}

void cEntitySelectorLampLight::Draw(cEditorWindowViewport* apViewport, cRendererCallbackFunctions* apFunctions)
{
	cEntityWrapperEntity* pLamp = mpEditMode->GetSelectedLamp();
	iEditorWorld* pWorld = mpEditMode->GetEditorWorld();
	if(pLamp == NULL || pWorld == NULL) return;

	iLowLevelGraphics* pGfx = apFunctions->GetLowLevelGfx();
	apFunctions->SetDepthTest(false);

	// Highlight every visible PointLight as an easy clickable target
	tEntityWrapperMap& mapEnts = pWorld->GetEntities();
	for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
	{
		iEntityWrapper* pEnt = it->second;
		if(pEnt == NULL || !pEnt->IsVisible() || pEnt->GetTypeID() != eEditorEntityType_Light)
			continue;

		iEntityWrapperLight* pLight = (iEntityWrapperLight*)pEnt;
		if(pLight->GetLightType() != eEditorEntityLightType_Point && pLight != mpHoveredLight)
			continue;

		bool bHovered = (pLight == mpHoveredLight);
		cColor colRing = bHovered ? cColor(0.25f, 0.96f, 0.65f, 1.0f) : cColor(1.0f, 0.78f, 0.22f, 0.85f);
		float fRad = bHovered ? 0.24f : 0.16f;
		pGfx->DrawSphere(pLight->GetPosition(), fRad, colRing);
	}

	// Draw live glowing tether from lamp to hovered light (or aiming ray in focused viewport)
	cVector3f vStart = pLamp->GetPosition();
	if(mpHoveredLight)
	{
		cVector3f vEnd = mpHoveredLight->GetPosition();
		cColor colSnap(0.25f, 0.96f, 0.65f, 1.0f);
		pGfx->DrawLine(vStart, vEnd, colSnap);
		pGfx->DrawSphere((vStart + vEnd) * 0.5f, 0.06f, colSnap);
		mpHoveredLight->Draw(apViewport, apFunctions, NULL, true, colSnap, cColor(0.5f, 1.0f));
	}
	else if(apViewport == mpEditMode->GetEditor()->GetFocusedViewport())
	{
		cVector3f vRayStart = apViewport->GetUnprojectedStart();
		cVector3f vRayDir = apViewport->GetUnprojectedDir();
		float fDist = cMath::Max(1.0f, cMath::Vector3Dist(vRayStart, vStart));
		cVector3f vAimEnd = vRayStart + vRayDir * fDist;
		cColor colAim(0.35f, 0.72f, 1.0f, 0.95f);
		pGfx->DrawLine(vStart, vAimEnd, colAim);
		pGfx->DrawSphere(vAimEnd, 0.07f, colAim);
	}

	apFunctions->SetDepthTest(true);
}

//----------------------------------------------------------------------------





