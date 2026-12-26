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

#include "EditorWindowEntityEditBoxBodyShape.h"

#include "EntityWrapperBodyShape.h"
#include "EntityWrapperBody.h"

#include "EditorEditModeSelect.h"
#include "EditorSelection.h"

#include "EditorWorld.h"
#include "EditorActionEntity.h"
#include "EditorActionsBodies.h"

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxBodyShape::cEditorWindowEntityEditBoxBodyShape(cEditorEditModeSelect* apEditMode, cEntityWrapperBodyShape* apObject) : cEditorWindowEntityEditBox(apEditMode,apObject)
{
	mpEntity = apObject;
	mpLPreset = NULL;
	mpCBPreset = NULL;
	mpChkPresetExtras = NULL;
	mpGCenterSubMesh = NULL;
	mpCBSubMeshes = NULL;
	mpBCenterSubMesh = NULL;
	mpBPickSubMesh = NULL;
	mpSubMeshHighlighter = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxBodyShape::~cEditorWindowEntityEditBoxBodyShape()
{
	if(mpSubMeshHighlighter)
	{
		if(mpEditMode && mpEditMode->GetCurrentEntitySelector() == mpSubMeshHighlighter)
			mpEditMode->SetCurrentEntitySelector(NULL);
		hplDelete(mpSubMeshHighlighter);
		mpSubMeshHighlighter = NULL;
	}
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxBodyShape::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));
	mpTabBodyShape = mpTabs->AddTab(_W("Shape"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	AddPropertyName(mpTabGeneral);
	AddPropertyPosition(mpTabGeneral);
	AddPropertyRotation(mpTabGeneral);
	AddPropertyScale(mpTabGeneral);

	cVector3f vPos = cVector3f(10,10,0.1f);
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y;
	mpInpPosition->SetPosition(vPos);
	vPos.y += mpInpPosition->GetSize().y;
	mpInpRotation->SetPosition(vPos);
	vPos.y += mpInpRotation->GetSize().y;
	mpInpScale->SetPosition(vPos);
	vPos.y += mpInpScale->GetSize().y;

	////////////////////////////////////////
	// Properties in Tab 'Shape'
	AddButtonBody(mpTabBodyShape);
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxBodyShape::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);
	PopulateSubMeshList();
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxBodyShape::PopulateSubMeshList()
{
	if(mpCBSubMeshes==NULL)
		return;

	tEntityWrapperList lstSubMeshes;
	cEntityWrapperBodyShape::GetAllSubMeshesInWorld(mpEditor->GetEditorWorld(), lstSubMeshes);

	// Only rebuild if count or IDs changed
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

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxBodyShape::AddButtonBody(cWidgetTab* apParentTab)
{
	mpLPreset = mpSet->CreateWidgetLabel(cVector3f(10, 10, 0.1f), cVector2f(160, 16), _W("Body Preset:"), apParentTab);
	mpCBPreset = mpSet->CreateWidgetComboBox(cVector3f(10, 28, 0.1f), cVector2f(166, 24), _W(""), apParentTab);
	mpCBPreset->SetMaxShownItems(12);
	for(int i = 0; i < (int)eBodyPreset_LastEnum; ++i)
		mpCBPreset->AddItem(cString::To16Char(cEntityWrapperBodyShape::GetBodyPresetDef((eBodyPreset)i).mpLabel));
	mpCBPreset->SetSelectedItem(0, false, false);
	mpCBPreset->SetToolTipEnabled(true);
	mpCBPreset->SetToolTip(_W("Preset applied when clicking Create Body (physics, joint/light & entity type)"));

	mpChkPresetExtras = mpSet->CreateWidgetCheckBox(cVector3f(10, 56, 0.1f), cVector2f(166, 20), _W("Auto Joint & Entity Type"), apParentTab);
	mpChkPresetExtras->SetChecked(true, false);
	mpChkPresetExtras->SetDefaultFontSize(cVector2f(11.0f, 11.0f));

	cVector3f vPos = cVector3f(12, 82, 0.1f);
	for(int i=0; i<2; ++i)
	{
		mvButtons[i] = mpSet->CreateWidgetButton(vPos + cVector3f(0,(float)i*30,0),cVector2f(162,25), _W(""), apParentTab);
		mvButtons[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));
	}

	mvButtons[0]->SetText(_W("Create Body"));
	mvButtons[1]->SetText(_W("Detach from body"));

	////////////////////////////////////////
	// Center on SubMesh
	mpGCenterSubMesh = mpSet->CreateWidgetGroup(cVector3f(8, 150, 0.1f), cVector2f(174, 132), _W("Center on SubMesh"), apParentTab);

	mpCBSubMeshes = mpSet->CreateWidgetComboBox(cVector3f(10, 18, 0.1f), cVector2f(154, 25), _W(""), mpGCenterSubMesh);

	mpBCenterSubMesh = mpSet->CreateWidgetButton(cVector3f(10, 50, 0.1f), cVector2f(154, 26), _W("Center on SubMesh"), mpGCenterSubMesh);
	mpBCenterSubMesh->SetToolTipEnabled(true);
	mpBCenterSubMesh->SetToolTip(_W("Snap this shape to the center of the selected submesh"));
	mpBCenterSubMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpBPickSubMesh = mpSet->CreateWidgetButton(cVector3f(10, 82, 0.1f), cVector2f(154, 26), _W("Pick SubMesh in View"), mpGCenterSubMesh);
	mpBPickSubMesh->SetToolTipEnabled(true);
	mpBPickSubMesh->SetToolTip(_W("Click any submesh in the viewport to snap this shape to its center"));
	mpBPickSubMesh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Button_OnPressed));

	mpSubMeshHighlighter = hplNew(cEntitySelectorHighlighter, (mpEditMode));
	mpSubMeshHighlighter->GetFilter()->SetTypeFilter(eEditorEntityType_SubMesh, true);
	mpSubMeshHighlighter->SetMouseUpCallback(this, kGuiCallback(SubMesh_OnPick));

	PopulateSubMeshList();
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxBodyShape::SubMesh_OnPick(iWidget* apWidget, const cGuiMessageData& aData)
{
	iEntityWrapper* pPicked = mpSubMeshHighlighter ? mpSubMeshHighlighter->GetPickedEntity() : NULL;

	mpEditMode->SetCurrentEntitySelector(NULL);
	if(mpBPickSubMesh)
		mpBPickSubMesh->SetText(_W("Pick SubMesh in View"));

	if(pPicked && pPicked->GetTypeID() == eEditorEntityType_SubMesh && mpEntity)
	{
		tEntityWrapperList lstSubs;
		lstSubs.push_back(pPicked);
		tIntList lstShapes;
		lstShapes.push_back(mpEntity->GetID());

		iEditorAction* pAction = cEntityWrapperBodyShape::CreateActionCenterShapesOnSubMeshes(mpEditor->GetEditorWorld(), lstShapes, lstSubs);
		if(pAction)
			mpEditor->AddAction(pAction);
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxBodyShape, SubMesh_OnPick);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxBodyShape::Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	cEntityWrapperBody* pParentBody = mpEntity->GetParentBody();
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	tIntList& lstShapeIDs = mpEditor->GetSelection()->GetEntityIDs();

	iEditorAction* pAction = NULL;

	if(apWidget==mvButtons[0])
	{
		if(pParentBody!=NULL)
			return true;

		eBodyPreset preset = (eBodyPreset)cMath::Clamp(mpCBPreset ? mpCBPreset->GetSelectedItem() : 0, 0, (int)eBodyPreset_LastEnum - 1);
		bool bExtras = (mpChkPresetExtras == NULL || mpChkPresetExtras->IsChecked());
		pAction = mpEntity->CreateActionCreateBody(preset, bExtras);
	}
	else if(apWidget==mvButtons[1])
	{
		if(pParentBody==NULL)
			return true;

		pAction = hplNew(cEditorActionBodyRemoveShapes,(pWorld, lstShapeIDs));
	}
	else if(apWidget == mpBCenterSubMesh)
	{
		if(mpCBSubMeshes && mpEntity)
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

			tIntList lstShapes;
			lstShapes.push_back(mpEntity->GetID());
			pAction = cEntityWrapperBodyShape::CreateActionCenterShapesOnSubMeshes(pWorld, lstShapes, lstTargets);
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
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxBodyShape,Button_OnPressed);

//----------------------------------------------------------------------------
