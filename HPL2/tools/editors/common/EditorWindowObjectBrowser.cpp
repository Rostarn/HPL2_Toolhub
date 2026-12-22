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

#include "EditorWindowObjectBrowser.h"
#include "EditorThumbnailBuilder.h"
#include "EditorGrid.h"
#include "EditorBaseClasses.h"
#include "EditorWorld.h"

#include <algorithm>

//-------------------------------------------------------------------

static const tWString gsFavSetLabel = _W("[Fav] Favorites");
static const tWString gsGroupSetPrefix = _W("[Group] ");
static const tWString gsBuiltInFavGroupName = _W("Favorites");

static bool MatchesSearchLower(const tWString& asName, const tWString& asSearchLower)
{
	if(asSearchLower.empty())
		return true;
	tWString sLower = cString::ToLowerCaseW(asName);
	return sLower.find(asSearchLower) != tWString::npos;
}

static tWString TrimWString(const tWString& asStr)
{
	size_t lStart = 0;
	while(lStart < asStr.size() && (asStr[lStart] == _W(' ') || asStr[lStart] == _W('\t')))
		++lStart;
	size_t lEnd = asStr.size();
	while(lEnd > lStart && (asStr[lEnd - 1] == _W(' ') || asStr[lEnd - 1] == _W('\t')))
		--lEnd;
	return asStr.substr(lStart, lEnd - lStart);
}

static tWString NormalizeKeyLower(const tWString& asKey)
{
	tWString sNorm = cString::ReplaceCharToW(asKey, _W("\\"), _W("/"));
	while(sNorm.empty()==false && sNorm[0] == _W('/'))
		sNorm = sNorm.substr(1);
	return cString::ToLowerCaseW(sNorm);
}

//-------------------------------------------------------------------
// PERSISTENT PERSONAL FAVORITES & GROUPS
//-------------------------------------------------------------------

cEditorBrowserFavorites& cEditorBrowserFavorites::Get()
{
	static cEditorBrowserFavorites sInstance;
	return sInstance;
}

cEditorBrowserFavorites::cEditorBrowserFavorites()
{
	mbLoaded = false;
}

void cEditorBrowserFavorites::EnsureLoaded(iEditorBase* apEditor)
{
	if(mbLoaded || apEditor==NULL)
		return;

	mbLoaded = true;
	tWString sPath = cString::AddSlashAtEndW(apEditor->GetHomeDir()) + _W("ToolhubFavorites.xml");
	if(cPlatform::FileExists(sPath)==false)
		return;

	// Use LowLevel CreateXmlDocument + CreateFromFile directly because LoadXmlDocument only searches game resource dirs
	iXmlDocument* pDoc = apEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	if(pDoc==NULL)
		return;

	if(pDoc->CreateFromFile(sPath)==false)
	{
		hplDelete(pDoc);
		return;
	}

	cXmlNodeListIterator itScopes = pDoc->GetChildIterator();
	while(itScopes.HasNext())
	{
		cXmlElement* pScopeElem = itScopes.Next()->ToElement();
		if(pScopeElem==NULL || pScopeElem->GetValue() != "Scope")
			continue;

		tString sScope = pScopeElem->GetAttributeString("Name", "");
		if(sScope.empty()) continue;

		cXmlNodeListIterator itGroups = pScopeElem->GetChildIterator();
		while(itGroups.HasNext())
		{
			cXmlElement* pGroupElem = itGroups.Next()->ToElement();
			if(pGroupElem==NULL || pGroupElem->GetValue() != "Group")
				continue;

			tWString sGroup = TrimWString(cString::To16Char(pGroupElem->GetAttributeString("Name", "")));
			if(sGroup.empty()) continue;

			std::vector<cBrowserFavoriteItem>& vItems = mmapScopes[sScope][sGroup];
			cXmlNodeListIterator itItems = pGroupElem->GetChildIterator();
			while(itItems.HasNext())
			{
				cXmlElement* pItemElem = itItems.Next()->ToElement();
				if(pItemElem==NULL || pItemElem->GetValue() != "Item")
					continue;

				cBrowserFavoriteItem item;
				item.msKey = cString::To16Char(pItemElem->GetAttributeString("Key", ""));
				item.msSet = cString::To16Char(pItemElem->GetAttributeString("Set", ""));
				item.msLabel = cString::To16Char(pItemElem->GetAttributeString("Label", ""));
				if(item.msKey.empty()==false)
					vItems.push_back(item);
			}
		}
	}

	hplDelete(pDoc);
}

void cEditorBrowserFavorites::Save(iEditorBase* apEditor)
{
	if(apEditor==NULL)
		return;

	tWString sHomeDir = apEditor->GetHomeDir();
	if(cPlatform::FolderExists(sHomeDir)==false)
		cPlatform::CreateFolder(sHomeDir);

	tWString sPath = cString::AddSlashAtEndW(sHomeDir) + _W("ToolhubFavorites.xml");
	iXmlDocument* pDoc = apEditor->GetEngine()->GetResources()->GetLowLevel()->CreateXmlDocument();
	if(pDoc==NULL)
		return;

	pDoc->SetValue("ToolhubFavorites");

	for(tScopeMap::const_iterator itS = mmapScopes.begin(); itS != mmapScopes.end(); ++itS)
	{
		cXmlElement* pScopeElem = pDoc->CreateChildElement("Scope");
		pScopeElem->SetAttributeString("Name", itS->first);

		const tGroupMap& mapGroups = itS->second;
		for(tGroupMap::const_iterator itG = mapGroups.begin(); itG != mapGroups.end(); ++itG)
		{
			cXmlElement* pGroupElem = pScopeElem->CreateChildElement("Group");
			pGroupElem->SetAttributeString("Name", cString::To8Char(itG->first));

			const std::vector<cBrowserFavoriteItem>& vItems = itG->second;
			for(size_t i = 0; i < vItems.size(); ++i)
			{
				cXmlElement* pItemElem = pGroupElem->CreateChildElement("Item");
				pItemElem->SetAttributeString("Key", cString::To8Char(vItems[i].msKey));
				pItemElem->SetAttributeString("Set", cString::To8Char(vItems[i].msSet));
				pItemElem->SetAttributeString("Label", cString::To8Char(vItems[i].msLabel));
			}
		}
	}

	pDoc->SaveToFile(sPath);
	hplDelete(pDoc);
}

bool cEditorBrowserFavorites::IsFavorite(const tString& asScope, const tWString& asKey) const
{
	return IsInGroup(asScope, gsBuiltInFavGroupName, asKey);
}

bool cEditorBrowserFavorites::ToggleFavorite(iEditorBase* apEditor, const tString& asScope, const tWString& asKey, const tWString& asSet, const tWString& asLabel)
{
	return ToggleInGroup(apEditor, asScope, gsBuiltInFavGroupName, asKey, asSet, asLabel);
}

tWStringVec cEditorBrowserFavorites::GetGroupNames(const tString& asScope) const
{
	tWStringVec vOut;
	tScopeMap::const_iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return vOut;

	for(tGroupMap::const_iterator itG = itS->second.begin(); itG != itS->second.end(); ++itG)
	{
		if(itG->first != gsBuiltInFavGroupName)
			vOut.push_back(itG->first);
	}
	return vOut;
}

bool cEditorBrowserFavorites::HasGroup(const tString& asScope, const tWString& asGroup) const
{
	tScopeMap::const_iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return false;
	return itS->second.find(asGroup) != itS->second.end();
}

void cEditorBrowserFavorites::CreateGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup)
{
	tWString sClean = TrimWString(asGroup);
	if(sClean.empty() || sClean == gsBuiltInFavGroupName)
		return;
	mmapScopes[asScope][sClean];
	Save(apEditor);
}

void cEditorBrowserFavorites::DeleteGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup)
{
	if(asGroup.empty() || asGroup == gsBuiltInFavGroupName)
		return;
	tScopeMap::iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return;
	itS->second.erase(asGroup);
	Save(apEditor);
}

bool cEditorBrowserFavorites::IsInGroup(const tString& asScope, const tWString& asGroup, const tWString& asKey) const
{
	tScopeMap::const_iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return false;
	tGroupMap::const_iterator itG = itS->second.find(asGroup);
	if(itG == itS->second.end())
		return false;

	tWString sKeyLow = NormalizeKeyLower(asKey);
	const std::vector<cBrowserFavoriteItem>& vItems = itG->second;
	for(size_t i = 0; i < vItems.size(); ++i)
	{
		if(NormalizeKeyLower(vItems[i].msKey) == sKeyLow)
			return true;
	}
	return false;
}

void cEditorBrowserFavorites::AddToGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey, const tWString& asSet, const tWString& asLabel)
{
	tWString sCleanGroup = TrimWString(asGroup);
	if(sCleanGroup.empty() || asKey.empty())
		return;
	if(IsInGroup(asScope, sCleanGroup, asKey))
		return;

	cBrowserFavoriteItem item;
	item.msKey = asKey;
	item.msSet = asSet;
	item.msLabel = asLabel;
	mmapScopes[asScope][sCleanGroup].push_back(item);
	Save(apEditor);
}

void cEditorBrowserFavorites::RemoveFromGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey)
{
	tScopeMap::iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return;
	tGroupMap::iterator itG = itS->second.find(asGroup);
	if(itG == itS->second.end())
		return;

	tWString sKeyLow = NormalizeKeyLower(asKey);
	std::vector<cBrowserFavoriteItem>& vItems = itG->second;
	for(size_t i = 0; i < vItems.size(); ++i)
	{
		if(NormalizeKeyLower(vItems[i].msKey) == sKeyLow)
		{
			vItems.erase(vItems.begin() + i);
			Save(apEditor);
			return;
		}
	}
}

