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

#ifndef HPLEDITOR_EDITOR_WINDOW_ENTITIES_H
#define HPLEDITOR_EDITOR_WINDOW_ENTITIES_H

#include "EditorWindowObjectBrowser.h"

//----------------------------------------------------------

class cEditorEditModeEntities;

class cEditorObjectIndexEntities;
class cEditorObjectIndexDirEntities;
class cEditorObjectIndexEntryEntity;

//----------------------------------------------------------

struct cCompoundBrowserItem
{
	bool mbIsHeader;
	bool mbIsMapCompound;
	int mlMapCompoundID;
	tString msFilePath;
	tWString msDisplayName;
	cVector3f mvLocalBVMin;
	cVector3f mvLocalBVMax;
	int mlComponentCount;
};

//----------------------------------------------------------

class cEditorObjectIndexEntryEntity : public iEditorObjectIndexEntryMeshObject
{
public:
	cEditorObjectIndexEntryEntity(cEditorObjectIndexDirEntities* apDir);

	bool CreateFromFile(const tWString& asFilename);
	cMeshEntity* CreateTempEntity(cWorld* apWorld);
};

class cEditorObjectIndexDirEntities : public iEditorObjectIndexDir
{
public:
	cEditorObjectIndexDirEntities(cEditorObjectIndexEntities* apIndex, cEditorObjectIndexDirEntities* apParent=NULL);

	iEditorObjectIndexEntry* CreateEntry();
};

class cEditorObjectIndexEntities : public iEditorObjectIndex
{
public:
	cEditorObjectIndexEntities(iEditorBase* apEditor, const tWString& asBaseFolder);

	iEditorObjectIndexDir* CreateDir(iEditorObjectIndexDir* apParent=NULL);
};

//----------------------------------------------------------

class cEditorWindowEntities : public cEditorWindowObjectBrowser
{
public:
	cEditorWindowEntities(cEditorEditModeEntities* apEditMode, const tWStringVec& avBaseDirs);
	~cEditorWindowEntities();

	void Reset();

	bool IsCompoundsCategorySelected();
	const cCompoundBrowserItem* GetSelectedCompound();

protected:
	iEditorObjectIndex* CreateSpecificIndex(iEditorBase* apEditorBase, const tWString& asFolder);

	void OnInit(){}
	void OnInitLayout();
	void OnLoadLevel(){}
	void OnUpdate(float afTimeStep){}
	void OnSetActive(bool abX);
	
	bool Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Input_OnTextBoxEnter);

	void ResetInputs();

	tString GetBrowserScopeName() { return "Entities"; }
	tWString GetBaseGroupTitle() { return _W("Entities"); }
	int GetBrowserDirCategory() const { return eDir_Entities; }
	bool ShouldIncludeEntry(iEditorObjectIndexEntryMeshObject* apEntry);
	void AddExtraCategoriesToSetList();
	bool IsCustomCategoryActive();
	void PopulateCustomCategoryList(const tWString& asSearchLower);
	bool GetSelectedCustomItemInfo(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel);
	void UpdateCustomCategoryObjectInfo();
	void OnRefreshCustomCategory();

	cMeshEntity* CreatePreviewEntity(iEditorObjectIndexEntryMeshObject* apEntry);

	////////////////////////////////////////////////////
	// Data
	std::vector<cCompoundBrowserItem> mvListedCompounds;
};

//----------------------------------------------------------

#endif // HPLEDITOR_EDITOR_WINDOW_ENTITIES_H
