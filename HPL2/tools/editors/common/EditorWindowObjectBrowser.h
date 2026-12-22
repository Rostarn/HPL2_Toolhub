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

#ifndef HPLEDITOR_EDITOR_WINDOW_OBJECT_BROWSER_H
#define HPLEDITOR_EDITOR_WINDOW_OBJECT_BROWSER_H

#include "EditorWindow.h"
#include "EditorIndex.h"
#include "EditorAssetPacks.h"

//----------------------------------------------------------

class iEditorBase;

class iEditorObjectIndex;
class iEditorObjectIndexEntry;

class cEditorWindowObjectBrowser;

//----------------------------------------------------------
// PERSISTENT PERSONAL FAVORITES & CUSTOM GROUPS
//----------------------------------------------------------

struct cBrowserFavoriteItem
{
	tWString msKey;
	tWString msSet;
	tWString msLabel;
};

class cEditorBrowserFavorites
{
public:
	static cEditorBrowserFavorites& Get();

	void EnsureLoaded(iEditorBase* apEditor);
	void Save(iEditorBase* apEditor);

	bool IsFavorite(const tString& asScope, const tWString& asKey) const;
	bool ToggleFavorite(iEditorBase* apEditor, const tString& asScope, const tWString& asKey, const tWString& asSet, const tWString& asLabel);

	tWStringVec GetGroupNames(const tString& asScope) const;
	bool HasGroup(const tString& asScope, const tWString& asGroup) const;
	void CreateGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup);
	void DeleteGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup);

	bool IsInGroup(const tString& asScope, const tWString& asGroup, const tWString& asKey) const;
	void AddToGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey, const tWString& asSet, const tWString& asLabel);
	void RemoveFromGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey);
	bool ToggleInGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey, const tWString& asSet, const tWString& asLabel);

	std::vector<cBrowserFavoriteItem> GetGroupItems(const tString& asScope, const tWString& asGroup) const;

protected:
	cEditorBrowserFavorites();

	typedef std::map<tWString, std::vector<cBrowserFavoriteItem> > tGroupMap;
	typedef std::map<tString, tGroupMap> tScopeMap;

	tScopeMap mmapScopes;
	bool mbLoaded;
};

//----------------------------------------------------------

////////////////////////////////////////////////////////////
// BASE INDEX ENTRY FOR MESH OBJECTS
////////////////////////////////////////////////////////////

//----------------------------------------------------------

class iEditorObjectIndexEntryMeshObject : public iEditorObjectIndexEntry
{
public:
	iEditorObjectIndexEntryMeshObject(iEditorObjectIndexDir* apDir);

	bool CreateFromFile(const tWString& asFilename);
	bool CreateFromXmlElement(cXmlElement* apElement);

	const cVector3f& GetBVMin() { return mvBVMin; }
	const cVector3f& GetBVMax() { return mvBVMax; }
	int GetTriangleCount() { return mlTriangleCount; }

	virtual tWString& GetMeshFileName();

	void Save(cXmlElement* apElement);

	virtual cMeshEntity* CreateTempEntity(cWorld* apWorld);
protected:
	void BuildThumbnail();

	cVector3f mvBVMin;
	cVector3f mvBVMax;
	int mlTriangleCount;

	tString msTempFileName;

	tWString msMeshFileName;
};


//----------------------------------------------------------

////////////////////////////////////////////////////////////
// OBJECT BROWSER WINDOW
////////////////////////////////////////////////////////////

//----------------------------------------------------------

class cEditorWindowObjectBrowser : public iEditModeObjectCreatorWindow
{
public:
	cEditorWindowObjectBrowser(iEditorEditMode* apEditMode, const tWStringVec& avBaseDirs, bool abAddCategoryHeaders);
	~cEditorWindowObjectBrowser();

	virtual iEditorObjectIndexEntryMeshObject* GetSelectedObject();
	cMeshEntity* GetPreviewEntity() { return mpPreviewEntity; }

	void Reset();
	void RefreshForAssetPacks();

	cMesh* GetSelectedMesh();
protected:
	void OnInitLayout();
	void OnSetActive(bool abX);

