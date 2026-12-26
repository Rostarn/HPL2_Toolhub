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

#include "EditorWindowEntityEditBoxSubMesh.h"

#include "EntityWrapperBody.h"
#include "EntityWrapperBodyShape.h"

#include "EditorEditModeSelect.h"

#include "EditorWindowViewport.h"
#include "EditorWorld.h"

#include "EditorActionEntity.h"
#include "EditorActionMisc.h"
#include "EditorActionsSubMesh.h"
#include "EngineEntity.h"

#include "EntityWrapperSubMesh.h"

#include "EditorWindowEntityEditBoxJoint.h"

//----------------------------------------------------------------------------

int cEditorWindowEntityEditBoxSubMesh::mlLastFitShapeIdx = 0;
int cEditorWindowEntityEditBoxSubMesh::mlLastFitAxisIdx = 0;

static eEditorBodyShape FitDropdownIndexToBodyShape(int alIdx)
{
	switch(alIdx)
	{
	case 0: return eEditorBodyShape_Box;
	case 1: return eEditorBodyShape_Sphere;
	case 2: return eEditorBodyShape_Cylinder;
	case 3: return eEditorBodyShape_Capsule;
	default: return eEditorBodyShape_Box;
	}
}

static iEditorAction* CreateSubMeshesSnapFloorAction(const tEntityWrapperList& alstSubMeshes)
{
	cVector3f vMin, vMax;
	if(cEntityWrapperBodyShape::ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax) == false)
		return NULL;
	if(fabsf(vMin.y) < 1e-4f)
		return NULL;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Snap Mesh to Floor"));
	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt == NULL || pEnt->CanTranslate() == false) continue;
		cVector3f vNewPos = pEnt->GetPosition() + cVector3f(0.0f, -vMin.y, 0.0f);
		pComp->AddAction(pEnt->CreateSetPropertyActionVector3f(eObjVec3f_Position, vNewPos));
	}
	if(pComp->IsEmpty())
	{
		hplDelete(pComp);
		return NULL;
	}
	return pComp;
}

static iEditorAction* CreateSubMeshesCenterXZAction(const tEntityWrapperList& alstSubMeshes)
{
	cVector3f vMin, vMax;
	if(cEntityWrapperBodyShape::ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax) == false)
		return NULL;
	cVector3f vCenter = (vMin + vMax) * 0.5f;
	if(fabsf(vCenter.x) < 1e-4f && fabsf(vCenter.z) < 1e-4f)
		return NULL;

	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Center Mesh X/Z"));
	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt == NULL || pEnt->CanTranslate() == false) continue;
		cVector3f vNewPos = pEnt->GetPosition() - cVector3f(vCenter.x, 0.0f, vCenter.z);
		pComp->AddAction(pEnt->CreateSetPropertyActionVector3f(eObjVec3f_Position, vNewPos));
	}
	if(pComp->IsEmpty())
	{
		hplDelete(pComp);
		return NULL;
	}
	return pComp;
}

static iEditorAction* CreateSubMeshesRescaleHeightAction(const tEntityWrapperList& alstSubMeshes, float afTargetHeight)
{
	if(afTargetHeight < 0.01f)
		return NULL;
	cVector3f vMin, vMax;
	if(cEntityWrapperBodyShape::ComputeSubMeshesWorldBounds(alstSubMeshes, vMin, vMax) == false)
		return NULL;
	float fCurH = vMax.y - vMin.y;
	if(fCurH < 1e-4f)
		return NULL;

	float fRatio = afTargetHeight / fCurH;
	if(fabsf(fRatio - 1.0f) < 1e-4f)
		return NULL;

	cVector3f vAnchor((vMin.x + vMax.x) * 0.5f, vMin.y, (vMin.z + vMax.z) * 0.5f);
	cEditorActionCompoundAction* pComp = hplNew(cEditorActionCompoundAction, ("Rescale Mesh to Target Height"));
	for(tEntityWrapperList::const_iterator it = alstSubMeshes.begin(); it != alstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pEnt = *it;
		if(pEnt == NULL || pEnt->CanTranslate() == false || pEnt->GetScaleType() == eScaleType_None) continue;
		cVector3f vNewScale = pEnt->GetScale() * fRatio;
		cVector3f vNewPos = vAnchor + (pEnt->GetPosition() - vAnchor) * fRatio;
		pComp->AddAction(pEnt->CreateSetPropertyActionVector3f(eObjVec3f_Scale, vNewScale));
		pComp->AddAction(pEnt->CreateSetPropertyActionVector3f(eObjVec3f_Position, vNewPos));
	}
	if(pComp->IsEmpty())
	{
		hplDelete(pComp);
		return NULL;
	}
	return pComp;
}

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// SUBMESH EDIT BOX
//////////////////////////////////////////////////////////////////////////////

