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

#ifndef HPL_GUI_POP_UP_FILE_PICKER_H
#define HPL_GUI_POP_UP_FILE_PICKER_H

#include "gui/WidgetBaseClasses.h"
#include "gui/GuiPopUp.h"

namespace hpl {

	class cGuiSet;
	class cGuiSkin;

	class cWidgetWindow;
	class cWidgetMultiPropertyListBox;
	class cWidgetListBox;
	class cWidgetButton;
	class cWidgetTextBox;
	class cWidgetComboBox;
	class cWidgetLabel;
	class cWidgetFrame;

	//---------------------------------------------------------------

	//---------------------------------------------------------------

	class cGuiPopUpFilePicker : public iGuiPopUp, public iFileBrowser
	{
	public:
		cGuiPopUpFilePicker(cGuiSet* apSet, cGuiSkin* apSkin, eFilePickerType aeType, const tWString &asStartPath, bool abShowHiddenFiles,
							void *apCallbackObject, tGuiCallbackFunc apCallback, const tWString& asStartFilename=_W(""));
		virtual ~cGuiPopUpFilePicker();

		void Init();

		void SetSaveFileDest( tWString &asFileName );
		void SetLoadFileListDest( tWStringVec &asFileList );
		void AddCustomPlace(const tWString& asLabel, const tWString& asTargetPath);
		void SetFolderSelectMode(bool abX, const tWString& asTitle = _W("Select Folder"));

	protected:
		/////////////////////////////
		// Own functions
		void OnCloseSpecific();

		bool Button_Pressed(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Button_Pressed);

		bool MessageBoxReturnCallback( iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(MessageBoxReturnCallback);

		bool Directory_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Directory_OnSelectionChange);

		bool PathInput_OnEnter(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(PathInput_OnEnter);

		bool Places_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(Places_OnSelectionChange);

		bool SearchInput_OnChange(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(SearchInput_OnChange);

		bool FileList_OnSelectionDblClick(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(FileList_OnSelectionDblClick);

		bool FileList_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(FileList_OnSelectionChange);

		bool FilterList_OnSelectionChange(iWidget* apWidget, const cGuiMessageData& aData);
		kGuiCallbackDeclarationEnd(FilterList_OnSelectionChange);

		tWString CleanUserPathInput(const tWString& asRaw) const;
		bool TryNavigatePathInput(const tWString& asRawInput, bool abAllowAutoTriggerFile);
		void PopulatePlacesList();
		void SetStatusMessage(const tWString& asMsg, bool abIsError = false);

		void BuildSaveFileName();
		void BuildLoadFileList();

		void OnAddFilter();
		void OnNavigate();
		void PopulateFileList();

		void ClosePopUp(bool abPickedFile);

		//////////////////////////////
		// Data
		tWString msStartFilename;

		tWString* mpSaveFileDest;
		tWStringVec* mpLoadFileListDest;

		eFilePickerType mPickerType;
		bool mbCallbackInvoked;
		bool mbUpdatingPlaces;
		bool mbFolderSelectMode;

		cGuiGfxElement* mvGfxFileTypeIcons[6];
		cGuiGfxElement* mpGfxUpButton;

		cWidgetComboBox* mpCurrentDirectory;
		cWidgetTextBox* mpPathInput;
		cWidgetButton* mpBtnGo;
		cWidgetListBox* mpPlacesList;
		tWStringVec mvPlaceTargets;
		cWidgetTextBox* mpSearchInput;
		cWidgetButton* mpBtnClearSearch;
		cWidgetMultiPropertyListBox* mpFileList;
		cWidgetLabel* mpLblFileName;
		cWidgetTextBox* mpCurrentFileName;
		cWidgetComboBox* mpFilterList;
		cWidgetLabel* mpStatusLabel;
		cWidgetButton* mvButtons[3];
		
		void* mpCallbackObject;
		tGuiCallbackFunc mpCallback;
	};
};

#endif // HPL_GUI_POP_UP_FILE_PICKER_H
