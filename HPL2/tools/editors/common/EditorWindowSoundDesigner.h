/*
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

#ifndef HPLEDITOR_EDITOR_WINDOW_SOUND_DESIGNER_H
#define HPLEDITOR_EDITOR_WINDOW_SOUND_DESIGNER_H

#include "EditorWindow.h"

#include <vector>

//--------------------------------------------------------------------

class cEditorWindowSoundDesigner : public iEditorWindowPopUp
{
public:
	cEditorWindowSoundDesigner(iEditorBase* apEditor,
							   const tWString& asInitialSntFile = _W(""),
							   void* apOnSavedObj = NULL,
							   tGuiCallbackFunc apOnSavedCb = NULL);
	~cEditorWindowSoundDesigner();

	bool LoadSntFile(const tWString& asFile);
	bool SaveSntFile(const tWString& asFile);

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);
	void OnUpdate(float afTimeStep);

	void ResetToDefaults();
	void SyncUiFromData();
	void RebuildMainList();
	void UpdateVolumeLabel();
	void ApplyLiveVolume();
	void StopPreview();
	void PlayPreviewSound(const tString& asClipFile);
	void UpdateFaderFromMouse(float afGlobalX);
	void ApplyPreset(int alIdx);
	void SetStatus(const tWString& asMsg, bool abError = false);

	// Callbacks
	bool BtnNew_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnNew_Pressed);
	bool BtnOpen_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnOpen_Pressed);
	bool BtnSave_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSave_Pressed);
	bool BtnSaveAs_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnSaveAs_Pressed);
	bool BtnApplyPreset_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnApplyPreset_Pressed);

	bool BtnAddMain_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnAddMain_Pressed);
	bool BtnRemMain_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnRemMain_Pressed);
	bool BtnPlayStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPlayStop_Pressed);
	bool MainList_DblClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MainList_DblClick);

	bool BtnBrowseStart_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnBrowseStart_Pressed);
	bool BtnClearStart_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClearStart_Pressed);
	bool BtnBrowseStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnBrowseStop_Pressed);
	bool BtnClearStop_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClearStop_Pressed);

	bool PickerOpenSnt_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PickerOpenSnt_Callback);
	bool PickerSaveSnt_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PickerSaveSnt_Callback);
	bool PickerAudioClip_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PickerAudioClip_Callback);

	bool VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_OnDraw);
	bool VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseDown);
	bool VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseMove);
	bool VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseUp);

	bool WindowSpecificInputCallback(iEditorInput* apInput);

	// Data model
	tWString msCurrentSntPath;
	tWString msLastAudioDir;
	std::vector<tString> mvMainClips;
	tString msStartClip;
	tString msStopClip;

	float mfVolume;
	float mfMinDist;
	float mfMaxDist;
	bool mbUse3D;
	bool mbLoop;
	bool mbStream;
	bool mbFadeStart;
	bool mbFadeStop;
	bool mbBlockable;
	float mfBlockVolMul;
	float mfRandom;
	float mfInterval;
	int mlPriority;

	// Live preview sound handle
	cSoundEntry* mpPreviewEntry;
	int mlPreviewEntryId;

	// File picker staging
	tWStringVec mvPickerFiles;
	tWString msPickerSaveFile;
	int mlClipTargetSlot; // 0=Main, 1=Start, 2=Stop

	void* mpOnSavedObj;
	tGuiCallbackFunc mpOnSavedCb;

	// Widgets
	cGuiGfxElement* mpWhiteGfx;
	bool mbDraggingVol;

	cWidgetButton* mpBtnNew;
	cWidgetButton* mpBtnOpen;
	cWidgetButton* mpBtnSave;
	cWidgetButton* mpBtnSaveAs;
	cWidgetComboBox* mpCmbPreset;
	cWidgetButton* mpBtnApplyPreset;

	cWidgetListBox* mpLstMainClips;
	cWidgetButton* mpBtnAddMain;
	cWidgetButton* mpBtnRemMain;
	cWidgetButton* mpBtnPlayStop;

	cWidgetTextBox* mpTxtStartClip;
	cWidgetButton* mpBtnBrowseStart;
	cWidgetButton* mpBtnClearStart;
	cWidgetTextBox* mpTxtStopClip;
	cWidgetButton* mpBtnBrowseStop;
	cWidgetButton* mpBtnClearStop;

	cWidgetLabel* mpLblVolReadout;
	cWidgetFrame* mpVolFaderFrame;
	cEditorInputNumber* mpInpVolume;
	cEditorInputVec2* mpInpDistance;
	cEditorInputBool* mpInpUse3D;
	cEditorInputBool* mpInpLoop;
	cEditorInputBool* mpInpStream;
	cEditorInputBool* mpInpFadeStart;
	cEditorInputBool* mpInpFadeStop;
	cEditorInputBool* mpInpBlockable;
	cEditorInputNumber* mpInpBlockMul;
	cEditorInputNumber* mpInpRandom;
	cEditorInputNumber* mpInpInterval;
	cEditorInputNumber* mpInpPriority;

	cWidgetLabel* mpLblStatus;
};

//--------------------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_SOUND_DESIGNER_H
