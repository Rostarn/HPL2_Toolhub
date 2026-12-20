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

#ifndef LEVEL_EDITOR_WINDOW_REPLACE_ASSET_H
#define LEVEL_EDITOR_WINDOW_REPLACE_ASSET_H

#include "../common/EditorWindow.h"

#include <vector>

//--------------------------------------------------------------------

class cLevelEditorWindowReplaceAsset : public iEditorWindowPopUp
{
public:
	cLevelEditorWindowReplaceAsset(iEditorBase* apEditor);
	~cLevelEditorWindowReplaceAsset();

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);

	void PopulateMapAssets();
	void AutoFillFromSelection();
	void UpdateMatchCount();
	int CollectMatches(tEntityWrapperList& alstOut);
	tString NormalizeAssetKey(const tString& asPath) const;

	bool Type_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Type_SelectionChange);

	bool FindCombo_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FindCombo_SelectionChange);

	bool Scope_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Scope_SelectionChange);

	bool BtnPickSelected_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnPickSelected_Pressed);

	bool BtnBrowseReplace_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnBrowseReplace_Pressed);

	bool BrowseReplace_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BrowseReplace_Callback);

	bool BtnReplace_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnReplace_Pressed);

	bool BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClose_Pressed);

	cWidgetComboBox* mpCBAssetType;    // 0 = Static Object (.dae), 1 = Entity (.ent)
	cWidgetComboBox* mpCBFindAsset;    // Lists unique assets currently in the map
	cWidgetButton* mpBtnPickSelected;

	cWidgetTextBox* mpTBReplaceWith;
	cWidgetButton* mpBtnBrowseReplace;

	cWidgetComboBox* mpCBScope;        // 0 = Entire Map, 1 = Selected Objects Only
	cWidgetLabel* mpLblMatchInfo;
	cWidgetLabel* mpLblStatus;

	cWidgetButton* mpBtnReplace;
	cWidgetButton* mpBtnClose;

	std::vector<tString> mvMapAssetKeys;   // Normalized path/filename per combo item
	tWStringVec mvPickedFiles;
	tWString msReplaceFullPath;
	bool mbSyncingUI;
};

//--------------------------------------------------------------------

#endif // LEVEL_EDITOR_WINDOW_REPLACE_ASSET_H
