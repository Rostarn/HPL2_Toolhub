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

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_JOINT_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_JOINT_H

#include "../common/StdAfx.h"
using namespace hpl;

#include "EditorWindowEntityEditBox.h"
#include "EditorEditModeSelect.h"

#include <vector>

//----------------------------------------------------------------------

class iEditorBase;
class iEntityWrapper;
class cEditorEditModeSelect;
class cEntityWrapperBody;
class iEntityWrapperJoint;

//----------------------------------------------------------------------

struct sJointEyecandySlider
{
	cWidgetFrame* mpTrack;
	cWidgetLabel* mpReadout;
	cWidgetTextBox* mpLinkedBox;
	int mlPropID;
	float mfMinRange;
	float mfMaxRange;
	float mfStep;
	float mfDefaultVal;
	cColor mFillColor;
	tWString msUnit;
	bool mbShowZeroTick;
	bool mbPercent;

	sJointEyecandySlider()
		: mpTrack(NULL), mpReadout(NULL), mpLinkedBox(NULL)
		, mlPropID(-1), mfMinRange(0), mfMaxRange(1), mfStep(0.01f), mfDefaultVal(0)
		, mFillColor(0.25f, 0.65f, 1.0f, 1.0f), mbShowZeroTick(false), mbPercent(false)
	{}
};

//----------------------------------------------------------------------

class cEditorWindowEntityEditBoxJoint : public cEditorWindowEntityEditBox
{
public:
	cEditorWindowEntityEditBoxJoint(cEditorEditModeSelect* apEditMode, iEntityWrapperJoint* apObject);
	virtual ~cEditorWindowEntityEditBoxJoint();

	void Create();
protected:
	void OnUpdate(float afTimeStep);

	void AddPropertySetJointBase(cWidgetTab* apParentTab);
	void AddPropertySetJointSounds(cWidgetTab* apParentTab);
	void AddPropertySetBall(cWidgetTab* apParentTab);
	void AddPropertySetHinge(cWidgetTab* apParentTab);
	void AddPropertySetScrewSlider(cWidgetTab* apParentTab);

	int CreateEyecandySlider(iWidget* apParent,
							 const cVector3f& avPos,
							 float afWidth,
							 const tWString& asLabel,
							 const tWString& asUnit,
							 int alPropID,
							 float afMinRange,
							 float afMaxRange,
							 float afStep,
							 float afDefaultVal,
							 const cColor& aFillCol,
							 cWidgetTextBox* apLinkedBox,
							 bool abShowZeroTick=false,
							 bool abPercent=false);

	float GetJointFloatProp(int alPropID) const;
	void SetJointFloatLive(int alPropID, float afVal);
	void UpdateSliderReadout(const sJointEyecandySlider& aS, float afVal);
	void UpdateSliderFromMouse(int alIdx, float afAbsMouseX);
	int FindSliderByWidget(iWidget* apWidget) const;

