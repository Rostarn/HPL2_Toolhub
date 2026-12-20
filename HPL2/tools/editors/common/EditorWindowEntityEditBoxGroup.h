/*
 * Copyright © 2009-2020 Frictional Games
 * Copyright © 2026 HPL2_Toolhub Contributors
 *
 * This file is part of HPL2_Toolhub (derived from Amnesia: The Dark Descent).
 *
 * HPL2_Toolhub is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * HPL2_Toolhub is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with HPL2_Toolhub.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_GROUP_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_GROUP_H

#include "EditorWindowEntityEditBox.h"

//---------------------------------------------------------------------

class cEditorEditModeSelect;

//---------------------------------------------------------------------

class cEditorWindowEntityEditBoxGroup : public cEditorWindowEntityEditBox
{
public:
	cEditorWindowEntityEditBoxGroup(cEditorEditModeSelect* apEditMode, const tEntityWrapperList& alstEntities);
	virtual ~cEditorWindowEntityEditBoxGroup();

	void Create();

protected:
	void OnUpdate(float afTimeStep);
	bool WindowSpecificInputCallback(iEditorInput* apInput);

	void CollectLiveLights(tEntityWrapperList& alstOut);
	void ApplyBrightnessScale(float afMul);
	void ApplyRadiusScale(float afMul);
	void ApplyTemperatureShift(bool abWarmer);
	void ApplyBatchShadows(bool abCast);
	void ApplyBatchActive(bool abActive);

	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	tEntityWrapperList mlstEntities;
	tIntVec mvEntityIDs;

	cWidgetTab* mpTabGroup;
	cWidgetLabel* mpLblSummary;

	// Quick Multi-Object Actions
	cWidgetButton* mpBtnSnapFloor;
	cWidgetButton* mpBtnReplaceAsset;
	cWidgetButton* mpBtnAllActiveOn;
	cWidgetButton* mpBtnAllActiveOff;

	// Batch Light Controls (only created when 1+ lights are selected)
	cWidgetGroup* mpGroupLights;
	cWidgetButton* mpBtnBrightM20;
	cWidgetButton* mpBtnBrightM10;
	cWidgetButton* mpBtnBrightP10;
	cWidgetButton* mpBtnBrightP20;

	cWidgetButton* mpBtnRadM20;
	cWidgetButton* mpBtnRadM10;
	cWidgetButton* mpBtnRadP10;
	cWidgetButton* mpBtnRadP20;

	cWidgetButton* mpBtnWarmer;
	cWidgetButton* mpBtnCooler;

	cEditorInputColorFrame* mpInpSharedColor;

	cWidgetButton* mpBtnShadowsOn;
	cWidgetButton* mpBtnShadowsOff;

	cWidgetButton* mvButtonsBodyShape[2];
};

//---------------------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_GROUP_H
