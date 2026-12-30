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

#ifndef HPL2_TOOLHUB_LANG_EDITOR_H
#define HPL2_TOOLHUB_LANG_EDITOR_H

#include "../common/EditorBaseClasses.h"

class cLangEditorWindow;

//--------------------------------------------------------------------

class cLangEditor : public iEditorBase
{
public:
	cLangEditor(const tString& asInitialFile = "");
	~cLangEditor();

	bool OpenLangFile(const tWString& asFilePath);
	void SyncWithMapFile(const tWString& asMapPath);
	void RefreshMapElements();

	bool HasUnsavedChanges();
	bool SaveAutosaveSnapshot(const tWString& asTargetPath);
	bool SaveDirectAutosave();
	bool RestoreRecoveredAutosave(const tWString& asBackupPath, const tWString& asOriginalSourcePath);
	unsigned int GetAutosaveRevision() const;
	tWString GetAutosaveSourceFile() const;
	tWString GetAutosaveFileExt() const { return _W("lang"); }

	cLangEditorWindow* GetLangWindow() { return mpLangWindow; }

protected:
	void LoadEditorSession(iXmlDocument* apDoc, cXmlElement** apElement) {}
	void SaveEditorSession(iXmlDocument* apDoc, cXmlElement** apElement) {}

	void AppSpecificReset() {}
	void AppSpecificLoad(iXmlDocument* apDoc) {}
	void AppSpecificSave(iXmlDocument* apDoc) {}

	void SetUpWindowAreas() {}
	void InitRenderTarget(const cVector2f& avSize) {}
	void CreateViewports() {}

	void OnSetUpDirectories();
	void OnUpdate(float afTimeStep);
	void OnSetSelectedViewport() {}
	void OnPostUpdateLayout() {}
	void OnSetEditorActive(bool abX);
	void OnResizeLayout();

	void OnInit() {}
	void OnInitInput() {}
	void OnInitLayout();

	void OnLoadConfig() {}
	void OnSaveConfig() {}

	void SetUpClassDefinitions(cEditorUserClassDefinitionManager* apManager) {}

	iEditorWorld* CreateSpecificWorld() { return NULL; }
	iEditorWindowLowerToolbar* CreateSpecificLowerToolbar() { return NULL; }
	iEditorWindowEditModeSidebar* CreateSpecificEditModeSidebar() { return NULL; }

	tString msInitialFile;
	cLangEditorWindow* mpLangWindow;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_LANG_EDITOR_H
