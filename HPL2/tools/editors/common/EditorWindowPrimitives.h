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

#ifndef HPLEDITOR_EDITOR_WINDOW_PRIMITIVES_H
#define HPLEDITOR_EDITOR_WINDOW_PRIMITIVES_H

#include "EditorWindow.h"

//----------------------------------------------------------

class cEditorEditModePrimitives;

//----------------------------------------------------------

class cEditorWindowPrimitives : public iEditModeObjectCreatorWindow
{
public:
	cEditorWindowPrimitives(cEditorEditModePrimitives* apEditMode);
	~cEditorWindowPrimitives();

	void Reset();

	const tString& GetMaterial();
	cVector3f GetTileAmount();
	cVector3f GetTileOffset();
	float GetTextureAngle();
	bool GetAlignToWorld();
	bool GetCollides();
	bool GetCastShadows();

protected:
	void OnInit(){}
	void OnInitLayout();

	void OnLoadLevel(){}
	void OnUpdate(float afTimeStep){}

	void OnSetActive(bool abX);

 	void ResetInputs();

	bool WindowSpecificInputCallback(iEditorInput*);

	bool MatSet_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MatSet_OnChange);

	bool Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Search_OnTextChange);

	bool ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ClearSearch_OnPressed);

	bool MatList_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(MatList_OnChange);

	bool Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Fav_OnPressed);

	bool AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddToGroup_OnPressed);

	bool NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewGroup_OnPressed);

	bool DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DelGroup_OnPressed);

	bool ViewMode_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ViewMode_OnPressed);

	bool ThumbCanvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ThumbCanvas_OnDraw);

	bool ThumbCanvas_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ThumbCanvas_OnMouseDown);

	bool ThumbCanvas_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ThumbCanvas_OnMouseMove);

	bool ThumbCanvas_OnMouseLeave(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ThumbCanvas_OnMouseLeave);

	void BuildMatSetList();
	void UpdateMatList();
	void SelectMaterialAtIndex(int alIdx);
	void RebuildThumbGridLayout();
	void ClearThumbCache();
	int HitTestThumbTile(const cVector2f& avGlobalMousePos) const;
	void ApplyViewMode();
	cGuiGfxElement* LoadMaterialThumbnailGfx(const tWString& asMatRelPath);
	void UpdateFavGroupButtons();
	void CollectMatsRecursive(const tWString& asDir, tWStringVec& avOutPaths, int alDepth);
	bool IsPersonalGroupSelected(tWString& asOutGroup) const;
	bool GetActiveMatInfo(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel);

	////////////////////////////////////////////////////
	// Data
	
	// Material Browser
	cWidgetGroup* mpGMaterialBrowser;
	cWidgetComboBox* mpCBMatSets;
	cWidgetButton* mpButtonViewMode;
	cWidgetTextBox* mpSearchBox;
	cWidgetButton* mpButtonClearSearch;
	cWidgetListBox* mpListMaterials;
	cWidgetFrame* mpThumbFrame;
	cWidgetFrame* mpThumbCanvas;
	cWidgetButton* mpButtonFav;
	cWidgetButton* mpButtonAddToGroup;
	cWidgetTextBox* mpGroupNameBox;
	cWidgetButton* mpButtonNewGroup;
	cWidgetButton* mpButtonDelGroup;

	tWStringVec mvTextureDirs;
	tWStringVec mvTextureDirLabels;
	tWStringVec mvListedMatPaths;
	tWStringVec mvRecentMaterials;
	tWString msSearch;

	struct sMatThumbTile
	{
		int mlListIndex;
		bool mbIsHeader;
		bool mbIsFavorite;
		cVector2f mvPos;
		cVector2f mvSize;
		tWString msLabel;
		tWString msFullLabel;
		tWString msMatRelPath;
		cGuiGfxElement* mpThumbGfx;
		bool mbThumbLoaded;
	};
	std::vector<sMatThumbTile> mvThumbTiles;
	bool mbThumbnailView;
	int mlHoveredTileIdx;

	// General
	cEditorInputEnum* mpInpPrimitiveType;
	cEditorInputFile* mpInputMaterial;
	cEditorInputBool* mpInputCastShadows;
	cEditorInputBool* mpInpCollides;

	// Plane
	cEditorInputNumber* mpInpTextureAngle;
	cEditorInputVec3* mpInputTileAmount;
	cEditorInputVec3* mpInputTileOffset;
	cEditorInputBool* mpInputAlignToWorld;

	tWStringVec mvFilesToLoad;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_PRIMITIVES_H
