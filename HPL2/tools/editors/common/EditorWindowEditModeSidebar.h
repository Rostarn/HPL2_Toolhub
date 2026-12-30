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

#ifndef HPLEDITOR_EDITOR_WINDOW_EDIT_MODE_SIDEBAR_H
#define HPLEDITOR_EDITOR_WINDOW_EDIT_MODE_SIDEBAR_H

#include "../common/StdAfx.h"

using namespace hpl;

#include "EditorWindow.h"

//----------------------------------------------------------------

//----------------------------------------------------------------

class iEditorWindowEditModeSidebar : public iEditorWindow
{
public:
	iEditorWindowEditModeSidebar(iEditorBase* apEditor);
	virtual ~iEditorWindowEditModeSidebar();

	void OnInitLayout();
	void OnUpdate(float afTimeStep);

	void AddSectionSeparator(const tWString& asTitle=_W(""));
	cWidgetButton* AddToolButton(const tWString& asLabel,
								 const tString& asIconFile,
								 const tWString& asTooltip,
								 void* apCallbackObject,
								 tGuiCallbackFunc apCallback,
								 bool abToggleable=false);

	cWidgetButton* AddBottomHeroButton(const tWString& asLabel,
									   const tString& asIconFile,
									   const tWString& asTooltip,
									   const cColor& aAccentColor,
									   void* apCallbackObject,
									   tGuiCallbackFunc apCallback);

	void OnChangeSize();
    
protected:
	///////////////////////////
	// Own functions
	bool Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_Pressed);

	///////////////////////////
	// Data
	std::vector<cWidgetButton*> mvEditModeButtons;
	std::vector<cWidgetButton*> mvToolButtons;
	std::vector<cWidgetFrame*> mvSectionDividers;
	std::vector<cWidgetLabel*> mvSectionLabels;
	cWidgetButton* mpBottomHeroButton;
	cWidgetFrame* mpBottomHeroDivider;
	float mfNextButtonY;
};

//----------------------------------------------------------------

#endif // EDIT_MODE_TOOLBOX_H