cEditorWindowEntityEditBoxSubMesh::cEditorWindowEntityEditBoxSubMesh(cEditorEditModeSelect* apEditMode,cEntityWrapperSubMesh* apObject) : cEditorWindowEntityEditBox(apEditMode,apObject)
{
	mpEntity = apObject;
	mpBEditMaterial = NULL;
	mpGMeshUtils = NULL;
	mpBSnapFloor = NULL;
	mpBCenterXZ = NULL;
	mpInpTargetHeight = NULL;
	mpBRescaleHeight = NULL;
	mpGFitCollider = NULL;
	mpInpFitShape = NULL;
	mpInpFitAxis = NULL;
	mpBFitShape = NULL;
	mpBCreateBodyFromMesh = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxSubMesh::~cEditorWindowEntityEditBoxSubMesh()
{
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSubMesh::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);
	AddPropertyScale(mpTabGeneral);

	cVector3f vPos = cVector3f(10,10,0.1f);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y +5;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y +5;
	mpInpRotation->SetPosition(vPos);
	vPos.y += mpInpRotation->GetSize().y +5;
	mpInpScale->SetPosition(vPos);
	vPos.y += mpInpScale->GetSize().y +5;

	mpInpMaterial = CreateInputFile(vPos, _W("Material"), "", mpTabGeneral);
	mpInpMaterial->SetBrowserType(eEditorResourceType_Material);
	vPos.y += mpInpMaterial->GetSize().y + 6;

	if(mpEditor && mpEditor->GetToolhubHost())
	{
		mpBEditMaterial = mpSet->CreateWidgetButton(cVector3f(10, vPos.y, 0.1f), cVector2f(164, 24), _W("Edit Material (.mat)"), mpTabGeneral);
		mpBEditMaterial->SetDefaultFontSize(cVector2f(11.5f, 11.5f));
		mpBEditMaterial->SetToolTip(_W("Open this submesh's material directly in the Material Editor tab"));
		mpBEditMaterial->SetToolTipEnabled(true);
		mpBEditMaterial->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
		vPos.y += 30;
	}

	////////////////////////////////////////
	// Mesh & Pivot Utilities
	vPos.y += 6;
	mpGMeshUtils = mpSet->CreateWidgetGroup(cVector3f(6, vPos.y, 0.1f), cVector2f(172, 108), _W("Mesh & Pivot Tools"), mpTabGeneral);

	mpBSnapFloor = mpSet->CreateWidgetButton(cVector3f(8, 16, 0.1f), cVector2f(76, 24), _W("Floor Y=0"), mpGMeshUtils);
	mpBSnapFloor->SetDefaultFontSize(cVector2f(11.0f));
	mpBSnapFloor->SetToolTip(_W("Move mesh vertically so its lowest vertex rests cleanly on Y = 0"));
	mpBSnapFloor->SetToolTipEnabled(true);
	mpBSnapFloor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBCenterXZ = mpSet->CreateWidgetButton(cVector3f(88, 16, 0.1f), cVector2f(76, 24), _W("Center XZ"), mpGMeshUtils);
	mpBCenterXZ->SetDefaultFontSize(cVector2f(11.0f));
	mpBCenterXZ->SetToolTip(_W("Center mesh horizontally around world X = 0, Z = 0"));
	mpBCenterXZ->SetToolTipEnabled(true);
	mpBCenterXZ->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpInpTargetHeight = CreateInputNumber(cVector3f(8, 48, 0.1f), _W("Target H (m)"), "", mpGMeshUtils, 76, 0.1f);
	mpInpTargetHeight->SetLowerBound(true, 0.01f);
	mpInpTargetHeight->SetValue(1.0f, false);

	mpBRescaleHeight = mpSet->CreateWidgetButton(cVector3f(92, 66, 0.1f), cVector2f(72, 24), _W("Rescale"), mpGMeshUtils);
	mpBRescaleHeight->SetDefaultFontSize(cVector2f(11.5f));
	mpBRescaleHeight->SetToolTip(_W("Uniformly rescale this mesh so its height matches Target H (meters)"));
	mpBRescaleHeight->SetToolTipEnabled(true);
	mpBRescaleHeight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	bool bCanMove = (mpEntity && mpEntity->CanTranslate());
	bool bCanScale = (bCanMove && mpEntity->GetScaleType() != eScaleType_None);
	mpBSnapFloor->SetEnabled(bCanMove);
	mpBCenterXZ->SetEnabled(bCanMove);
	mpBRescaleHeight->SetEnabled(bCanScale);
	if(mpInpTargetHeight->GetHandle()) mpInpTargetHeight->GetHandle()->SetEnabled(bCanScale);

	////////////////////////////////////////
	// Fit Collider & Body Creation
	vPos.y += 116;
	mpGFitCollider = mpSet->CreateWidgetGroup(cVector3f(6, vPos.y, 0.1f), cVector2f(172, 178), _W("Fit Collider"), mpTabGeneral);

	cVector3f vFitPos = cVector3f(8, 14, 0.1f);
	mpInpFitShape = CreateInputEnum(vFitPos, _W("Shape"), "", tWStringList(), mpGFitCollider, 156);
	mpInpFitShape->AddValue(_W("Box"));
	mpInpFitShape->AddValue(_W("Sphere"));
	mpInpFitShape->AddValue(_W("Cylinder"));
	mpInpFitShape->AddValue(_W("Capsule"));
	mpInpFitShape->SetValue(mlLastFitShapeIdx, false);

	vFitPos.y += mpInpFitShape->GetSize().y + 6;
	mpInpFitAxis = CreateInputEnum(vFitPos, _W("Axis (Cyl / Cap)"), "", tWStringList(), mpGFitCollider, 156);
	mpInpFitAxis->AddValue(_W("Auto"));
	mpInpFitAxis->AddValue(_W("X"));
	mpInpFitAxis->AddValue(_W("Y"));
	mpInpFitAxis->AddValue(_W("Z"));
	mpInpFitAxis->SetValue(mlLastFitAxisIdx, false);

	vFitPos.y += mpInpFitAxis->GetSize().y + 10;
	mpBFitShape = mpSet->CreateWidgetButton(vFitPos, cVector2f(156, 26), _W("Fit Shape to Mesh"), mpGFitCollider);
	mpBFitShape->SetDefaultFontSize(12.5f);
	mpBFitShape->SetToolTipEnabled(true);
	mpBFitShape->SetToolTip(_W("Create a collision shape fitted to this submesh"));
	mpBFitShape->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	vFitPos.y += 32;
	mpBCreateBodyFromMesh = mpSet->CreateWidgetButton(vFitPos, cVector2f(156, 26), _W("Create Body + Attach"), mpGFitCollider);
	mpBCreateBodyFromMesh->SetDefaultFontSize(12.5f);
	mpBCreateBodyFromMesh->SetToolTipEnabled(true);
	mpBCreateBodyFromMesh->SetToolTip(_W("Fit shape, create body, and attach this submesh in one step"));
	mpBCreateBodyFromMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	UpdateFitAxisEnabled();
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSubMesh::UpdateFitAxisEnabled()
{
	if(mpInpFitShape==NULL || mpInpFitAxis==NULL)
		return;

	eEditorBodyShape shape = FitDropdownIndexToBodyShape(mpInpFitShape->GetValue());
	bool bUseAxis = (shape == eEditorBodyShape_Cylinder || shape == eEditorBodyShape_Capsule);
	mpInpFitAxis->GetHandle()->SetEnabled(bUseAxis);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSubMesh::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity==NULL)
		return true;

	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	eEditorBodyShape shape = FitDropdownIndexToBodyShape(mpInpFitShape->GetValue());
	eShapeFitAxis axis = (eShapeFitAxis)cMath::Clamp(mpInpFitAxis->GetValue(), 0, (int)eShapeFitAxis_LastEnum - 1);

	mlLastFitShapeIdx = mpInpFitShape->GetValue();
	mlLastFitAxisIdx = mpInpFitAxis->GetValue();

	if(apWidget == mpBEditMaterial)
	{
		if(mpEditor == NULL || mpEditor->GetToolhubHost() == NULL)
			return true;

		tWString sMatPath;
		tString sMatFile = mpEntity->GetMaterialFile();
		if(!sMatFile.empty())
		{
			tWString sW = cString::To16Char(cString::ReplaceCharTo(sMatFile, "\\", "/"));
			if(cPlatform::FileExists(sW)) sMatPath = sW;
			else sMatPath = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(sMatFile);
			if(sMatPath.empty())
				sMatPath = mpEditor->GetEngine()->GetResources()->GetFileSearcher()->GetFilePath(cString::GetFileName(sMatFile));
		}

		if(sMatPath.empty() && mpEntity->GetEngineEntity())
		{
			cSubMeshEntity* pSub = (cSubMeshEntity*)mpEntity->GetEngineEntity()->GetEntity();
			if(pSub && pSub->GetMaterial() && !pSub->GetMaterial()->GetFullPath().empty())
				sMatPath = pSub->GetMaterial()->GetFullPath();
		}

		if(!sMatPath.empty() && cPlatform::FileExists(sMatPath) &&
		   cString::ToLowerCaseW(cString::GetFileExtW(sMatPath)) == _W("mat"))
			mpEditor->GetToolhubHost()->OpenFileInToolhub(sMatPath);
		else
			mpEditor->ShowMessageBox(_W("Material Not Found"), _W("Could not locate a .mat file on disk for this submesh."), _W("OK"), _W(""), NULL, NULL);
		return true;
	}

	tEntityWrapperList lstSubMeshes;
	lstSubMeshes.push_back(mpEntity);

	iEditorAction* pAction = NULL;
	if(apWidget == mpBSnapFloor)
	{
		pAction = CreateSubMeshesSnapFloorAction(lstSubMeshes);
	}
	else if(apWidget == mpBCenterXZ)
	{
		pAction = CreateSubMeshesCenterXZAction(lstSubMeshes);
	}
	else if(apWidget == mpBRescaleHeight)
	{
		float fTargetH = mpInpTargetHeight ? mpInpTargetHeight->GetValue() : 1.0f;
		pAction = CreateSubMeshesRescaleHeightAction(lstSubMeshes, fTargetH);
	}
	else if(apWidget == mpBFitShape)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, lstSubMeshes, shape, axis, false);
	}
	else if(apWidget == mpBCreateBodyFromMesh)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, lstSubMeshes, shape, axis, true);
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxSubMesh, Button_OnPressed);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxSubMesh::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput)==true)
		return true;

	if(apInput == mpInpFitShape)
	{
		mlLastFitShapeIdx = mpInpFitShape->GetValue();
		UpdateFitAxisEnabled();
		return true;
	}
	else if(apInput == mpInpFitAxis)
	{
		mlLastFitAxisIdx = mpInpFitAxis->GetValue();
		return true;
	}

	iEditorAction* pAction = NULL;

	if(apInput==mpInpMaterial)
	{
		pAction = mpEntity->CreateSetPropertyActionString(eSubMeshStr_Material, cString::To8Char(mpInpMaterial->GetValue()));
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxSubMesh::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);
	if(mpInpMaterial && mpEntity)
		mpInpMaterial->SetValue(cString::To16Char(mpEntity->GetMaterialFile()), false);
}

