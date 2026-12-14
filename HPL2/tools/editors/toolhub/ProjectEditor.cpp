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

#include "ProjectEditor.h"
#include "ProjectOverviewWindow.h"

#include "../common/DirectoryHandler.h"

//--------------------------------------------------------------------

cProjectEditor::cProjectEditor()
	: iEditorBase(_W("Projects"), _W("*.map"))
{
	mpProjectWindow = NULL;
}

cProjectEditor::~cProjectEditor()
{
}

//--------------------------------------------------------------------

void cProjectEditor::OnSetUpDirectories()
{
	const tWString& sWorkingDir = GetWorkingDir();
	mpDirHandler->AddLookUpDir(eDir_Maps, sWorkingDir + mpMainConfig->GetStringW("Directories", "MapsDir", _W("maps")), true);
}

//--------------------------------------------------------------------

void cProjectEditor::OnInitLayout()
{
	mpProjectWindow = hplNew(cProjectOverviewWindow, (this));
	mpProjectWindow->Init();
	mpProjectWindow->SetActive(true);
	AddWindow(mpProjectWindow);
}

//--------------------------------------------------------------------

void cProjectEditor::OnUpdate(float afTimeStep)
{
	if(mpProjectWindow)
		mpProjectWindow->Update(afTimeStep);
}

//--------------------------------------------------------------------

void cProjectEditor::OnSetEditorActive(bool abX)
{
	if(abX && mpProjectWindow)
	{
		mpProjectWindow->SetActive(true);
	}
}

//--------------------------------------------------------------------

void cProjectEditor::OnResizeLayout()
{
	if(mpProjectWindow)
	{
		mpProjectWindow->OnResizeLayout(cVector2f(mvScreenSize.x, mvScreenSize.y - mfTopOffset));
	}
}
