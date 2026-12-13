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
#include "EditorActionsSubMesh.h"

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

//----------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////
// SUBMESH EDIT BOX
//////////////////////////////////////////////////////////////////////////////

cEditorWindowEntityEditBoxSubMesh::cEditorWindowEntityEditBoxSubMesh(cEditorEditModeSelect* apEditMode,cEntityWrapperSubMesh* apObject) : cEditorWindowEntityEditBox(apEditMode,apObject)
{
	mpEntity = apObject;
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

	////////////////////////////////////////
	// Fit Collider & Body Creation
	vPos.y += mpInpMaterial->GetSize().y + 14;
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

	tEntityWrapperList lstSubMeshes;
	lstSubMeshes.push_back(mpEntity);

	iEditorAction* pAction = NULL;
	if(apWidget == mpBFitShape)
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
	tWString sTitle = _W("Fit Collider (") + cString::ToStringW((int)mlstEntities.size()) + _W(")");
	mpGFitCollider = mpSet->CreateWidgetGroup(cVector3f(10, 16, 0.1f), cVector2f(180, 178), sTitle, mpBGFrame);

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
	if(apWidget == mpBFitShape)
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