bool cEditorBrowserFavorites::ToggleInGroup(iEditorBase* apEditor, const tString& asScope, const tWString& asGroup, const tWString& asKey, const tWString& asSet, const tWString& asLabel)
{
	if(IsInGroup(asScope, asGroup, asKey))
	{
		RemoveFromGroup(apEditor, asScope, asGroup, asKey);
		return false;
	}
	else
	{
		AddToGroup(apEditor, asScope, asGroup, asKey, asSet, asLabel);
		return true;
	}
}

std::vector<cBrowserFavoriteItem> cEditorBrowserFavorites::GetGroupItems(const tString& asScope, const tWString& asGroup) const
{
	tScopeMap::const_iterator itS = mmapScopes.find(asScope);
	if(itS == mmapScopes.end())
		return std::vector<cBrowserFavoriteItem>();
	tGroupMap::const_iterator itG = itS->second.find(asGroup);
	if(itG == itS->second.end())
		return std::vector<cBrowserFavoriteItem>();
	return itG->second;
}

//-------------------------------------------------------------------
//-------------------------------------------------------------------

iEditorObjectIndexEntryMeshObject::iEditorObjectIndexEntryMeshObject(iEditorObjectIndexDir* apDir) : iEditorObjectIndexEntry(apDir)
{
}

//-------------------------------------------------------------------

tWString& iEditorObjectIndexEntryMeshObject::GetMeshFileName()
{
	if(msMeshFileName==_W(""))
		msMeshFileName = GetFileNameRelPath();
	
	return msMeshFileName;
}

//-------------------------------------------------------------------

bool iEditorObjectIndexEntryMeshObject::CreateFromFile(const tWString& asFilename)
{
	if(iEditorObjectIndexEntry::CreateFromFile(asFilename)==false)
		return false;

	iEditorObjectIndex* pIndex = mpParentDir->GetIndex();
	
	cMeshEntity* pMeshEntity = CreateTempEntity(pIndex->GetEditor()->GetTempWorld());
	if(pMeshEntity == NULL || pMeshEntity->GetMesh() == NULL)
		return false;

	mlTriangleCount = pMeshEntity->GetMesh()->GetTriangleCount();

	if(pMeshEntity->GetSubMeshEntityNum() > 0)
	{
		mvBVMin = 999999999.0f;
		mvBVMax = -999999999.0f;
		for(int i=0;i<pMeshEntity->GetSubMeshEntityNum();++i)
		{
			cSubMeshEntity* pSubMeshEntity = pMeshEntity->GetSubMeshEntity(i);

			cBoundingVolume* pBV = pSubMeshEntity->GetBoundingVolume();
			cMath::ExpandAABB(mvBVMin, mvBVMax, pBV->GetMin(), pBV->GetMax());
		}
	}
	else
	{
		mvBVMin = cVector3f(-0.25f);
		mvBVMax = cVector3f(0.25f);
	}
	
	return true;
}

//-------------------------------------------------------------------

bool iEditorObjectIndexEntryMeshObject::CreateFromXmlElement(cXmlElement* apElement)
{
	if(iEditorObjectIndexEntry::CreateFromXmlElement(apElement)==false)
		return false;

	mlTriangleCount = apElement->GetAttributeInt("TriCount");
	mvBVMin = apElement->GetAttributeVector3f("BVMin");
	mvBVMax = apElement->GetAttributeVector3f("BVMax");

	return true;
}

//-------------------------------------------------------------------

void iEditorObjectIndexEntryMeshObject::Save(cXmlElement* apElement)
{
	iEditorObjectIndexEntry::Save(apElement);

	apElement->SetAttributeInt("TriCount", mlTriangleCount);
	apElement->SetAttributeVector3f("BVMin", mvBVMin);
	apElement->SetAttributeVector3f("BVMax", mvBVMax);
}

//-------------------------------------------------------------------

void iEditorObjectIndexEntryMeshObject::BuildThumbnail()
{
	iEditorObjectIndex* pIndex = mpParentDir->GetIndex();
	iEditorBase* pEditor = pIndex->GetEditor();
	cEditorThumbnailBuilder* pTmbBuilder = pEditor->GetThumbnailBuilder();
	
	bool bIsUpdated = IsUpdated();
	if(bIsUpdated || cPlatform::FileExists(GetThumbnailFilename())==false)
	{
		pEditor->ShowLoadingWindow(_W("Loading"), _W("Creating Thumbnail"));
		cMeshEntity* pEnt = CreateTempEntity(pEditor->GetTempWorld());
		if(pEnt == NULL)
			return;

		pTmbBuilder->BuildThumbnailFromMeshEntity(pEnt, _W(""));

		if(bIsUpdated==false)
			pIndex->SetRefreshThumbnails(true);
	}
}

//-------------------------------------------------------------------

cMeshEntity* iEditorObjectIndexEntryMeshObject::CreateTempEntity(cWorld* apWorld)
{
	iEditorObjectIndex* pIndex = mpParentDir->GetIndex();
	iEditorBase* pEditor = pIndex->GetEditor();
	cResources* pResources = pEditor->GetEngine()->GetResources();

	tString sSourceFile = cString::To8Char(GetFileNameFullPath());

	cMesh* pMesh = pResources->GetMeshManager()->CreateMesh(sSourceFile);
	if(pMesh==NULL)
		return NULL;

	cMeshEntity* pMeshEntity = apWorld->CreateMeshEntity("TempObject_"+msFileName, pMesh);
	if(pMeshEntity == NULL)
		return NULL;
	pMeshEntity->SetSourceFile(sSourceFile);
	pMeshEntity->SetActive(false);
	pMeshEntity->SetVisible(false);

	return pMeshEntity;
}

//-------------------------------------------------------------------
// OBJECT BROWSER WINDOW
//-------------------------------------------------------------------

cEditorWindowObjectBrowser::cEditorWindowObjectBrowser(iEditorEditMode* apEditMode,
													   const tWStringVec& avBaseDirs,
													   bool abAddCategoryHeaders) : iEditModeObjectCreatorWindow(apEditMode)
{
	mvBaseDirs = avBaseDirs;
	mbAddCategoryHeaders = abAddCategoryHeaders;
	
	mpPreviewEntity = NULL;
	mpCurrentIndex = NULL;
	for(int i = 0; i < 4; ++i) mvSourceFilterBtns[i] = NULL;
	mSourceFilter = eAssetPackSource_All;

	mpButtonViewMode = NULL;
	mpSearchBox = NULL;
	mpPillSearchAll = NULL;
	mpButtonClearSearch = NULL;
	mbSearchAll = true;
	mpThumbFrame = NULL;
	mpThumbCanvas = NULL;
	mpButtonFav = NULL;
	mpButtonAddToGroup = NULL;
	mpGroupNameBox = NULL;
	mpButtonNewGroup = NULL;
	mpButtonDelGroup = NULL;

	mbThumbnailView = false;
	mlHoveredTileIdx = -1;
}

cEditorWindowObjectBrowser::~cEditorWindowObjectBrowser()
{
	ClearThumbCache();

	mpObjectList->ClearItems();
	mvCurrentListedEntries.clear();

	if(mpPreviewEntity)
		mpEditor->GetEditorWorld()->GetWorld()->DestroyMeshEntity(mpPreviewEntity);

	STLMapDeleteAll(mmapObjectIndices);
}

//-------------------------------------------------------------------