//----------------------------------------------------------------------------
//////////////////////////////////////////////////////////////////////////////
// GROUP SUBMESHES EDIT BOX
//////////////////////////////////////////////////////////////////////////////
//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxGroupSubMeshes::cEditorWindowEntityEditBoxGroupSubMeshes(cEditorEditModeSelect* apEditMode, const tEntityWrapperList& alstEntities)
	: cEditorWindowEntityEditBoxGroup(apEditMode, alstEntities)
{
	mpGMeshUtils = NULL;
	mpBSnapFloor = NULL;
	mpBCenterXZ = NULL;
	mpInpTargetHeight = NULL;
	mpBRescaleHeight = NULL;
	mpGFitCollider = NULL;
	mpInpFitShape = NULL;
	mpInpFitAxis = NULL;
	mpBFitShape = NULL;
	mpBCreateBodyFromMesh = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxGroupSubMeshes::~cEditorWindowEntityEditBoxGroupSubMeshes()
{
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroupSubMeshes::Create()
{
	mpGMeshUtils = mpSet->CreateWidgetGroup(cVector3f(10, 14, 0.1f), cVector2f(180, 108), _W("Mesh & Pivot Tools"), mpBGFrame);

	mpBSnapFloor = mpSet->CreateWidgetButton(cVector3f(10, 16, 0.1f), cVector2f(78, 24), _W("Floor Y=0"), mpGMeshUtils);
	mpBSnapFloor->SetDefaultFontSize(cVector2f(11.0f));
	mpBSnapFloor->SetToolTip(_W("Shift selected meshes together so their bottom rests on Y = 0"));
	mpBSnapFloor->SetToolTipEnabled(true);
	mpBSnapFloor->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBCenterXZ = mpSet->CreateWidgetButton(cVector3f(92, 16, 0.1f), cVector2f(78, 24), _W("Center XZ"), mpGMeshUtils);
	mpBCenterXZ->SetDefaultFontSize(cVector2f(11.0f));
	mpBCenterXZ->SetToolTip(_W("Center selected meshes horizontally around world X = 0, Z = 0"));
	mpBCenterXZ->SetToolTipEnabled(true);
	mpBCenterXZ->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpInpTargetHeight = CreateInputNumber(cVector3f(10, 48, 0.1f), _W("Target H (m)"), "", mpGMeshUtils, 78, 0.1f);
	mpInpTargetHeight->SetLowerBound(true, 0.01f);
	mpInpTargetHeight->SetValue(1.0f, false);

	mpBRescaleHeight = mpSet->CreateWidgetButton(cVector3f(96, 66, 0.1f), cVector2f(74, 24), _W("Rescale"), mpGMeshUtils);
	mpBRescaleHeight->SetDefaultFontSize(cVector2f(11.5f));
	mpBRescaleHeight->SetToolTip(_W("Uniformly rescale all selected meshes together to match Target H (meters)"));
	mpBRescaleHeight->SetToolTipEnabled(true);
	mpBRescaleHeight->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	bool bAnyMove = false, bAnyScale = false;
	for(tEntityWrapperList::const_iterator it = mlstEntities.begin(); it != mlstEntities.end(); ++it)
	{
		if(*it && (*it)->CanTranslate())
		{
			bAnyMove = true;
			if((*it)->GetScaleType() != eScaleType_None) bAnyScale = true;
		}
	}
	mpBSnapFloor->SetEnabled(bAnyMove);
	mpBCenterXZ->SetEnabled(bAnyMove);
	mpBRescaleHeight->SetEnabled(bAnyScale);
	if(mpInpTargetHeight->GetHandle()) mpInpTargetHeight->GetHandle()->SetEnabled(bAnyScale);

	tWString sTitle = _W("Fit Collider (") + cString::ToStringW((int)mlstEntities.size()) + _W(")");
	mpGFitCollider = mpSet->CreateWidgetGroup(cVector3f(10, 130, 0.1f), cVector2f(180, 178), sTitle, mpBGFrame);

	cVector3f vFitPos = cVector3f(10, 14, 0.1f);
	mpInpFitShape = CreateInputEnum(vFitPos, _W("Shape"), "", tWStringList(), mpGFitCollider, 160);
	mpInpFitShape->AddValue(_W("Box"));
	mpInpFitShape->AddValue(_W("Sphere"));
	mpInpFitShape->AddValue(_W("Cylinder"));
	mpInpFitShape->AddValue(_W("Capsule"));
	mpInpFitShape->SetValue(0, false);

	vFitPos.y += mpInpFitShape->GetSize().y + 6;
	mpInpFitAxis = CreateInputEnum(vFitPos, _W("Axis (Cyl / Cap)"), "", tWStringList(), mpGFitCollider, 160);
	mpInpFitAxis->AddValue(_W("Auto"));
	mpInpFitAxis->AddValue(_W("X"));
	mpInpFitAxis->AddValue(_W("Y"));
	mpInpFitAxis->AddValue(_W("Z"));
	mpInpFitAxis->SetValue(0, false);

	vFitPos.y += mpInpFitAxis->GetSize().y + 10;
	mpBFitShape = mpSet->CreateWidgetButton(vFitPos, cVector2f(160, 26), _W("Fit Shape to Meshes"), mpGFitCollider);
	mpBFitShape->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	vFitPos.y += 32;
	mpBCreateBodyFromMesh = mpSet->CreateWidgetButton(vFitPos, cVector2f(160, 26), _W("Create Body + Attach"), mpGFitCollider);
	mpBCreateBodyFromMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	UpdateFitAxisEnabled();
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroupSubMeshes::UpdateFitAxisEnabled()
{
	if(mpInpFitShape==NULL || mpInpFitAxis==NULL)
		return;

	eEditorBodyShape shape = FitDropdownIndexToBodyShape(mpInpFitShape->GetValue());
	bool bUseAxis = (shape == eEditorBodyShape_Cylinder || shape == eEditorBodyShape_Capsule);
	mpInpFitAxis->GetHandle()->SetEnabled(bUseAxis);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroupSubMeshes::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput == mpInpFitShape)
	{
		UpdateFitAxisEnabled();
		return true;
	}
	return true;
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroupSubMeshes::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	eEditorBodyShape shape = FitDropdownIndexToBodyShape(mpInpFitShape->GetValue());
	eShapeFitAxis axis = (eShapeFitAxis)cMath::Clamp(mpInpFitAxis->GetValue(), 0, (int)eShapeFitAxis_LastEnum - 1);

	iEditorAction* pAction = NULL;
	if(apWidget == mpBSnapFloor)
	{
		pAction = CreateSubMeshesSnapFloorAction(mlstEntities);
	}
	else if(apWidget == mpBCenterXZ)
	{
		pAction = CreateSubMeshesCenterXZAction(mlstEntities);
	}
	else if(apWidget == mpBRescaleHeight)
	{
		float fTargetH = mpInpTargetHeight ? mpInpTargetHeight->GetValue() : 1.0f;
		pAction = CreateSubMeshesRescaleHeightAction(mlstEntities, fTargetH);
	}
	else if(apWidget == mpBFitShape)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, mlstEntities, shape, axis, false);
	}
	else if(apWidget == mpBCreateBodyFromMesh)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, mlstEntities, shape, axis, true);
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxGroupSubMeshes, Button_OnPressed);

//----------------------------------------------------------------------------
