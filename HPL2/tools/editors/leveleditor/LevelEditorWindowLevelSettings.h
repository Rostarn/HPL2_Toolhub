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

#ifndef HPLEDITOR_EDITOR_LEVEL_SETTINGS_H
#define HPLEDITOR_EDITOR_LEVEL_SETTINGS_H

#include "../common/EditorWindow.h"

class cLevelEditorWindowLevelSettings : public iEditorWindowPopUp
{
public:
	cLevelEditorWindowLevelSettings(iEditorBase* apEditor);
	~cLevelEditorWindowLevelSettings();

protected:
	void OnUpdate(float afTimeStep);
	void OnInitLayout();
	void OnSetActive(bool abX);

	bool WindowSpecificInputCallback(iEditorInput* apInput);

	void UpdateMoodPresetInfo();

	bool MoodPreset_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MoodPreset_SelectionChange);

	bool MoodPreset_Apply(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MoodPreset_Apply);

	bool ResetDecals(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ResetDecals);

	////////////////////////////////////
	// Data
	cEditorInputBool* mpInpSkyboxActive;
	cEditorInputFile* mpInpSkyboxTexture;
	cEditorInputColorFrame* mpInpSkyboxColor;

	cEditorInputBool* mpInpFogActive;
	cEditorInputBool* mpInpFogCulling;
	cEditorInputNumber* mpInpFogStart;
	cEditorInputNumber* mpInpFogEnd;
	cEditorInputNumber* mpInpFogFallOffExp;
	cEditorInputColorFrame* mpInpFogColor;

	cEditorInputNumber* mpInpGlobalMaxDecalTris;
	cWidgetButton*	mpBResetDecals;

	// Mood Presets tab
	cWidgetListBox* mpLBMoodPresets;
	cWidgetLabel* mpLblMoodDesc;
	cWidgetCheckBox* mpChkApplyAmbientBox;
	cWidgetButton* mpBtnApplyMood;
	cWidgetLabel* mpLblMoodStatus;
};

#endif //HPLEDITOR_EDITOR_WORLD_SETTINGS_H
