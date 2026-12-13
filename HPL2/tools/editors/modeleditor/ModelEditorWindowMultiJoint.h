/*
 * Copyright © 2009-2020 Frictional Games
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

#ifndef MODEL_EDITOR_WINDOW_MULTI_JOINT_H
#define MODEL_EDITOR_WINDOW_MULTI_JOINT_H

#include "../common/EditorWindow.h"
#include "../common/EditorTypes.h"

#include <set>
#include <vector>

class cModelEditor;
class cModelEditorWorld;
class cEntityWrapperBody;
class iEntityWrapperJoint;

//--------------------------------------------------------------------

class cModelEditorWindowMultiJoint : public iEditorWindowPopUp
{
public:
	cModelEditorWindowMultiJoint(cModelEditor* apEditor);
	~cModelEditorWindowMultiJoint();

protected:
	struct sJointGroupInfo
	{
		eEditorEntityJointType mJointType;
		tString msGroupLabel;
		tString msDefaultSuffix;
		std::vector<iEntityWrapperJoint*> mvJoints;
		std::set<int> msetBodyIDs;
		std::set<int> msetShapeIDs;
		std::set<int> msetSubMeshIDs;
		std::set<int> msetAuxEntityIDs;
		std::set<tString> msetSubMeshNames;
	};

	struct sEntityTypeOption
	{
		tWString msDisplay;
		tString msType;
		tString msSubType;
	};

	void OnInitLayout();
	void OnSetActive(bool abX);

	void AnalyzeCurrentModel();
	void RefreshUI();
	void PopulateTypeOptionsForRow(int alRow, eEditorEntityJointType aJointType);

	bool SaveSubMeshSubsetToMSH(cMesh* apSrcMesh, const std::set<tString>& asetSubMeshNames, const tWString& asOutMshPath);
	bool ExportSplitPart(cModelEditorWorld* apWorld,
						 const sJointGroupInfo& aGroup,
						 const tString& asTypeName,
						 const tString& asSubTypeName,
						 const tWString& asOutEntPath,
						 const tWString& asOutMshPath);
	bool ExportCompoundFile(cModelEditorWorld* apWorld,
							const tString& asBaseName,
							const std::vector<tWString>& avPartEntPaths,
							const std::vector<tString>& avPartNames,
							tWString& asOutCompoundPath);

	bool ExecuteSplitExport();
	bool ApplySingleEntityGrabPreset();

	bool Button_OnPressed(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(Button_OnPressed);

	bool BrowseDir_Callback(iWidget* apWidget, const cGuiMessageData& aData);
	kGuiCallbackDeclarationEnd(BrowseDir_Callback);

	////////////////////////////////////////////////////
	// Data
	cModelEditor* mpModelEditor;

	std::vector<sJointGroupInfo> mvGroups;
	std::vector<sEntityTypeOption> mvRowTypeOptions[4];
	tWString msSelectedOutDir;
	tWStringVec mvBrowseFiles;

	// UI widgets
	cWidgetLabel* mpLabelStatus;

	cWidgetGroup* mpGroupParts;
	cWidgetLabel* mpLabelColJoint;
	cWidgetLabel* mpLabelColSuffix;
	cWidgetLabel* mpLabelColType;
	cWidgetLabel* mvRowLabelJoint[4];
	cWidgetTextBox* mvRowInputSuffix[4];
	cWidgetComboBox* mvRowComboType[4];

	cWidgetLabel* mpLabelPrimary;
	cWidgetComboBox* mpComboPrimary;

	cWidgetGroup* mpGroupOutput;
	cWidgetLabel* mpLabelBaseName;
	cWidgetTextBox* mpInputBaseName;
	cWidgetLabel* mpLabelOutDir;
	cWidgetTextBox* mpInputOutDir;
	cWidgetButton* mpButtonBrowseDir;
	cWidgetCheckBox* mpCheckCompound;

	cWidgetButton* mpButtonExport;
	cWidgetButton* mpButtonGrabPreset;
	cWidgetButton* mpButtonClose;
};

//--------------------------------------------------------------------

#endif // MODEL_EDITOR_WINDOW_MULTI_JOINT_H
