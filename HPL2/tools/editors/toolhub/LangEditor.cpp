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

#include "LangEditor.h"
#include "LangEditorWindow.h"

#include "../common/DirectoryHandler.h"

//--------------------------------------------------------------------

cLangEditor::cLangEditor(const tString& asInitialFile)
	: iEditorBase(_W("Language Files"), _W("*.lang"))
{
	msInitialFile = asInitialFile;
	mpLangWindow = NULL;
}

cLangEditor::~cLangEditor()
{
}

//--------------------------------------------------------------------

bool cLangEditor::OpenLangFile(const tWString& asFilePath)
{
	if(mpLangWindow)
		return mpLangWindow->LoadLangFile(asFilePath);
	return false;
}

void cLangEditor::SyncWithMapFile(const tWString& asMapPath)
{
	if(mpLangWindow)
		mpLangWindow->SyncWithMapFile(asMapPath);
}

void cLangEditor::RefreshMapElements()
{
	if(mpLangWindow)
		mpLangWindow->ScanMapAndScript();
}

bool cLangEditor::HasUnsavedChanges()
{
	return mpLangWindow ? mpLangWindow->IsModified() : false;
}

bool cLangEditor::SaveAutosaveSnapshot(const tWString& asTargetPath)
{
	return mpLangWindow ? mpLangWindow->SaveAutosaveSnapshot(asTargetPath) : false;
}

bool cLangEditor::SaveDirectAutosave()
{
	if(mpLangWindow == NULL || mpLangWindow->GetCurrentFilePath().empty())
		return false;
	if(!CanDirectAutosave(mpLangWindow->GetCurrentFilePath()))
		return false;
	return mpLangWindow->SaveLangFile(mpLangWindow->GetCurrentFilePath());
}

bool cLangEditor::RestoreRecoveredAutosave(const tWString& asBackupPath, const tWString& asOriginalSourcePath)
{
	return mpLangWindow ? mpLangWindow->RestoreRecoveredFile(asBackupPath, asOriginalSourcePath) : false;
}

unsigned int cLangEditor::GetAutosaveRevision() const
{
	return mpLangWindow ? mpLangWindow->GetAutosaveRevision() : 0;
}

tWString cLangEditor::GetAutosaveSourceFile() const
{
	return mpLangWindow ? mpLangWindow->GetCurrentFilePath() : _W("");
}

//--------------------------------------------------------------------

void cLangEditor::OnSetUpDirectories()
{
	const tWString& sWorkingDir = GetWorkingDir();
	mpDirHandler->AddLookUpDir(eDir_Maps, sWorkingDir + mpMainConfig->GetStringW("Directories", "MapsDir", _W("maps")), true);
}

//--------------------------------------------------------------------

void cLangEditor::OnInitLayout()
{
	mpLangWindow = hplNew(cLangEditorWindow, (this));
	mpLangWindow->Init();
	mpLangWindow->SetActive(true);
	AddWindow(mpLangWindow);

	if(!msInitialFile.empty())
	{
		mpLangWindow->LoadLangFile(cString::To16Char(msInitialFile));
	}
}

//--------------------------------------------------------------------

void cLangEditor::OnUpdate(float afTimeStep)
{
	if(mpLangWindow)
		mpLangWindow->Update(afTimeStep);
}

//--------------------------------------------------------------------

void cLangEditor::OnSetEditorActive(bool abX)
{
	if(abX && mpLangWindow)
	{
		mpLangWindow->SetActive(true);
	}
}

//--------------------------------------------------------------------

void cLangEditor::OnResizeLayout()
{
	if(mpLangWindow)
	{
		mpLangWindow->OnResizeLayout(cVector2f(mvScreenSize.x, mvScreenSize.y - mfTopOffset));
	}
}
