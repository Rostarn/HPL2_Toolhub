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

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_STATIC_OBJECT_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_STATIC_OBJECT_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "EditorWindowEntityEditBox.h"

//----------------------------------------------------------------------

class iEntityWrapper;

class cEditorEditModeSelect;

//----------------------------------------------------------------------

class cEditorWindowEntityEditBoxStaticObject : public cEditorWindowEntityEditBox
{
public:
	cEditorWindowEntityEditBoxStaticObject(cEditorEditModeSelect* apEditMode,cEntityWrapperStaticObject* apObject);
	virtual ~cEditorWindowEntityEditBoxStaticObject();

	void Create();
protected:
	void AddPropertySetStaticObject(cWidgetTab* apParentTab);
	void AddDoorPlacerControls(cWidgetTab* apParentTab, const cVector3f& avPos);
	void UpdateDoorPlacerState(bool abSyncChoiceFromPlaced = false);
	iEntityWrapper* FindPlacedEntityInFrame(int* apOutOptionIdx = NULL, bool* apOutFlipped = NULL);
	void PlaceOrReplaceDoor(int alChoiceIdx, bool abFlip);
	void RotatePlacedDoor(bool abFlip);

	bool PlaceDoor_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PlaceDoor_OnPressed);

	bool RotateDoor_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RotateDoor_OnPressed);

	bool EditMaterial_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(EditMaterial_OnPressed);

	bool WindowSpecificInputCallback(iEditorInput* apInput);

	void OnUpdate(float afTimeStep);

	cWidgetTab* mpTabGeneral;
	cWidgetTab* mpTabStaticObject;

	cEntityWrapperStaticObject* mpEntity;

	cEditorInputFile* mpInpMeshFile;
	cEditorInputBool* mpInpCastShadows;
	cEditorInputBool* mpInpCollides;
	cWidgetButton* mpBEditMaterial;

	// Doorframe auto-place door controls (only created for matching doorframe meshes)
	cWidgetGroup* mpGDoorPlacer;
	cEditorInputEnum* mpInpDoorChoice;
	cEditorInputBool* mpInpFlipDoor;
	cWidgetButton* mpBPlaceDoor;
	cWidgetButton* mpBRotateDoor;
	tString msDoorFrameKey;
	tStringVec mvMatchingDoors;
};

//----------------------------------------------------------------------


#endif // HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_STATIC_OBJECT_H