iEditorObjectIndexEntryMeshObject* cEditorWindowObjectBrowser::GetSelectedObject()
{
	if(!IsSearchAllActive() && IsCustomCategoryActive())
		return NULL;

	int lIndex = mpObjectList->GetSelectedItem();

	if(lIndex < 0 || lIndex >= (int)mvCurrentListedEntries.size())
		return NULL;

	return mvCurrentListedEntries[lIndex];
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::Reset()
{
	mpObjectList->SetSelectedItem(-1);
	UpdateObjectInfo();
}

void cEditorWindowObjectBrowser::RefreshForAssetPacks()
{
	// Drop cached in-memory indices so newly converted or newly mounted folders always re-scan cleanly
	STLMapDeleteAll(mmapObjectIndices);
	mpCurrentIndex = NULL;

	UpdateSourceFilterButtons();
	tWString sPrevSet = mpObjectSets ? mpObjectSets->GetText() : _W("");
	BuildObjectSetList();
	if(mpObjectSets && mpObjectSets->GetItemNum() > 0)
	{
		int lRestore = -1;
		for(int i = 0; i < mpObjectSets->GetItemNum(); ++i)
		{
			if(mpObjectSets->GetItemText(i) == sPrevSet) { lRestore = i; break; }
		}
		if(lRestore >= 0)
			mpObjectSets->SetSelectedItem(lRestore, false, true);
		else
			mpObjectSets->SetSelectedItem(0, false, true);
	}
	else
	{
		mpCurrentIndex = NULL;
		UpdateObjectList();
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::OnSetActive(bool abX)
{
	iEditModeObjectCreatorWindow::OnSetActive(abX);

	if(abX == false && mpPreviewEntity)
		mpPreviewEntity->SetVisible(false);
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::IsFavoritesSetSelected() const
{
	if(mpObjectSets==NULL) return false;
	return mpObjectSets->GetText() == gsFavSetLabel;
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::IsPersonalGroupSetSelected(tWString& asOutGroupName) const
{
	if(mpObjectSets==NULL) return false;
	const tWString& sText = mpObjectSets->GetText();
	if(sText.size() > gsGroupSetPrefix.size() && sText.substr(0, gsGroupSetPrefix.size()) == gsGroupSetPrefix)
	{
		asOutGroupName = sText.substr(gsGroupSetPrefix.size());
		return true;
	}
	return false;
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::GetSelectedItemFavKey(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel)
{
	if(!IsSearchAllActive() && IsCustomCategoryActive())
		return GetSelectedCustomItemInfo(asOutKey, asOutSet, asOutLabel);

	iEditorObjectIndexEntryMeshObject* pObj = GetSelectedObject();
	if(pObj==NULL)
		return false;

	asOutKey = pObj->GetFileNameRelPath();
	asOutLabel = cString::To16Char(pObj->GetEntryName());

	// Derive the set full path directly from the entry's root index so Favorites work across TDD & AMFP!
	iEditorObjectIndex* pIdx = pObj->GetDir() ? pObj->GetDir()->GetIndex() : NULL;
	if(pIdx && pIdx->GetBaseFolderFullPath().empty()==false)
	{
		asOutSet = pIdx->GetBaseFolderFullPath();
	}
	else if(pIdx && pIdx->GetBaseFolder().empty()==false)
	{
		asOutSet = pIdx->GetBaseFolder();
	}
	else if(mpObjectSets)
	{
		asOutSet = mpObjectSets->GetText();
	}

	return true;
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ObjectSets_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sPersonalGrp;
	if(IsPersonalGroupSetSelected(sPersonalGrp) && mpGroupNameBox)
	{
		mpGroupNameBox->SetText(sPersonalGrp);
	}

	BuildObjectList();
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser,ObjectSets_OnChange);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::SourceFilter_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(apWidget == NULL) return true;
	int lSrc = apWidget->GetUserValue();
	if(lSrc < 0 || lSrc >= eAssetPackSource_LastEnum) lSrc = 0;
	mSourceFilter = (eAssetPackSource)lSrc;
	UpdateSourceFilterButtons();

	BuildObjectSetList();
	if(mpObjectSets && mpObjectSets->GetItemNum() > 0)
	{
		// Jump straight to the first real asset set when picking AMFP/Pack/TDD
		int lPick = 0;
		if(mSourceFilter == eAssetPackSource_TDD || mSourceFilter == eAssetPackSource_All)
		{
			for(int i = 0; i < mpObjectSets->GetItemNum(); ++i)
			{
				if(mmapSetLabelToFullDir.find(mpObjectSets->GetItemText(i)) != mmapSetLabelToFullDir.end())
				{
					lPick = i;
					break;
				}
			}
		}
		mpObjectSets->SetSelectedItem(lPick, false, true);
	}
	else
	{
		mpCurrentIndex = NULL;
		UpdateObjectList();
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, SourceFilter_OnPressed);

void cEditorWindowObjectBrowser::UpdateSourceFilterButtons()
{
	for(int i = 0; i < 4; ++i)
	{
		if(mvSourceFilterBtns[i])
			mvSourceFilterBtns[i]->SetPressed((int)mSourceFilter == i, false);
	}
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ObjectList_OnChangeSelection(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateObjectInfo();
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ObjectList_OnChangeSelection);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::Input_OnTextBoxEnter(iWidget* apWidget, const cGuiMessageData& aData)
{
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, Input_OnTextBoxEnter);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox)
		msCurrentSearch = cString::ToLowerCaseW(TrimWString(mpSearchBox->GetText()));
	UpdateObjectList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, Search_OnTextChange);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox)
		mpSearchBox->SetText(_W(""));
	msCurrentSearch = _W("");
	UpdateObjectList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ClearSearch_OnPressed);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::SearchAll_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpPillSearchAll == NULL || mpSet == NULL || cGui::mpGfxRect == NULL)
		return true;

	cGuiGfxElement* pRect = cGui::mpGfxRect;
	cVector3f vPos = mpPillSearchAll->GetGlobalPosition();
	cVector2f vSz = mpPillSearchAll->GetSize();
	float fZ = vPos.z + 0.1f;

	// Rounded pill track (inset 2px vertically so it sits sleekly centered)
	float fX = vPos.x;
	float fY = vPos.y + 2.0f;
	float fW = vSz.x;
	float fH = vSz.y - 4.0f;

	cColor colTrack = mbSearchAll ? cColor(0.11f, 0.48f, 0.30f, 0.96f) : cColor(0.14f, 0.16f, 0.21f, 0.96f);
	cColor colBorder = mbSearchAll ? cColor(0.28f, 0.92f, 0.56f, 0.98f) : cColor(0.32f, 0.36f, 0.44f, 0.85f);
	cColor colKnob = mbSearchAll ? cColor(0.88f, 1.0f, 0.94f, 1.0f) : cColor(0.56f, 0.60f, 0.68f, 0.95f);
	cColor colText = mbSearchAll ? cColor(0.92f, 1.0f, 0.95f, 1.0f) : cColor(0.62f, 0.66f, 0.74f, 0.95f);

	// Soft corner-clipped pill fill
	mpSet->DrawGfx(pRect, cVector3f(fX + 2.0f, fY, fZ), cVector2f(fW - 4.0f, fH), colTrack);
	mpSet->DrawGfx(pRect, cVector3f(fX, fY + 2.0f, fZ), cVector2f(fW, fH - 4.0f), colTrack);

	// Crisp 1px pill border
	mpSet->DrawGfx(pRect, cVector3f(fX + 2.0f, fY, fZ + 0.02f), cVector2f(fW - 4.0f, 1.0f), colBorder);
	mpSet->DrawGfx(pRect, cVector3f(fX + 2.0f, fY + fH - 1.0f, fZ + 0.02f), cVector2f(fW - 4.0f, 1.0f), colBorder);
	mpSet->DrawGfx(pRect, cVector3f(fX, fY + 2.0f, fZ + 0.02f), cVector2f(1.0f, fH - 4.0f), colBorder);
	mpSet->DrawGfx(pRect, cVector3f(fX + fW - 1.0f, fY + 2.0f, fZ + 0.02f), cVector2f(1.0f, fH - 4.0f), colBorder);

	// Sliding pill knob
	float fKnobSz = fH - 6.0f;
	float fKnobX = mbSearchAll ? (fX + fW - fKnobSz - 3.5f) : (fX + 3.5f);
	float fKnobY = fY + 3.0f;
	mpSet->DrawGfx(pRect, cVector3f(fKnobX + 1.0f, fKnobY, fZ + 0.05f), cVector2f(fKnobSz - 2.0f, fKnobSz), colKnob);
	mpSet->DrawGfx(pRect, cVector3f(fKnobX, fKnobY + 1.0f, fZ + 0.05f), cVector2f(fKnobSz, fKnobSz - 2.0f), colKnob);

	// Label ("ALL") positioned opposite the sliding knob
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	if(pFont)
	{
		float fTextCenterX = mbSearchAll ? (fX + (fW - fKnobSz - 3.5f) * 0.5f + 1.0f)
										 : (fX + fKnobSz + 3.5f + (fW - fKnobSz - 3.5f) * 0.5f - 1.0f);
		mpSet->DrawFont(_W("ALL"), pFont, cVector3f(fTextCenterX, fY + 4.5f, fZ + 0.08f),
			cVector2f(9.5f, 9.5f), colText, eFontAlign_Center);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, SearchAll_OnDraw);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::SearchAll_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if((aData.mlVal & eGuiMouseButton_Left) == 0)
		return true;
	mbSearchAll = !mbSearchAll;
	UpdateObjectList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, SearchAll_OnMouseDown);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sKey, sSet, sLabel;
	if(GetSelectedItemFavKey(sKey, sSet, sLabel)==false)
		return true;

	cEditorBrowserFavorites::Get().ToggleFavorite(mpEditor, GetBrowserScopeName(), sKey, sSet, sLabel);
	int lPrevSel = mpObjectList->GetSelectedItem();
	UpdateObjectList();
	if(lPrevSel >= 0 && lPrevSel < mpObjectList->GetItemNum())
		mpObjectList->SetSelectedItem(lPrevSel, false, false);
	UpdateObjectInfo();
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, Fav_OnPressed);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sKey, sSet, sLabel;
	if(GetSelectedItemFavKey(sKey, sSet, sLabel)==false)
		return true;

	tWString sTargetGroup;
	if(IsPersonalGroupSetSelected(sTargetGroup)==false && mpGroupNameBox)
		sTargetGroup = TrimWString(mpGroupNameBox->GetText());

	if(sTargetGroup.empty())
	{
		// If user didn't enter a group name yet, use first existing custom group or default "Pinned"
		tWStringVec vGroups = cEditorBrowserFavorites::Get().GetGroupNames(GetBrowserScopeName());
		sTargetGroup = vGroups.empty() ? _W("Pinned") : vGroups[0];
		if(mpGroupNameBox) mpGroupNameBox->SetText(sTargetGroup);
	}

	bool bHadGroup = cEditorBrowserFavorites::Get().HasGroup(GetBrowserScopeName(), sTargetGroup);
	cEditorBrowserFavorites::Get().ToggleInGroup(mpEditor, GetBrowserScopeName(), sTargetGroup, sKey, sSet, sLabel);

	if(bHadGroup==false)
	{
		tWString sCurrentSet = mpObjectSets->GetText();
		BuildObjectSetList();
		for(int i = 0; i < mpObjectSets->GetItemNum(); ++i)
		{
			if(mpObjectSets->GetItemText(i) == sCurrentSet)
			{
				mpObjectSets->SetSelectedItem(i, false, false);
				break;
			}
		}
	}

	if(IsPersonalGroupSetSelected(sTargetGroup))
		UpdateObjectList();
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, AddToGroup_OnPressed);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpGroupNameBox==NULL)
		return true;

	tWString sNewName = TrimWString(mpGroupNameBox->GetText());
	if(sNewName.empty() || sNewName == gsBuiltInFavGroupName)
		return true;

	cEditorBrowserFavorites::Get().CreateGroup(mpEditor, GetBrowserScopeName(), sNewName);

	// Also add the currently selected item right into the newly created group for convenience!
	tWString sKey, sSet, sLabel;
	if(GetSelectedItemFavKey(sKey, sSet, sLabel))
		cEditorBrowserFavorites::Get().AddToGroup(mpEditor, GetBrowserScopeName(), sNewName, sKey, sSet, sLabel);

	tWString sCurrentSet = mpObjectSets->GetText();
	BuildObjectSetList();
	bool bRestored = false;
	if(sCurrentSet.empty()==false)
	{
		for(int i = 0; i < mpObjectSets->GetItemNum(); ++i)
		{
			if(mpObjectSets->GetItemText(i) == sCurrentSet)
			{
				mpObjectSets->SetSelectedItem(i, false, false);
				bRestored = true;
				break;
			}
		}
	}
	if(bRestored==false)
	{
		tWString sNewSetLabel = gsGroupSetPrefix + sNewName;
		for(int i = 0; i < mpObjectSets->GetItemNum(); ++i)
		{
			if(mpObjectSets->GetItemText(i) == sNewSetLabel)
			{
				mpObjectSets->SetSelectedItem(i, false, true);
				break;
			}
		}
	}
	else if(IsPersonalGroupSetSelected(sCurrentSet))
	{
		UpdateObjectList();
	}
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, NewGroup_OnPressed);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::GroupName_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, GroupName_OnTextChange);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sGroupToDel;
	if(IsPersonalGroupSetSelected(sGroupToDel)==false && mpGroupNameBox)
		sGroupToDel = TrimWString(mpGroupNameBox->GetText());

	if(sGroupToDel.empty() || cEditorBrowserFavorites::Get().HasGroup(GetBrowserScopeName(), sGroupToDel)==false)
		return true;

	cEditorBrowserFavorites::Get().DeleteGroup(mpEditor, GetBrowserScopeName(), sGroupToDel);
	if(mpGroupNameBox) mpGroupNameBox->SetText(_W(""));
	BuildObjectSetList();
	if(mpObjectSets->GetItemNum() > 0)
		mpObjectSets->SetSelectedItem(0, false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, DelGroup_OnPressed);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::Refresh_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(IsCustomCategoryActive())
	{
		OnRefreshCustomCategory();
		UpdateObjectList();
		return true;
	}

	if(mpCurrentIndex && mpCurrentIndex->Refresh())
		UpdateObjectList();
	else
		UpdateObjectList();

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, Refresh_OnPressed);

