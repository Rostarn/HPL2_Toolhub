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

#include "EditorWindowPrimitives.h"
#include "EditorWindowObjectBrowser.h"
#include "EditorEditModePrimitive.h"

#include "EditorTypes.h"
#include "EditorInput.h"
#include "EntityWrapper.h"

#include <algorithm>

//-------------------------------------------------------------------

static tString gsPrimitiveMaterial;

static const tString gsPrimScope = "Primitives";
static const tWString gsPrimFavLabel = _W("[Fav] Favorites");
static const tWString gsPrimRecentLabel = _W("[Recent]");
static const tWString gsPrimGroupPrefix = _W("[Group] ");

static tWString TrimPrimStr(const tWString& asX)
{
	size_t a = 0;
	while(a < asX.size() && (asX[a] == _W(' ') || asX[a] == _W('\t'))) ++a;
	size_t b = asX.size();
	while(b > a && (asX[b - 1] == _W(' ') || asX[b - 1] == _W('\t'))) --b;
	return asX.substr(a, b - a);
}

//-------------------------------------------------------------------

cEditorWindowPrimitives::cEditorWindowPrimitives(cEditorEditModePrimitives* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
	mpGMaterialBrowser = NULL;
	mpCBMatSets = NULL;
	mpButtonViewMode = NULL;
	mpSearchBox = NULL;
	mpButtonClearSearch = NULL;
	mpListMaterials = NULL;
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

cEditorWindowPrimitives::~cEditorWindowPrimitives()
{
	ClearThumbCache();
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::Reset()
{
	ResetInputs();
}

//-------------------------------------------------------------------

const tString& cEditorWindowPrimitives::GetMaterial()
{
	gsPrimitiveMaterial = cString::To8Char(mpInputMaterial->GetValue());
	return gsPrimitiveMaterial;
}

cVector3f cEditorWindowPrimitives::GetTileAmount() { return mpInputTileAmount->GetValue(); }
cVector3f cEditorWindowPrimitives::GetTileOffset() { return mpInputTileOffset->GetValue(); }
float cEditorWindowPrimitives::GetTextureAngle() { return mpInpTextureAngle->GetValue(); }
bool cEditorWindowPrimitives::GetAlignToWorld() { return mpInputAlignToWorld->GetValue(); }
bool cEditorWindowPrimitives::GetCollides() { return mpInpCollides->GetValue(); }
bool cEditorWindowPrimitives::GetCastShadows() { return mpInputCastShadows->GetValue(); }

//-------------------------------------------------------------------

bool cEditorWindowPrimitives::IsPersonalGroupSelected(tWString& asOutGroup) const
{
	if(mpCBMatSets==NULL) return false;
	const tWString& sText = mpCBMatSets->GetText();
	if(sText.size() > gsPrimGroupPrefix.size() && sText.substr(0, gsPrimGroupPrefix.size()) == gsPrimGroupPrefix)
	{
		asOutGroup = sText.substr(gsPrimGroupPrefix.size());
		return true;
	}
	return false;
}

//-------------------------------------------------------------------

bool cEditorWindowPrimitives::GetActiveMatInfo(tWString& asOutKey, tWString& asOutSet, tWString& asOutLabel)
{
	int lSel = mpListMaterials ? mpListMaterials->GetSelectedItem() : -1;
	if(lSel >= 0 && lSel < (int)mvListedMatPaths.size())
	{
		asOutKey = mvListedMatPaths[lSel];
		asOutLabel = cString::SetFileExtW(cString::GetFileNameW(asOutKey), _W(""));
		asOutSet = mpCBMatSets ? mpCBMatSets->GetText() : _W("");
		return true;
	}

	if(mpInputMaterial && mpInputMaterial->GetValue().empty()==false)
	{
		asOutKey = mpInputMaterial->GetValue();
		asOutLabel = cString::SetFileExtW(cString::GetFileNameW(asOutKey), _W(""));
		asOutSet = _W("");
		return true;
	}

	return false;
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::CollectMatsRecursive(const tWString& asDir, tWStringVec& avOutPaths, int alDepth)
{
	if(alDepth > 3 || cPlatform::FolderExists(asDir)==false)
		return;

	tWStringList lstFiles;
	cPlatform::FindFilesInDir(lstFiles, asDir, _W("*.mat"), false);
	lstFiles.sort();
	for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
	{
		avOutPaths.push_back(cString::AddSlashAtEndW(asDir) + *it);
	}

	tWStringList lstFolders;
	cPlatform::FindFoldersInDir(lstFolders, asDir, false);
	lstFolders.sort();
	for(tWStringListIt it = lstFolders.begin(); it != lstFolders.end(); ++it)
	{
		CollectMatsRecursive(cString::AddSlashAtEndW(asDir) + *it, avOutPaths, alDepth + 1);
	}
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::BuildMatSetList()
{
	cEditorBrowserFavorites::Get().EnsureLoaded(mpEditor);

	mvTextureDirs.clear();
	mvTextureDirLabels.clear();
	mpCBMatSets->ClearItems();

	mpCBMatSets->AddItem(gsPrimFavLabel);
	mpCBMatSets->AddItem(gsPrimRecentLabel);

	tWStringVec vGroups = cEditorBrowserFavorites::Get().GetGroupNames(gsPrimScope);
	for(size_t i = 0; i < vGroups.size(); ++i)
		mpCBMatSets->AddItem(gsPrimGroupPrefix + vGroups[i]);

	// Discover material folders inside textures/ and static_objects/
	tWString sWorkDir = cString::AddSlashAtEndW(mpEditor->GetWorkingDir());
	tWString vScanRoots[2] = { sWorkDir + _W("textures"), sWorkDir + _W("static_objects") };
	tWString vPrefixes[2]  = { _W(""), _W("static/") };

	for(int r = 0; r < 2; ++r)
	{
		if(cPlatform::FolderExists(vScanRoots[r])==false)
			continue;

		tWStringList lstFolders;
		cPlatform::FindFoldersInDir(lstFolders, vScanRoots[r], false);
		lstFolders.sort();
		for(tWStringListIt it = lstFolders.begin(); it != lstFolders.end(); ++it)
		{
			tWString sDir = cString::AddSlashAtEndW(vScanRoots[r]) + *it;
			tWString sLabel = vPrefixes[r] + *it;
			mvTextureDirs.push_back(sDir);
			mvTextureDirLabels.push_back(sLabel);
			mpCBMatSets->AddItem(sLabel);
		}
	}
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::UpdateMatList()
{
	if(mpListMaterials==NULL || mpCBMatSets==NULL)
		return;

	mpListMaterials->ClearItems();
	mvListedMatPaths.clear();

	tWString sSet = mpCBMatSets->GetText();
	tWString sGroupName;

	tWStringVec vCandidates;
	if(sSet == gsPrimFavLabel)
	{
		std::vector<cBrowserFavoriteItem> vItems = cEditorBrowserFavorites::Get().GetGroupItems(gsPrimScope, _W("Favorites"));
		for(size_t i = 0; i < vItems.size(); ++i) vCandidates.push_back(vItems[i].msKey);
	}
	else if(sSet == gsPrimRecentLabel)
	{
		vCandidates = mvRecentMaterials;
	}
	else if(IsPersonalGroupSelected(sGroupName))
	{
		std::vector<cBrowserFavoriteItem> vItems = cEditorBrowserFavorites::Get().GetGroupItems(gsPrimScope, sGroupName);
		for(size_t i = 0; i < vItems.size(); ++i) vCandidates.push_back(vItems[i].msKey);
	}
	else
	{
		for(size_t i = 0; i < mvTextureDirLabels.size(); ++i)
		{
			if(mvTextureDirLabels[i] == sSet)
			{
				CollectMatsRecursive(mvTextureDirs[i], vCandidates, 0);
				break;
			}
		}
	}

	for(size_t i = 0; i < vCandidates.size(); ++i)
	{
		tWString sFull = vCandidates[i];
		tWString sRel = mpEditor->GetPathRelToWD(sFull);
		if(sRel.empty())
			sRel = sFull;
		tWString sName = cString::SetFileExtW(cString::GetFileNameW(sRel), _W(""));

		if(msSearch.empty()==false &&
		   cString::ToLowerCaseW(sName).find(msSearch) == tWString::npos &&
		   cString::ToLowerCaseW(sRel).find(msSearch) == tWString::npos)
			continue;

		bool bFav = cEditorBrowserFavorites::Get().IsFavorite(gsPrimScope, sRel);
		mpListMaterials->AddItem((bFav ? _W("[*] ") : _W("")) + sName);
		mvListedMatPaths.push_back(sRel);
	}

	if(mvListedMatPaths.empty() && (sSet == gsPrimFavLabel || sSet == gsPrimRecentLabel || IsPersonalGroupSelected(sGroupName)))
	{
		cWidgetItem* pHint = mpListMaterials->AddItem(sSet == gsPrimRecentLabel ? _W("(No recent materials)") : _W("(Empty - click + Fav / + Grp)"));
		pHint->SetSelectable(false);
	}

	if(mpGMaterialBrowser)
		mpGMaterialBrowser->SetText(_W("Materials (") + cString::ToStringW((int)mvListedMatPaths.size()) + _W(")"));

	RebuildThumbGridLayout();
	UpdateFavGroupButtons();
}

//-------------------------------------------------------------------

static tWString FitMatTileCaption(iFontData* apFont, const tWString& asText, const cVector2f& avFontSize, float afMaxWidth)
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

static void DrawMatRectOutline(cGuiSet* apSet, const cVector3f& avPos, const cVector2f& avSize, float afThick, const cColor& aCol)
{
	cGuiGfxElement* pRect = cGui::mpGfxRect;
	if(pRect == NULL) return;
	apSet->DrawGfx(pRect, avPos, cVector2f(avSize.x, afThick), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(0, avSize.y - afThick, 0), cVector2f(avSize.x, afThick), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(0, afThick, 0), cVector2f(afThick, avSize.y - afThick * 2.0f), aCol);
	apSet->DrawGfx(pRect, avPos + cVector3f(avSize.x - afThick, afThick, 0), cVector2f(afThick, avSize.y - afThick * 2.0f), aCol);
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::SelectMaterialAtIndex(int alIdx)
{
	if(alIdx >= 0 && alIdx < (int)mvListedMatPaths.size())
	{
		tWString sMat = mvListedMatPaths[alIdx];
		mpInputMaterial->SetValue(sMat, false, true);

		// Add to recent materials list
		tWStringVec::iterator itFound = std::find(mvRecentMaterials.begin(), mvRecentMaterials.end(), sMat);
		if(itFound != mvRecentMaterials.end())
			mvRecentMaterials.erase(itFound);
		mvRecentMaterials.insert(mvRecentMaterials.begin(), sMat);
		if(mvRecentMaterials.size() > 30)
			mvRecentMaterials.resize(30);
	}
	UpdateFavGroupButtons();
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::ClearThumbCache()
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

void cEditorWindowPrimitives::RebuildThumbGridLayout()
{
	ClearThumbCache();

	if(mpListMaterials == NULL || mpThumbCanvas == NULL)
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

	int lItemCount = mpListMaterials->GetItemNum();
	int lCol = 0;
	float fCurY = fPadY;

	for(int i = 0; i < lItemCount; ++i)
	{
		cWidgetItem* pItem = mpListMaterials->GetItem(i);
		if(pItem == NULL)
			continue;

		bool bHeader = (pItem->IsSelectable() == false);
		tWString sRawText = pItem->GetText();

		sMatThumbTile tile;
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
			tile.msLabel = FitMatTileCaption(pFont, sRawText, cVector2f(10.0f), tile.mvSize.x - 6.0f);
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

			if(i < (int)mvListedMatPaths.size())
			{
				tile.msMatRelPath = mvListedMatPaths[i];
				tile.mbIsFavorite = cEditorBrowserFavorites::Get().IsFavorite(gsPrimScope, tile.msMatRelPath);
			}

			tile.mvPos = cVector2f(fPadX + lCol * (fTileW + fGapX), fCurY);
			tile.mvSize = cVector2f(fTileW, fTileH);
			tile.msFullLabel = sCleanName;
			tile.msLabel = FitMatTileCaption(pFont, sCleanName, vCaptionSize, fTileW - 6.0f);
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

	float fTotalH = cMath::Max(fCurY + fPadY, mpThumbFrame ? mpThumbFrame->GetSize().y : 222.0f);
	mpThumbCanvas->SetSize(cVector2f(fCanvasW, fTotalH));
	if(mpThumbFrame)
	{
		mpThumbFrame->ScrollToPosition(cVector2f(0.0f, 0.0f));
	}
}

//-------------------------------------------------------------------

int cEditorWindowPrimitives::HitTestThumbTile(const cVector2f& avGlobalMousePos) const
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
		const sMatThumbTile& t = mvThumbTiles[i];
		if(fLocalX >= t.mvPos.x && fLocalX <= t.mvPos.x + t.mvSize.x &&
		   fLocalY >= t.mvPos.y && fLocalY <= t.mvPos.y + t.mvSize.y)
			return (int)i;
	}
	return -1;
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::ApplyViewMode()
{
	if(mpButtonViewMode)
		mpButtonViewMode->SetPressed(mbThumbnailView, false);

	if(mpListMaterials)
	{
		mpListMaterials->SetVisible(!mbThumbnailView);
		mpListMaterials->SetEnabled(!mbThumbnailView);
	}
	if(mpThumbFrame)
	{
		mpThumbFrame->SetVisible(mbThumbnailView);
		mpThumbFrame->SetEnabled(mbThumbnailView);
		if(mbThumbnailView && mpThumbCanvas)
		{
			mpThumbCanvas->SetPosition(mpThumbCanvas->GetLocalPosition());
			mpThumbFrame->Update(0.0f);

			int lSel = mpListMaterials ? mpListMaterials->GetSelectedItem() : -1;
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

cGuiGfxElement* cEditorWindowPrimitives::LoadMaterialThumbnailGfx(const tWString& asMatRelPath)
{
	if(asMatRelPath.empty() || mpEditor == NULL || mpSet == NULL)
		return NULL;

	cResources* pRes = mpEditor->GetEngine()->GetResources();
	cGui* pGui = mpSet->GetGui();
	if(pRes == NULL || pGui == NULL)
		return NULL;

	// Locate full .mat path on disk
	tWString sMatFullPath = asMatRelPath;
	if(cPlatform::FileExists(sMatFullPath) == false)
	{
		tWString sFromWD = cString::AddSlashAtEndW(mpEditor->GetWorkingDir()) + asMatRelPath;
		if(cPlatform::FileExists(sFromWD))
			sMatFullPath = sFromWD;
		else
			sMatFullPath = pRes->GetFileSearcher()->GetFilePath(cString::To8Char(asMatRelPath));
	}
	if(sMatFullPath.empty() || cPlatform::FileExists(sMatFullPath) == false)
		return NULL;

	iXmlDocument* pDoc = pRes->GetLowLevel()->CreateXmlDocument();
	if(pDoc == NULL)
		return NULL;

	tString sTexFile;
	if(pDoc->CreateFromFile(sMatFullPath))
	{
		cXmlElement* pUnits = pDoc->GetFirstElement("TextureUnits");
		if(pUnits)
		{
			const char* vOrder[] = { "Diffuse", "Illumination", "Alpha", "Specular" };
			for(int k = 0; k < 4 && sTexFile.empty(); ++k)
			{
				cXmlElement* pUnit = pUnits->GetFirstElement(vOrder[k]);
				if(pUnit)
					sTexFile = pUnit->GetAttributeString("File", "");
			}
			if(sTexFile.empty())
			{
				cXmlNodeListIterator it = pUnits->GetChildIterator();
				while(it.HasNext() && sTexFile.empty())
				{
					cXmlElement* pChild = it.Next()->ToElement();
					if(pChild)
						sTexFile = pChild->GetAttributeString("File", "");
				}
			}
		}
	}
	hplDelete(pDoc);

	if(sTexFile.empty())
		return NULL;

	if(cString::GetFilePath(sTexFile).length() <= 1)
		sTexFile = cString::SetFilePath(sTexFile, cString::To8Char(cString::GetFilePathW(sMatFullPath)));

	return pGui->CreateGfxTexture(sTexFile, eGuiMaterial_Diffuse, eTextureType_2D);
}

//-------------------------------------------------------------------

void cEditorWindowPrimitives::UpdateFavGroupButtons()
{
	tWString sKey, sSet, sLabel;
	bool bHas = GetActiveMatInfo(sKey, sSet, sLabel);

	if(mpButtonFav)
	{
		mpButtonFav->SetEnabled(bHas);
		bool bFav = bHas && cEditorBrowserFavorites::Get().IsFavorite(gsPrimScope, sKey);
		mpButtonFav->SetText(bFav ? _W("- Fav") : _W("+ Fav"));
	}

	if(mpButtonAddToGroup)
	{
		mpButtonAddToGroup->SetEnabled(bHas);
		tWString sGrp;
		if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
			sGrp = TrimPrimStr(mpGroupNameBox->GetText());
		bool bInGrp = bHas && !sGrp.empty() && cEditorBrowserFavorites::Get().IsInGroup(gsPrimScope, sGrp, sKey);
		mpButtonAddToGroup->SetText(bInGrp ? _W("- Grp") : _W("+ Grp"));
	}
}

//-------------------------------------------------------------------

bool cEditorWindowPrimitives::MatSet_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp) && mpGroupNameBox)
		mpGroupNameBox->SetText(sGrp);
	UpdateMatList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, MatSet_OnChange);

bool cEditorWindowPrimitives::Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox)
		msSearch = cString::ToLowerCaseW(TrimPrimStr(mpSearchBox->GetText()));
	UpdateMatList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, Search_OnTextChange);

bool cEditorWindowPrimitives::ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox) mpSearchBox->SetText(_W(""));
	msSearch = _W("");
	UpdateMatList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ClearSearch_OnPressed);

bool cEditorWindowPrimitives::MatList_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	SelectMaterialAtIndex(mpListMaterials ? mpListMaterials->GetSelectedItem() : -1);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, MatList_OnChange);

bool cEditorWindowPrimitives::ViewMode_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	mbThumbnailView = mpButtonViewMode ? mpButtonViewMode->IsPressed() : !mbThumbnailView;
	ApplyViewMode();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ViewMode_OnPressed);

bool cEditorWindowPrimitives::ThumbCanvas_OnDraw(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mbThumbnailView == false || mpThumbCanvas == NULL || mpThumbFrame == NULL)
		return true;

	cGuiGfxElement* pRect = cGui::mpGfxRect;
	iFontData* pFont = mpSet->GetSkin()->GetFont(eGuiSkinFont_Default)->mpFont;
	if(pRect == NULL || pFont == NULL)
		return true;

	cVector3f vCanvasPos = mpThumbCanvas->GetGlobalPosition();
	cVector3f vFramePos = mpThumbFrame->GetGlobalPosition();
	float fViewTop = vFramePos.y;
	float fViewBot = vFramePos.y + mpThumbFrame->GetSize().y;
	float fBaseZ = vCanvasPos.z + 0.05f;

	int lSelectedListIdx = mpListMaterials ? mpListMaterials->GetSelectedItem() : -1;

	for(size_t i = 0; i < mvThumbTiles.size(); ++i)
	{
		sMatThumbTile& t = mvThumbTiles[i];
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

		if(t.mbThumbLoaded == false)
		{
			t.mbThumbLoaded = true;
			t.mpThumbGfx = LoadMaterialThumbnailGfx(t.msMatRelPath);
		}

		bool bSelected = (t.mlListIndex == lSelectedListIdx);
		bool bHovered = ((int)i == mlHoveredTileIdx);

		cColor colBg = bSelected ? cColor(0.145f, 0.235f, 0.405f, 1.0f) :
					   (bHovered ? cColor(0.165f, 0.192f, 0.250f, 1.0f) :
								   cColor(0.118f, 0.134f, 0.172f, 1.0f));
		mpSet->DrawGfx(pRect, vPos, t.mvSize, colBg);

		const float fThumbSize = 44.0f;
		cVector3f vThumbPos = vPos + cVector3f((t.mvSize.x - fThumbSize) * 0.5f, 3.0f, 0.04f);
		mpSet->DrawGfx(pRect, vThumbPos, cVector2f(fThumbSize), cColor(0.062f, 0.072f, 0.098f, 1.0f));

		if(t.mpThumbGfx)
		{
			mpSet->DrawGfx(t.mpThumbGfx, vThumbPos + cVector3f(0, 0, 0.03f), cVector2f(fThumbSize), cColor(1, 1));
		}
		else
		{
			mpSet->DrawGfx(pRect, vThumbPos + cVector3f(1.0f, 1.0f, 0.02f), cVector2f(fThumbSize - 2.0f), cColor(0.10f, 0.12f, 0.16f, 1.0f));
			mpSet->DrawFont(_W("MAT"), pFont,
							vThumbPos + cVector3f(fThumbSize * 0.5f, 16.0f, 0.04f),
							cVector2f(10.0f), cColor(0.55f, 0.65f, 0.80f, 0.9f), eFontAlign_Center);
		}

		if(t.mbIsFavorite)
		{
			cVector3f vBadgePos = vPos + cVector3f(t.mvSize.x - 13.0f, 2.0f, 0.11f);
			mpSet->DrawGfx(pRect, vBadgePos, cVector2f(11.0f, 11.0f), cColor(0.08f, 0.09f, 0.12f, 0.88f));
			mpSet->DrawFont(_W("*"), pFont,
							vBadgePos + cVector3f(5.5f, 0.5f, 0.02f),
							cVector2f(11.0f), cColor(1.0f, 0.80f, 0.22f, 1.0f), eFontAlign_Center);
		}

		cColor colText = bSelected ? cColor(0.96f, 0.98f, 1.0f, 1.0f) : cColor(0.84f, 0.87f, 0.93f, 1.0f);
		mpSet->DrawFont(t.msLabel, pFont,
						vPos + cVector3f(t.mvSize.x * 0.5f, 49.0f, 0.06f),
						cVector2f(9.5f), colText, eFontAlign_Center);

		if(bSelected)
			DrawMatRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 2.0f, cColor(0.23f, 0.51f, 0.96f, 1.0f));
		else if(bHovered)
			DrawMatRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 1.0f, cColor(0.36f, 0.50f, 0.74f, 1.0f));
		else
			DrawMatRectOutline(mpSet, vPos + cVector3f(0, 0, 0.14f), t.mvSize, 1.0f, cColor(0.20f, 0.23f, 0.29f, 1.0f));
	}

	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ThumbCanvas_OnDraw);

