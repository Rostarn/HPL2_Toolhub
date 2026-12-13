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

#include "EditorWindowBodies.h"
#include "EditorEditModeBodies.h"

#include "EditorGrid.h"
#include "EditorWorld.h"
#include "EntityWrapperBodyShape.h"

//-------------------------------------------------------------------

static tWString gsEditorShapeName[] =
{
	_W("Box"),
	_W("Cylinder"),
	_W("Capsule"),
	_W("Sphere")
};

////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
////////////////////////////////////////////////////////////////////

//-------------------------------------------------------------------

cEditorWindowBodies::cEditorWindowBodies(cEditorEditModeBodies* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
	mpEditMode = apEditMode;
	mpShapeSelection = NULL;
	mpGFitToMesh = NULL;
	mpLSubMesh = NULL;
	mpCBSubMeshes = NULL;
	mpLAxis = NULL;
	mpCBAxis = NULL;
	mpBFitShape = NULL;
	mpBCreateBody = NULL;
}

cEditorWindowBodies::~cEditorWindowBodies()
{
}

//-------------------------------------------------------------------

void cEditorWindowBodies::Reset()
{
	ResetInputs();
}

//-------------------------------------------------------------------

eEditorBodyShape cEditorWindowBodies::GetBodyShapeType()
{
	return (eEditorBodyShape) mpShapeSelection->GetSelectedItem();
}

//-------------------------------------------------------------------

void cEditorWindowBodies::OnInitLayout()
{
	//////////////////////
	// Set up layout
	mpBGFrame->SetSize(cVector2f(200,600));

	cVector3f vPos = cVector3f(5,8,1);

	///////////////////////////////////////////////////
	// Shape Selection
	mpShapeSelection = mpSet->CreateWidgetComboBox(vPos, cVector2f(190, 25), _W(""), mpBGFrame);
	for(int i=0; i< eEditorBodyShape_LastEnum; ++i)
	{
		mpShapeSelection->AddItem(gsEditorShapeName[i]);
	}
	mpShapeSelection->SetSelectedItem(0);
	mpShapeSelection->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ShapeType_OnChange));

	///////////////////////////////////////////////////
	// Fit to SubMesh
	mpGFitToMesh = mpSet->CreateWidgetGroup(cVector3f(6, 48, 1), cVector2f(188, 186), _W("Fit to SubMesh"), mpBGFrame);

	mpLSubMesh = mpSet->CreateWidgetLabel(cVector3f(10, 14, 0.1f), 0, _W("Target SubMesh"), mpGFitToMesh);
	mpCBSubMeshes = mpSet->CreateWidgetComboBox(cVector3f(10, 32, 0.1f), cVector2f(168, 25), _W(""), mpGFitToMesh);

	mpLAxis = mpSet->CreateWidgetLabel(cVector3f(10, 64, 0.1f), 0, _W("Axis (Cyl / Cap)"), mpGFitToMesh);
	mpCBAxis = mpSet->CreateWidgetComboBox(cVector3f(10, 82, 0.1f), cVector2f(168, 25), _W(""), mpGFitToMesh);
	mpCBAxis->AddItem(_W("Auto"));
	mpCBAxis->AddItem(_W("X"));
	mpCBAxis->AddItem(_W("Y"));
	mpCBAxis->AddItem(_W("Z"));
	mpCBAxis->SetSelectedItem(0);

	mpBFitShape = mpSet->CreateWidgetButton(cVector3f(10, 116, 0.1f), cVector2f(168, 26), _W("Fit Shape to Mesh"), mpGFitToMesh);
	mpBFitShape->SetToolTipEnabled(true);
	mpBFitShape->SetToolTip(_W("Create the chosen shape sized and centered to the target submesh"));
	mpBFitShape->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBCreateBody = mpSet->CreateWidgetButton(cVector3f(10, 148, 0.1f), cVector2f(168, 26), _W("Create Body + Attach"), mpGFitToMesh);
	mpBCreateBody->SetToolTipEnabled(true);
	mpBCreateBody->SetToolTip(_W("Fit shape, create a body, and attach the submesh(es) in one step"));
	mpBCreateBody->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	UpdateAxisEnabled();
	PopulateSubMeshList();
}

//-------------------------------------------------------------------

void cEditorWindowBodies::OnUpdate(float afTimeStep)
{
	PopulateSubMeshList();
}

//-------------------------------------------------------------------

