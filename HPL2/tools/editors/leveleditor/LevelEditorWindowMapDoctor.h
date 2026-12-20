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

#ifndef LEVEL_EDITOR_WINDOW_MAP_DOCTOR_H
#define LEVEL_EDITOR_WINDOW_MAP_DOCTOR_H

#include "../common/EditorWindow.h"

#include <vector>

//--------------------------------------------------------------------

enum eMapDoctorSeverity
{
	eMapDocSev_Error = 0,
	eMapDocSev_Warning,
	eMapDocSev_Info
};

struct cMapDoctorIssue
{
	eMapDoctorSeverity mSeverity;
	tString msCategory;
	tString msObjectName;
	int mlEntityID; // -1 for map-level issues
	tString msSummary;
	tString msSuggestion;

	cMapDoctorIssue()
		: mSeverity(eMapDocSev_Info)
		, mlEntityID(-1)
	{}
};

//--------------------------------------------------------------------

class cLevelEditorWindowMapDoctor : public iEditorWindowPopUp
{
public:
	cLevelEditorWindowMapDoctor(iEditorBase* apEditor);
	~cLevelEditorWindowMapDoctor();

	void RunScan();
	void Reset();

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);

	void PopulateTable();
	void UpdateDetailPanel();
	void FocusSelectedIssue();

	tWString FindCompanionLangFile(const tWString& asMapPath) const;

	bool Filter_Changed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Filter_Changed);

	bool List_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(List_SelectionChange);

	bool List_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(List_DoubleClick);

	bool BtnRescan_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnRescan_Pressed);

	bool BtnFocus_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFocus_Pressed);

	bool BtnFixDuplicates_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnFixDuplicates_Pressed);

	bool BtnClose_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BtnClose_Pressed);

	cWidgetLabel* mpLblSummary;
	cWidgetComboBox* mpCmbFilter;
	cWidgetButton* mpBtnRescan;
	cWidgetMultiPropertyListBox* mpLstIssues;

	cWidgetFrame* mpDetailFrame;
	cWidgetLabel* mpLblDetailTitle;
	cWidgetLabel* mpLblDetailBody;

	cWidgetButton* mpBtnFocus;
	cWidgetButton* mpBtnFixDuplicates;
	cWidgetButton* mpBtnClose;

	std::vector<cMapDoctorIssue> mvAllIssues;
	std::vector<int> mvFilteredIndices;
	int mlErrorCount;
	int mlWarnCount;
	int mlInfoCount;
	int mlDuplicateCount;
};

//--------------------------------------------------------------------

#endif // LEVEL_EDITOR_WINDOW_MAP_DOCTOR_H