//-------------------------------------------------------------------

static tWString FitTileCaption(iFontData* apFont, const tWString& asText, const cVector2f& avFontSize, float afMaxWidth)
{
	if(apFont == NULL || asText.empty())
		return asText;
	if(apFont->GetLength(avFontSize, asText.c_str()) <= afMaxWidth)
		return asText;

	tWString sEllipsis = _W("..");
	float fEllipsisW = apFont->GetLength(avFontSize, sEllipsis.c_str());
	tWString sOut = asText;
	while(sOut.size() > 1 && apFont->GetLength(avFontSize, sOut.c_str()) + fEllipsisW > afMaxWidth)
		sOut.erase(sOut.size() - 1);
	return sOut + sEllipsis;
}

static void DrawTileRectOutline(cGuiSet* apSet, const cVector3f& avPos, const cVector2f& avSize, float afThick, const cColor& aCol)
{
	cGuiGfxElement* pRect = cGui::mpGfxRect;
	if(pRect == NULL) return;
	apSet->DrawGfx(pRect, avPos, cVector2f(avSize.x, afThick), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(0, avSize.y - afThick, 0), cVector2f(avSize.x, afThick), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(0, afThick, 0), cVector2f(afThick, avSize.y - afThick * 2.0f), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(avSize.x - afThick, afThick, 0), cVector2f(afThick, avSize.y - afThick * 2.0f), aCol);
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ViewMode_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbThumbnailView = mpButtonViewMode ? mpButtonViewMode->IsPressed() : !mbThumbnailView;
	ApplyViewMode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ViewMode_OnPressed);

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::ApplyViewMode()
{
	if(mpButtonViewMode)
		mpButtonViewMode->SetPressed(mbThumbnailView, false);

	if(mpObjectList)
	{
		mpObjectList->SetVisible(!mbThumbnailView);
		mpObjectList->SetEnabled(!mbThumbnailView);
	}
	if(mpThumbFrame)
	{
		mpThumbFrame->SetVisible(mbThumbnailView);
		mpThumbFrame->SetEnabled(mbThumbnailView);
		if(mbThumbnailView && mpThumbCanvas)
		{
			mpThumbCanvas->SetPosition(mpThumbCanvas->GetLocalPosition());
			mpThumbFrame->Update(0.0f);

			// Scroll selected tile into view if one is selected
			int lSel = mpObjectList ? mpObjectList->GetSelectedItem() : -1;
			if(lSel >= 0)
			{
				for(size_t i = 0; i < mvThumbTiles.size(); ++i)
				{
					if(mvThumbTiles[i].mlListIndex == lSel && mvThumbTiles[i].mbIsHeader == false)
					{
						float fViewH = mpThumbFrame->GetSize().y;
						float fTargetY = cMath::Max(0.0f, mvThumbTiles[i].mvPos.y - (fViewH - mvThumbTiles[i].mvSize.y) * 0.5f);
						mpThumbFrame->ScrollToPosition(cVector2f(0.0f, fTargetY));
						break;
					}
				}
			}
		}
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::ClearThumbCache()
{
	cGui* pGui = mpSet ? mpSet->GetGui() : NULL;
	for(size_t i = 0; i < mvThumbTiles.size(); ++i)
	{
		if(mvThumbTiles[i].mpThumbGfx && pGui)
		{
			pGui->DestroyGfx(mvThumbTiles[i].mpThumbGfx);
			mvThumbTiles[i].mpThumbGfx = NULL;
		}
	}
	mvThumbTiles.clear();
	mlHoveredTileIdx = -1;
	if(mpThumbCanvas)
	{
		mpThumbCanvas->SetToolTip(_W(""));
		mpThumbCanvas->SetToolTipEnabled(false);
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::RebuildThumbGridLayout()
{
	ClearThumbCache();

	if(mpObjectList == NULL || mpThumbCanvas == NULL)
		return;

	const float fCanvasW = 152.0f;
	const float fPadX = 4.0f;
	const float fPadY = 4.0f;
	const float fGapX = 6.0f;
	const float fGapY = 4.0f;
	const float fTileW = 69.0f;
	const float fTileH = 62.0f;
	const float fHeaderH = 18.0f;

	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	const cVector2f vCaptionSize(9.5f);

	int lItemCount = mpObjectList->GetItemNum();
	int lCol = 0;
	float fCurY = fPadY;

	tString sScope = GetBrowserScopeName();

	for(int i = 0; i < lItemCount; ++i)
	{
		cWidgetItem* pItem = mpObjectList->GetItem(i);
		if(pItem == NULL)
			continue;

		bool bHeader = (pItem->IsSelectable() == false);
		tWString sRawText = pItem->GetText();

		sThumbTile tile;
		tile.mlListIndex = i;
		tile.mbIsHeader = bHeader;
		tile.mbIsFavorite = false;
		tile.mpThumbGfx = NULL;
		tile.mbThumbLoaded = false;

		if(bHeader)
		{
			if(lCol != 0)
			{
				fCurY += fTileH + fGapY;
				lCol = 0;
			}
			tile.mvPos = cVector2f(fPadX, fCurY);
			tile.mvSize = cVector2f(fCanvasW - fPadX * 2.0f, fHeaderH);
			tile.msFullLabel = sRawText;
			tile.msLabel = FitTileCaption(pFont, sRawText, cVector2f(10.0f), tile.mvSize.x - 6.0f);
			mvThumbTiles.push_back(tile);
			fCurY += fHeaderH + fGapY;
		}
		else
		{
			tWString sCleanName = sRawText;
			if(sCleanName.size() > 4 && sCleanName.substr(0, 4) == _W("[*] "))
			{
				tile.mbIsFavorite = true;
				sCleanName = sCleanName.substr(4);
			}

			if(i < (int)mvCurrentListedEntries.size() && mvCurrentListedEntries[i] != NULL)
			{
				iEditorObjectIndexEntryMeshObject* pEntry = mvCurrentListedEntries[i];
				tile.msThumbFile = cString::To8Char(pEntry->GetThumbnailFilename());
				tile.mbIsFavorite = cEditorBrowserFavorites::Get().IsFavorite(sScope, pEntry->GetFileNameRelPath());
			}

			tile.mvPos = cVector2f(fPadX + lCol * (fTileW + fGapX), fCurY);
			tile.mvSize = cVector2f(fTileW, fTileH);
			tile.msFullLabel = sCleanName;
			tile.msLabel = FitTileCaption(pFont, sCleanName, vCaptionSize, fTileW - 6.0f);
			mvThumbTiles.push_back(tile);

			lCol++;
			if(lCol >= 2)
			{
				lCol = 0;
				fCurY += fTileH + fGapY;
			}
		}
	}

	if(lCol != 0)
		fCurY += fTileH + fGapY;

	float fTotalH = cMath::Max(fCurY + fPadY, mpThumbFrame ? mpThumbFrame->GetSize().y : 264.0f);
	mpThumbCanvas->SetSize(cVector2f(fCanvasW, fTotalH));
	if(mpThumbFrame)
	{
		mpThumbFrame->ScrollToPosition(cVector2f(0.0f, 0.0f));
	}
}

//-------------------------------------------------------------------

int cEditorWindowObjectBrowser::HitTestThumbTile(const cVector2f& avGlobalMousePos) const
{
	if(mpThumbCanvas == NULL || mpThumbFrame == NULL)
		return -1;

	cVector3f vFramePos = mpThumbFrame->GetGlobalPosition();
	cVector2f vFrameSize = mpThumbFrame->GetSize();
	if(avGlobalMousePos.x < vFramePos.x || avGlobalMousePos.x > vFramePos.x + vFrameSize.x - 14.0f ||
	   avGlobalMousePos.y < vFramePos.y || avGlobalMousePos.y > vFramePos.y + vFrameSize.y)
		return -1;

	cVector3f vCanvasPos = mpThumbCanvas->GetGlobalPosition();
	float fLocalX = avGlobalMousePos.x - vCanvasPos.x;
	float fLocalY = avGlobalMousePos.y - vCanvasPos.y;

	for(size_t i = 0; i < mvThumbTiles.size(); ++i)
	{
		const sThumbTile& t = mvThumbTiles[i];
		if(fLocalX >= t.mvPos.x && fLocalX <= t.mvPos.x + t.mvSize.x &&
		   fLocalY >= t.mvPos.y && fLocalY <= t.mvPos.y + t.mvSize.y)
			return (int)i;
	}
	return -1;
}

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ThumbCanvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbThumbnailView == false || mpThumbCanvas == NULL || mpThumbFrame == NULL)
		return true;

	cGui* pGui = mpSet->GetGui();
	cGuiGfxElement* pRect = cGui::mpGfxRect;
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	if(pRect == NULL || pFont == NULL)
		return true;

	cVector3f vCanvasPos = mpThumbCanvas->GetGlobalPosition();
	cVector3f vFramePos = mpThumbFrame->GetGlobalPosition();
	float fViewTop = vFramePos.y;
	float fViewBot = vFramePos.y + mpThumbFrame->GetSize().y;
	float fBaseZ = vCanvasPos.z + 0.05f;

	int lSelectedListIdx = mpObjectList ? mpObjectList->GetSelectedItem() : -1;

	for(size_t i = 0; i < mvThumbTiles.size(); ++i)
	{
		sThumbTile& t = mvThumbTiles[i];
		float fTileGlobalY = vCanvasPos.y + t.mvPos.y;
		if(fTileGlobalY + t.mvSize.y < fViewTop - 4.0f || fTileGlobalY > fViewBot + 4.0f)
			continue;

		cVector3f vPos(vCanvasPos.x + t.mvPos.x, fTileGlobalY, fBaseZ);

		if(t.mbIsHeader)
		{
			mpSet->DrawGfx(pRect, vPos, t.mvSize, cColor(0.115f, 0.130f, 0.168f, 0.90f));
			mpSet->DrawFont(t.msLabel, pFont,
							vPos + cVector3f(t.mvSize.x * 0.5f, 3.5f, 0.04f),
							cVector2f(10.0f), cColor(0.62f, 0.72f, 0.88f, 1.0f), eFontAlign_Center);
			continue;
		}

		// Lazy-load thumbnail only when tile enters visible scroll window
		if(t.mbThumbLoaded == false)
		{
			t.mbThumbLoaded = true;
			if(t.msThumbFile.empty() == false && cPlatform::FileExists(cString::To16Char(t.msThumbFile)))
				t.mpThumbGfx = pGui->CreateGfxImage(t.msThumbFile, eGuiMaterial_Diffuse);
		}

		bool bSelected = (t.mlListIndex == lSelectedListIdx);
		bool bHovered = ((int)i == mlHoveredTileIdx);

		cColor colBg = bSelected ? cColor(0.145f, 0.235f, 0.405f, 1.0f) :
					   (bHovered ? cColor(0.165f, 0.192f, 0.250f, 1.0f) :
								   cColor(0.118f, 0.134f, 0.172f, 1.0f));
		mpSet->DrawGfx(pRect, vPos, t.mvSize, colBg);

		// Thumbnail bay (44x44 centered near top)
		const float fThumbSize = 44.0f;
		cVector3f vThumbPos = vPos + cVector3f((t.mvSize.x - fThumbSize) * 0.5f, 3.0f, 0.04f);
		mpSet->DrawGfx(pRect, vThumbPos, cVector2f(fThumbSize), cColor(0.062f, 0.072f, 0.098f, 1.0f));

		if(t.mpThumbGfx)
		{
			mpSet->DrawGfx(t.mpThumbGfx, vThumbPos + cVector3f(0, 0, 0.03f), cVector2f(fThumbSize), cColor(1, 1));
		}
		else
		{
			// Stylized emblem for Compounds or items without a generated .tga thumbnail
			mpSet->DrawGfx(pRect, vThumbPos + cVector3f(1.0f, 1.0f, 0.02f), cVector2f(fThumbSize - 2.0f), cColor(0.088f, 0.128f, 0.175f, 1.0f));
			mpSet->DrawGfx(pRect, vThumbPos + cVector3f(10.0f, 8.0f, 0.03f), cVector2f(14.0f, 14.0f), cColor(0.23f, 0.51f, 0.96f, 0.85f));
			mpSet->DrawGfx(pRect, vThumbPos + cVector3f(19.0f, 14.0f, 0.04f), cVector2f(14.0f, 14.0f), cColor(0.20f, 0.78f, 0.74f, 0.85f));
			mpSet->DrawFont(_W("CMP"), pFont,
							vThumbPos + cVector3f(fThumbSize * 0.5f, 30.0f, 0.05f),
							cVector2f(9.0f), cColor(0.76f, 0.90f, 1.0f, 0.95f), eFontAlign_Center);
		}

		// Favorite badge in top-right corner of tile
		if(t.mbIsFavorite)
		{
			cVector3f vBadgePos = vPos + cVector3f(t.mvSize.x - 13.0f, 2.0f, 0.11f);
			mpSet->DrawGfx(pRect, vBadgePos, cVector2f(11.0f, 11.0f), cColor(0.08f, 0.09f, 0.12f, 0.88f));
			mpSet->DrawFont(_W("*"), pFont,
							vBadgePos + cVector3f(5.5f, 0.5f, 0.02f),
							cVector2f(11.0f), cColor(1.0f, 0.80f, 0.22f, 1.0f), eFontAlign_Center);
		}

		// Caption centered below thumbnail
		cColor colText = bSelected ? cColor(0.96f, 0.98f, 1.0f, 1.0f) : cColor(0.84f, 0.87f, 0.93f, 1.0f);
		mpSet->DrawFont(t.msLabel, pFont,
						vPos + cVector3f(t.mvSize.x * 0.5f, 49.0f, 0.06f),
						cVector2f(9.5f), colText, eFontAlign_Center);

		// Crisp tile border
		if(bSelected)
			DrawTileRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 2.0f, cColor(0.23f, 0.51f, 0.96f, 1.0f));
		else if(bHovered)
			DrawTileRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 1.0f, cColor(0.36f, 0.50f, 0.74f, 1.0f));
		else
			DrawTileRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 1.0f, cColor(0.20f, 0.23f, 0.29f, 1.0f));
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ThumbCanvas_OnDraw);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ThumbCanvas_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbThumbnailView == false)
		return false;

	if(aData.mlVal & (eGuiMouseButton_WheelUp | eGuiMouseButton_WheelDown))
	{
		if(mpThumbFrame)
			mpThumbFrame->ProcessMessage(eGuiMessage_MouseDown, aData);
		return true;
	}

	if(aData.mlVal & eGuiMouseButton_Left)
	{
		int lTileIdx = HitTestThumbTile(aData.mvPos);
		if(lTileIdx >= 0 && lTileIdx < (int)mvThumbTiles.size() && mvThumbTiles[lTileIdx].mbIsHeader == false)
		{
			int lListIdx = mvThumbTiles[lTileIdx].mlListIndex;
			if(mpObjectList && lListIdx >= 0 && lListIdx < mpObjectList->GetItemNum())
			{
				mpObjectList->SetSelectedItem(lListIdx, false, false, eListBoxSelectType_Select, true);
				UpdateObjectInfo();
				UpdateFavGroupButtons();
			}
		}
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ThumbCanvas_OnMouseDown);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ThumbCanvas_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbThumbnailView == false)
		return false;

	int lNewHover = HitTestThumbTile(aData.mvPos);
	if(lNewHover != mlHoveredTileIdx)
	{
		mlHoveredTileIdx = lNewHover;
		if(mpThumbCanvas)
		{
			if(mlHoveredTileIdx >= 0 && mlHoveredTileIdx < (int)mvThumbTiles.size() && mvThumbTiles[mlHoveredTileIdx].mbIsHeader == false)
			{
				mpThumbCanvas->SetToolTip(mvThumbTiles[mlHoveredTileIdx].msFullLabel);
				mpThumbCanvas->SetToolTipEnabled(true);
			}
			else
			{
				mpThumbCanvas->SetToolTip(_W(""));
				mpThumbCanvas->SetToolTipEnabled(false);
			}
		}
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ThumbCanvas_OnMouseMove);