bool cEditorWindowPrimitives::ThumbCanvas_OnMouseDown(iWidget* apWidget, const cGuiMessageData& aData)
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
			if(mpListMaterials && lListIdx >= 0 && lListIdx < mpListMaterials->GetItemNum())
			{
				mpListMaterials->SetSelectedItem(lListIdx, false, false, eListBoxSelectType_Select, true);
				SelectMaterialAtIndex(lListIdx);
			}
		}
		return true;
	}

	return false;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ThumbCanvas_OnMouseDown);

bool cEditorWindowPrimitives::ThumbCanvas_OnMouseMove(iWidget* apWidget, const cGuiMessageData& aData)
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
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ThumbCanvas_OnMouseMove);

bool cEditorWindowPrimitives::ThumbCanvas_OnMouseLeave(iWidget* apWidget, const cGuiMessageData& aData)
{
	mlHoveredTileIdx = -1;
	if(mpThumbCanvas)
	{
		mpThumbCanvas->SetToolTip(_W(""));
		mpThumbCanvas->SetToolTipEnabled(false);
	}
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, ThumbCanvas_OnMouseLeave);

bool cEditorWindowPrimitives::Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sKey, sSet, sLabel;
	if(GetActiveMatInfo(sKey, sSet, sLabel)==false)
		return true;

	int lPrevSel = mpListMaterials ? mpListMaterials->GetSelectedItem() : -1;
	cEditorBrowserFavorites::Get().ToggleFavorite(mpEditor, gsPrimScope, sKey, sSet, sLabel);
	UpdateMatList();
	if(mpListMaterials && lPrevSel >= 0 && lPrevSel < mpListMaterials->GetItemNum())
		mpListMaterials->SetSelectedItem(lPrevSel, false, false, eListBoxSelectType_Select, true);
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, Fav_OnPressed);

