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

#include "EditorWindowAreas.h"
#include "EditorWindowObjectBrowser.h"
#include "EditorEditModeAreas.h"
#include "EntityWrapperArea.h"

//---------------------------------------------------------------------------

static const tString gsAreaScope = "Areas";
static const tWString gsAreaAllLabel = _W("All Areas");
static const tWString gsAreaFavLabel = _W("[Fav] Favorites");
static const tWString gsAreaGroupPrefix = _W("[Group] ");

static tWString TrimAreaStr(const tWString& asX)
{
	size_t a = 0;
	while(a < asX.size() && (asX[a] == _W(' ') || asX[a] == _W('\t'))) ++a;
	size_t b = asX.size();
	while(b > a && (asX[b - 1] == _W(' ') || asX[b - 1] == _W('\t'))) --b;
	return asX.substr(a, b - a);
}

//---------------------------------------------------------------------------

cEditorWindowAreas::cEditorWindowAreas(cEditorEditModeAreas* apEditMode) : iEditModeObjectCreatorWindow(apEditMode)
{
	mlCurrentSubType = 0;
	mpGroupTypeSelector = NULL;
	mpFilterSets = NULL;
	mpSearchBox = NULL;
	mpButtonClearSearch = NULL;
	mpListAreaTypes = NULL;
	mpButtonFav = NULL;
	mpButtonAddToGroup = NULL;
	mpGroupNameBox = NULL;
	mpButtonNewGroup = NULL;
	mpButtonDelGroup = NULL;
}

//---------------------------------------------------------------------------

bool cEditorWindowAreas::IsPersonalGroupSelected(tWString& asOutGroup) const
{
	if(mpFilterSets==NULL) return false;
	const tWString& sText = mpFilterSets->GetText();
	if(sText.size() > gsAreaGroupPrefix.size() && sText.substr(0, gsAreaGroupPrefix.size()) == gsAreaGroupPrefix)
	{
		asOutGroup = sText.substr(gsAreaGroupPrefix.size());
		return true;
	}
	return false;
}

//---------------------------------------------------------------------------

void cEditorWindowAreas::BuildFilterSets()
{
	cEditorBrowserFavorites::Get().EnsureLoaded(mpEditor);

	mpFilterSets->ClearItems();
	mpFilterSets->AddItem(gsAreaAllLabel);
	mpFilterSets->AddItem(gsAreaFavLabel);

	tWStringVec vGroups = cEditorBrowserFavorites::Get().GetGroupNames(gsAreaScope);
	for(size_t i = 0; i < vGroups.size(); ++i)
		mpFilterSets->AddItem(gsAreaGroupPrefix + vGroups[i]);
}

//---------------------------------------------------------------------------

