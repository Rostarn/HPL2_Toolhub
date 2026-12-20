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

#ifndef HPLEDITOR_EDITOR_WINDOW_SOUND_BROWSER_H
#define HPLEDITOR_EDITOR_WINDOW_SOUND_BROWSER_H

#include "../common/StdAfx.h"

using namespace hpl;

#include "EditorWindow.h"

#include <vector>

//--------------------------------------------------------------------

class iEditorBase;

//--------------------------------------------------------------------

class cEditorWindowSoundBrowser : public iEditorWindowPopUp, public iFileBrowser
{
public:
	cEditorWindowSoundBrowser(iEditorBase* apEditor,
								const tWString& asStartDir,
								tWString& asFilename,
								void* apCallbackObject, tGuiCallbackFunc apCallback);
	~cEditorWindowSoundBrowser();

	void Close(bool abX);

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);

	void OnNavigate();
	void OnAddFilter() {}

	void PopulatePlacesList();
	void UpdateCurrentDirectory();
	void PopulateFileList();
	void UpdateSoundInfoLabel();
	void StopAndDestroyPreview();
	void ApplyLivePreviewVolume();
	void UpdateVolumeFromMouse(float afGlobalX);

	bool VolFader_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_OnDraw);
	bool VolFader_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseDown);
	bool VolFader_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseMove);
	bool VolFader_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(VolFader_MouseUp);

	bool Window_OnUpdate(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Window_OnUpdate);
	bool CurrentDirectory_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(CurrentDirectory_OnSelectionChange);
	bool UpButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(UpButton_OnPressed);
	bool Places_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Places_OnSelectionChange);
	bool Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Search_OnTextChange);
	bool AutoPlay_OnCheckChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AutoPlay_OnCheckChange);
	bool FileList_OnClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileList_OnClick);
	bool FileList_OnDblClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileList_OnDblClick);
	bool PlayStop_OnClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PlayStop_OnClick);
	bool DesignSnt_OnClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DesignSnt_OnClick);
	bool Designer_OnSaved(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Designer_OnSaved);
	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	tWString msCurrentDirectory;
	tWString& msFilename;

	void* mpCallbackObject;
	tGuiCallbackFunc mpCallback;

	cWidgetButton* mpBUp;
	cWidgetComboBox* mpCBCurrentDirectory;
	cWidgetTextBox* mpTBSearch;
	cWidgetListBox* mpLBPlaces;
	std::vector<tWString> mvPlacePaths;
	bool mbSyncingPlaces;
	bool mbSyncingDirCombo;

	cWidgetMultiPropertyListBox* mpLBFiles;
	cWidgetLabel* mpLblSoundInfo;
	cWidgetCheckBox* mpChkAutoPlay;

	cWidgetTextBox* mpTBCurrentFileName;

	cGuiGfxElement* mvGfxTypes[2];
	cGuiGfxElement* mvGfxButtons[2];

	cWidgetButton* mpBPlayStop;
	cWidgetButton* mpBtnDesignSnt;
	cWidgetButton* mvButtons[2];
	cWidgetFrame* mpVolFaderFrame;
	cWidgetLabel* mpLblVolPct;
	cGuiGfxElement* mpWhiteGfx;
	bool mbDraggingVol;

	iSoundData* mpTestSound;
	cSoundEntity* mpSoundEntity;
	bool mbSpaceWasDown;

	static bool sbAutoPlay;
	static float sfPreviewVolume;
};

//---------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_SOUND_BROWSER_H