bool cEditorWindowPrimitives::AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sKey, sSet, sLabel;
	if(GetActiveMatInfo(sKey, sSet, sLabel)==false)
		return true;

	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
		sGrp = TrimPrimStr(mpGroupNameBox->GetText());

	if(sGrp.empty())
	{
		tWStringVec vGroups = cEditorBrowserFavorites::Get().GetGroupNames(gsPrimScope);
		sGrp = vGroups.empty() ? _W("Floors") : vGroups[0];
		if(mpGroupNameBox) mpGroupNameBox->SetText(sGrp);
	}

	bool bHadGroup = cEditorBrowserFavorites::Get().HasGroup(gsPrimScope, sGrp);
	cEditorBrowserFavorites::Get().ToggleInGroup(mpEditor, gsPrimScope, sGrp, sKey, sSet, sLabel);

	if(bHadGroup==false)
	{
		tWString sCur = mpCBMatSets->GetText();
		BuildMatSetList();
		for(int i = 0; i < mpCBMatSets->GetItemNum(); ++i)
		{
			if(mpCBMatSets->GetItemText(i) == sCur) { mpCBMatSets->SetSelectedItem(i, false, false); break; }
		}
	}

	UpdateMatList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, AddToGroup_OnPressed);

bool cEditorWindowPrimitives::NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpGroupNameBox==NULL) return true;
	tWString sGrp = TrimPrimStr(mpGroupNameBox->GetText());
	if(sGrp.empty() || sGrp == _W("Favorites")) return true;

	cEditorBrowserFavorites::Get().CreateGroup(mpEditor, gsPrimScope, sGrp);

	tWString sKey, sSet, sLabel;
	if(GetActiveMatInfo(sKey, sSet, sLabel))
		cEditorBrowserFavorites::Get().AddToGroup(mpEditor, gsPrimScope, sGrp, sKey, sSet, sLabel);

	tWString sCur = mpCBMatSets->GetText();
	BuildMatSetList();
	for(int i = 0; i < mpCBMatSets->GetItemNum(); ++i)
	{
		if(mpCBMatSets->GetItemText(i) == sCur) { mpCBMatSets->SetSelectedItem(i, false, false); break; }
	}
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, NewGroup_OnPressed);

