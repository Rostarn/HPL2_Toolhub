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

#include "EditorWindowEntities.h"
#include "EditorEditModeEntities.h"
#include "EditorThumbnailBuilder.h"

#include "EditorGrid.h"
#include "EditorWorld.h"
#include "EditorIndex.h"
#include "EditorHelper.h"
#include "EntityWrapperCompoundObject.h"
#include "EngineEntity.h"

//-------------------------------------------------------------------

static const tWString gsCompoundsSetLabel = _W("[Compounds]");

static bool CompoundMatchesSearch(const tWString& asText, const tWString& asSearchLower)
{
	if(asSearchLower.empty())
		return true;
	return cString::ToLowerCaseW(asText).find(asSearchLower) != tWString::npos;
}

//-------------------------------------------------------------------

cEditorObjectIndexEntryEntity::cEditorObjectIndexEntryEntity(cEditorObjectIndexDirEntities* apDir) : iEditorObjectIndexEntryMeshObject(apDir)
{
}

//-------------------------------------------------------------------

bool cEditorObjectIndexEntryEntity::CreateFromFile(const tWString& asFilename)
{
	// Skip incompatible external AMFP entity classes BEFORE attempting mesh/skeleton/thumbnail loading!
	if(mpParentDir && mpParentDir->GetIndex())
	{
		tWString sCandidateFull = cString::AddSlashAtEndW(mpParentDir->GetFullPath()) + asFilename;
		cEditorAssetPacks& packs = cEditorAssetPacks::Get();
		if(packs.GetHideIncompatibleEntities() && packs.IsPathInExternalPack(sCandidateFull))
		{
			if(!packs.IsEntityCompatibleWithTDD(mpParentDir->GetIndex()->GetEditor(), sCandidateFull))
				return false;
		}
	}
	return iEditorObjectIndexEntryMeshObject::CreateFromFile(asFilename);
}

//-------------------------------------------------------------------

cMeshEntity* cEditorObjectIndexEntryEntity::CreateTempEntity(cWorld* apWorld)
{
	iEditorObjectIndex* pIndex = mpParentDir->GetIndex();
	iEditorBase* pEditor = pIndex->GetEditor();

	tString sSourceFile = cString::To8Char(GetFileNameFullPath());

	cMeshEntity* pEnt = pEditor->GetEngineEntityLoader()->LoadEntFile(-1, "TempObject_"+sSourceFile, sSourceFile, apWorld, false, false, false, false, false);
	if(pEnt == NULL) return NULL;
	
	pEnt->SetSourceFile(sSourceFile);
	pEnt->SetActive(false);
	pEnt->SetVisible(false);

	return pEnt;
}

//-------------------------------------------------------------------

cEditorObjectIndexDirEntities::cEditorObjectIndexDirEntities(cEditorObjectIndexEntities* apIndex, cEditorObjectIndexDirEntities* apParent) : iEditorObjectIndexDir(apIndex, apParent)
{
}

iEditorObjectIndexEntry* cEditorObjectIndexDirEntities::CreateEntry()
{
	return hplNew(cEditorObjectIndexEntryEntity,(this));
}

//-------------------------------------------------------------------

cEditorObjectIndexEntities::cEditorObjectIndexEntities(iEditorBase* apEditor,
													   const tWString& asBaseFolder) : iEditorObjectIndex(apEditor,
																										  asBaseFolder,
																										  _W("enp"),
																										  "Entities",
																										  "Entity",
																										  true)
{
	AddFileFilter(_W("*.ent"));
}

//-------------------------------------------------------------------

iEditorObjectIndexDir* cEditorObjectIndexEntities::CreateDir(iEditorObjectIndexDir* apParent)
{
	return hplNew(cEditorObjectIndexDirEntities, (this, (cEditorObjectIndexDirEntities*)apParent));
}

//-------------------------------------------------------------------
// CONSTRUCTORS
//-------------------------------------------------------------------

cEditorWindowEntities::cEditorWindowEntities(cEditorEditModeEntities* apEditMode,
											 const tWStringVec& avBaseDirs) : cEditorWindowObjectBrowser(apEditMode,
																									 avBaseDirs,
																									 false)
{
	mbRotateUpdated = true;
}

cEditorWindowEntities::~cEditorWindowEntities()
{
}

//-------------------------------------------------------------------

void cEditorWindowEntities::Reset()
{
	mpObjectList->SetSelectedItem(-1);
	UpdateObjectInfo();
	ResetInputs();
}

