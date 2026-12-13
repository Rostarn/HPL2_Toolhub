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

#include "EditorWindowEntityEditBoxGroupShapes.h"

#include "EntityWrapper.h"

#include "EditorEditModeSelect.h"
#include "EditorActionEntity.h"
#include "EditorActionsBodies.h"

#include "EntityWrapperBody.h"
#include "EntityWrapperBodyShape.h"

#include "EditorWorld.h"
#include "EditorHelper.h"

//---------------------------------------------------------------------------

cEditorWindowEntityEditBoxGroupShapes::cEditorWindowEntityEditBoxGroupShapes(cEditorEditModeSelect* apEditMode, const tEntityWrapperList& alstEntities) : cEditorWindowEntityEditBoxGroup(apEditMode, alstEntities)
{
	mpBCreateBody = NULL;
	mpBDetachFromBody = NULL;
	mpGCenterSubMesh = NULL;
	mpCBSubMeshes = NULL;
	mpBCenterSubMesh = NULL;
	mpBPickSubMesh = NULL;
	mpSubMeshHighlighter = NULL;
}

cEditorWindowEntityEditBoxGroupShapes::~cEditorWindowEntityEditBoxGroupShapes()
{
	if(mpSubMeshHighlighter)
	{
		if(mpEditMode && mpEditMode->GetCurrentEntitySelector() == mpSubMeshHighlighter)
			mpEditMode->SetCurrentEntitySelector(NULL);
		hplDelete(mpSubMeshHighlighter);
		mpSubMeshHighlighter = NULL;
	}
}

//---------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroupShapes::Create()
{
	cWidgetButton** vButtons[2] = { &mpBCreateBody, &mpBDetachFromBody };

	cVector3f vPos = cVector3f(15, 20, 0.1f);
	for(int i=0;i<2;++i)
	{
		*vButtons[i] = mpSet->CreateWidgetButton(vPos + cVector3f(0,(float)i*32,0), cVector2f(168,26), _W(""), mpBGFrame);
		(*vButtons[i])->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	}

	mpBCreateBody->SetText(_W("Create Body"));
	mpBDetachFromBody->SetText(_W("Detach from Body"));

	////////////////////////////////////////
	// Center on SubMesh
	mpGCenterSubMesh = mpSet->CreateWidgetGroup(cVector3f(10, 96, 0.1f), cVector2f(178, 132), _W("Center on SubMesh"), mpBGFrame);

	mpCBSubMeshes = mpSet->CreateWidgetComboBox(cVector3f(10, 18, 0.1f), cVector2f(158, 25), _W(""), mpGCenterSubMesh);

	mpBCenterSubMesh = mpSet->CreateWidgetButton(cVector3f(10, 50, 0.1f), cVector2f(158, 26), _W("Center on SubMesh"), mpGCenterSubMesh);
	mpBCenterSubMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBPickSubMesh = mpSet->CreateWidgetButton(cVector3f(10, 82, 0.1f), cVector2f(158, 26), _W("Pick SubMesh in View"), mpGCenterSubMesh);
	mpBPickSubMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpSubMeshHighlighter = hplNew(cEntitySelectorHighlighter, (mpEditMode));
	mpSubMeshHighlighter->GetFilter()->SetTypeFilter(eEditorEntityType_SubMesh, true);
	mpSubMeshHighlighter->SetMouseUpCallback(this, kGuiCallback(SubMesh_OnPick));

	PopulateSubMeshList();
}

//--------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroupShapes::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBoxGroup::OnUpdate(afTimeStep);
	PopulateSubMeshList();
}

//--------------------------------------------------------------------------

void cEditorWindowEntityEditBoxGroupShapes::PopulateSubMeshList()
{
	if(mpCBSubMeshes==NULL)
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
	if(mpBCenterSubMesh) mpBCenterSubMesh->SetEnabled(bHasSubMeshes);
	if(mpBPickSubMesh) mpBPickSubMesh->SetEnabled(bHasSubMeshes);
}

//--------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroupShapes::SubMesh_OnPick(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEntityWrapper* pPicked = mpSubMeshHighlighter ? mpSubMeshHighlighter->GetPickedEntity() : NULL;

	mpEditMode->SetCurrentEntitySelector(NULL);
	if(mpBPickSubMesh)
		mpBPickSubMesh->SetText(_W("Pick SubMesh in View"));

	if(pPicked && pPicked->GetTypeID() == eEditorEntityType_SubMesh)
	{
		tEntityWrapperList lstSubs;
		lstSubs.push_back(pPicked);

		tIntList lstShapeIDs;
		cEditorHelper::GetIDsFromEntityList(mlstEntities, lstShapeIDs);

		iEditorAction* pAction = cEntityWrapperBodyShape::CreateActionCenterShapesOnSubMeshes(mpEditor->GetEditorWorld(), lstShapeIDs, lstSubs);
		if(pAction)
			mpEditor->AddAction(pAction);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxGroupShapes, SubMesh_OnPick);

//--------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxGroupShapes::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tIntList lstEntityIDs;
	cEditorHelper::GetIDsFromEntityList(mlstEntities, lstEntityIDs);
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();

	iEditorAction* pAction = NULL;

	if(apWidget==mpBCreateBody)
	{
		pAction = cEntityWrapperBodyShape::CreateActionCreateBodyFromShapes(pWorld, lstEntityIDs);
	}
	else if(apWidget==mpBDetachFromBody)
	{
		pAction = hplNew(cEditorActionBodyRemoveShapes,(mpEditMode->GetEditorWorld(), lstEntityIDs));
	}
	else if(apWidget == mpBCenterSubMesh)
	{
		if(mpCBSubMeshes)
		{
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

			pAction = cEntityWrapperBodyShape::CreateActionCenterShapesOnSubMeshes(pWorld, lstEntityIDs, lstTargets);
		}
	}
	else if(apWidget == mpBPickSubMesh)
	{
		if(mpEditMode->GetCurrentEntitySelector() == mpSubMeshHighlighter)
		{
			mpEditMode->SetCurrentEntitySelector(NULL);
			mpBPickSubMesh->SetText(_W("Pick SubMesh in View"));
		}
		else
		{
			mpBPickSubMesh->SetText(_W("Cancel Pick"));
			mpEditMode->SetCurrentEntitySelector(mpSubMeshHighlighter);
		}
		return true;
	}

	if(pAction)
		mpEditor->AddAction(pAction);

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxGroupShapes,Button_OnPressed);

//--------------------------------------------------------------------------
