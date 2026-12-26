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

#ifndef MODEL_EDITOR_WINDOW_MODEL_DOCTOR_H
#define MODEL_EDITOR_WINDOW_MODEL_DOCTOR_H

#include "../common/EditorWindow.h"

class cModelEditor;

//--------------------------------------------------------------------

enum eModelDoctorSeverity
{
	eModelDoctorSeverity_Error = 0,
	eModelDoctorSeverity_Warning,
	eModelDoctorSeverity_Info,
};

struct sModelDoctorIssue
{
	eModelDoctorSeverity mSeverity;
	tString msCategory;
	tString msObjectName;
	int mlEntityID;
	tString msSummary;
	tString msSuggestion;
};

//--------------------------------------------------------------------

class cModelEditorWindowModelDoctor : public iEditorWindowPopUp
{
public:
	cModelEditorWindowModelDoctor(cModelEditor* apEditor);
	~cModelEditorWindowModelDoctor();

	void RunScan();

protected:
	void OnInitLayout();
	void OnSetActive(bool abX);

	void ApplyThemeColors();
	void PopulateTable();
	void UpdateDetailBox();
	void FocusSelectedIssue();
	void RunAutoFixes();

	bool FilterBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(FilterBtn_Pressed);

	bool List_SelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(List_SelectionChange);

	bool List_DoubleClick(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(List_DoubleClick);

	bool ActionBtn_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(ActionBtn_Pressed);

	cModelEditor* mpModelEditor;

	// Header card
	cWidgetFrame* mpHeaderCard;
	cWidgetFrame* mpHeaderAccent;
	cWidgetLabel* mpLblTitle;
	cWidgetLabel* mpLblSummary;

	// Filter bar
	cWidgetButton* mpBtnFilterAll;
	cWidgetButton* mpBtnFilterErrors;
	cWidgetButton* mpBtnFilterWarnings;
	cWidgetButton* mpBtnRescan;

	// Issues table
	cWidgetMultiPropertyListBox* mpLstIssues;

	// Detail box
	cWidgetFrame* mpDetailFrame;
	cWidgetLabel* mpLblDetailTitle;
	cWidgetLabel* mpLblDetailBody;

	// Footer actions
	cWidgetButton* mpBtnSelectObj;
	cWidgetButton* mpBtnAutoFix;
	cWidgetButton* mpBtnClose;

	std::vector<sModelDoctorIssue> mvAllIssues;
	std::vector<int> mvFilteredIndices;
	int mlFilterMode; // 0 = All, 1 = Errors, 2 = Warnings
	int mlErrorCount;
	int mlWarnCount;
};

//--------------------------------------------------------------------

#endif // MODEL_EDITOR_WINDOW_MODEL_DOCTOR_H