void cEditorWindowAreas::UpdateAreaList()
{
	if(mpListAreaTypes==NULL)
		return;

	cEditorEditModeAreas* pEditMode = (cEditorEditModeAreas*)mpEditMode;
	int lCurrentSubType = mlCurrentSubType;

	mpListAreaTypes->ClearItems();
	mvListedTypeIndices.clear();

	bool bFavOnly = (mpFilterSets && mpFilterSets->GetText() == gsAreaFavLabel);
	tWString sGroupName;
	bool bGroupOnly = !bFavOnly && IsPersonalGroupSelected(sGroupName);

	int lSelectIdx = -1;
	for(size_t i = 0; i < mvAreaTypes.size(); ++i)
	{
		const tWString& sType = mvAreaTypes[i];

		if(bFavOnly && cEditorBrowserFavorites::Get().IsFavorite(gsAreaScope, sType)==false)
			continue;
		if(bGroupOnly && cEditorBrowserFavorites::Get().IsInGroup(gsAreaScope, sGroupName, sType)==false)
			continue;

		if(msSearch.empty()==false && cString::ToLowerCaseW(sType).find(msSearch) == tWString::npos)
			continue;

		bool bFav = cEditorBrowserFavorites::Get().IsFavorite(gsAreaScope, sType);
		mpListAreaTypes->AddItem((bFav ? _W("[*] ") : _W("")) + sType);
		mvListedTypeIndices.push_back((int)i);

		if((int)i == lCurrentSubType)
			lSelectIdx = (int)mvListedTypeIndices.size() - 1;
	}

	if(mvListedTypeIndices.empty() && (bFavOnly || bGroupOnly))
	{
		cWidgetItem* pHint = mpListAreaTypes->AddItem(bFavOnly ? _W("(No favorites yet)") : _W("(Group is empty)"));
		pHint->SetSelectable(false);
	}

	if(mpGroupTypeSelector)
		mpGroupTypeSelector->SetText(_W("Areas (") + cString::ToStringW((int)mvListedTypeIndices.size()) + _W(")"));

	if(lSelectIdx >= 0)
		mpListAreaTypes->SetSelectedItem(lSelectIdx, false, false);
	else if(mvListedTypeIndices.empty()==false)
	{
		mpListAreaTypes->SetSelectedItem(0, false, false);
		mlCurrentSubType = mvListedTypeIndices[0];
		pEditMode->SetSubType(mlCurrentSubType);
	}

	UpdateFavGroupButtons();
}

//---------------------------------------------------------------------------

void cEditorWindowAreas::UpdateFavGroupButtons()
{
	int lSel = mpListAreaTypes ? mpListAreaTypes->GetSelectedItem() : -1;
	bool bHasSel = (lSel >= 0 && lSel < (int)mvListedTypeIndices.size());
	tWString sKey = bHasSel ? mvAreaTypes[mvListedTypeIndices[lSel]] : _W("");

	if(mpButtonFav)
	{
		mpButtonFav->SetEnabled(bHasSel);
		bool bFav = bHasSel && cEditorBrowserFavorites::Get().IsFavorite(gsAreaScope, sKey);
		mpButtonFav->SetText(bFav ? _W("- Fav") : _W("+ Fav"));
	}

	if(mpButtonAddToGroup)
	{
		mpButtonAddToGroup->SetEnabled(bHasSel);
		tWString sGrp;
		if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
			sGrp = TrimAreaStr(mpGroupNameBox->GetText());
		bool bInGrp = bHasSel && !sGrp.empty() && cEditorBrowserFavorites::Get().IsInGroup(gsAreaScope, sGrp, sKey);
		mpButtonAddToGroup->SetText(bInGrp ? _W("- Grp") : _W("+ Grp"));
	}
}

//---------------------------------------------------------------------------

