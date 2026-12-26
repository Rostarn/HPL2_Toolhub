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

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_SOUND_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_SOUND_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "EditorWindowEntityEditBox.h"

//----------------------------------------------------------------------

class iEditorBase;

class cEditorEditModeSelect;
class cEntityWrapperSound;

//----------------------------------------------------------------------

class cEditorWindowEntityEditBoxSound : public cEditorWindowEntityEditBox
{
public:
	cEditorWindowEntityEditBoxSound(cEditorEditModeSelect* apEditMode, cEntityWrapperSound* apSound);
	virtual ~cEditorWindowEntityEditBoxSound();

	void Create();

protected:
	void AddPropertySetSound(cWidgetTab* apParentTab);
	void OnUpdate(float afTimeStep);
	bool WindowSpecificInputCallback(iEditorInput* apInput);

	void StopPreview();
	void ApplyLivePreviewVolume();
	void UpdateSoundMetaAndStates();
	void UpdateFaderFromMouse(float afGlobalX, bool abCommitAction);

	bool BtnPlayStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayStop_Pressed);

	bool BtnDesignSnt_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnDesignSnt_Pressed);

	bool Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Designer_OnSaved);

	bool BtnCopyDefaults_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnCopyDefaults_Pressed);

	bool VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_OnDraw);
	bool VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseDown);
	bool VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseMove);
	bool VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseUp);

	void UpdateDistSliderFromMouse(float afGlobalX, bool abCommitAction);
	bool DistSlider_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DistSlider_OnDraw);
	bool DistSlider_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DistSlider_MouseDown);
	bool DistSlider_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DistSlider_MouseMove);
	bool DistSlider_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DistSlider_MouseUp);

	tWStringVec mvLoadedFiles;
	static tWString msLastPath;

	cWidgetTab* mpTabGeneral;
	cWidgetTab* mpTabSound;

	cEntityWrapperSound* mpEntity;

	cWidgetCheckBox* mpCheckBoxUseDefault;

	cEditorInputBool* mpInpUseDefault;
	cWidgetLabel* mpLblOverrideHint;

	cEditorInputVec2* mpInpDistance;
	cWidgetFrame* mpDistSliderFrame;
	cWidgetLabel* mpLblDistHelp;

	cWidgetLabel* mpLblVolumeReadout;
	cWidgetFrame* mpVolFaderFrame;
	cEditorInputNumber* mpInpVolume;
	cEditorInputFile* mpInpSoundEntity;

	cWidgetButton* mpBtnPlayStop;
	cWidgetButton* mpBtnDesignSnt;
	cWidgetButton* mpBtnCopyDefaults;
	cWidgetLabel* mpLblSoundMeta;

	cGuiGfxElement* mpWhiteGfx;
	bool mbDraggingVol;
	float mfDragVolume;
	int mlDraggingDistHandle; // 0 = none, 1 = min, 2 = max
	float mfDragMinDist;
	float mfDragMaxDist;
	float mfDragStartMinDist;
	float mfDragStartMaxDist;
	float mfDragRangeMax;

	cSoundEntity* mpPreviewSound;
};

//----------------------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_SOUND_H