	bool Slider_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Slider_OnDraw);
	bool Slider_MouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Slider_MouseDown);
	bool Slider_MouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Slider_MouseMove);
	bool Slider_MouseUp(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Slider_MouseUp);

	bool Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Preview_OnDraw);

	bool PresetButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(PresetButton_OnPressed);

	bool InputCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(InputCallback);

	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	bool BrowseButton_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BrowseButton_OnPressed);

	bool SetParentBodyCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SetParentBodyCallback);

	bool SetChildBodyCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SetChildBodyCallback);

	void AttachBodyToJoint(int alBody);

	bool FileMoveSoundCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileMoveSoundCallback);

	bool FileMinLimitSoundCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileMinLimitSoundCallback);

	bool FileMaxLimitSoundCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileMaxLimitSoundCallback);

	bool FileBreakSoundCallback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FileBreakSoundCallback);

	bool WindowSpecificInputCallback(iEditorInput* apInput);

	//////////////////////////////////
	// Tabs
	cWidgetTab* mpTabGeneral;
	cWidgetTab* mpTabJointBase;
	cWidgetTab* mpTabSpecific;
	cWidgetTab* mpTabJointSounds;

	////////////////////////////////////
	// Joint Base
	cWidgetButton* mvButtons[2];
	cWidgetButton* mpBtnClearParent;
	cWidgetButton* mpBtnClearChild;
	cWidgetLabel* mpLblParentBodyStatus;
	cWidgetLabel* mpLblChildBodyStatus;

	cWidgetCheckBox* mpCheckBoxStickyMinLimit;
	cWidgetCheckBox* mpCheckBoxStickyMaxLimit;
	cWidgetLabel* mpLabelLimitStepCount;
	cWidgetTextBox* mpInputLimitStepCount;
	cWidgetCheckBox* mpCheckBoxCollideBodies;
	cWidgetCheckBox* mpCheckBoxBreakable;
	cWidgetLabel* mpLabelBreakForce;
	cWidgetTextBox* mpInputBreakForce;

	///////////////////////////////////
	// Sound related
	cWidgetFrame* mpSoundsScrollFrame;
	cWidgetLabel* mpLabelMoveSound;
	cWidgetTextBox* mpInputMoveSound;
	cWidgetButton* mpButtonMoveSoundBrowse;

	cEditorInputEnum* mpInpMoveType;

	cWidgetLabel* mpLabelMinMoveSpeed;
	cWidgetTextBox* mpInputMinMoveSpeed;
	cWidgetLabel* mpLabelMinMoveFreq;
	cWidgetTextBox* mpInputMinMoveFreq;
	cWidgetLabel* mpLabelMinMoveFreqSpeed;
	cWidgetTextBox* mpInputMinMoveFreqSpeed;
	cWidgetLabel* mpLabelMinMoveVolume;
	cWidgetTextBox* mpInputMinMoveVolume;

	cWidgetLabel* mpLabelMaxMoveSpeed;
	cWidgetTextBox* mpInputMaxMoveSpeed;
	cWidgetLabel* mpLabelMaxMoveFreq;
	cWidgetTextBox* mpInputMaxMoveFreq;
	cWidgetLabel* mpLabelMaxMoveFreqSpeed;
	cWidgetTextBox* mpInputMaxMoveFreqSpeed;
	cWidgetLabel* mpLabelMaxMoveVolume;
	cWidgetTextBox* mpInputMaxMoveVolume;

	cWidgetLabel* mpLabelMiddleMoveSpeed;
	cWidgetTextBox* mpInputMiddleMoveSpeed;
	cWidgetLabel* mpLabelMiddleMoveVolume;
	cWidgetTextBox* mpInputMiddleMoveVolume;

	cWidgetLabel* mpLabelMinLimitSound;
	cWidgetTextBox* mpInputMinLimitSound;
	cWidgetButton* mpButtonMinLimitSoundBrowse;

	cWidgetLabel* mpLabelMaxLimitSound;
	cWidgetTextBox* mpInputMaxLimitSound;
	cWidgetButton* mpButtonMaxLimitSoundBrowse;

	cWidgetLabel* mpLabelMinLimitMinSpeed;
	cWidgetTextBox* mpInputMinLimitMinSpeed;
	cWidgetLabel* mpLabelMinLimitMaxSpeed;
	cWidgetTextBox* mpInputMinLimitMaxSpeed;

	cWidgetLabel* mpLabelMaxLimitMinSpeed;
	cWidgetTextBox* mpInputMaxLimitMinSpeed;
	cWidgetLabel* mpLabelMaxLimitMaxSpeed;
	cWidgetTextBox* mpInputMaxLimitMaxSpeed;

	cWidgetLabel* mpLabelBreakSound;
	cWidgetTextBox* mpInputBreakSound;
	cWidgetButton* mpButtonBreakSoundBrowse;

	///////////////////////////////////
	// Specific Joint Limits + Live Visual Preview + Presets
	cWidgetFrame* mpPreviewCanvas;
	cWidgetLabel* mpLblPreviewCaption;
	std::vector<cWidgetButton*> mvPresetButtons;

	// Ball
	cWidgetLabel* mpLabelMaxConeAngle;
	cWidgetTextBox* mpInputMaxConeAngle;
	cWidgetLabel* mpLabelMaxTwistAngle;
	cWidgetTextBox* mpInputMaxTwistAngle;

	// Hinge
	cWidgetLabel* mpLabelMinAngle;
	cWidgetTextBox* mpInputMinAngle;
	cWidgetLabel* mpLabelMaxAngle;
	cWidgetTextBox* mpInputMaxAngle;

	// Screw / Slider
	cWidgetLabel* mpLabelMinDistance;
	cWidgetTextBox* mpInputMinDistance;
	cWidgetLabel* mpLabelMaxDistance;
	cWidgetTextBox* mpInputMaxDistance;

	///////////////////////////////////
	// Eyecandy Slider System
	std::vector<sJointEyecandySlider> mvSliders;
	int mlDraggingSlider;
	float mfDragStartVal;
	float mfDragCurrentVal;
	cGuiGfxElement* mpWhiteGfx;

	//////////////////////////////////
	tWString msLastPath;
	tWStringVec mvLoadedFiles;

	iEntityWrapperJoint* mpEntity;
	cEntitySelectorHighlighter* mpCurrentBodyHighlighter;

	static int mlTabOnTopIndex;
};

//----------------------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_ENTITY_EDIT_BOX_JOINT_H