//-------------------------------------------------------------------

bool cEditorWindowEntities::ShouldIncludeEntry(iEditorObjectIndexEntryMeshObject* apEntry)
{
	if(apEntry == NULL) return false;
	cEditorAssetPacks& packs = cEditorAssetPacks::Get();
	if(!packs.GetHideIncompatibleEntities()) return true;

	tWString sFull = apEntry->GetFileNameFullPath();
	if(packs.IsPathInExternalPack(sFull))
		return packs.IsEntityCompatibleWithTDD(mpEditor, sFull);

	return true;
}

//-------------------------------------------------------------------

bool cEditorWindowEntities::IsCompoundsCategorySelected()
{
	return mpObjectSets && mpObjectSets->GetText() == gsCompoundsSetLabel;
}

//-------------------------------------------------------------------

const cCompoundBrowserItem* cEditorWindowEntities::GetSelectedCompound()
{
	if(IsCompoundsCategorySelected()==false)
		return NULL;

	int lSel = mpObjectList ? mpObjectList->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvListedCompounds.size())
		return NULL;

	if(mvListedCompounds[lSel].mbIsHeader)
		return NULL;

	return &mvListedCompounds[lSel];
}

//-------------------------------------------------------------------

void cEditorWindowEntities::AddExtraCategoriesToSetList()
{
	if(mpObjectSets)
		mpObjectSets->AddItem(gsCompoundsSetLabel);
}

//-------------------------------------------------------------------

bool cEditorWindowEntities::IsCustomCategoryActive()
{
	return IsCompoundsCategorySelected();
}

//-------------------------------------------------------------------

