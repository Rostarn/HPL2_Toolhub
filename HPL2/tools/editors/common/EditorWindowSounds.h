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

#ifndef HPLEDITOR_EDITOR_WINDOW_SOUNDS_H
#define HPLEDITOR_EDITOR_WINDOW_SOUNDS_H

#include "EditorWindow.h"

#include <vector>

//----------------------------------------------------------

class cEditorEditModeSounds;

//----------------------------------------------------------

class cEditorWindowSounds : public iEditModeObjectCreatorWindow
{
public:
	cEditorWindowSounds(cEditorEditModeSounds* apEditMode);
	~cEditorWindowSounds();

	const tWString& GetSoundFile() { return mpInpSound->GetFullPath(); }
	bool GetUseDefault() const { return mpInpUseDefault ? mpInpUseDefault->GetValue() : true; }
	float GetMinDistance() const { return mpInpMinDist ? mpInpMinDist->GetValue() : 1.0f; }
	float GetMaxDistance() const { return mpInpMaxDist ? mpInpMaxDist->GetValue() : 5.0f; }
	float GetVolume() const { return mpInpVolume ? mpInpVolume->GetValue() : 1.0f; }

protected:
	void OnInit() {}
	void OnInitLayout();
	void OnSetActive(bool abX);

	void OnLoadLevel() {}
	void OnUpdate(float afTimeStep);

	bool WindowSpecificInputCallback(iEditorInput* apInput);

	void StopPreview();
	void ApplyLivePreviewVolume();
	void UpdateOverrideStates();
	void UpdateFaderFromMouse(float afGlobalX);
	void RefreshSoundMetaAndDefaults(const tWString& asFullPath);
	void PushRecentSound(const tWString& asFullPath);
	void RebuildRecentList();

	bool BtnPreview_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPreview_Pressed);

	bool BtnDesignSnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDesignSnt_Pressed);

	bool Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Designer_OnSaved);

	bool RecentList_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(RecentList_SelectionChange);

	bool VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_OnDraw);
	bool VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseDown);
	bool VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseMove);
	bool VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseUp);

	////////////////////////////////////////////////////
	// Data
	cEditorInputFile* mpInpSound;
	cWidgetButton* mpBtnPreview;
	cWidgetButton* mpBtnDesignSnt;
	cWidgetLabel* mpLblSoundMeta;

	cEditorInputBool* mpInpUseDefault;
	cWidgetLabel* mpLblOverrideHint;

	cWidgetLabel* mpLblVolumeReadout;
	cWidgetFrame* mpVolFaderFrame;
	cEditorInputNumber* mpInpVolume;

	cEditorInputNumber* mpInpMinDist;
	cEditorInputNumber* mpInpMaxDist;
	cWidgetLabel* mpLblDistHelp;

	cWidgetLabel* mpLblRecent;
	cWidgetListBox* mpLstRecent;
	std::vector<tWString> mvRecentPaths;
	bool mbSyncingRecent;

	cGuiGfxElement* mpWhiteGfx;
	bool mbDraggingVol;
	float mfSntDefaultVolume;

	cSoundEntity* mpPreviewSound;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_SOUNDS_H