	bool ObjectSets_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ObjectSets_OnChange);

	bool SourceFilter_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SourceFilter_OnPressed);

	bool ObjectList_OnChangeSelection(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ObjectList_OnChangeSelection);

	bool Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Input_OnTextBoxEnter);

	bool Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Search_OnTextChange);

	bool ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ClearSearch_OnPressed);

	bool SearchAll_OnDraw(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SearchAll_OnDraw);

	bool SearchAll_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(SearchAll_OnMouseDown);

	bool Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Fav_OnPressed);

	bool AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(AddToGroup_OnPressed);

	bool NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(NewGroup_OnPressed);

	bool DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(DelGroup_OnPressed);

	bool GroupName_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(GroupName_OnTextChange);

	bool Refresh_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Refresh_OnPressed);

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

	void BuildObjectSetList();
	void BuildObjectSetListHelper(const tWString& asFolder, int alLevel, const tWString& asLabelPrefix = _W(""));
	void UpdateSourceFilterButtons();

	void BuildObjectList();
	void BuildObjectListHelper(const tWString& asBaseFolder, const tWString& asCurrentFolder, tWStringList& alstInvalidFiles);
	void ClearObjectList();
	virtual void UpdateObjectList();
	void RebuildThumbGridLayout();
	void ClearThumbCache();
	int HitTestThumbTile(const cVector2f& avGlobalMousePos) const;
	void ApplyViewMode();

	void WriteInvalidFileListToFile(tWString& asFolder, tWStringList& alstInvalidFiles);

	virtual void UpdateObjectInfo();
	bool IsSearchAllActive() const { return mbSearchAll && !msCurrentSearch.empty(); }
	void UpdateFavGroupButtons();
	void UpdateSelectionGroupTitle(int alCount);
	void AddEntriesInDirToList(iEditorObjectIndexDir* apDir, std::vector<iEditorObjectIndexEntryMeshObject*>& avEntries, const tWString& asSearchLower);
	iEditorObjectIndexEntryMeshObject* FindEntryByKey(iEditorObjectIndexDir* apDir, const tWString& asKey);
	bool IsFavoritesSetSelected() const;
	bool IsPersonalGroupSetSelected(tWString& asOutGroupName) const;
	bool GetSelectedItemFavKey(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel);

	virtual tString GetBrowserScopeName() { return "Objects"; }
	virtual tWString GetBaseGroupTitle() { return _W("Objects"); }
	virtual int GetBrowserDirCategory() const { return -1; }
	virtual bool ShouldIncludeEntry(iEditorObjectIndexEntryMeshObject* apEntry) { return true; }
	virtual void AddExtraCategoriesToSetList() {}
	virtual bool IsCustomCategoryActive() { return false; }
	virtual void PopulateCustomCategoryList(const tWString& asSearchLower) {}
	virtual bool GetSelectedCustomItemInfo(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel) { return false; }
	virtual void UpdateCustomCategoryObjectInfo() {}
	virtual void OnRefreshCustomCategory() {}

	iEditorObjectIndex* CreateIndex(const tWString& asFolder, bool abRefresh=true);
	iEditorObjectIndex* CreateIndexByFullPath(const tWString& asFullDir, bool abRefresh=true);
	virtual iEditorObjectIndex* CreateSpecificIndex(iEditorBase* apEditorBase, const tWString& asFolder)=0;

	virtual cMeshEntity* CreatePreviewEntity(iEditorObjectIndexEntryMeshObject* apEntry)=0;

	////////////////////////////////////////////////////
	// Data
	tWStringVec mvBaseDirs;
	tWStringVec mvDirectories;

	// Layout stuff
	cWidgetGroup* mpSelectionGroup;
	cWidgetButton* mvSourceFilterBtns[4];
	eAssetPackSource mSourceFilter;
	std::map<tWString, tWString> mmapSetLabelToFullDir;
	cWidgetComboBox* mpObjectSets;
	cWidgetButton* mpButtonViewMode;
	cWidgetTextBox* mpSearchBox;
	cWidgetFrame* mpPillSearchAll;
	cWidgetButton* mpButtonClearSearch;
	bool mbSearchAll;
	cWidgetListBox* mpObjectList;
	cWidgetFrame* mpThumbFrame;
	cWidgetFrame* mpThumbCanvas;
	cWidgetButton* mpButtonFav;
	cWidgetButton* mpButtonAddToGroup;
	cWidgetButton* mpButtonRefresh;
	cWidgetTextBox* mpGroupNameBox;
	cWidgetButton* mpButtonNewGroup;
	cWidgetButton* mpButtonDelGroup;

	cWidgetGroup* mpInfoGroup;
	cWidgetLabel* mvLabelBVSize[2];
	cWidgetLabel* mvLabelPolyCount[2];
	cWidgetLabel* mpLabelThumbnail;
	cWidgetImage* mpThumbnail;

	tWStringVec mvCategoryStrings;
	tWString msCurrentSearch;

	bool mbAddCategoryHeaders;

	cMeshEntity* mpPreviewEntity;

	std::map<tWString, iEditorObjectIndex*> mmapObjectIndices;
	iEditorObjectIndex* mpCurrentIndex;
	std::vector<iEditorObjectIndexEntryMeshObject*> mvCurrentListedEntries;

	struct sThumbTile
	{
		int mlListIndex;
		bool mbIsHeader;
		bool mbIsFavorite;
		cVector2f mvPos;
		cVector2f mvSize;
		tWString msLabel;
		tWString msFullLabel;
		tString msThumbFile;
		cGuiGfxElement* mpThumbGfx;
		bool mbThumbLoaded;
	};
	std::vector<sThumbTile> mvThumbTiles;
	bool mbThumbnailView;
	int mlHoveredTileIdx;

	tIntVec mvDirIndices;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_OBJECT_BROWSER_H