void cEditorWindowEntities::PopulateCustomCategoryList(const tWString& asSearchLower)
{
	mvListedCompounds.clear();

	int lTotalItems = 0;

	// 1. Saved Compound Library files (*.expobj) from HomeDir/Compounds and WorkingDir/compounds
	tWStringVec vCompoundDirs;
	tWString sHomeCompounds = cString::AddSlashAtEndW(mpEditor->GetHomeDir()) + _W("Compounds");
	vCompoundDirs.push_back(sHomeCompounds);

	tWString sWorkCompounds = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + _W("compounds");
	if(cString::ToLowerCaseW(sWorkCompounds) != cString::ToLowerCaseW(sHomeCompounds))
		vCompoundDirs.push_back(sWorkCompounds);

	std::vector<cCompoundBrowserItem> vSavedItems;
	for(size_t d = 0; d < vCompoundDirs.size(); ++d)
	{
		if(cPlatform::FolderExists(vCompoundDirs[d])==false)
			continue;

		tWStringList lstFiles;
		cPlatform::FindFilesInDir(lstFiles, vCompoundDirs[d], _W("*.expobj"), false);
		lstFiles.sort();

		for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
		{
			tWString sFileName = *it;
			tWString sBaseName = cString::SetFileExtW(sFileName, _W(""));
			if(CompoundMatchesSearch(sBaseName, asSearchLower)==false)
				continue;

			tWString sFullPath = cString::AddSlashAtEndW(vCompoundDirs[d]) + sFileName;
			cCompoundBrowserItem item;
			item.mbIsHeader = false;
			item.mbIsMapCompound = false;
			item.mlMapCompoundID = -1;
			item.msFilePath = cString::To8Char(sFullPath);
			item.msDisplayName = sBaseName;
			item.mvLocalBVMin = cVector3f(-0.5f);
			item.mvLocalBVMax = cVector3f(0.5f);
			item.mlComponentCount = 0;

			iEditorWorld::ReadCompoundMeta(mpEditor, item.msFilePath, item.mvLocalBVMin, item.mvLocalBVMax, item.mlComponentCount);
			vSavedItems.push_back(item);
		}
	}

	if(vSavedItems.empty()==false)
	{
		cWidgetItem* pHdr = mpObjectList->AddItem(_W("-- Saved Library --"));
		pHdr->SetSelectable(false);
		cCompoundBrowserItem hdrItem;
		hdrItem.mbIsHeader = true;
		hdrItem.mbIsMapCompound = false;
		hdrItem.mlMapCompoundID = -1;
		hdrItem.mlComponentCount = 0;
		mvListedCompounds.push_back(hdrItem);

		for(size_t i = 0; i < vSavedItems.size(); ++i)
		{
			const cCompoundBrowserItem& item = vSavedItems[i];
			tWString sLabel = item.msDisplayName;
			if(item.mlComponentCount > 0)
				sLabel += _W(" (") + cString::ToStringW(item.mlComponentCount) + _W(")");
			mpObjectList->AddItem(sLabel);
			mvListedCompounds.push_back(item);
			++lTotalItems;
		}
	}

	// 2. Live Compounds currently present in this map
	std::vector<cCompoundBrowserItem> vMapItems;
	iEditorWorld* pWorld = mpEditor->GetEditorWorld();
	if(pWorld)
	{
		tEntityWrapperMap& mapEnts = pWorld->GetEntities();
		for(tEntityWrapperMapIt it = mapEnts.begin(); it != mapEnts.end(); ++it)
		{
			iEntityWrapper* pEnt = it->second;
			if(pEnt==NULL || pEnt->GetTypeID() != eEditorEntityType_Compound)
				continue;

			cEntityWrapperCompoundObject* pComp = (cEntityWrapperCompoundObject*)pEnt;
			tWString sNameW = cString::To16Char(pComp->GetName());
			if(CompoundMatchesSearch(sNameW, asSearchLower)==false)
				continue;

			cVector3f vBVMin(1e30f), vBVMax(-1e30f);
			const tEntityWrapperList& lstComps = pComp->GetComponents();
			int lCount = 0;
			for(tEntityWrapperList::const_iterator itC = lstComps.begin(); itC != lstComps.end(); ++itC)
			{
				iEntityWrapper* pChild = *itC;
				if(pChild==NULL) continue;
				++lCount;
				cVector3f vPos = pChild->GetPosition();
				cVector3f vMin = vPos - cVector3f(0.25f);
				cVector3f vMax = vPos + cVector3f(0.25f);
				if(pChild->GetEngineEntity() && pChild->GetEngineEntity()->GetRenderBV())
				{
					cBoundingVolume* pBV = pChild->GetEngineEntity()->GetRenderBV();
					vMin = pBV->GetMin();
					vMax = pBV->GetMax();
				}
				cMath::ExpandAABB(vBVMin, vBVMax, vMin, vMax);
			}

			cCompoundBrowserItem item;
			item.mbIsHeader = false;
			item.mbIsMapCompound = true;
			item.mlMapCompoundID = pComp->GetID();
			item.msDisplayName = sNameW;
			item.mlComponentCount = lCount;
			if(lCount > 0)
			{
				cVector3f vOrigin((vBVMin.x + vBVMax.x) * 0.5f, vBVMin.y, (vBVMin.z + vBVMax.z) * 0.5f);
				item.mvLocalBVMin = vBVMin - vOrigin;
				item.mvLocalBVMax = vBVMax - vOrigin;
			}
			else
			{
				item.mvLocalBVMin = cVector3f(-0.5f);
				item.mvLocalBVMax = cVector3f(0.5f);
			}

			vMapItems.push_back(item);
		}
	}

	if(vMapItems.empty()==false)
	{
		cWidgetItem* pHdr = mpObjectList->AddItem(_W("-- In Current Map --"));
		pHdr->SetSelectable(false);
		cCompoundBrowserItem hdrItem;
		hdrItem.mbIsHeader = true;
		hdrItem.mbIsMapCompound = true;
		hdrItem.mlMapCompoundID = -1;
		hdrItem.mlComponentCount = 0;
		mvListedCompounds.push_back(hdrItem);

		for(size_t i = 0; i < vMapItems.size(); ++i)
		{
			const cCompoundBrowserItem& item = vMapItems[i];
			tWString sLabel = _W("[Map] ") + item.msDisplayName + _W(" (") + cString::ToStringW(item.mlComponentCount) + _W(")");
			mpObjectList->AddItem(sLabel);
			mvListedCompounds.push_back(item);
			++lTotalItems;
		}
	}

	if(lTotalItems == 0)
	{
		cWidgetItem* pHint = mpObjectList->AddItem(_W("(No compounds yet)"));
		pHint->SetSelectable(false);
		cCompoundBrowserItem hdrItem;
		hdrItem.mbIsHeader = true;
		hdrItem.mbIsMapCompound = false;
		hdrItem.mlMapCompoundID = -1;
		hdrItem.mlComponentCount = 0;
		mvListedCompounds.push_back(hdrItem);
	}

	UpdateSelectionGroupTitle(lTotalItems);
}

//-------------------------------------------------------------------

bool cEditorWindowEntities::GetSelectedCustomItemInfo(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel)
{
	return false;
}

//-------------------------------------------------------------------

