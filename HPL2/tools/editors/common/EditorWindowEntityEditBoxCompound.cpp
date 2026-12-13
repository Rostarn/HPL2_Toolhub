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

#include "EditorWindowEntityEditBoxCompound.h"

#include "EntityWrapperCompoundObject.h"

#include "EditorEditModeSelect.h"
#include "EditorWorld.h"
#include "EditorActionEntity.h"
#include "EditorActionCompoundObject.h"
#include "EditorHelper.h"

#include "EditorInput.h"

#include <algorithm>

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxCompound::cEditorWindowEntityEditBoxCompound(cEditorEditModeSelect* apEditMode, cEntityWrapperCompoundObject* apObject) : cEditorWindowEntityEditBox(apEditMode,apObject)
{
	mpEntity = apObject;
	mpGCompoundTools = NULL;
	mpLComponentCount = NULL;
	mpBSaveToLibrary = NULL;
	mpBExportAs = NULL;
	mpBUngroup = NULL;
	mpLStatus = NULL;
}

//----------------------------------------------------------------------------

cEditorWindowEntityEditBoxCompound::~cEditorWindowEntityEditBoxCompound()
{
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxCompound::Create()
{
	mpTabGeneral = mpTabs->AddTab(_W("General"));

	////////////////////////////////////////
	// Properties in Tab 'General'
	cVector3f vPos = cVector3f(10,10,0.1f);
	AddPropertyName(mpTabGeneral);
	
	mpInpName->SetPosition(vPos);
	vPos.y += mpInpName->GetSize().y+5;

	if(mpEntity->CanTranslate())
	{
		AddPropertyPosition(mpTabGeneral);
		mpInpPosition->SetPosition(vPos);
		vPos.y += mpInpPosition->GetSize().y+5;
	}
	if(mpEntity->CanRotate())
	{
		AddPropertyRotation(mpTabGeneral);
		mpInpRotation->SetPosition(vPos);
		vPos.y += mpInpRotation->GetSize().y+5;
	}
	if(mpEntity->CanScale())
	{
		AddPropertyScale(mpTabGeneral);
		mpInpScale->SetPosition(vPos);
		vPos.y += mpInpScale->GetSize().y+5;
	}

	////////////////////////////////////////
	// Compound Library & Export Tools
	vPos.y += 10;
	mpGCompoundTools = mpSet->CreateWidgetGroup(cVector3f(6, vPos.y, 0.1f), cVector2f(172, 152), _W("Compound Library"), mpTabGeneral);

	mpLComponentCount = mpSet->CreateWidgetLabel(cVector3f(8, 14, 0.1f), cVector2f(156, 18), _W(""), mpGCompoundTools);
	mpLComponentCount->SetDefaultFontSize(12.0f);

	mpBSaveToLibrary = mpSet->CreateWidgetButton(cVector3f(8, 36, 0.1f), cVector2f(156, 26), _W("Save to Compounds"), mpGCompoundTools);
	mpBSaveToLibrary->SetDefaultFontSize(12.5f);
	mpBSaveToLibrary->SetToolTipEnabled(true);
	mpBSaveToLibrary->SetToolTip(_W("Save this compound to the cross-map Compounds library (visible in Entities > [Compounds])"));
	mpBSaveToLibrary->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBExportAs = mpSet->CreateWidgetButton(cVector3f(8, 68, 0.1f), cVector2f(156, 26), _W("Export Compound As..."), mpGCompoundTools);
	mpBExportAs->SetDefaultFontSize(12.5f);
	mpBExportAs->SetToolTipEnabled(true);
	mpBExportAs->SetToolTip(_W("Export this compound and all its entities to a .expobj file"));
	mpBExportAs->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpBUngroup = mpSet->CreateWidgetButton(cVector3f(8, 100, 0.1f), cVector2f(156, 24), _W("Ungroup Compound"), mpGCompoundTools);
	mpBUngroup->SetDefaultFontSize(12.5f);
	mpBUngroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(InputCallback));

	mpLStatus = mpSet->CreateWidgetLabel(cVector3f(8, 128, 0.1f), cVector2f(156, 18), _W(""), mpGCompoundTools);
	mpLStatus->SetDefaultFontSize(11.5f);
	mpLStatus->SetDefaultFontColor(cColor(0.32f, 0.88f, 0.56f, 1.0f));
}

//----------------------------------------------------------------------------

void cEditorWindowEntityEditBoxCompound::OnUpdate(float afTimeStep)
{
	cEditorWindowEntityEditBox::OnUpdate(afTimeStep);
	if(mpLComponentCount && mpEntity)
	{
		int lCount = (int)mpEntity->GetComponents().size();
		mpLComponentCount->SetText(_W("Contains: ") + cString::ToStringW(lCount) + _W(" objects"));
	}
}

//----------------------------------------------------------------------------

static tWString SanitizeCompoundFilename(const tString& asName)
{
	tString sClean;
	for(size_t i = 0; i < asName.size(); ++i)
	{
		char c = asName[i];
		if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ' ')
			sClean.push_back(c);
		else
			sClean.push_back('_');
	}
	if(sClean.empty()) sClean = "Compound";
	return cString::To16Char(sClean);
}

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxCompound::ExportFilePickerCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(aData.mlVal == 1 && mpEntity && msExportFilename != _W(""))
	{
		tEntityWrapperList lstExport;
		lstExport.push_back(mpEntity);
		mpEditor->GetEditorWorld()->ExportObjects(cString::To8Char(msExportFilename), lstExport);
		mpEditor->SetLayoutNeedsUpdate(true);
		if(mpLStatus)
			mpLStatus->SetText(_W("Exported!"));
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxCompound, ExportFilePickerCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxCompound::InputCallback(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpEntity==NULL)
		return true;

	tWString sCompoundsDir = cString::AddSlashAtEndW(mpEditor->GetHomeDir()) + _W("Compounds");
	if(cPlatform::FolderExists(sCompoundsDir)==false)
		cPlatform::CreateFolder(sCompoundsDir);

	if(apWidget == mpBSaveToLibrary)
	{
		tWString sFile = cString::AddSlashAtEndW(sCompoundsDir) + SanitizeCompoundFilename(mpEntity->GetName()) + _W(".expobj");
		tEntityWrapperList lstExport;
		lstExport.push_back(mpEntity);
		mpEditor->GetEditorWorld()->ExportObjects(cString::To8Char(sFile), lstExport);
		mpEditor->SetLayoutNeedsUpdate(true);
		if(mpLStatus)
			mpLStatus->SetText(_W("Saved to [Compounds]!"));
	}
	else if(apWidget == mpBExportAs)
	{
		msExportFilename = SanitizeCompoundFilename(mpEntity->GetName()) + _W(".expobj");
		mpSet->CreatePopUpSaveFilePicker(msExportFilename, _W("Compound Objects"), _W("*.expobj"),
										 sCompoundsDir, false, this, kGuiCallback(ExportFilePickerCallback));
	}
	else if(apWidget == mpBUngroup)
	{
		tIntList lstSubIDs;
		cEditorHelper::GetIDsFromEntityList(mpEntity->GetComponents(), lstSubIDs);
		mpEditor->AddAction(hplNew(cEditorActionCompoundObjectRemoveEntities, (mpEditor->GetEditorWorld(), lstSubIDs)));
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntityEditBoxCompound,InputCallback);

//----------------------------------------------------------------------------

bool cEditorWindowEntityEditBoxCompound::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(cEditorWindowEntityEditBox::WindowSpecificInputCallback(apInput))
		return true;

	return true;
}

//----------------------------------------------------------------------------