//-------------------------------------------------------------------

bool cEditorWindowObjectBrowser::ThumbCanvas_OnMouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredTileIdx = -1;
	if(mpThumbCanvas)
	{
		mpThumbCanvas->SetToolTip(_W(""));
		mpThumbCanvas->SetToolTipEnabled(false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowObjectBrowser, ThumbCanvas_OnMouseLeave);

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::OnInitLayout()
{
	cEditorBrowserFavorites::Get().EnsureLoaded(mpEditor);

	mpBGFrame->SetSize(cVector2f(200, 740));

	///////////////////////////////////////////////////
	// Object Selection (Source filter pills, category + Grid toggle, live search, tall list / 2x4 thumbnail grid, fav/groups)
	mpSelectionGroup = mpSet->CreateWidgetGroup(cVector3f(5, 8, 0.1f), cVector2f(184, 406), GetBaseGroupTitle(), mpBGFrame);

	// Asset Source Filter Tabs: All | TDD | AMFP | Pack
	static const wchar_t* kSrcLabels[4] = { L"All", L"TDD", L"AMFP", L"Pack" };
	static const wchar_t* kSrcTips[4] = {
		L"Show assets from TDD + all enabled Asset Packs",
		L"Show Amnesia: The Dark Descent assets only",
		L"Show Amnesia: A Machine for Pigs assets (configure in Settings -> Asset Packs)",
		L"Show Extra Custom Asset Pack (configure in Settings -> Asset Packs)"
	};
	const float fPillW = 40.5f;
	for(int i = 0; i < 4; ++i)
	{
		mvSourceFilterBtns[i] = mpSet->CreateWidgetButton(
			cVector3f(8.0f + i * (fPillW + 2.0f), 10.0f, 0.1f),
			cVector2f(fPillW, 20.0f),
			kSrcLabels[i],
			mpSelectionGroup,
			true);
		mvSourceFilterBtns[i]->SetDefaultFontSize(cVector2f(10.0f, 10.0f));
		mvSourceFilterBtns[i]->SetUserValue(i);
		mvSourceFilterBtns[i]->SetToolTip(kSrcTips[i]);
		mvSourceFilterBtns[i]->SetToolTipEnabled(true);
		mvSourceFilterBtns[i]->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(SourceFilter_OnPressed));
	}
	UpdateSourceFilterButtons();

	mpObjectSets = mpSet->CreateWidgetComboBox(cVector3f(8, 34, 0.1f), cVector2f(128, 24), _W(""), mpSelectionGroup);
	mpObjectSets->SetDefaultFontSize(11.0f);
	mpObjectSets->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ObjectSets_OnChange));
	mpObjectSets->SetCanEdit(false);

	mpButtonViewMode = mpSet->CreateWidgetButton(cVector3f(138, 34, 0.1f), cVector2f(38, 24), _W("Grid"), mpSelectionGroup, true);
	mpButtonViewMode->SetDefaultFontSize(10.5f);
	mpButtonViewMode->SetToolTipEnabled(true);
	mpButtonViewMode->SetToolTip(_W("Toggle Thumbnail Grid / List view"));
	mpButtonViewMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ViewMode_OnPressed));

	mpSearchBox = mpSet->CreateWidgetTextBox(cVector3f(8, 62, 0.1f), cVector2f(96, 24), _W(""), mpSelectionGroup);
	mpSearchBox->SetDefaultFontSize(11.5f);
	mpSearchBox->SetToolTipEnabled(true);
	mpSearchBox->SetToolTip(_W("Type to search live (with ALL switch ON, searches every category in this browser!)"));
	mpSearchBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Search_OnTextChange));

	mpPillSearchAll = mpSet->CreateWidgetFrame(cVector3f(106, 62, 0.15f), cVector2f(46, 24), false, mpSelectionGroup, false, false);
	mpPillSearchAll->SetDrawBackground(false);
	mpPillSearchAll->SetToolTipEnabled(true);
	mpPillSearchAll->SetToolTip(_W("Search All Categories (ON = green): searches across all folders in this browser without picking a category first"));
	mpPillSearchAll->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(SearchAll_OnDraw));
	mpPillSearchAll->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(SearchAll_OnMouseDown));

	mpButtonClearSearch = mpSet->CreateWidgetButton(cVector3f(154, 62, 0.1f), cVector2f(22, 24), _W("X"), mpSelectionGroup);
	mpButtonClearSearch->SetToolTipEnabled(true);
	mpButtonClearSearch->SetToolTip(_W("Clear search"));
	mpButtonClearSearch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ClearSearch_OnPressed));

	mpObjectList = mpSet->CreateWidgetListBox(cVector3f(8, 90, 0.1f), cVector2f(168, 245), mpSelectionGroup);
	mpObjectList->SetDefaultFontSize(11.5f);
	mpObjectList->SetBackgroundZ(0.001f);
	mpObjectList->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(ObjectList_OnChangeSelection));

	mpThumbFrame = mpSet->CreateWidgetFrame(cVector3f(8, 90, 0.1f), cVector2f(168, 245), true, mpSelectionGroup, false, true);
	mpThumbFrame->SetDrawBackground(true);
	mpThumbFrame->SetBackgroundZ(0.001f);
	mpThumbFrame->SetBackGroundColor(mpSet->GetSkin()->IsModernDarkTheme() ? cColor(0.082f, 0.094f, 0.125f, 1.0f) : cColor(0.25f, 1.0f));
	mpThumbFrame->SetVisible(false);
	mpThumbFrame->SetEnabled(false);

	mpThumbCanvas = mpSet->CreateWidgetFrame(cVector3f(0, 0, 0.2f), cVector2f(152, 264), false, mpThumbFrame, false, false);
	mpThumbCanvas->SetDrawBackground(false);
	mpThumbCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(ThumbCanvas_OnDraw));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(ThumbCanvas_OnMouseDown));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(ThumbCanvas_OnMouseMove));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(ThumbCanvas_OnMouseLeave));

	mpButtonFav = mpSet->CreateWidgetButton(cVector3f(8, 341, 0.1f), cVector2f(54, 25), _W("+ Fav"), mpSelectionGroup);
	mpButtonFav->SetToolTipEnabled(true);
	mpButtonFav->SetToolTip(_W("Add or remove selected item from Favorites"));
	mpButtonFav->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Fav_OnPressed));

	mpButtonAddToGroup = mpSet->CreateWidgetButton(cVector3f(65, 341, 0.1f), cVector2f(56, 25), _W("+ Grp"), mpSelectionGroup);
	mpButtonAddToGroup->SetToolTipEnabled(true);
	mpButtonAddToGroup->SetToolTip(_W("Add or remove selected item in the personal group below"));
	mpButtonAddToGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddToGroup_OnPressed));

	mpButtonRefresh = mpSet->CreateWidgetButton(cVector3f(124, 341, 0.1f), cVector2f(52, 25), _W("Refresh"), mpSelectionGroup);
	mpButtonRefresh->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Refresh_OnPressed));

	mpGroupNameBox = mpSet->CreateWidgetTextBox(cVector3f(8, 371, 0.1f), cVector2f(88, 24), _W(""), mpSelectionGroup);
	mpGroupNameBox->SetDefaultFontSize(11.0f);
	mpGroupNameBox->SetToolTipEnabled(true);
	mpGroupNameBox->SetToolTip(_W("Personal group name (type a name and press Enter or +New)"));
	mpGroupNameBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(GroupName_OnTextChange));
	mpGroupNameBox->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonNewGroup = mpSet->CreateWidgetButton(cVector3f(99, 371, 0.1f), cVector2f(40, 24), _W("+New"), mpSelectionGroup);
	mpButtonNewGroup->SetToolTipEnabled(true);
	mpButtonNewGroup->SetToolTip(_W("Create personal group and add selected item"));
	mpButtonNewGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonDelGroup = mpSet->CreateWidgetButton(cVector3f(142, 371, 0.1f), cVector2f(34, 24), _W("Del"), mpSelectionGroup);
	mpButtonDelGroup->SetToolTipEnabled(true);
	mpButtonDelGroup->SetToolTip(_W("Delete the named personal group"));
	mpButtonDelGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(DelGroup_OnPressed));

	///////////////////////////////////////////////
	// Compact side-by-side Object info: 84x84 thumbnail + BB Size + Poly/Obj count
	mpInfoGroup = mpSet->CreateWidgetGroup(cVector3f(5, 420, 0.1f), cVector2f(184, 118), _W("Object Info"), mpBGFrame);

	mpLabelThumbnail = mpSet->CreateWidgetLabel(cVector3f(10, 14, 0.1f), cVector2f(50, 18), _W(""), mpInfoGroup);
	mpLabelThumbnail->SetVisible(false);

	cWidgetFrame* pThumbFrame = mpSet->CreateWidgetFrame(cVector3f(8, 16, 0.5f), 84, true, mpInfoGroup);
	pThumbFrame->SetBackGroundColor(mpSet->GetSkin()->IsModernDarkTheme() ? cColor(0.078f, 0.090f, 0.118f, 1.0f) : cColor(0.4f,1));
	pThumbFrame->SetBackgroundZ(0);
	pThumbFrame->SetDrawBackground(true);

	mpThumbnail = mpSet->CreateWidgetImage("", cVector3f(0, 0, 1.1f), 84, eGuiMaterial_Diffuse, false, pThumbFrame);

	mvLabelBVSize[0] = mpSet->CreateWidgetLabel(cVector3f(98, 18, 0.1f), cVector2f(80, 16), _W("BB Size:"), mpInfoGroup);
	mvLabelBVSize[0]->SetDefaultFontSize(11.0f);
	mvLabelBVSize[1] = mpSet->CreateWidgetLabel(cVector3f(98, 34, 0.1f), cVector2f(80, 18), _W(""), mpInfoGroup);
	mvLabelBVSize[1]->SetDefaultFontSize(10.5f);

	mvLabelPolyCount[0] = mpSet->CreateWidgetLabel(cVector3f(98, 58, 0.1f), cVector2f(80, 16), _W("Polys:"), mpInfoGroup);
	mvLabelPolyCount[0]->SetDefaultFontSize(11.0f);
	mvLabelPolyCount[1] = mpSet->CreateWidgetLabel(cVector3f(98, 74, 0.1f), cVector2f(80, 18), _W(""), mpInfoGroup);
	mvLabelPolyCount[1]->SetDefaultFontSize(10.5f);

	BuildObjectSetList();
	UpdateFavGroupButtons();
	ApplyViewMode();
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::BuildObjectSetList()
{
	cEditorBrowserFavorites::Get().EnsureLoaded(mpEditor);

	mvDirectories.clear();
	mmapSetLabelToFullDir.clear();
	mpObjectSets->ClearItems();

	// 1. Personal Favorites, Custom Groups & Extra Categories (shown in All & TDD views)
	if(mSourceFilter == eAssetPackSource_All || mSourceFilter == eAssetPackSource_TDD)
	{
		mpObjectSets->AddItem(gsFavSetLabel);

		tWStringVec vCustomGroups = cEditorBrowserFavorites::Get().GetGroupNames(GetBrowserScopeName());
		for(size_t i = 0; i < vCustomGroups.size(); ++i)
			mpObjectSets->AddItem(gsGroupSetPrefix + vCustomGroups[i]);

		AddExtraCategoriesToSetList();

		// 2. TDD base asset folders
		for(int i = 0; i < (int)mvBaseDirs.size(); ++i)
			BuildObjectSetListHelper(mvBaseDirs[i], 0, _W(""));
	}

	// 3. External Asset Packs (AMFP / Custom Pack)
	int lDirCat = GetBrowserDirCategory();
	if(lDirCat >= 0 && (mSourceFilter == eAssetPackSource_All || mSourceFilter == eAssetPackSource_AMFP || mSourceFilter == eAssetPackSource_Extra))
	{
		std::vector<sAssetPackDirEntry> vPackDirs;
		cEditorAssetPacks::Get().GetPackSubDirs(lDirCat, vPackDirs);
		for(size_t i = 0; i < vPackDirs.size(); ++i)
		{
			if(mSourceFilter != eAssetPackSource_All && vPackDirs[i].mSource != mSourceFilter)
				continue;
			// Compact prefix so labels never overflow the category dropdown:
			// All mode: [M] / [M*] / [P]; single-source AMFP mode: "" / "* " for converted!
			tWString sPrefix = (mSourceFilter == eAssetPackSource_All) ? vPackDirs[i].msTag : vPackDirs[i].msCompactTag;
			BuildObjectSetListHelper(vPackDirs[i].msDir, 0, sPrefix);
		}
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::BuildObjectSetListHelper(const tWString& asFolder, int alLevel, const tWString& asLabelPrefix)
{
	tWStringList lstObjectDirs;
	cPlatform::FindFoldersInDir(lstObjectDirs, asFolder, false);
	lstObjectDirs.sort();

	for(tWStringListIt it = lstObjectDirs.begin(); it != lstObjectDirs.end(); ++it)
	{
		tWString sDir = cString::AddSlashAtEndW(asFolder) + *it;

		tWString sItem = asLabelPrefix;
		sItem.append(alLevel, _W('-'));
		sItem += *it;

		mvDirectories.push_back(sDir);
		mmapSetLabelToFullDir[sItem] = sDir;
		mpObjectSets->AddItem(sItem);
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::WriteInvalidFileListToFile(tWString& asFolder, tWStringList& alstInvalidFiles)
{
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::BuildObjectList()
{
	tWString sPersonalGrp;
	if(IsFavoritesSetSelected() || IsPersonalGroupSetSelected(sPersonalGrp) || IsCustomCategoryActive())
	{
		UpdateObjectList();
		return;
	}

	mpCurrentIndex = CreateIndex(mpObjectSets->GetText());
	UpdateObjectList();
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::ClearObjectList()
{
	ClearThumbCache();
	mvCurrentListedEntries.clear();
	mpObjectList->ClearItems();
	UpdateObjectInfo();
}

//-------------------------------------------------------------------

iEditorObjectIndexEntryMeshObject* cEditorWindowObjectBrowser::FindEntryByKey(iEditorObjectIndexDir* apDir, const tWString& asKey)
{
	if(apDir==NULL)
		return NULL;

	tWString sKeyLow = NormalizeKeyLower(asKey);
	tWString sKeyFile = cString::ToLowerCaseW(cString::GetFileNameW(sKeyLow));
	iEditorObjectIndexEntryMeshObject* pFilenameFallback = NULL;

	const tIndexEntryMap& mapEntries = apDir->GetEntries();
	for(tIndexEntryMapConstIt it = mapEntries.begin(); it != mapEntries.end(); ++it)
	{
		iEditorObjectIndexEntryMeshObject* pEntry = (iEditorObjectIndexEntryMeshObject*)it->second;
		if(pEntry==NULL) continue;
		if(NormalizeKeyLower(pEntry->GetFileNameRelPath()) == sKeyLow)
			return pEntry;
		if(pFilenameFallback==NULL && sKeyFile.empty()==false &&
		   cString::ToLowerCaseW(cString::To16Char(pEntry->GetFileName())) == sKeyFile)
			pFilenameFallback = pEntry;
	}

	tIndexDirMap& mapSubDirs = (tIndexDirMap&)apDir->GetSubDirs();
	for(tIndexDirMapIt it = mapSubDirs.begin(); it != mapSubDirs.end(); ++it)
	{
		iEditorObjectIndexEntryMeshObject* pFound = FindEntryByKey(it->second, asKey);
		if(pFound) return pFound;
	}

	return pFilenameFallback;
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::UpdateSelectionGroupTitle(int alCount)
{
	if(mpSelectionGroup)
		mpSelectionGroup->SetText(GetBaseGroupTitle() + _W(" (") + cString::ToStringW(alCount) + _W(")"));
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::UpdateObjectList()
{
	ClearObjectList();

	// Cross-category "Search All": when All toggle is ON and user types a search query,
	// search EVERY available category set matching the active source filter (TDD / AMFP / Pack)!
	if(IsSearchAllActive() && mpObjectSets)
	{
		if(msCurrentSearch.size() < 2)
		{
			cWidgetItem* pHint = mpObjectList->AddItem(_W("Type 2+ chars to search all..."));
			pHint->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);
			UpdateSelectionGroupTitle(0);
			RebuildThumbGridLayout();
			return;
		}

		int lTotalMatches = 0;
		const int lMaxResults = 400;
		for(int i = 0; i < mpObjectSets->GetItemNum() && lTotalMatches < lMaxResults; ++i)
		{
			tWString sSetLabel = mpObjectSets->GetItemText(i);
			if(mmapSetLabelToFullDir.find(sSetLabel) == mmapSetLabelToFullDir.end())
				continue;

			iEditorObjectIndex* pIdx = CreateIndex(sSetLabel, false);
			if(pIdx == NULL || pIdx->GetRootDir() == NULL) continue;

			size_t lBeforeCount = mvCurrentListedEntries.size();
			// Temporarily append a category header, then remove it if this set had zero matches
			cWidgetItem* pHdr = mpObjectList->AddItem(_W("-- ") + sSetLabel + _W(" --"));
			pHdr->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);

			size_t lAfterHdr = mvCurrentListedEntries.size();
			AddEntriesInDirToList(pIdx->GetRootDir(), mvCurrentListedEntries, msCurrentSearch);

			int lAddedHere = 0;
			for(size_t k = lAfterHdr; k < mvCurrentListedEntries.size(); ++k)
			{
				if(mvCurrentListedEntries[k] != NULL) ++lAddedHere;
			}

			if(lAddedHere == 0)
			{
				// Remove unused header so only categories with real matches appear!
				mpObjectList->RemoveItem(mpObjectList->GetItemNum() - 1);
				mvCurrentListedEntries.resize(lBeforeCount);
			}
			else
			{
				lTotalMatches += lAddedHere;
			}
		}

		if(lTotalMatches == 0)
		{
			cWidgetItem* pNone = mpObjectList->AddItem(_W("(No matches in any category)"));
			pNone->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);
		}

		UpdateSelectionGroupTitle(lTotalMatches);
		RebuildThumbGridLayout();
		return;
	}

	if(IsCustomCategoryActive())
	{
		PopulateCustomCategoryList(msCurrentSearch);
		RebuildThumbGridLayout();
		return;
	}

	tWString sGroupName;
	bool bFav = IsFavoritesSetSelected();
	bool bCustomGroup = !bFav && IsPersonalGroupSetSelected(sGroupName);

	if(bFav || bCustomGroup)
	{
		tWString sTargetGroup = bFav ? gsBuiltInFavGroupName : sGroupName;
		std::vector<cBrowserFavoriteItem> vItems = cEditorBrowserFavorites::Get().GetGroupItems(GetBrowserScopeName(), sTargetGroup);

		int lShown = 0;
		for(size_t i = 0; i < vItems.size(); ++i)
		{
			const cBrowserFavoriteItem& item = vItems[i];
			if(MatchesSearchLower(item.msLabel, msCurrentSearch)==false &&
			   MatchesSearchLower(item.msKey, msCurrentSearch)==false)
				continue;

			// Pass abRefresh=false so loading multiple items from the same folder never invalidates earlier entries
			iEditorObjectIndex* pIdx = item.msSet.empty() ? NULL : CreateIndex(item.msSet, false);
			iEditorObjectIndexEntryMeshObject* pEntry = pIdx ? FindEntryByKey(pIdx->GetRootDir(), item.msKey) : NULL;
			if(pEntry==NULL)
				continue;

			bool bStar = cEditorBrowserFavorites::Get().IsFavorite(GetBrowserScopeName(), pEntry->GetFileNameRelPath());
			tWString sDisplay = (bStar ? _W("[*] ") : _W("")) + cString::To16Char(pEntry->GetEntryName());
			mpObjectList->AddItem(sDisplay);
			mvCurrentListedEntries.push_back(pEntry);
			++lShown;
		}
		if(lShown == 0)
		{
			cWidgetItem* pHint = mpObjectList->AddItem(bFav ? _W("(No favorites yet)") : _W("(Group is empty)"));
			pHint->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);
		}
		UpdateSelectionGroupTitle(lShown);
		RebuildThumbGridLayout();
		return;
	}

	if(mpCurrentIndex==NULL)
	{
		if(mSourceFilter == eAssetPackSource_AMFP && !cEditorAssetPacks::Get().IsAmfpActive())
		{
			cWidgetItem* pHint = mpObjectList->AddItem(_W("Link AMFP in Settings"));
			pHint->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);
		}
		else if(mSourceFilter == eAssetPackSource_Extra && !cEditorAssetPacks::Get().IsCustomPackActive())
		{
			cWidgetItem* pHint = mpObjectList->AddItem(_W("Link Extra Pack in Settings"));
			pHint->SetSelectable(false);
			mvCurrentListedEntries.push_back(NULL);
		}
		UpdateSelectionGroupTitle(0);
		RebuildThumbGridLayout();
		return;
	}

	AddEntriesInDirToList(mpCurrentIndex->GetRootDir(), mvCurrentListedEntries, msCurrentSearch);

	int lEntryCount = 0;
	for(size_t i = 0; i < mvCurrentListedEntries.size(); ++i)
	{
		if(mvCurrentListedEntries[i] != NULL) ++lEntryCount;
	}
	UpdateSelectionGroupTitle(lEntryCount);
	RebuildThumbGridLayout();
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::UpdateFavGroupButtons()
{
	tWString sKey, sSet, sLabel;
	bool bHasSel = GetSelectedItemFavKey(sKey, sSet, sLabel);

	if(mpButtonFav)
	{
		mpButtonFav->SetEnabled(bHasSel);
		bool bFav = bHasSel && cEditorBrowserFavorites::Get().IsFavorite(GetBrowserScopeName(), sKey);
		mpButtonFav->SetText(bFav ? _W("- Fav") : _W("+ Fav"));
	}

	if(mpButtonAddToGroup)
	{
		mpButtonAddToGroup->SetEnabled(bHasSel);
		tWString sGrp;
		if(IsPersonalGroupSetSelected(sGrp)==false && mpGroupNameBox)
			sGrp = TrimWString(mpGroupNameBox->GetText());
		bool bInGrp = bHasSel && !sGrp.empty() && cEditorBrowserFavorites::Get().IsInGroup(GetBrowserScopeName(), sGrp, sKey);
		mpButtonAddToGroup->SetText(bInGrp ? _W("- Grp") : _W("+ Grp"));
	}
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::UpdateObjectInfo()
{
	if(!IsSearchAllActive() && IsCustomCategoryActive())
	{
		UpdateCustomCategoryObjectInfo();
		return;
	}

	iEditorObjectIndexEntryMeshObject* pObj = GetSelectedObject();
	cGui* pGui = mpEditor->GetEngine()->GetGui();

	tWString sBVSize;
	tWString sTriCount;

	cGuiGfxElement* pImg = mpThumbnail->GetImage();
	if(pImg!=NULL)
		pGui->DestroyGfx(pImg);

	cWorld* pWorld = mpEditor->GetEditorWorld()->GetWorld();

	if(mpPreviewEntity)
		pWorld->DestroyMeshEntity(mpPreviewEntity);
	mpPreviewEntity = pObj?pObj->CreateTempEntity(pWorld):NULL;

	mvLabelPolyCount[0]->SetText(_W("Polys:"));

	if(pObj==NULL)
	{
		sBVSize = _W("");
		sTriCount = _W("");
		pImg = NULL;
	}
	else
	{
		cVector3f vBVSize = pObj->GetBVMax() - pObj->GetBVMin();
		
		sBVSize = _W("(");
		for(int i=0;i<3;++i)
		{
			sBVSize += cString::ToStringW(vBVSize.v[i], 2, true);
			if(i!=2) sBVSize += _W(", ");
		}
		sBVSize += _W(")");

		sTriCount = cString::ToStringW(pObj->GetTriangleCount());
		tString sThumbFile = cString::To8Char(pObj->GetThumbnailFilename());
		pImg = pGui->CreateGfxImage(sThumbFile, eGuiMaterial_Diffuse);
	}

	mvLabelBVSize[1]->SetText(sBVSize);
	mvLabelPolyCount[1]->SetText(sTriCount);

	mpThumbnail->SetImage(pImg);
}

//-------------------------------------------------------------------

iEditorObjectIndex* cEditorWindowObjectBrowser::CreateIndexByFullPath(const tWString& asFullDir, bool abRefresh)
{
	if(asFullDir.empty() || !cPlatform::FolderExists(asFullDir))
		return NULL;

	tWString sKey = cString::ToLowerCaseW(cString::ReplaceCharToW(cString::AddSlashAtEndW(asFullDir), _W("\\"), _W("/")));
	std::map<tWString, iEditorObjectIndex*>::iterator it = mmapObjectIndices.find(sKey);
	if(it != mmapObjectIndices.end())
	{
		iEditorObjectIndex* pIndex = it->second;
		if(abRefresh)
			pIndex->Refresh();
		return pIndex;
	}

	mpEditor->ShowLoadingWindow(_W("Loading"), _W("Loading"));

	iEditorObjectIndex* pIndex = CreateSpecificIndex(mpEditor, asFullDir);
	if(pIndex)
	{
		mmapObjectIndices[sKey] = pIndex;
		pIndex->Create();
	}
	return pIndex;
}

iEditorObjectIndex* cEditorWindowObjectBrowser::CreateIndex(const tWString& asFolder, bool abRefresh)
{
	if(asFolder.empty())
		return NULL;

	// 1. Mapped set display label -> exact full directory (prevents TDD vs AMFP folder name clashes and CWD collisions!)
	std::map<tWString, tWString>::const_iterator itMap = mmapSetLabelToFullDir.find(asFolder);
	if(itMap != mmapSetLabelToFullDir.end())
		return CreateIndexByFullPath(itMap->second, abRefresh);

	// 2. Direct full directory path (e.g. from Favorites storing GetBaseFolderFullPath() with path separators)
	bool bHasSep = (asFolder.find(_W("/")) != tWString::npos || asFolder.find(_W("\\")) != tWString::npos);
	if(bHasSep && cPlatform::FolderExists(asFolder))
		return CreateIndexByFullPath(asFolder, abRefresh);

	// 3. Fallback search across base dirs
	for(int i=0;i<(int)mvBaseDirs.size();++i)
	{
		tWString sFolder = cString::AddSlashAtEndW(mvBaseDirs[i]) + asFolder;
		if(cPlatform::FolderExists(sFolder))
			return CreateIndexByFullPath(sFolder, abRefresh);
	}

	return NULL;
}

//-------------------------------------------------------------------

void cEditorWindowObjectBrowser::AddEntriesInDirToList(iEditorObjectIndexDir* apDir, std::vector<iEditorObjectIndexEntryMeshObject*>& avEntries, const tWString& asSearchLower)
{
	if(apDir==NULL)
		return;

	tString sScope = GetBrowserScopeName();

	const tIndexEntryMap& mapEntries = apDir->GetEntries();
	for(tIndexEntryMapConstIt itEntries = mapEntries.begin(); itEntries != mapEntries.end(); ++itEntries)
	{
		iEditorObjectIndexEntryMeshObject* pEntry = (iEditorObjectIndexEntryMeshObject*)itEntries->second;
		if(pEntry==NULL) continue;

		if(!ShouldIncludeEntry(pEntry))
			continue;

		tWString sNameW = cString::To16Char(pEntry->GetEntryName());
		if(MatchesSearchLower(sNameW, asSearchLower)==false)
			continue;

		bool bFav = cEditorBrowserFavorites::Get().IsFavorite(sScope, pEntry->GetFileNameRelPath());
		mpObjectList->AddItem((bFav ? _W("[*] ") : _W("")) + sNameW);
		avEntries.push_back(pEntry);
	}

	tIndexDirMap& mapSubDirs = (tIndexDirMap&)apDir->GetSubDirs();
	for(tIndexDirMapIt itSubDirs = mapSubDirs.begin(); itSubDirs != mapSubDirs.end(); ++itSubDirs)
	{
		iEditorObjectIndexDir* pSubDir = itSubDirs->second;

		size_t lBeforeCount = avEntries.size();
		int lHeaderItemIdx = -1;

		if(mbAddCategoryHeaders && apDir->GetParentDir()==NULL)
		{
			cWidgetItem* pDirHeader = mpObjectList->AddItem(_W("-- ") + pSubDir->GetDirName() + _W(" --"));
			pDirHeader->SetSelectable(false);
			lHeaderItemIdx = mpObjectList->GetItemNum() - 1;
			avEntries.push_back(NULL);
		}

		AddEntriesInDirToList(pSubDir, avEntries, asSearchLower);

		// Hide empty category headers when search filter hides all items inside that sub-folder
		if(lHeaderItemIdx != -1 && avEntries.size() == lBeforeCount + 1)
		{
			mpObjectList->RemoveItem(lHeaderItemIdx);
			avEntries.pop_back();
		}
	}
}

//-------------------------------------------------------------------
