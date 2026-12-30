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

#include "ScriptEditor.h"
#include "ScriptEditorWindow.h"

#include "../common/DirectoryHandler.h"

//--------------------------------------------------------------------

cScriptEditor::cScriptEditor(const tString& asCommandLine)
	: iEditorBase(_W("Scripts"), _W("*.hps"))
{
	mpScriptWindow = NULL;
	msCommandLineFile = asCommandLine;
}

cScriptEditor::~cScriptEditor()
{
}

//--------------------------------------------------------------------

bool cScriptEditor::HasUnsavedChanges()
{
	if(mpScriptWindow)
		return mpScriptWindow->HasUnsavedChanges();
	return false;
}

bool cScriptEditor::SaveAutosaveSnapshot(const tWString& asTargetPath)
{
	return mpScriptWindow ? mpScriptWindow->SaveAutosaveSnapshot(asTargetPath) : false;
}

bool cScriptEditor::SaveDirectAutosave()
{
	if(mpScriptWindow == NULL || mpScriptWindow->GetFilePath().empty())
		return false;
	if(!CanDirectAutosave(mpScriptWindow->GetFilePath()))
		return false;
	return mpScriptWindow->SaveToFile(mpScriptWindow->GetFilePath());
}

bool cScriptEditor::RestoreRecoveredAutosave(const tWString& asBackupPath, const tWString& asOriginalSourcePath)
{
	return mpScriptWindow ? mpScriptWindow->RestoreRecoveredFile(asBackupPath, asOriginalSourcePath) : false;
}

unsigned int cScriptEditor::GetAutosaveRevision() const
{
	return mpScriptWindow ? mpScriptWindow->GetAutosaveRevision() : 0;
}

tWString cScriptEditor::GetAutosaveSourceFile() const
{
	return mpScriptWindow ? mpScriptWindow->GetFilePath() : _W("");
}

bool cScriptEditor::IsSafeForAutosave() const
{
	if(!iEditorBase::IsSafeForAutosave())
		return false;
	return mpScriptWindow ? mpScriptWindow->IsSafeForAutosave() : true;
}

//--------------------------------------------------------------------

void cScriptEditor::SyncWithMapFile(const tWString& asMapPath)
{
	if(mpScriptWindow)
		mpScriptWindow->SyncWithMapFile(asMapPath, false);
}

//--------------------------------------------------------------------

void cScriptEditor::RefreshMapObjects()
{
	if(mpScriptWindow)
		mpScriptWindow->RefreshMapObjects();
}

//--------------------------------------------------------------------

void cScriptEditor::OnInit()
{
}

//--------------------------------------------------------------------

void cScriptEditor::OnSetUpDirectories()
{
	const tWString& sWorkingDir = GetWorkingDir();
	mpDirHandler->AddLookUpDir(eDir_Maps, sWorkingDir + mpMainConfig->GetStringW("Directories", "MapsDir", _W("maps")), true);
}

//--------------------------------------------------------------------

void cScriptEditor::OnInitLayout()
{
	mpScriptWindow = hplNew(cScriptEditorWindow, (this));
	mpScriptWindow->Init();
	mpScriptWindow->SetActive(true);
	AddWindow(mpScriptWindow);

	if(!msCommandLineFile.empty())
	{
		tWString sFile = cString::To16Char(msCommandLineFile);
		if(cPlatform::FileExists(sFile))
			mpScriptWindow->LoadFromFile(sFile);
	}
}

//--------------------------------------------------------------------

void cScriptEditor::OnUpdate(float afTimeStep)
{
	if(mpScriptWindow)
		mpScriptWindow->Update(afTimeStep);
}

//--------------------------------------------------------------------

void cScriptEditor::OnSetEditorActive(bool abX)
{
	if(mpScriptWindow == NULL) return;
	if(abX)
	{
		mpScriptWindow->RefreshMapObjects();
		mpScriptWindow->FocusCodeCanvas();
	}
	else
	{
		mpScriptWindow->StopEventPlayback();
	}
}

//--------------------------------------------------------------------

void cScriptEditor::OnResizeLayout()
{
	if(mpScriptWindow)
	{
		mpScriptWindow->OnResizeLayout(cVector2f(mvScreenSize.x, mvScreenSize.y - mfTopOffset));
	}
}