bool cEditorWindowAreas::FilterSet_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp) && mpGroupNameBox)
		mpGroupNameBox->SetText(sGrp);
	UpdateAreaList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, FilterSet_OnChange);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::Search_OnTextChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox)
		msSearch = cString::ToLowerCaseW(TrimAreaStr(mpSearchBox->GetText()));
	UpdateAreaList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, Search_OnTextChange);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::ClearSearch_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpSearchBox)
		mpSearchBox->SetText(_W(""));
	msSearch = _W("");
	UpdateAreaList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, ClearSearch_OnPressed);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::AreaList_OnChange(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpListAreaTypes->GetSelectedItem();
	if(lSel >= 0 && lSel < (int)mvListedTypeIndices.size())
	{
		cEditorEditModeAreas* pEditMode = (cEditorEditModeAreas*)mpEditMode;
		mlCurrentSubType = mvListedTypeIndices[lSel];
		pEditMode->SetSubType(mlCurrentSubType);
	}
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, AreaList_OnChange);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::Fav_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpListAreaTypes ? mpListAreaTypes->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvListedTypeIndices.size())
		return true;

	tWString sKey = mvAreaTypes[mvListedTypeIndices[lSel]];
	cEditorBrowserFavorites::Get().ToggleFavorite(mpEditor, gsAreaScope, sKey, _W(""), sKey);
	UpdateAreaList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, Fav_OnPressed);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::AddToGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	int lSel = mpListAreaTypes ? mpListAreaTypes->GetSelectedItem() : -1;
	if(lSel < 0 || lSel >= (int)mvListedTypeIndices.size())
		return true;

	tWString sKey = mvAreaTypes[mvListedTypeIndices[lSel]];
	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
		sGrp = TrimAreaStr(mpGroupNameBox->GetText());

	if(sGrp.empty())
	{
		tWStringVec vGroups = cEditorBrowserFavorites::Get().GetGroupNames(gsAreaScope);
		sGrp = vGroups.empty() ? _W("Pinned") : vGroups[0];
		if(mpGroupNameBox) mpGroupNameBox->SetText(sGrp);
	}

	bool bHadGroup = cEditorBrowserFavorites::Get().HasGroup(gsAreaScope, sGrp);
	cEditorBrowserFavorites::Get().ToggleInGroup(mpEditor, gsAreaScope, sGrp, sKey, _W(""), sKey);

	if(bHadGroup==false)
	{
		tWString sCur = mpFilterSets->GetText();
		BuildFilterSets();
		for(int i = 0; i < mpFilterSets->GetItemNum(); ++i)
		{
			if(mpFilterSets->GetItemText(i) == sCur) { mpFilterSets->SetSelectedItem(i, false, false); break; }
		}
	}

	UpdateAreaList();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, AddToGroup_OnPressed);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::NewGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	if(mpGroupNameBox==NULL) return true;
	tWString sGrp = TrimAreaStr(mpGroupNameBox->GetText());
	if(sGrp.empty() || sGrp == _W("Favorites")) return true;

	cEditorBrowserFavorites::Get().CreateGroup(mpEditor, gsAreaScope, sGrp);

	int lSel = mpListAreaTypes ? mpListAreaTypes->GetSelectedItem() : -1;
	if(lSel >= 0 && lSel < (int)mvListedTypeIndices.size())
	{
		tWString sKey = mvAreaTypes[mvListedTypeIndices[lSel]];
		cEditorBrowserFavorites::Get().AddToGroup(mpEditor, gsAreaScope, sGrp, sKey, _W(""), sKey);
	}

	tWString sCur = mpFilterSets->GetText();
	BuildFilterSets();
	for(int i = 0; i < mpFilterSets->GetItemNum(); ++i)
	{
		if(mpFilterSets->GetItemText(i) == sCur) { mpFilterSets->SetSelectedItem(i, false, false); break; }
	}
	UpdateFavGroupButtons();
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, NewGroup_OnPressed);

//---------------------------------------------------------------------------

bool cEditorWindowAreas::DelGroup_OnPressed(iWidget* apWidget, const cGuiMessageData& aData)
{
	tWString sGrp;
	if(IsPersonalGroupSelected(sGrp)==false && mpGroupNameBox)
		sGrp = TrimAreaStr(mpGroupNameBox->GetText());
	if(sGrp.empty() || cEditorBrowserFavorites::Get().HasGroup(gsAreaScope, sGrp)==false)
		return true;

	cEditorBrowserFavorites::Get().DeleteGroup(mpEditor, gsAreaScope, sGrp);
	if(mpGroupNameBox) mpGroupNameBox->SetText(_W(""));
	BuildFilterSets();
	mpFilterSets->SetSelectedItem(0, false, true);
	return true;
}
kGuiCallbackDeclaredFuncEnd(cEditorWindowAreas, DelGroup_OnPressed);

//---------------------------------------------------------------------------

