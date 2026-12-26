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

#ifndef MODEL_EDITOR_WINDOW_USER_SETTINGS_H
#define MODEL_EDITOR_WINDOW_USER_SETTINGS_H

#include "../common/EditorWindow.h"
#include "../common/EditorVar.h"

#include "ModelEditorTypes.h"

//--------------------------------------------------------------------------------

class cModelEditor;
class cModelEditorWindowUserSettings;
class cModelEditorVarCardPanel;

//--------------------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////////////
// USER SETTINGS WINDOW
//////////////////////////////////////////////////////////////////////////////////

//--------------------------------------------------------------------------------

class cModelEditorWindowUserSettings : public iEditorWindowPopUp
{
public:
	cModelEditorWindowUserSettings(cModelEditor* apEditor);
	~cModelEditorWindowUserSettings();

protected:
	void OnSetActive(bool abX);
	void OnInitLayout();
	void OnUpdate(float afTimeStep);

	bool TypeList_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(TypeList_OnChange);

	bool SubTypeList_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SubTypeList_OnChange);

	bool Filter_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Filter_OnChange);

	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	static bool VarValue_OnChanged(void* apObj, iEditorVarInput* apInput);

	void PopulateTypeList();
	void PopulateSubTypeList();
	void PopulateVarList();
	void ApplyThemeColors();
	void UpdateClassSummary();
	void ApplyFilter();

	///////////////////////////////////////////////////
	// Data
	cModelEditor* mpEditor;

	// Header class card
	cWidgetFrame* mpHeaderCard;
	cWidgetFrame* mpHeaderAccent;
	cWidgetLabel* mpLabelType;
	cWidgetComboBox* mpComboBoxType;
	cWidgetLabel* mpLabelSubType;
	cWidgetComboBox* mpComboBoxSubType;
	cWidgetLabel* mpLabelStats;
	cWidgetLabel* mpLabelClassDesc;

	// Search / filter toolbar
	cWidgetLabel* mpLabelFilter;
	cWidgetTextBox* mpTextFilter;
	cWidgetButton* mpBtnClearFilter;
	cWidgetButton* mpBtnModifiedOnly;
	cWidgetButton* mpBtnResetDefaults;

	// Scrollable variable cards container
	cWidgetFrame* mpFrameVars;
	cModelEditorVarCardPanel* mpInputPanel;
	cWidgetLabel* mpLabelEmptyState;

	// Footer
	cWidgetFrame* mpFooterDivider;
	cWidgetLabel* mpLabelFooterHint;
	cWidgetButton* mpBtnDone;

	bool mbModifiedOnly;
};

//--------------------------------------------------------------------------------

#endif // MODEL_EDITOR_WINDOW_USER_SETTINGS_H