bool cEditorWindowPrimitives::DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
		sGrp = TrimPrimStr(mpGroupNameBox->GetText());
	if(sGrp.empty() || cEditorBrowserFavorites::Get().HasGroup(gsPrimScope, sGrp)==false)
		return true;

	cEditorBrowserFavorites::Get().DeleteGroup(mpEditor, gsPrimScope, sGrp);
	if(mpGroupNameBox) mpGroupNameBox->SetText(_W(""));
	BuildMatSetList();
	mpCBMatSets->SetSelectedItem(0, false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowPrimitives, DelGroup_OnPressed);

//-------------------------------------------------------------------

void cEditorWindowPrimitives::OnInitLayout()
{
	mpBGFrame->SetSize(cVector2f(200, 786));

	///////////////////////////////////////////////////
	// Material Browser (category + Grid toggle, live search, list / 2x3+ thumbnail grid, fav/groups)
	mpGMaterialBrowser = mpSet->CreateWidgetGroup(cVector3f(5, 8, 0.1f), cVector2f(184, 364), _W("Materials"), mpBGFrame);
	mpGMaterialBrowser->SetAccentColor(cColor(0.36f, 0.68f, 0.98f, 1.0f));

	mpCBMatSets = mpSet->CreateWidgetComboBox(cVector3f(8, 12, 0.1f), cVector2f(122, 25), _W(""), mpGMaterialBrowser);
	mpCBMatSets->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MatSet_OnChange));

	mpButtonViewMode = mpSet->CreateWidgetButton(cVector3f(133, 12, 0.1f), cVector2f(43, 25), _W("Grid"), mpGMaterialBrowser, true);
	mpButtonViewMode->SetToolTipEnabled(true);
	mpButtonViewMode->SetToolTip(_W("Toggle Thumbnail Grid / List view"));
	mpButtonViewMode->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ViewMode_OnPressed));

	mpSearchBox = mpSet->CreateWidgetTextBox(cVector3f(8, 42, 0.1f), cVector2f(142, 24), _W(""), mpGMaterialBrowser);
	mpSearchBox->SetDefaultFontSize(11.5f);
	mpSearchBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Search_OnTextChange));

	mpButtonClearSearch = mpSet->CreateWidgetButton(cVector3f(152, 42, 0.1f), cVector2f(24, 24), _W("X"), mpGMaterialBrowser);
	mpButtonClearSearch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ClearSearch_OnPressed));

	mpListMaterials = mpSet->CreateWidgetListBox(cVector3f(8, 71, 0.1f), cVector2f(168, 222), mpGMaterialBrowser);
	mpListMaterials->SetDefaultFontSize(11.5f);
	mpListMaterials->SetBackgroundZ(0.001f);
	mpListMaterials->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(MatList_OnChange));

	mpThumbFrame = mpSet->CreateWidgetFrame(cVector3f(8, 71, 0.1f), cVector2f(168, 222), true, mpGMaterialBrowser, false, true);
	mpThumbFrame->SetDrawBackground(true);
	mpThumbFrame->SetBackgroundZ(0.001f);
	mpThumbFrame->SetBackGroundColor(mpSet->GetSkin()->IsModernDarkTheme() ? cColor(0.082f, 0.094f, 0.125f, 1.0f) : cColor(0.25f, 1.0f));
	mpThumbFrame->SetVisible(false);
	mpThumbFrame->SetEnabled(false);

	mpThumbCanvas = mpSet->CreateWidgetFrame(cVector3f(0, 0, 0.2f), cVector2f(152, 222), false, mpThumbFrame, false, false);
	mpThumbCanvas->SetDrawBackground(false);
	mpThumbCanvas->AddCallback(eGuiMessage_OnDraw, this, kGuiCallback(ThumbCanvas_OnDraw));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseDown, this, kGuiCallback(ThumbCanvas_OnMouseDown));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseMove, this, kGuiCallback(ThumbCanvas_OnMouseMove));
	mpThumbCanvas->AddCallback(eGuiMessage_MouseLeave, this, kGuiCallback(ThumbCanvas_OnMouseLeave));

	mpButtonFav = mpSet->CreateWidgetButton(cVector3f(8, 299, 0.1f), cVector2f(82, 25), _W("+ Fav"), mpGMaterialBrowser);
	mpButtonFav->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Fav_OnPressed));

	mpButtonAddToGroup = mpSet->CreateWidgetButton(cVector3f(94, 299, 0.1f), cVector2f(82, 25), _W("+ Grp"), mpGMaterialBrowser);
	mpButtonAddToGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddToGroup_OnPressed));

	mpGroupNameBox = mpSet->CreateWidgetTextBox(cVector3f(8, 329, 0.1f), cVector2f(88, 24), _W(""), mpGMaterialBrowser);
	mpGroupNameBox->SetDefaultFontSize(11.0f);
	mpGroupNameBox->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonNewGroup = mpSet->CreateWidgetButton(cVector3f(99, 329, 0.1f), cVector2f(40, 24), _W("+New"), mpGMaterialBrowser);
	mpButtonNewGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonDelGroup = mpSet->CreateWidgetButton(cVector3f(142, 329, 0.1f), cVector2f(34, 24), _W("Del"), mpGMaterialBrowser);
	mpButtonDelGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(DelGroup_OnPressed));

	///////////////////////////////////////////////////
	// Primitive Properties
	cVector3f vPos = cVector3f(8, 380, 1);

	mpInpPrimitiveType = CreateInputEnum(vPos, _W("Type"), "", tWStringList(), mpBGFrame, 174);
	cEditorEditModePrimitives* pEditMode = (cEditorEditModePrimitives*)mpEditMode;
	for(int i=0; i<pEditMode->GetTypeNum(); ++i)
	{
		iEntityWrapperType* pType = pEditMode->GetType(i);
		mpInpPrimitiveType->AddValue(cString::To16Char(pType->GetXmlElementName()));
	}

	vPos.y += mpInpPrimitiveType->GetSize().y + 10;

	mpInputMaterial = CreateInputFile(vPos, _W("Material"), "InputMaterial", mpBGFrame, 120);
	mpInputMaterial->SetBrowserType(eEditorResourceType_Material);

	vPos.y += mpInputMaterial->GetSize().y + 10;

	mpInputTileAmount = CreateInputVec3(vPos, _W("Tile Amount"), "InputTileAmount", mpBGFrame);
	vPos.y += mpInputTileAmount->GetSize().y + 10;

	mpInputTileOffset = CreateInputVec3(vPos, _W("Tile Offset"), "InputTileOffset", mpBGFrame);
	vPos.y += mpInputTileOffset->GetSize().y + 10;

	mpInpTextureAngle = CreateInputNumber(vPos, _W("Texture Angle (deg)"), "", mpBGFrame, 120, 15);
	mpInpTextureAngle->SetLowerBound(true, 0.0f);
	mpInpTextureAngle->SetUpperBound(true, 360.0f);
	vPos.y += mpInpTextureAngle->GetSize().y + 10;

	mpInputAlignToWorld = CreateInputBool(vPos, _W("Align to World Coordinates"), "InputAlignToWorld", mpBGFrame);
	vPos.y += mpInputAlignToWorld->GetSize().y + 8;

	mpInputCastShadows = CreateInputBool(vPos, _W("Cast Shadows"), "InputCastShadows", mpBGFrame);
	vPos.y += mpInputCastShadows->GetSize().y + 8;

	mpInpCollides = CreateInputBool(vPos, _W("Collides"), "", mpBGFrame);

	mpInpPrimitiveType->SetValue(0);
	mpInputMaterial->SetValue(_W(""),false);
	mpInputTileAmount->SetValue(1,false,true);
	mpInputTileOffset->SetValue(0,false, true);
	mpInpTextureAngle->SetValue(0,false);
	mpInputAlignToWorld->SetValue(false,false,true);
	mpInputCastShadows->SetValue(false,false,true);
	mpInpCollides->SetValue(true,false,true);

	BuildMatSetList();
	if(mpCBMatSets->GetItemNum() > 0)
	{
		int lInitialSet = 0;
		bool bHasFavs = cEditorBrowserFavorites::Get().GetGroupItems(gsPrimScope, _W("Favorites")).empty()==false;
		if(bHasFavs==false && mvTextureDirLabels.empty()==false)
		{
			for(int i = 0; i < mpCBMatSets->GetItemNum(); ++i)
			{
				if(mpCBMatSets->GetItemText(i) == mvTextureDirLabels[0])
				{
					lInitialSet = i;
					break;
				}
			}
		}
		mpCBMatSets->SetSelectedItem(lInitialSet, false, false);
	}
	UpdateMatList();
	ApplyViewMode();
}