void cEditorWindowAreas::OnInitLayout()
{
	mpBGFrame->SetSize(cVector2f(200, 400));
	mpBGFrame->SetClipActive(false);

	mpGroupTypeSelector = mpSet->CreateWidgetGroup(cVector3f(5, 8, 0.1f), cVector2f(190, 354), _W("Areas"), mpBGFrame);
	mpGroupTypeSelector->SetAccentColor(cColor(0.20f, 0.84f, 0.56f, 1.0f));

	mpFilterSets = mpSet->CreateWidgetComboBox(cVector3f(8, 12, 0.2f), cVector2f(174, 25), _W(""), mpGroupTypeSelector);
	mpFilterSets->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(FilterSet_OnChange));

	mpSearchBox = mpSet->CreateWidgetTextBox(cVector3f(8, 42, 0.1f), cVector2f(148, 24), _W(""), mpGroupTypeSelector);
	mpSearchBox->SetDefaultFontSize(11.5f);
	mpSearchBox->AddCallback(eGuiMessage_TextChange, this, kGuiCallback(Search_OnTextChange));

	mpButtonClearSearch = mpSet->CreateWidgetButton(cVector3f(158, 42, 0.1f), cVector2f(24, 24), _W("X"), mpGroupTypeSelector);
	mpButtonClearSearch->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(ClearSearch_OnPressed));

	mpListAreaTypes = mpSet->CreateWidgetListBox(cVector3f(8, 71, 0.1f), cVector2f(174, 212), mpGroupTypeSelector);
	mpListAreaTypes->SetDefaultFontSize(11.5f);
	mpListAreaTypes->SetBackgroundZ(0.001f);
	mpListAreaTypes->AddCallback(eGuiMessage_SelectionChange, this, kGuiCallback(AreaList_OnChange));

	mpButtonFav = mpSet->CreateWidgetButton(cVector3f(8, 289, 0.1f), cVector2f(84, 25), _W("+ Fav"), mpGroupTypeSelector);
	mpButtonFav->SetAccentColor(cColor(0.96f, 0.72f, 0.20f, 1.0f));
	mpButtonFav->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(Fav_OnPressed));

	mpButtonAddToGroup = mpSet->CreateWidgetButton(cVector3f(96, 289, 0.1f), cVector2f(86, 25), _W("+ Grp"), mpGroupTypeSelector);
	mpButtonAddToGroup->SetAccentColor(cColor(0.22f, 0.78f, 0.92f, 1.0f));
	mpButtonAddToGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(AddToGroup_OnPressed));

	mpGroupNameBox = mpSet->CreateWidgetTextBox(cVector3f(8, 319, 0.1f), cVector2f(94, 24), _W(""), mpGroupTypeSelector);
	mpGroupNameBox->SetDefaultFontSize(11.0f);
	mpGroupNameBox->AddCallback(eGuiMessage_TextBoxEnter, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonNewGroup = mpSet->CreateWidgetButton(cVector3f(105, 319, 0.1f), cVector2f(40, 24), _W("+New"), mpGroupTypeSelector);
	mpButtonNewGroup->SetAccentColor(cColor(0.18f, 0.82f, 0.52f, 1.0f));
	mpButtonNewGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(NewGroup_OnPressed));

	mpButtonDelGroup = mpSet->CreateWidgetButton(cVector3f(148, 319, 0.1f), cVector2f(34, 24), _W("Del"), mpGroupTypeSelector);
	mpButtonDelGroup->SetAccentColor(cColor(0.90f, 0.30f, 0.36f, 1.0f));
	mpButtonDelGroup->AddCallback(eGuiMessage_ButtonPressed, this, kGuiCallback(DelGroup_OnPressed));

	mvAreaTypes.clear();
	cEditorEditModeAreas* pEditMode = (cEditorEditModeAreas*)mpEditMode;
	for(int i=0;i<pEditMode->GetTypeNum();++i)
	{
		cEntityWrapperTypeArea* pAreaType = (cEntityWrapperTypeArea*)pEditMode->GetType(i);
		mvAreaTypes.push_back(cString::To16Char(pAreaType->GetAreaType()));
	}

	BuildFilterSets();
	mpFilterSets->SetSelectedItem(0, false, false);
	UpdateAreaList();
}

//---------------------------------------------------------------------------
