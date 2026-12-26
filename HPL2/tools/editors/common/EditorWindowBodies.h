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

#ifndef HPLEDITOR_EDITOR_WINDOW_BODIES_H
#define HPLEDITOR_EDITOR_WINDOW_BODIES_H

#include "EditorWindow.h"

//----------------------------------------------------------

class cEditorEditModeBodies;

//----------------------------------------------------------

class cEditorWindowBodies : public iEditModeObjectCreatorWindow
{
public:
	cEditorWindowBodies(cEditorEditModeBodies* apEditMode);
	~cEditorWindowBodies();

	eEditorBodyShape GetBodyShapeType();

	void Reset();

protected:
	void OnInit(){}
	void OnInitLayout();

	void OnLoadLevel(){}
	void OnUpdate(float afTimeStep);

	void OnSetActive(bool abX);

 	void ResetInputs();
	void PopulateSubMeshList();
	void UpdateAxisEnabled();
	void UpdatePresetSummary();

	bool ShapeType_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ShapeType_OnChange);

	bool FitMode_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FitMode_OnChange);

	bool Preset_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Preset_OnChange);

	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	////////////////////////////////////////////////////
	// Data
	cEditorEditModeBodies* mpEditMode;
	
	// Layout stuff
	cWidgetComboBox *mpShapeSelection;

	// Auto-fit to submesh controls
	cWidgetGroup* mpGFitToMesh;
	cWidgetLabel* mpLSubMesh;
	cWidgetComboBox* mpCBSubMeshes;
	cWidgetLabel* mpLFitMode;
	cWidgetComboBox* mpCBFitMode;
	cWidgetLabel* mpLAxis;
	cWidgetComboBox* mpCBAxis;
	cWidgetLabel* mpLMaxBoxes;
	cWidgetComboBox* mpCBMaxBoxes;
	cWidgetButton* mpBFitShape;
	cWidgetButton* mpBCreateBody;
	cWidgetGroup* mpGBodyPreset;
	cWidgetComboBox* mpCBPreset;
	cWidgetLabel* mpLPresetInfo;
	cWidgetCheckBox* mpChkPresetExtras;
	tIntVec mvSubMeshIDs;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_BODIES_H