void cEditorWindowPrimitives::OnSetActive(bool abX)
{
	if(abX)
	{
		Reset();
		UpdateFavGroupButtons();
	}
}

void cEditorWindowPrimitives::ResetInputs()
{
}

bool cEditorWindowPrimitives::WindowSpecificInputCallback(iEditorInput* apInput)
{
	if(apInput==mpInpPrimitiveType)
		((cEditorEditModePrimitives*)mpEditMode)->SetPrimitiveType(mpInpPrimitiveType->GetValue());
	else if(apInput==mpInputMaterial)
	{
		tWString sMat = mpEditor->GetPathRelToWD(mpInputMaterial->GetValue());
		if(sMat.empty()==false)
		{
			tWStringVec::iterator itFound = std::find(mvRecentMaterials.begin(), mvRecentMaterials.end(), sMat);
			if(itFound != mvRecentMaterials.end())
				mvRecentMaterials.erase(itFound);
			mvRecentMaterials.insert(mvRecentMaterials.begin(), sMat);
			if(mvRecentMaterials.size() > 30)
				mvRecentMaterials.resize(30);
			if(mpCBMatSets && mpCBMatSets->GetText() == gsPrimRecentLabel)
				UpdateMatList();
		}
		UpdateFavGroupButtons();
	}

	return true;
}

//-------------------------------------------------------------------
