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

#ifndef HPL2_TOOLHUB_SCRIPT_EDITOR_H
#define HPL2_TOOLHUB_SCRIPT_EDITOR_H

#include "../common/EditorBaseClasses.h"

class cScriptEditorWindow;

//--------------------------------------------------------------------

class cScriptEditor : public iEditorBase
{
public:
	cScriptEditor(const tString& asCommandLine = "");
	~cScriptEditor();

	bool HasUnsavedChanges();
	bool SaveAutosaveSnapshot(const tWString& asTargetPath);
	bool SaveDirectAutosave();
	bool RestoreRecoveredAutosave(const tWString& asBackupPath, const tWString& asOriginalSourcePath);
	unsigned int GetAutosaveRevision() const;
	tWString GetAutosaveSourceFile() const;
	tWString GetAutosaveFileExt() const { return _W("hps"); }
	bool IsSafeForAutosave() const;

	void SyncWithMapFile(const tWString& asMapPath);
	void RefreshMapObjects();

	cScriptEditorWindow* GetScriptWindow() { return mpScriptWindow; }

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

	void OnInit();
	void OnInitInput() {}
	void OnInitLayout();

	void OnLoadConfig() {}
	void OnSaveConfig() {}

	void SetUpClassDefinitions(cEditorUserClassDefinitionManager* apManager) {}

	iEditorWorld* CreateSpecificWorld() { return NULL; }
	iEditorWindowLowerToolbar* CreateSpecificLowerToolbar() { return NULL; }
	iEditorWindowEditModeSidebar* CreateSpecificEditModeSidebar() { return NULL; }

	cScriptEditorWindow* mpScriptWindow;
	tString msCommandLineFile;
};

//--------------------------------------------------------------------

#endif // HPL2_TOOLHUB_SCRIPT_EDITOR_H
