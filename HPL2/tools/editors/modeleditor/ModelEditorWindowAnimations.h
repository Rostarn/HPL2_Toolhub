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

#ifndef MODELEDITOR_EDITOR_WINDOW_ANIMATIONS_H
#define MODELEDITOR_EDITOR_WINDOW_ANIMATIONS_H

#include "../common/EditorWindow.h"
#include "ModelEditor.h"

class cModelEditor;
class cAnimationWrapper;

//-------------------------------------------------------------------------

class cModelEditorWindowAnimations : public iEditorWindowPopUp
{
public:
	cModelEditorWindowAnimations(cModelEditor* apEditor);

protected:
	void OnSetActive(bool abX);
	void OnInitLayout();
	void OnUpdate(float afTimeStep);

	bool InputCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InputCallback);
	bool SoundBrowse_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SoundBrowse_Callback);
	bool WindowSpecificInputCallback(iEditorInput* apInput);

	cModelEditor* mpEditor;

	bool CheckAnimNameAvailable(const tString& asName);

	void ApplyThemeColors();
	void RefreshAnimList(int alSelectIndex=-2);
	void UpdateAnimInputs(int alSelectEvent=-2);
	void UpdateEventInputs();
	void UpdateValidationStatus();

	/////////////
	// Header Banner
	cWidgetFrame* mpHeaderBanner;
	cWidgetFrame* mpHeaderAccent;
	cWidgetLabel* mpLblHeaderTitle;
	cWidgetLabel* mpLblHeaderSub;

	/////////////
	// Left Card: Animations List
	cWidgetFrame* mpLeftCard;
	cWidgetLabel* mpLblClipsHeader;
	cWidgetFrame* mpLeftDivider;
	cWidgetListBox* mpListAnimations;
	cWidgetButton* mpBAddAnimation;
	cWidgetButton* mpBDupAnimation;
	cWidgetButton* mpBRemAnimation;

	/////////////
	// Right Top Card: Clip Properties
	cWidgetFrame* mpClipCard;
	cWidgetFrame* mpClipAccent;
	cWidgetLabel* mpLblClipHeader;
	cEditorInputText* mpInpAnimName;
	cWidgetLabel* mpLblHintName;
	cEditorInputFile* mpInpAnimFile;
	cWidgetLabel* mpLblHintFile;
	cEditorInputNumber* mpInpAnimSpeed;
	cWidgetButton* mvBtnSpeedPresets[4];
	cWidgetLabel* mpLblHintSpeed;
	cEditorInputNumber* mpInpAnimSpecialEventTime;
	cWidgetLabel* mpLblHintSpecial;

	/////////////
	// Right Bottom Card: Timed Events
	cWidgetFrame* mpEventsCard;
	cWidgetFrame* mpEventsAccent;
	cWidgetLabel* mpLblEventsHeader;
	cWidgetListBox* mpListEvents;
	cWidgetButton* mpBAddEvent;
	cWidgetButton* mpBRemEvent;

	cWidgetFrame* mpEventInspectorCard;
	cWidgetLabel* mpLblEventInspectorTitle;
	cEditorInputNumber* mpInpEventTime;
	cEditorInputEnum* mpInpEventType;
	cEditorInputText* mpInpEventValue;
	cWidgetButton* mpBtnBrowseSound;
	cWidgetLabel* mpLblEventHelp;

	/////////////
	// Footer
	cWidgetFrame* mpFooterDivider;
	cWidgetLabel* mpLblStatus;
	cWidgetButton* mpBOK;
	cWidgetButton* mpBCancel;

	std::vector<cAnimationWrapper> mvTempAnimations;
	tWStringVec mvPickedSoundFiles;
	tWString msLastSoundBrowseDir;
};

//-------------------------------------------------------------------------

#endif // MODELEDITOR_EDITOR_WINDOW_ANIMATIONS_H
