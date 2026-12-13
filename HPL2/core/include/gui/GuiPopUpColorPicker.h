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

#ifndef HPL_GUI_POP_UP_COLOR_PICKER_H
#define HPL_GUI_POP_UP_COLOR_PICKER_H

#include "gui/GuiPopUp.h"

namespace hpl {

	class cGuiSet;
	class cGuiSkin;
	class cGuiGfxElement;
	class iTexture;

	class cWidgetWindow;
	class cWidgetButton;
	class cWidgetTextBox;
	class cWidgetFrame;
	class cWidgetSlider;
	class cWidgetLabel;

	//---------------------------------------------------------------

	class cGuiPopUpColorPicker : public iGuiPopUp
	{
	public:
		cGuiPopUpColorPicker(cGuiSet* apSet, cGuiSkin* apSkin,const cVector3f& avPos,cColor* apDestColor, void *apCallbackObject, tGuiCallbackFunc apCallback);
		virtual ~cGuiPopUpColorPicker();		

	protected:
		/////////////////////////////
		// Own functions
		bool Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Button_Pressed);

		bool Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Input_OnTextBoxEnter);

		bool HexInput_OnEnter(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(HexInput_OnEnter);

		bool Picker_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Picker_OnDraw);

		bool Picker_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Picker_OnMouseDown);

		bool Picker_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Picker_OnMouseMove);

		bool Picker_OnMouseUp(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Picker_OnMouseUp);

		bool Preview_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Preview_OnDraw);

		bool Preview_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Preview_OnMouseDown);

		bool Swatch_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Swatch_OnDraw);

		bool Swatch_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Swatch_OnMouseDown);

		bool WindowClose(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(WindowClose);

		void Init();
		void CreateGradientTextures();
		void DestroyGradientTextures();

		void ClosePopUp();

		void SetColorFromRGB(const cColor& aColor, bool abUpdateHSV);
		void UpdateColorFromHSV();
		void UpdateInputs();
		void UpdateHexAndHSVReadout();
		void UpdateFromMousePos(const cVector2f& avMousePos);

		//////////////////////////////
		// Data
		cVector3f mvPos;

		cColor mOldColor;
		cColor mColor;
		cColor* mpDestColor;

		float mfHue; // 0..360
		float mfSat; // 0..1
		float mfVal; // 0..1

		int mlDragTarget; // 0=none, 1=SV, 2=Hue, 3=Alpha

		// Interactive picker canvases
		cWidgetFrame* mpFrameSV;
		cWidgetFrame* mpFrameHue;
		cWidgetFrame* mpFrameAlpha;
		cWidgetFrame* mpFramePreview;

		// Generated GPU gradient textures & Gfx elements
		iTexture* mpTexSVWhite;
		iTexture* mpTexSVBlack;
		iTexture* mpTexHue;
		iTexture* mpTexAlphaGrad;
		iTexture* mpTexChecker;

		cGuiGfxElement* mpGfxSVWhite;
		cGuiGfxElement* mpGfxSVBlack;
		cGuiGfxElement* mpGfxHue;
		cGuiGfxElement* mpGfxAlphaGrad;
		cGuiGfxElement* mpGfxChecker;

		// Right-hand inspector widgets
		cWidgetLabel* mpLabelNew;
		cWidgetLabel* mpLabelOld;
		cWidgetLabel* mpLabelHex;
		cWidgetTextBox* mpInputHex;
		cWidgetLabel* mpLabelHSV;

		cWidgetLabel* mvLabelColorComponent[4];
		cWidgetTextBox* mvInputColorComponent[4];

		// Preset & recent swatches
		cWidgetLabel* mpLabelPresets;
		cWidgetLabel* mpLabelRecent;
		cWidgetFrame* mvPresetSwatches[12];
		cWidgetFrame* mvRecentSwatches[12];

		cWidgetButton* mvButtons[3];

		void * mpCallbackObject;
		tGuiCallbackFunc mpCallback;	
	};
};

#endif // HPL_GUI_POP_UP_COLOR_PICKER_H
