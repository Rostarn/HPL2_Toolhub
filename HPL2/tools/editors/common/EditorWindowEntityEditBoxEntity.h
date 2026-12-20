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

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_ENTITY_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_ENTITY_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "EditorWindowEntityEditBox.h"

//----------------------------------------------------------------------

class iEntityWrapper;
class iEntityWrapperLight;

class cEntityWrapperEntity;
class cEditorEditModeSelect;

//----------------------------------------------------------------------

class cEditorWindowEntityEditBoxEntity : public cEditorWindowEntityEditBoxUserDefinedEntity
{
public:
	cEditorWindowEntityEditBoxEntity(cEditorEditModeSelect* apEditMode,cEntityWrapperEntity* apObject);
	virtual ~cEditorWindowEntityEditBoxEntity();

	void Create();
	void UpdateEditBoxHeight();
	bool VarInputCallback(iEditorVarInput* apInput);

protected:
	bool WindowSpecificInputCallback(iEditorInput* apInput);
	void OnUpdate(float afTimeStep);

	bool IsLampEntity() const;
	iEntityWrapperLight* GetConnectedPointLight() const;
	void BuildLightTab();
	void UpdateLightTab();

	bool LightActionButton_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(LightActionButton_Pressed);

	bool OpenInModelEditor_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(OpenInModelEditor_Pressed);

	cWidgetTab* mpTabGeneral;
	cWidgetTab* mpTabEntity;
	cWidgetTab* mpTabLight;

	cEntityWrapperEntity* mpEntity;
	cEditorInputFile* mpInpFile;
	cWidgetButton* mpBtnEditModel;

	// Connected PointLight studio panel (shown on Lamp entities)
	cWidgetFrame* mpFLight;
	cWidgetLabel* mpLblLightStatus;
	cWidgetButton* mpBtnCreateLight;
	cWidgetButton* mpBtnPickLight;
	cWidgetButton* mpBtnSelectLight;
	cWidgetButton* mpBtnUnlinkLight;
	cWidgetDummy* mpGroupLightProps;

	cEditorInputBool* mpInpSyncLampLight;
	cEditorInputBool* mpInpLightActive;
	cEditorInputColorFrame* mpInpLightDiffuse;
	cEditorInputNumber* mpInpLightRadius;
	cEditorInputVec3* mpInpLightPos;
	cEditorInputBool* mpInpLightShadows;
	cEditorInputBool* mpInpLightFlicker;
	cEditorInputNumber* mpInpLightFlickerOffRadius;
	cEditorInputColorFrame* mpInpLightFlickerOffColor;
	cEditorInputNumber* mpInpLampConnAmount;
};

//----------------------------------------------------------------------


#endif // HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_ENTITY_H