void cEditorWindowBodies::OnSetActive(bool abX)
{
	if(abX)
	{
		Reset();
		PopulateSubMeshList();
		UpdateAxisEnabled();
	}
}

//-------------------------------------------------------------------

void cEditorWindowBodies::ResetInputs()
{
}

//-------------------------------------------------------------------

void cEditorWindowBodies::UpdateAxisEnabled()
{
	if(mpShapeSelection==NULL || mpCBAxis==NULL)
		return;

	eEditorBodyShape shape = GetBodyShapeType();
	bool bUseAxis = (shape == eEditorBodyShape_Cylinder || shape == eEditorBodyShape_Capsule);
	mpCBAxis->SetEnabled(bUseAxis);
}

//-------------------------------------------------------------------

void cEditorWindowBodies::PopulateSubMeshList()
{
	if(mpCBSubMeshes==NULL || mpEditor==NULL || mpEditor->GetEditorWorld()==NULL)
		return;

	tEntityWrapperList lstSubMeshes;
	cEntityWrapperBodyShape::GetAllSubMeshesInWorld(mpEditor->GetEditorWorld(), lstSubMeshes);

	bool bNeedsRebuild = ((int)lstSubMeshes.size() != (int)mvSubMeshIDs.size()) || (mpCBSubMeshes->GetItemNum() == 0);
	if(bNeedsRebuild==false)
	{
		int idx = 0;
		for(tEntityWrapperListIt it = lstSubMeshes.begin(); it != lstSubMeshes.end(); ++it, ++idx)
		{
			if((*it)->GetID() != mvSubMeshIDs[idx]) { bNeedsRebuild = true; break; }
		}
	}

	if(bNeedsRebuild==false)
		return;

	int lOldSel = mpCBSubMeshes->GetSelectedItem();
	mpCBSubMeshes->ClearItems();
	mvSubMeshIDs.clear();

	mpCBSubMeshes->AddItem(_W("(All SubMeshes)"));
	for(tEntityWrapperListIt it = lstSubMeshes.begin(); it != lstSubMeshes.end(); ++it)
	{
		iEntityWrapper* pSub = *it;
		mvSubMeshIDs.push_back(pSub->GetID());
		mpCBSubMeshes->AddItem(cString::To16Char(pSub->GetName()));
	}

	if(lOldSel >= 0 && lOldSel < mpCBSubMeshes->GetItemNum())
		mpCBSubMeshes->SetSelectedItem(lOldSel, false, false);
	else
		mpCBSubMeshes->SetSelectedItem(0, false, false);

	bool bHasSubMeshes = mvSubMeshIDs.empty() == false;
	if(mpBFitShape) mpBFitShape->SetEnabled(bHasSubMeshes);
	if(mpBCreateBody) mpBCreateBody->SetEnabled(bHasSubMeshes);
}

//-------------------------------------------------------------------

bool cEditorWindowBodies::ShapeType_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateAxisEnabled();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowBodies, ShapeType_OnChange);

//-------------------------------------------------------------------

bool cEditorWindowBodies::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	if(pWorld==NULL || mpCBSubMeshes==NULL)
		return true;

	tEntityWrapperList lstTargets;
	int lSel = mpCBSubMeshes->GetSelectedItem();
	if(lSel <= 0)
	{
		cEntityWrapperBodyShape::GetAllSubMeshesInWorld(pWorld, lstTargets);
	}
	else if(lSel - 1 < (int)mvSubMeshIDs.size())
	{
		iEntityWrapper* pSub = pWorld->GetEntity(mvSubMeshIDs[lSel - 1]);
		if(pSub) lstTargets.push_back(pSub);
	}

	if(lstTargets.empty())
		return true;

	eEditorBodyShape shape = GetBodyShapeType();
	eShapeFitAxis axis = (eShapeFitAxis)cMath::Clamp(mpCBAxis ? mpCBAxis->GetSelectedItem() : 0, 0, (int)eShapeFitAxis_LastEnum - 1);

	iEditorAction* pAction = NULL;
	if(apWidget == mpBFitShape)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, lstTargets, shape, axis, false);
	}
	else if(apWidget == mpBCreateBody)
	{
		pAction = cEntityWrapperBodyShape::CreateActionFitShapeToSubMeshes(pWorld, lstTargets, shape, axis, true);
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowBodies, Button_OnPressed);

//-------------------------------------------------------------------