void cEditorWindowEntities::UpdateCustomCategoryObjectInfo()
{
	cGui* pGui = mpEditor->GetEngine()->GetGui();
	cGuiGfxElement* pImg = mpThumbnail->GetImage();
	if(pImg != NULL)
		pGui->DestroyGfx(pImg);
	mpThumbnail->SetImage(NULL);

	cWorld* pWorld = mpEditor->GetEditorWorld()->GetWorld();
	if(mpPreviewEntity)
	{
		pWorld->DestroyMeshEntity(mpPreviewEntity);
		mpPreviewEntity = NULL;
	}

	mvLabelPolyCount[0]->SetText(_W("Objects:"));

	const cCompoundBrowserItem* pComp = GetSelectedCompound();
	if(pComp == NULL)
	{
		mvLabelBVSize[1]->SetText(_W(""));
		mvLabelPolyCount[1]->SetText(_W(""));
		return;
	}

	cVector3f vBVSize = pComp->mvLocalBVMax - pComp->mvLocalBVMin;
	tWString sBVSize = _W("(");
	for(int i = 0; i < 3; ++i)
	{
		sBVSize += cString::ToStringW(vBVSize.v[i], 2, true);
		if(i != 2) sBVSize += _W(", ");
	}
	sBVSize += _W(")");

	mvLabelBVSize[1]->SetText(sBVSize);
	mvLabelPolyCount[1]->SetText(cString::ToStringW(pComp->mlComponentCount) + (pComp->mbIsMapCompound ? _W(" (Map)") : _W(" (Saved)")));
}

//-------------------------------------------------------------------

void cEditorWindowEntities::OnRefreshCustomCategory()
{
}

//-------------------------------------------------------------------

void cEditorWindowEntities::OnSetActive(bool abX)
{
	cEditorWindowObjectBrowser::OnSetActive(abX);

	if(abX && IsCompoundsCategorySelected())
	{
		int lPrevSel = mpObjectList ? mpObjectList->GetSelectedItem() : -1;
		UpdateObjectList();
		if(lPrevSel >= 0 && lPrevSel < mpObjectList->GetItemNum() && mvListedCompounds[lPrevSel].mbIsHeader == false)
		{
			mpObjectList->SetSelectedItem(lPrevSel, false, false);
			UpdateObjectInfo();
		}
	}
}

//-------------------------------------------------------------------

bool cEditorWindowEntities::Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData)
{
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowEntities, Input_OnTextBoxEnter);

//-------------------------------------------------------------------

void cEditorWindowEntities::OnInitLayout()
{
	cEditorWindowObjectBrowser::OnInitLayout();
	mpBGFrame->SetSize(mpBGFrame->GetSize() + cVector2f(0, 260));

	mpSelectionGroup->SetText(_W("Entities"));

	cVector3f vPos = cVector3f(5, 554, 0.1f);

	///////////////////////////////////////////////
	// Surface, Scale and Rotation inputs
	AddCreateOnSurfaceControls();
	mpGSurface->SetPosition(vPos);
	vPos.y += mpGSurface->GetSize().y + 10;

	AddScaleControls();
	mpGScale->SetPosition(vPos);
	vPos.y += mpGScale->GetSize().y + 10;

	AddRotateControls();
	mpGRotate->SetPosition(vPos);
}

//-------------------------------------------------------------------

void cEditorWindowEntities::ResetInputs()
{
}

//-------------------------------------------------------------------

iEditorObjectIndex* cEditorWindowEntities::CreateSpecificIndex(iEditorBase* apEditorBase, const tWString& asFolder)
{
	return hplNew(cEditorObjectIndexEntities,(apEditorBase, asFolder));
}

//-------------------------------------------------------------------

cMeshEntity* cEditorWindowEntities::CreatePreviewEntity(iEditorObjectIndexEntryMeshObject* apEntry)
{
	if(apEntry==NULL)
		return NULL;

	cResources* pRes = mpEditor->GetEngine()->GetResources();
	tWString sFullPath = pRes->GetFileSearcher()->GetFilePath(apEntry->GetFileName());
	cWorld* pWorld = mpEditor->GetEditorWorld()->GetWorld();
	cEditorEntityLoader* pLoader = mpEditor->GetEngineEntityLoader();
	
	cMeshEntity* pEntity = pLoader->LoadEntFile(0, "PreviewEntity", apEntry->GetFileName(), pWorld, false, false, false, false, false);
	
	return pEntity;
}

//-------------------------------------------------------------------
