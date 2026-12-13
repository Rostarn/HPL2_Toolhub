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

#ifndef HPLEDITOR_EDITOR_WINDOW_AREAS_H
#define HPLEDITOR_EDITOR_WINDOW_AREAS_H

#include "EditorWindow.h"

//----------------------------------------------------------

class cEditorEditModeAreas;

//----------------------------------------------------------

class cEditorWindowAreas : public iEditModeObjectCreatorWindow
{
public:
	cEditorWindowAreas(cEditorEditModeAreas* apEditMode);

protected:
	void OnInit(){}
	void OnInitLayout();

	void OnLoadLevel(){}
	void OnUpdate(float afTimeStep){}

	bool FilterSet_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FilterSet_OnChange);

	bool Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Search_OnTextChange);

	bool ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ClearSearch_OnPressed);

	bool AreaList_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AreaList_OnChange);

	bool Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Fav_OnPressed);

	bool AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddToGroup_OnPressed);

	bool NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewGroup_OnPressed);

	bool DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DelGroup_OnPressed);

	void BuildFilterSets();
	void UpdateAreaList();
	void UpdateFavGroupButtons();
	bool IsPersonalGroupSelected(tWString& asOutGroup) const;

	////////////////////////////////////////////////////
	// Data
	tWStringVec mvAreaTypes;
	tIntVec mvListedTypeIndices;
	tWString msSearch;
	int mlCurrentSubType;

	cWidgetGroup* mpGroupTypeSelector;
	cWidgetComboBox* mpFilterSets;
	cWidgetTextBox* mpSearchBox;
	cWidgetButton* mpButtonClearSearch;
	cWidgetListBox* mpListAreaTypes;
	cWidgetButton* mpButtonFav;
	cWidgetButton* mpButtonAddToGroup;
	cWidgetTextBox* mpGroupNameBox;
	cWidgetButton* mpButtonNewGroup;
	cWidgetButton* mpButtonDelGroup;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_AREAS_H
